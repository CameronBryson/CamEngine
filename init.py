import os
from pathlib import Path
import subprocess
import sys


PROJECT_ROOT = Path(__file__).resolve().parent


def find_conan():
    names = ["conan"]
    if os.name == "nt":
        pathext = os.environ.get("PATHEXT") or ".COM;.EXE;.BAT;.CMD;.VBS;.JS;.WS;.MSC"
        names = [f"conan{extension}" for extension in pathext.split(";") if extension]
    for entry in os.environ.get("PATH", "").split(os.pathsep):
        directory = Path(entry.strip('"'))
        # Empty and relative PATH entries depend on the caller's working directory.
        if not directory.is_absolute():
            continue
        for name in names:
            candidate = directory / name
            if os.path.isfile(candidate) and os.access(candidate, os.X_OK):
                return candidate
    return None


def run_stage(name, command):
    print(f"Running {name}", flush=True)
    try:
        subprocess.run(command, cwd=PROJECT_ROOT, check=True)
    except subprocess.CalledProcessError as error:
        print(f"{name} failed with exit code {error.returncode}", file=sys.stderr)
        return error.returncode
    except OSError as error:
        print(f"Could not run {name}: {error}", file=sys.stderr)
        return 1
    return 0


def main():
    conan = find_conan()
    if conan is None:
        print("Could not find Conan in an absolute directory on PATH", file=sys.stderr)
        return 1

    for configuration in ("Debug", "Release"):
        result = run_stage(
            f"Conan {configuration}",
            (str(conan), "install", ".", "--build", "missing",
             "--output-folder=./dependencies", f"--settings=build_type={configuration}"),
        )
        if result:
            return result

    return run_stage("Premake vs2022", (str(PROJECT_ROOT / "premake5.exe"), "vs2022"))


if __name__ == "__main__":
    sys.exit(main())
