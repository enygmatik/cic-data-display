"""Check IDEmu's local Apple Silicon distribution without touching its images."""
import argparse
import json
import os
from pathlib import Path
import subprocess

CHECKLIST = Path(__file__).resolve().parents[1] / "docs/idemu.md"
DEFAULT = Path.home() / "Downloads/IDEmu-macos-arm64"
TOOLS = ("IDEmu.command", "bin/qemu-system-sh4")
IMAGES = ("ifs.bin", "flash.img", "efs.ifs", "build.json")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=os.getenv("IDEMU_HOME") or DEFAULT)
    parser.add_argument("--launch", action="store_true", help="Open the IDEmu setup GUI")
    args = parser.parse_args(argv)
    root = args.root.expanduser().resolve()
    print(f"IDEmu: {root}\nManual validation: {CHECKLIST}")
    print("Boot, CFW, app and controller: untested")
    missing = [f for f in TOOLS if not (root / f).is_file() or not os.access(root / f, os.X_OK)]
    if missing:
        print("Missing or not executable:", ", ".join(missing))
        return 1

    cic = root / "cic"
    missing = [f for f in IMAGES if not (cic / f).is_file() or not (cic / f).stat().st_size]
    if missing:
        print("Missing or empty CIC files:", ", ".join(missing))
        print("Use the IDEmu assistant to build CIC High with your own firmware.")
    else:
        try:
            data = json.loads((cic / "build.json").read_text())
        except (ValueError, OSError):
            data = None
        if isinstance(data, dict) and data.get("version"):
            print("CIC image files present, firmware:", data["version"])
        else:
            print("Invalid CIC build.json or missing firmware version")
            missing = ["build.json"]

    if args.launch:
        try:
            return subprocess.run([str(root / TOOLS[0])], cwd=root).returncode
        except OSError as exc:
            print(f"IDEmu launch failed: {exc}")
            return 1
    return int(bool(missing))


if __name__ == "__main__":
    raise SystemExit(main())
