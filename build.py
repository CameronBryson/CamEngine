"""Build the generated CamEngine VS2022 solution and refresh VS Code IntelliSense."""

import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parent
CONFIGURATIONS = ("Debug", "Release")


def find_msbuild(override=None):
    override = override or os.environ.get("CAMENGINE_MSBUILD")
    if override:
        path = Path(override).resolve()
        if not path.is_file():
            raise RuntimeError(f"MSBuild executable not found: {path}")
        return path

    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    if vswhere.is_file():
        paths = subprocess.check_output(
            [str(vswhere), "-latest", "-products", "*", "-version", "[17.0,18.0)",
             "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
             "-find", r"MSBuild\**\Bin\amd64\MSBuild.exe"],
            text=True,
        ).splitlines()
        if paths:
            return Path(paths[0])
    raise RuntimeError("VS2022 x64 MSBuild was not found. Install the C++ Build Tools or pass --msbuild.")


def export_intellisense(msbuild, configuration):
    project = ROOT / "src/CamEngine.vcxproj"
    output = ROOT / "build" / configuration
    # The design-time target supplies the same compiler options Visual Studio uses.
    # Use MSBuild's UTF-8 file logger to preserve paths independent of the terminal.
    with tempfile.TemporaryDirectory(prefix="intellisense-", dir=output) as temporary:
        log = Path(temporary) / "msbuild.log"
        subprocess.run(
            [str(msbuild), str(project), f"/p:Configuration={configuration}", "/p:Platform=x64",
             "/p:BuildingInsideVisualStudio=true", "/p:DesignTimeBuild=true",
             "/t:CamEngineIntelliSense", "/nologo", "/v:quiet", "/fl",
             f"/flp:LogFile={log};Verbosity=minimal;Encoding=UTF-8"],
            cwd=ROOT, check=True,
        )
        entries = []
        compiler = None
        includes = []
        sources = []
        for line in log.read_text(encoding="utf-8-sig").splitlines():
            field, _, value = line.strip().partition("=")
            if field == "CamEngineCompiler":
                compiler = Path(value)
            elif field == "CamEngineSystemIncludes":
                includes = [f"/I{path}" for path in value.split(";") if path]
            elif field == "CamEngineSources":
                sources = value.split(";")
            elif field == "CamEngineCommand":
                for source in sources:
                    file = project.parent / source
                    if compiler and file.is_relative_to(project.parent) and file.is_file():
                        entries.append({
                            "directory": str(project.parent),
                            "file": str(file),
                            "command": (f"{subprocess.list2cmdline([str(compiler)])} {value} "
                                        f"{subprocess.list2cmdline([*includes, str(file)])}"),
                        })

        if not compiler or not compiler.is_file() or not includes or not entries:
            raise RuntimeError(f"MSBuild did not provide compiler settings for {configuration} IntelliSense")
        destination = output / "compile_commands.json"
        contents = json.dumps(entries, indent=2) + "\n"
        if not destination.is_file() or destination.read_text(encoding="utf-8") != contents:
            database = Path(temporary) / destination.name
            database.write_text(contents, encoding="utf-8")
            database.replace(destination)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("configuration", choices=CONFIGURATIONS)
    parser.add_argument("--msbuild", type=Path, help="Path to the VS2022 x64 MSBuild executable")
    parser.add_argument("--build-log", type=Path, help="Write an MSBuild diagnostic log")
    args = parser.parse_args()
    if sys.platform != "win32":
        raise RuntimeError("This build requires Windows and VS2022 x64.")
    solution = ROOT / "CamEngine.sln"
    if not solution.is_file():
        raise RuntimeError("CamEngine.sln is missing. Run init.py to generate the solution.")
    msbuild = find_msbuild(args.msbuild)
    command = [str(msbuild), str(solution), f"/p:Configuration={args.configuration}", "/p:Platform=x64", "/nologo"]
    if args.build_log:
        command.extend(["/v:normal", "/fl", f"/flp:LogFile={args.build_log.resolve()};Verbosity=diagnostic"])
    subprocess.run(command, cwd=ROOT, check=True)
    export_intellisense(msbuild, args.configuration)


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
    except (OSError, RuntimeError) as error:
        sys.exit(f"Build failed: {error}")
