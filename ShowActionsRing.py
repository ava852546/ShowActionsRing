"""Compatibility launcher for the native Options+ 2.7+ relay executable."""

from pathlib import Path
import subprocess
import sys


def main():
    if sys.platform != "win32":
        print("ShowActionsRing requires Windows.", file=sys.stderr)
        return 1

    root = Path(__file__).resolve().parent
    for executable in (root / "build" / "ShowActionsRing.exe",
                       root / "bin" / "ShowActionsRing.exe"):
        if executable.is_file():
            return subprocess.run([str(executable), *sys.argv[1:]],
                                  check=False).returncode

    print("ShowActionsRing.exe was not found. Run build.bat first.",
          file=sys.stderr)
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
