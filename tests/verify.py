"""Build CamEngine and run the Windows CPU or OpenGL verification suite."""

import argparse
from contextlib import nullcontext
import ctypes
from ctypes import wintypes
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import time


ROOT = Path(__file__).resolve().parents[1]
ARTIFACTS = ROOT / "build" / "verification"
sys.path.insert(0, str(ROOT))
from build import CONFIGURATIONS, find_msbuild

RELOAD_FAILURES = (
    ("Could not compile fragment shader", "skybox.frag"),
    ("Could not link shader program", "pointshadow.geom"),
    ("Could not open fragment shader", "hdr.frag"),
    ("is empty or has an invalid source size", "fxaa.frag"),
)


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def run_logged(command, log, *, cwd=ROOT, env=None, timeout=1200, expected=0, stderr_log=None):
    print(f"{subprocess.list2cmdline(command)} (log: {log})", flush=True)
    error_stream = stderr_log.open("wb") if stderr_log else nullcontext(subprocess.STDOUT)
    with log.open("wb") as stream, error_stream as errors:
        result = subprocess.run(command, cwd=cwd, env=env, stdout=stream, stderr=errors, timeout=timeout)
    require(result.returncode == expected, f"Exit {result.returncode}, expected {expected}; see {log}")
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


def post_game_messages(pid, *messages):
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
                posted = all(user32.PostMessageW(window, *message) for message in messages)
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
                    require(post_game_messages(process.pid, (0x0010, 0, 0)), f"Could not post WM_CLOSE; see {log}")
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
    require(output.count("Published shader program") == 18,
            f"Smoke changed startup program inventory; see {log}")
    return output


def wait_for_game_log(process, log, marker):
    deadline = time.monotonic() + 90
    while process.poll() is None and time.monotonic() < deadline:
        if marker in log.read_text(encoding="utf-8", errors="replace"):
            return
        time.sleep(0.05)
    raise RuntimeError(f"Game did not report {marker!r} (exit {process.poll()}); see {log}")


def verify_live_reload(executable, cwd, shaders, artifacts, env, configuration, *, filter_graphics=False):
    identity = f"{configuration}-graphics-off" if filter_graphics else configuration
    directory = cwd / f"{identity} live shaders"
    shutil.copytree(shaders, directory)
    reload_env = {**env, "CAMENGINE_SHADER_DIR": str(directory),
                  "CAMENGINE_STATE_DIR": str(cwd / f"{identity} reload state")}
    if filter_graphics:
        reload_env["SPDLOG_LEVEL"] = "graphics=off"
    log = artifacts / f"{identity}-live-reload.log"
    stderr_log = artifacts / f"{identity}-live-reload.stderr.log"
    geometry = directory / "pointshadow.geom"
    original = geometry.read_bytes()
    focus = (0x0007, 0, 0)  # WM_SETFOCUS
    blur = (0x0008, 0, 0)  # WM_KILLFOCUS
    press_reload = (0x0100, ord("R"), 0x00130001)  # WM_KEYDOWN
    release_reload = (0x0101, ord("R"), 0xC0130001)  # WM_KEYUP
    print(f"Live reload {executable} (log: {log})", flush=True)
    with log.open("wb") as stream, stderr_log.open("wb") as errors:
        process = subprocess.Popen([str(executable)], cwd=cwd, env=reload_env,
                                   stdout=stream, stderr=errors, creationflags=subprocess.CREATE_NO_WINDOW)
        try:
            wait_for_game_log(process, log, "Entering main loop")
            geometry.write_bytes(original + b"\n#error R04 live reload control\n")
            # Drive GLFW's focus callbacks through the test window's queue. The first
            # tap occurs while blurred and must not contribute to the reload count.
            require(post_game_messages(process.pid, blur, press_reload, release_reload,
                                       focus, press_reload, release_reload),
                    f"Could not post blur, focus and R taps; see {log}")
            wait_for_game_log(process, log, "Shader reload finished: 13 published, 1 failed, 4 startup-only")
            geometry.write_bytes(original + b"\n// R04 valid geometry reload control\n")
            require(post_game_messages(process.pid, focus, press_reload),
                    f"Could not post R press; see {log}")
            wait_for_game_log(process, log, "Shader reload finished: 14 published, 0 failed, 4 startup-only")
            require(post_game_messages(process.pid, focus, (0x0100, ord("R"), 0x40130001)),
                    f"Could not post R repeat; see {log}")
            time.sleep(0.3)
            require(post_game_messages(process.pid, focus, release_reload, (0x0100, 0x1B, 0x00010001)),
                    f"Could not post R release and Escape; see {log}")
            require(process.wait(timeout=15) == 0, f"Reload app did not close with Escape; see {log}")
        finally:
            if process.poll() is None:
                process.kill()
                process.wait()

    output = log.read_text(encoding="utf-8", errors="replace")
    errors = stderr_log.read_text(encoding="utf-8", errors="replace")
    diagnostic = f"Could not compile geometry shader '{geometry}':"
    require((errors if filter_graphics else output).count(diagnostic) == 1 and
            diagnostic not in (output if filter_graphics else errors) and
            "R04 live reload control" in (errors if filter_graphics else output),
            f"Live geometry compiler diagnostic used the wrong stream; see {log} and {stderr_log}")
    require(output.count("Shader reload finished:") == 2 and
            output.count("Published shader program 'PointShadowMap'") == 2 and
            output.count("Keeping shader program 'PointShadowMap'") == 1 and
            "[critical]" not in output + errors and "Shutdown complete" in output,
            f"Live reload publication, attempt count or shutdown differed; see {log}")

    if filter_graphics:
        return
    require("OpenGL shutdown complete" in output, f"Reload app did not shut down OpenGL; see {log}")

    # A failure after the first 17 publications must stop startup before importing assets.
    late_stage = directory / "brdf.frag"
    late_stage.write_text("#version 460 core\n#error R04 startup shader control\n", encoding="utf-8")
    for suffix, levels in (("", {}), ("-global-off", {"SPDLOG_LEVEL": "off"}),
                           ("-graphics-off", {"SPDLOG_LEVEL": "graphics=off"})):
        log = artifacts / f"{configuration}-invalid-startup-shader{suffix}.log"
        stderr_log = artifacts / f"{configuration}-invalid-startup-shader{suffix}.stderr.log"
        output = run_logged([str(executable)], log, cwd=cwd, env={**reload_env, **levels},
                            timeout=30, expected=1, stderr_log=stderr_log)
        errors = stderr_log.read_text(encoding="utf-8", errors="replace")
        diagnostic = f"Could not compile fragment shader '{late_stage}':"
        require((errors if levels else output).count(diagnostic) == 1 and
                diagnostic not in (output if levels else errors) and
                "R04 startup shader control" in (errors if levels else output) and
                f"Required shader programs could not be loaded from '{directory}'" in errors and
                "Published shader program 'brdf'" not in output and "Successfully loaded model" not in output and
                "Entering main loop" not in output and "[critical]" not in output + errors,
                f"Invalid required startup shader did not report and reject the stage; see {log} and {stderr_log}")
        if levels.get("SPDLOG_LEVEL") != "off":
            require(output.count("Published shader program") == 17 and "Shutdown complete" in output and
                    "Shutting down logging system" in output, f"Startup did not unwind cleanly; see {log}")
        if not levels:
            require("OpenGL shutdown complete" in output, f"Startup did not shut down OpenGL; see {log}")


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
            require(output.count(f"Logging: {diagnostic} '{work / blocked}'") == 1,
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
    for file in ("premake5.exe", "premake5.lua", "build.py", "Directory.Build.targets"):
        shutil.copyfile(ROOT / file, project / file)
    for directory in ("dependencies", "assets", ".vscode"):
        shutil.copytree(ROOT / directory, project / directory)
    shutil.copytree(ROOT / "src", project / "src",
                    ignore=shutil.ignore_patterns("*.vcxproj", "*.vcxproj.*", "logs", "imgui.ini"))
    shutil.copytree(ROOT / "tests", project / "tests", ignore=shutil.ignore_patterns("__pycache__"))


def editor_profiles(project):
    settings = project / ".vscode"
    tasks = json.loads((settings / "tasks.json").read_text(encoding="utf-8"))
    launch_text = (settings / "launch.json").read_text(encoding="utf-8")
    launch = json.loads("\n".join(line for line in launch_text.splitlines()
                                  if not line.lstrip().startswith("//")))
    return ({task["label"]: task for task in tasks["tasks"]},
            {profile["name"]: profile for profile in launch["configurations"]})


def verify_staging(project, output):
    for source, destination in ((project / "src/Shaders", output / "Shaders"),
                                (project / "assets", output / "assets")):
        source_files = {file.relative_to(source) for file in source.rglob("*") if file.is_file()}
        output_files = {file.relative_to(destination) for file in destination.rglob("*") if file.is_file()}
        require(source_files == output_files, f"Wrong staged inventory in {destination}")
        for file in source_files:
            require((source / file).read_bytes() == (destination / file).read_bytes(),
                    f"Wrong staged contents for {destination / file}")
    require((project / "src/imgui-default.ini").read_bytes() == (output / "imgui-default.ini").read_bytes(),
            "Wrong staged ImGui seed")


def verify_intellisense(project, configuration):
    settings = json.loads((project / ".vscode/c_cpp_properties.json").read_text(encoding="utf-8"))
    profile = next(item for item in settings["configurations"] if item["name"] == f"{configuration} x64")
    database = Path(profile["compileCommands"].replace("${workspaceFolder}", str(project)))
    entries = json.loads(database.read_text(encoding="utf-8"))
    expected = {str(file) for file in (project / "src").rglob("*.cpp")}
    require(len(entries) == len(expected) and {entry["file"] for entry in entries} == expected,
            f"Missing or duplicate translation units in {database}")
    define = "DEBUG" if configuration == "Debug" else "NDEBUG"
    for entry in entries:
        command = entry["command"]
        require(f"/D {define} " in command and "/std:c++latest " in command and "/arch:AVX2 " in command
                and "cl.exe" in command and "\\ucrt" in command and "\\um" in command
                and "/D SPDLOG_COMPILED_LIB " in command,
                f"Missing project or SDK settings in {database}: {entry['file']}")


def verify_incremental_staging(project, output, artifacts, msbuild):
    source = project / "assets/staging-probe.txt"
    staged = output / "assets" / source.name
    unchanged = output / "Shaders/skybox.vert"
    timestamp = unchanged.stat().st_mtime_ns
    command = [str(msbuild), str(project / "CamEngine.sln"),
               "/p:Configuration=Debug", "/p:Platform=x64", "/nologo", "/v:minimal"]

    source.write_text("added\n", encoding="utf-8")
    run_logged(command, artifacts / "staging-add.log")
    require(staged.read_bytes() == source.read_bytes(), "Incremental build missed an added asset")
    source.write_text("changed contents\n", encoding="utf-8")
    run_logged(command, artifacts / "staging-edit.log")
    require(staged.read_bytes() == source.read_bytes(), "Incremental build missed a changed asset")
    source.unlink()
    run_logged(command, artifacts / "staging-remove.log")
    require(not staged.exists(), "Incremental build retained a deleted asset")
    require(unchanged.stat().st_mtime_ns == timestamp, "Incremental build rewrote an unchanged shader")


def build_variant(project, artifacts, msbuild, mode, caller):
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
            if mode == "ordinary":
                tasks, launch = editor_profiles(project)
                task = tasks[launch[configuration]["preLaunchTask"]]
                args = [arg.replace("${workspaceFolder}", str(project)) for arg in task["args"]]
                require(task["type"] == "process" and task["command"] == "python", "Wrong editor build entry point")
                env = {**os.environ, "CAMENGINE_MSBUILD": str(msbuild)}
                run_logged([sys.executable, *args, "--build-log", str(diagnostic)],
                           artifacts / f"{suffix}-build.log", cwd=caller, env=env)
                verify_staging(project, build / configuration / "bin")
                verify_intellisense(project, configuration)
            else:
                run_logged([str(msbuild), str(solution_directory / "CamEngine.sln"), *targets,
                            f"/p:Configuration={configuration}", "/p:Platform=x64", "/nologo", "/v:normal", "/fl",
                            f"/flp:logfile={diagnostic.name};verbosity=diagnostic"],
                           artifacts / f"{suffix}-build.log", cwd=project)
        finally:
            if diagnostic.is_file():
                shutil.copyfile(diagnostic, artifacts / diagnostic.name)
    return build


def verify_launch(project, ordinary_build, caller, artifacts, env, configuration):
    output = ordinary_build / configuration / "bin"
    _, launch = editor_profiles(project)
    profile = launch[configuration]
    editor_exe = Path(profile["program"].replace("${workspaceFolder}", str(project)))
    editor_cwd = Path(profile["cwd"].replace("${workspaceFolder}", str(project)))
    editor_env = {item["name"]: item["value"].replace("${workspaceFolder}", str(project))
                  for item in profile["environment"]}

    install = caller / f"{configuration} install \u6587"
    install.mkdir()
    for directory in ("assets", "Shaders"):
        shutil.copytree(output / directory, install / directory)
    for filename in ("CamEngine.exe", "imgui-default.ini"):
        shutil.copyfile(output / filename, install / filename)

    state = caller / f"{configuration} state \u6587"
    exe = output / "CamEngine.exe"
    layout = state / "imgui.ini"
    for name, app, cwd, extra_env in (
        ("root", exe, project, {}),
        ("output", exe, output, {}),
        ("editor", editor_exe, editor_cwd, editor_env),
        ("installed", install / exe.name, caller, {}),
    ):
        log = artifacts / f"{configuration}-{name}-smoke.log"
        verify_smoke(app, cwd, log, {**env, **extra_env, "CAMENGINE_STATE_DIR": str(state)})
        environment = (project if name == "editor" else app.parent) / "assets/environments/newport_loft.hdr"
        require(f"Successfully loaded environment map 'default' from '{environment}'" in log.read_text(encoding="utf-8"),
                f"Environment map was loaded from the wrong directory; see {log}")
        require(all("Entering main loop" in (state / "logs" / file).read_text(encoding="utf-8")
                    for file in ("engine.log", "engine_rotating.log")), f"Missing state logs; see {log}")
        settings = layout.read_text(encoding="utf-8")
        if name == "root":
            require("[Window][Hello, ImGui!]" in settings, f"Seed layout was not loaded; see {log}")
            # Put an active panel at a valid and distinguishable position for the next runs.
            section = "[Window][Performance Statistics]\n"
            before, panel = settings.split(section, 1)
            _, _, after = panel.partition("\n")
            layout.write_text(f"{before}{section}Pos=137,183\n{after}", encoding="utf-8")
        else:
            require("[Window][Performance Statistics]\nPos=137,183\n" in settings,
                    f"Saved panel position was not restored; see {log}")
        require(not (cwd / "logs").exists() and not (cwd / "imgui.ini").exists(),
                f"Smoke wrote state to caller directory {cwd}")

    flat_hdr_header = b"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 2 +X 4\n"
    rgbe = bytes((128, 64, 32, 129))
    row = bytes((0, 0, 255)) * 4
    tga = struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, 4, 2, 24, 0)
    bmp = b"BM" + struct.pack("<IIIIiiHHIIiiII", 78, 0, 54, 40, 4, 2, 1, 24, 0, 24, 0, 0, 0, 0)
    psd16_header = (
        b"8BPS" + struct.pack(">H6sHIIHHIIIH", 1, b"\x00" * 6, 3, 2, 4, 16, 3, 0, 0, 0, 1)
        + struct.pack(">6H", 2, 2, 2, 2, 2, 2)
    )
    psd16_payload = b"\xf9\xff\xf9\xff\xf9\x00\xf9\x00\xf9\x00\xf9\x00"
    jpeg = (install / "assets/Helmet/Default_albedo.jpg").read_bytes()
    for label, relative, replacement, expected_message, suppress in (
        ("short-tga", "environments/newport_loft.hdr", tga + row, "Required environment 'default'", False),
        ("short-bmp", "environments/newport_loft.hdr", bmp + row, "Required environment 'default'", False),
        ("short-jpeg", "environments/newport_loft.hdr", jpeg[:len(jpeg) * 9 // 10], "Required environment 'default'", False),
        ("unsupported-psd16-rle-truncated", "environments/newport_loft.hdr", psd16_header + psd16_payload[:6],
         "Required environment 'default'", False),
        ("unsupported-psd16-rle-complete", "environments/newport_loft.hdr", psd16_header + psd16_payload,
         "Required environment 'default'", False),
        ("missing-helmet", "Helmet/DamagedHelmet.gltf", None, "Required model 'Helmet'", False),
        ("empty-helmet", "Helmet/DamagedHelmet.gltf", b'{"asset":{"version":"2.0"},"scenes":[{"nodes":[0]}],"nodes":[{}]}',
         "Required model 'Helmet'", True),
        ("corrupt-environment", "environments/newport_loft.hdr", b"invalid HDR", "Required environment 'default'", False),
        ("truncated-environment", "environments/newport_loft.hdr", flat_hdr_header + rgbe * 5,
         "Required environment 'default'", False),
        ("truncated-environment-logs-off", "environments/newport_loft.hdr", flat_hdr_header + rgbe * 5,
         "Required environment 'default'", True),
    ):
        asset = install / "assets" / relative
        original = asset.with_suffix(asset.suffix + ".original")
        asset.rename(original)
        try:
            if replacement is not None:
                asset.write_bytes(replacement)
            log = artifacts / f"{configuration}-{label}.log"
            stderr_log = artifacts / f"{configuration}-{label}.stderr.log"
            failure_env = {**env, "CAMENGINE_STATE_DIR": str(state)}
            if suppress:
                failure_env["SPDLOG_LEVEL"] = "off"
            result = run_logged([str(install / exe.name)], log, cwd=caller, env=failure_env,
                                timeout=90, expected=1, stderr_log=stderr_log)
            errors = stderr_log.read_text(encoding="utf-8", errors="replace")
            require(expected_message in errors and str(asset) in errors and "Entering main loop" not in result and
                    (suppress or "OpenGL shutdown complete" in result), f"Required asset did not fail cleanly; see {log}")
            if label.startswith(("short-", "unsupported-")):
                require("Could not decode panorama" in errors and "Successfully loaded environment map" not in result,
                        f"Rejected image did not fail at decode admission; see {stderr_log}")
            if label.startswith("truncated-environment"):
                require("Truncated HDR pixel data" in errors and "Successfully loaded environment map" not in result,
                        f"Truncated HDR did not fail at decode admission; see {stderr_log}")
        finally:
            original.replace(asset)

    hdr = install / "assets/environments/newport_loft.hdr"
    original_hdr = hdr.with_suffix(".hdr.original")
    hdr.rename(original_hdr)
    try:
        for kind, content in (("flat-hdr", flat_hdr_header + rgbe * 8), ("tga", tga + row * 2),
                              ("bmp", bmp + row * 2), ("jpeg", jpeg)):
            hdr.write_bytes(content)
            verify_smoke(install / exe.name, caller, artifacts / f"{configuration}-complete-{kind}-smoke.log",
                         {**env, "CAMENGINE_STATE_DIR": str(state)})
    finally:
        original_hdr.replace(hdr)

    # The explicit editor shader path remains usable without a staged shader directory.
    (install / "Shaders").rename(install / "unstaged-shaders")
    blocked = caller / f"{configuration}-blocked-state"
    blocked.touch()
    log = artifacts / f"{configuration}-blocked-state-smoke.log"
    result = verify_smoke(install / exe.name, caller, log,
                          {**env, **editor_env, "CAMENGINE_STATE_DIR": str(blocked)})
    require("Logging: could not prepare" in result and "Could not use ImGui settings file" in result
            and blocked.is_file(), f"Unavailable writable state did not fall back to console; see {log}")

    blocked_logs = caller / f"{configuration}-blocked-logs"
    blocked_logs.mkdir()
    (blocked_logs / "logs").touch()
    log = artifacts / f"{configuration}-blocked-logs-smoke.log"
    result = verify_smoke(exe, caller, log, {**env, "CAMENGINE_STATE_DIR": str(blocked_logs)})
    require(f"Logging: could not prepare '{blocked_logs / 'logs'}'" in result
            and (blocked_logs / "imgui.ini").is_file(), f"Blocked logs interfered with layout persistence; see {log}")

    failure_env = {**env, "CAMENGINE_STATE_DIR": str(state)}
    for label, directory, extra_env in (
        ("missing-shaders", install / "Shaders", {}),
        ("missing-assets", install / "assets", editor_env),
    ):
        if label == "missing-assets":
            directory.rename(install / "unstaged-assets")
        for suffix, level_env in (("", {}), ("-global-off", {"SPDLOG_LEVEL": "off"}),
                                  ("-engine-off", {"SPDLOG_LEVEL": "engine=off"})):
            log = artifacts / f"{configuration}-{label}{suffix}.log"
            result = run_logged([str(install / exe.name)], log, cwd=caller,
                                env={**failure_env, **extra_env, **level_env}, timeout=30, expected=1)
            prefix = f"CamEngine: Required resource directory '{directory}' is unavailable: "
            require(any(line.startswith(prefix) and line[len(prefix):].strip() for line in result.splitlines())
                    and "Initializing engine systems" not in result, f"Missing pre-OpenGL path error; see {log}")
    verify_staging(project, output)


def verify_scene_capture(root):
    folders = list(root.iterdir())
    require(len(folders) == 1 and not folders[0].name.endswith(".partial"), "Expected one completed F12 capture")
    folder = folders[0]
    expected = {"final.png", "albedo.png", "normals.png", "depth.png", "ambient_occlusion.png"}
    require({path.name for path in folder.iterdir()} == expected, "Expected a flat folder of selected PNGs")
    for name in expected:
        with (folder / name).open("rb") as image:
            header = image.read(26)
        size = (1000, 560) if name == "ambient_occlusion.png" else (2000, 1120)
        require(header.startswith(b"\x89PNG\r\n\x1a\n") and struct.unpack_from(">II", header, 16) == size and
                header[25] in (0, 2), f"Expected an opaque native-resolution PNG for {name}")


def verify(scratch, artifacts, msbuild, graphics):
    env = dict(os.environ)
    for key in ("SPDLOG_LEVEL", "CAMENGINE_SHADER_DIR", "CAMENGINE_ENVIRONMENT_DIR", "CAMENGINE_STATE_DIR"):
        env.pop(key, None)
    if not graphics:
        verify_bootstrap(scratch, artifacts, env)

    project = scratch / "project"
    stage_build_inputs(project)
    caller = scratch / "unrelated caller"
    caller.mkdir()
    ordinary_build = build_variant(project, artifacts, msbuild, "ordinary", caller)
    if not graphics:
        verify_incremental_staging(project, ordinary_build / "Debug/bin", artifacts, msbuild)
    for mode in ("baseline",) if graphics else ("baseline", "trace"):
        build = build_variant(project, artifacts, msbuild, mode, caller)
        for configuration in CONFIGURATIONS:
            suffix = f"{mode}-{configuration}"
            binaries = build / configuration / "bin"
            cwd = scratch / suffix
            cwd.mkdir()
            suite = "graphics" if graphics else "cpu"
            env["CAMENGINE_SCREENSHOT_DIR"] = str(cwd / "screenshots")
            result = run_logged([str(binaries / "CamEngineVerification.exe"), suite, str(project)],
                                artifacts / f"{suffix}-{suite}.log", cwd=cwd, env=env, timeout=90)
            errors = [line for line in result.splitlines() if "[error]" in line or "[critical]" in line]
            if graphics:
                require(len(errors) == len(RELOAD_FAILURES) and all(
                    any("[error]" in line and message in line and filename in line for line in errors)
                    for message, filename in RELOAD_FAILURES),
                    f"{suffix} shader diagnostics differed from the four injected failures; see {artifacts}")
                shader_control, marker, input_control = result.partition("R04 mixed-poll scene reload\n")
                valid_reload = "Shader reload finished: 14 published, 0 failed, 4 startup-only"
                require(marker and shader_control.count(valid_reload) == 2 and input_control.count(valid_reload) == 1 and
                        result.count("Shader reload finished: 10 published, 4 failed, 4 startup-only") == 1 and
                        sum("Keeping shader program '" + name + "'" in result
                            for name in ("Skybox", "PointShadowMap", "HDR", "FXAA")) == 4,
                        f"{suffix} reload publication reporting differs from the active programs; see {artifacts}")
                for label, level in (("global-off", "off"), ("graphics-off", "graphics=off")):
                    filtered_log = artifacts / f"{suffix}-graphics-{label}.log"
                    stderr_log = artifacts / f"{suffix}-graphics-{label}.stderr.log"
                    filtered = run_logged([str(binaries / "CamEngineVerification.exe"), suite, str(project)],
                                          filtered_log, cwd=cwd, env={**env, "SPDLOG_LEVEL": level},
                                          timeout=90, stderr_log=stderr_log)
                    diagnostics = [line for line in stderr_log.read_text(encoding="utf-8", errors="replace").splitlines()
                                   if line.startswith("CamEngine: ")]
                    require("Graphics fixtures PASS" in filtered and
                            len(diagnostics) == len(RELOAD_FAILURES) and all(
                                any(message in line and str(cwd / "r04-shaders" / filename) in line
                                    for line in diagnostics) and message not in filtered
                                for message, filename in RELOAD_FAILURES),
                            f"{suffix} reload diagnostics did not survive {level}; see {stderr_log}")
                for suite, marker in (("startup", "Startup fixtures PASS"), ("admission", "Admission fixtures PASS"),
                                      ("capture", "Saved ")):
                    log = artifacts / f"{suffix}-{suite}.log"
                    fixture = binaries / "CamEngineVerification.exe"
                    if suite in ("startup", "capture"):
                        # Exercise firstInit with the same executable-relative assets as the ordinary app.
                        staged_fixture = ordinary_build / configuration / "bin" / fixture.name
                        shutil.copyfile(fixture, staged_fixture)
                        fixture = staged_fixture
                    try:
                        output = run_logged([str(fixture), suite, str(project)], log, cwd=cwd,
                                            env={**env, "CAMENGINE_STATE_DIR": str(cwd / "state"),
                                                 "CAMENGINE_SCREENSHOT_DIR": str(cwd / "scene")}, timeout=90)
                    finally:
                        if suite in ("startup", "capture"):
                            staged_fixture.unlink()
                    require(marker in output, f"Missing {suite} completion marker; see {log}")
                    if suite == "capture":
                        verify_scene_capture(cwd / "scene")
            else:
                require(not errors, f"{suffix} emitted engine errors; see {artifacts}")
                require(("Verification Trace visible" in result) == (mode == "trace") and
                        "Verification Trace filtered" not in result, f"{suffix} logging filter mismatch; see {artifacts}")
                if mode == "baseline":
                    verify_logging(binaries / "CamEngineVerification.exe", cwd, artifacts, env, suffix)

    if graphics:
        for configuration in CONFIGURATIONS:
            verify_launch(project, ordinary_build, caller, artifacts, env, configuration)
            for filter_graphics in (False, True):
                verify_live_reload(ordinary_build / configuration / "bin/CamEngine.exe", caller,
                                   project / "src/Shaders", artifacts, env, configuration,
                                   filter_graphics=filter_graphics)


def main():
    sys.stdout.reconfigure(errors="backslashreplace")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--graphics", action="store_true", help="Run hidden OpenGL fixtures and the default application smoke")
    parser.add_argument("--msbuild", type=Path, help="Path to the VS2022 x64 MSBuild executable")
    parser.add_argument("--scratch-root", type=Path, help="Short directory for working files (default: system temporary directory)")
    parser.add_argument("--keep-workspace", action="store_true", help="Keep staged files and builds for debugging")
    args = parser.parse_args()
    require(sys.platform == "win32", "This verification runner requires Windows and VS2022 x64")
    require((ROOT / "dependencies/conandeps.premake5.lua").is_file(), "Run init.py to generate the Conan dependencies first")
    msbuild = find_msbuild(args.msbuild)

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
