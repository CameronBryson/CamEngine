"""Build CamEngine and run the Windows CPU or OpenGL verification suite."""

import argparse
from contextlib import nullcontext
import ctypes
from ctypes import wintypes
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time


ROOT = Path(__file__).resolve().parents[1]
ARTIFACTS = ROOT / "build" / "verification"
CONFIGURATIONS = ("Debug", "Release")


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def find_msbuild():
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    if vswhere.is_file():
        output = subprocess.check_output(
            [str(vswhere), "-latest", "-products", "*", "-version", "[17.0,18.0)",
             "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
             "-find", r"MSBuild\**\Bin\amd64\MSBuild.exe"],
            text=True,
        ).splitlines()
        if output:
            return Path(output[0])
    raise RuntimeError("VS2022 x64 MSBuild was not found. Install the C++ Build Tools or pass --msbuild.")


def run_logged(command, log, *, cwd=ROOT, env=None, timeout=1200):
    print(f"{subprocess.list2cmdline(command)} (log: {log})", flush=True)
    with log.open("wb") as stream:
        result = subprocess.run(command, cwd=cwd, env=env, stdout=stream, stderr=subprocess.STDOUT, timeout=timeout)
    require(result.returncode == 0, f"Exit {result.returncode}; see {log}")
    return log.read_text(encoding="utf-8", errors="replace")


def verify_conan_lookup(scratch, artifacts, fixture_env):
    caller = scratch / "lookup" / "unrelated caller"
    tools = caller.parent / "configured tools"
    caller.mkdir(parents=True)
    tools.mkdir()
    for file in (caller / "conan.cmd", tools / "conan.cmd", tools / "conan.exe"):
        file.touch()

    # Inspect resolution without launching the placeholder files.
    command = [sys.executable, "-X", "utf8", "-c",
               "import runpy, sys; print(runpy.run_path(sys.argv[1])['find_conan']() or '')",
               str(ROOT / "init.py")]
    env = {**fixture_env, "PATH": f'.{os.pathsep}"{tools}"', "PATHEXT": ".CMD;.EXE"}
    output = run_logged(command, artifacts / "conan-path.log", cwd=caller, env=env, timeout=30)
    require(Path(output.strip()) == tools / "conan.cmd", "Conan lookup must honor absolute PATH and PATHEXT order")
    env["PATH"] = "."
    output = run_logged(command, artifacts / "conan-relative-path.log", cwd=caller, env=env, timeout=30)
    require(not output.strip(), "Conan lookup must ignore caller-relative PATH entries")


def verify_bootstrap(scratch, artifacts, fixture_env):
    verify_conan_lookup(scratch, artifacts, fixture_env)
    for name, debug_status, release_status, premake_fails, expected in (
        ("debug-fails", 17, 0, False, 17),
        ("release-fails", 0, 23, False, 23),
        ("premake-fails", 0, 0, True, 1),
        ("success", 0, 0, False, 0),
    ):
        project = scratch / name
        caller = project / "unrelated caller"
        tools = project / "fake tools"
        caller.mkdir(parents=True)
        tools.mkdir()
        shutil.copyfile(ROOT / "init.py", project / "init.py")
        shutil.copyfile(ROOT / "premake5.exe", project / "premake5.exe")
        (project / "premake5.lua").write_text(
            'local stages = assert(io.open("stages.txt", "a"))\n'
            'stages:write("Premake\\n")\nstages:close()\n'
            + ('error("intentional Premake failure")\n' if premake_fails else ""),
            encoding="ascii",
        )
        (tools / "conan.cmd").write_text(
            "@echo off\n"
            'if not exist "init.py" exit /b 90\n'
            'if "%*"=="install . --build missing --output-folder=./dependencies --settings=build_type=Debug" (\n'
            f'    echo Debug>>stages.txt\n    exit /b {debug_status}\n)\n'
            'if "%*"=="install . --build missing --output-folder=./dependencies --settings=build_type=Release" (\n'
            f'    echo Release>>stages.txt\n    exit /b {release_status}\n)\n'
            "exit /b 92\n",
            encoding="ascii",
        )
        env = {**fixture_env, "PATH": str(tools) + os.pathsep + fixture_env["PATH"]}
        log = artifacts / f"bootstrap-{name}.log"
        with log.open("wb") as stream:
            result = subprocess.run([sys.executable, str(project / "init.py")], cwd=caller, env=env,
                                    stdout=stream, stderr=subprocess.STDOUT, timeout=30)
        require(result.returncode == expected, f"Bootstrap {name} returned {result.returncode}; see {log}")
        stage_log = project / "stages.txt"
        require(stage_log.is_file(), f"Bootstrap {name} did not record any stages; see {log}")
        shutil.copyfile(stage_log, artifacts / f"bootstrap-{name}-stages.txt")
        stages = stage_log.read_text(encoding="ascii").splitlines()
        expected_stages = ["Debug", "Release", "Premake"][:1 if debug_status else 2 if release_status else 3]
        require(stages == expected_stages, f"Bootstrap {name} ran {stages}; see {log}")
        if expected:
            failing_stage = {"Debug": "Conan Debug", "Release": "Conan Release", "Premake": "Premake vs2022"}[stages[-1]]
            require(f"{failing_stage} failed with exit code {expected}" in log.read_text(encoding="utf-8", errors="replace"),
                    f"Bootstrap {name} did not identify the failed stage; see {log}")
        print(f"Bootstrap {name}: {', '.join(stages)}, exit {result.returncode}", flush=True)


def close_game_window(pid):
    user32 = ctypes.WinDLL("user32", use_last_error=True)
    callback_type = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    user32.EnumWindows.argtypes = (callback_type, wintypes.LPARAM)
    user32.GetWindowThreadProcessId.argtypes = (wintypes.HWND, ctypes.POINTER(wintypes.DWORD))
    user32.GetWindowTextW.argtypes = (wintypes.HWND, wintypes.LPWSTR, ctypes.c_int)
    user32.PostMessageW.argtypes = (wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM)
    posted = False

    @callback_type
    def find_window(window, _):
        nonlocal posted
        owner = wintypes.DWORD()
        user32.GetWindowThreadProcessId(window, ctypes.byref(owner))
        if owner.value == pid:
            title = ctypes.create_unicode_buffer(128)
            user32.GetWindowTextW(window, title, len(title))
            if title.value == "Game Window":
                posted = bool(user32.PostMessageW(window, 0x0010, 0, 0))  # WM_CLOSE
                return False
        return True

    user32.EnumWindows(find_window, 0)
    return posted


def verify_smoke(executable, working_directory, log, env):
    print(f"Smoke {executable} (log: {log})", flush=True)
    with log.open("wb") as stream:
        process = subprocess.Popen([str(executable)], cwd=working_directory, env=env,
                                   stdout=stream, stderr=subprocess.STDOUT, creationflags=subprocess.CREATE_NO_WINDOW)
        try:
            deadline = time.monotonic() + 90
            while time.monotonic() < deadline and process.poll() is None:
                if "Entering main loop" in log.read_text(encoding="utf-8", errors="replace"):
                    time.sleep(1)
                    require(close_game_window(process.pid), f"Could not post WM_CLOSE; see {log}")
                    break
                time.sleep(0.2)
            else:
                raise RuntimeError(f"Smoke did not reach the loop before close (exit {process.poll()}); see {log}")
            require(process.wait(timeout=15) == 0, f"Smoke exited with {process.returncode}; see {log}")
        finally:
            if process.poll() is None:
                process.kill()
                process.wait()

    output = log.read_text(encoding="utf-8", errors="replace")
    for marker in ("Successfully loaded model 'Helmet'", "Successfully loaded model 'Sponza'",
                   "Successfully loaded model 'Glass'", "Successfully loaded environment map 'default'",
                   "Scene initialization complete", "Entering main loop", "OpenGL shutdown complete",
                   "Shutting down logging system"):
        require(marker in output, f"Smoke missed {marker!r}; see {log}")
    require("[error]" not in output and "[critical]" not in output, f"Smoke emitted engine errors; see {log}")
    return output


def verify_logging(executable, cwd, artifacts, env, suffix):
    file_names = ("engine.log", "engine_rotating.log")
    for scenario, level, blocked in (
        ("normal", None, None),
        ("named", "graphics=debug", None),
        ("global-and-named", "info,graphics=debug", None),
        ("blocked-directory", None, "logs"),
        ("blocked-basic", None, "logs/engine.log"),
        ("blocked-rotating", None, "logs/engine_rotating.log"),
        ("registration-failure", None, None),
    ):
        work = cwd / "logging" / scenario
        work.mkdir(parents=True)
        if blocked == "logs":
            (work / blocked).touch()
        elif blocked:
            (work / blocked).mkdir(parents=True)
        fixture_env = env if level is None else {**env, "SPDLOG_LEVEL": level}
        log = artifacts / f"{suffix}-logging-{scenario}.log"
        output = run_logged([str(executable), "logging", scenario], log, cwd=work, env=fixture_env, timeout=90)
        markers = [f"Logging fixture {name}" for name in ("engine", "graphics", "resource")]
        require("Logging fixtures PASS" in output and all(marker in output for marker in markers),
                f"Logging fixture did not write all console messages; see {log}")
        if blocked:
            diagnostic = "could not prepare" if blocked == "logs" else "could not open"
            require(output.count(f"Logging: {diagnostic} '{blocked}'") == 1,
                    f"Missing or repeated fallback diagnostic; see {log}")
        if scenario == "registration-failure":
            require("Error initializing logging system:" in output and "Logging fixture restarted" in output,
                    f"Missing registration failure or restart evidence; see {log}")
        for name in file_names:
            destination = f"logs/{name}"
            if blocked not in ("logs", destination):
                sink_output = (work / destination).read_text(encoding="utf-8")
                expected = ["Logging fixture restarted"] if scenario == "registration-failure" else markers
                require(all(marker in sink_output for marker in expected),
                        f"Missing messages in {destination}; see {log}")


def stage_build_inputs(project):
    project.mkdir()
    for file in ("premake5.exe", "premake5.lua"):
        shutil.copyfile(ROOT / file, project / file)
    shutil.copytree(ROOT / "dependencies", project / "dependencies")
    shutil.copytree(ROOT / "src", project / "src",
                    ignore=shutil.ignore_patterns("*.vcxproj", "*.vcxproj.*", "logs", "imgui.ini"))
    shutil.copytree(ROOT / "tests", project / "tests", ignore=shutil.ignore_patterns("__pycache__"))


def build_variant(project, artifacts, msbuild, mode):
    premake = [str(project / "premake5.exe"), "vs2022"]
    build = project / "build"
    solution_directory = project
    if mode != "ordinary":
        premake.insert(1, f"--verification={mode}")
        build = build / "verification" / mode
        solution_directory = build
    run_logged(premake, artifacts / f"{mode}-premake.log", cwd=project)

    # The ordinary build already covers the app with normal flags. Build the full
    # TRACE solution to cover main.cpp with TRACE as well as the fixture sources.
    targets = ["/t:CamEngineVerification"] if mode == "baseline" else []
    for configuration in CONFIGURATIONS:
        suffix = f"{mode}-{configuration}"
        # Keep the path passed to MSBuild independent of the checkout depth.
        diagnostic = project / f"{suffix}-msbuild.log"
        try:
            run_logged([str(msbuild), str(solution_directory / "CamEngine.sln"), *targets,
                        f"/p:Configuration={configuration}", "/p:Platform=x64", "/nologo", "/v:normal", "/fl",
                        f"/flp:logfile={diagnostic.name};verbosity=diagnostic"],
                       artifacts / f"{suffix}-build.log", cwd=project)
        finally:
            if diagnostic.is_file():
                shutil.copyfile(diagnostic, artifacts / diagnostic.name)
    return build


def verify(scratch, artifacts, msbuild, graphics):
    env = dict(os.environ)
    env.pop("SPDLOG_LEVEL", None)
    if not graphics:
        verify_bootstrap(scratch, artifacts, env)

    project = scratch / "project"
    stage_build_inputs(project)
    ordinary_build = build_variant(project, artifacts, msbuild, "ordinary")
    for mode in ("baseline",) if graphics else ("baseline", "trace"):
        build = build_variant(project, artifacts, msbuild, mode)
        for configuration in CONFIGURATIONS:
            suffix = f"{mode}-{configuration}"
            binaries = build / configuration / "bin"
            cwd = scratch / suffix
            cwd.mkdir()
            suite = "graphics" if graphics else "cpu"
            result = run_logged([str(binaries / "CamEngineVerification.exe"), suite, str(project)],
                                artifacts / f"{suffix}-{suite}.log", cwd=cwd, env=env, timeout=90)
            require("[error]" not in result and "[critical]" not in result, f"{suffix} emitted engine errors; see {artifacts}")
            if not graphics:
                require(("Verification Trace visible" in result) == (mode == "trace") and
                        "Verification Trace filtered" not in result, f"{suffix} logging filter mismatch; see {artifacts}")
                if mode == "baseline":
                    verify_logging(binaries / "CamEngineVerification.exe", cwd, artifacts, env, suffix)

    if graphics:
        smoke = scratch / "smoke"
        shutil.copytree(ROOT / "assets", smoke / "assets")
        for configuration in CONFIGURATIONS:
            executable = ordinary_build / configuration / "bin/CamEngine.exe"
            for suffix in (configuration, f"{configuration}-blocked-logs"):
                working_directory = smoke / suffix
                shutil.copytree(project / "src/Shaders", working_directory / "Shaders")
                blocked = suffix != configuration
                if blocked:
                    (working_directory / "logs").touch()
                log = artifacts / f"{suffix}-smoke.log"
                output = verify_smoke(executable, working_directory, log, env)
                if blocked:
                    require("Logging: could not prepare 'logs'" in output, f"Missing startup fallback diagnostic; see {log}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--graphics", action="store_true", help="Run hidden OpenGL fixtures and the default application smoke")
    parser.add_argument("--msbuild", type=Path, help="Path to the VS2022 x64 MSBuild executable")
    parser.add_argument("--scratch-root", type=Path, help="Short directory for working files (default: system temporary directory)")
    parser.add_argument("--keep-workspace", action="store_true", help="Keep staged files and builds for debugging")
    args = parser.parse_args()
    require(sys.platform == "win32", "This verification runner requires Windows and VS2022 x64")
    require((ROOT / "dependencies/conandeps.premake5.lua").is_file(), "Run init.py to generate the Conan dependencies first")
    msbuild = args.msbuild.resolve() if args.msbuild else find_msbuild()

    scratch_root = args.scratch_root.resolve() if args.scratch_root else Path(tempfile.gettempdir())
    scratch_root.mkdir(parents=True, exist_ok=True)
    ARTIFACTS.mkdir(parents=True, exist_ok=True)
    artifacts = Path(tempfile.mkdtemp(prefix="run-", dir=ARTIFACTS))
    print(f"Verification artifacts: {artifacts}", flush=True)

    workspace = (nullcontext(tempfile.mkdtemp(prefix="ce-", dir=scratch_root)) if args.keep_workspace
                 else tempfile.TemporaryDirectory(prefix="ce-", dir=scratch_root))
    with workspace as directory:
        scratch = Path(directory)
        print(f"Verification workspace: {scratch}", flush=True)
        verify(scratch, artifacts, msbuild, args.graphics)

    print(f"Verification passed. Artifacts: {artifacts}", flush=True)


if __name__ == "__main__":
    try:
        main()
    except (RuntimeError, OSError, subprocess.SubprocessError) as error:
        sys.exit(f"Verification failed: {error}")
