"""Build or inspect a CFW app-only USB candidate without touching a device."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
APP = "cic-data-display"
LIB = "cic_data_display.so"
VERSION = "0.1.0"
ZIP = f"{APP}-{VERSION}.zip"
PREFIX = f"plugins/{APP}/"
MANIFEST = {
    "id": APP, "name": "CIC Data Display (Demo)", "version": VERSION,
    "type": "native", "lib": LIB, "menu": "VehicleInformation", "min_framework": "2",
}


def validate(manifest, library):
    if len(manifest) > 2048:
        raise ValueError("oversized manifest")
    lines = [x.strip() for x in manifest.decode("ascii").splitlines() if x.strip()]
    if not lines or lines[0] != "[plugin]" or sorted(lines[1:]) != sorted(
        f"{k}={v}" for k, v in MANIFEST.items()
    ):
        raise ValueError("plugin.ini does not match this release")
    # ELF32 little-endian, ET_DYN, EM_SH, EV_CURRENT. The compiler job
    # separately checks exported functions and runtime dependencies.
    if (len(library) < 52 or library[:7] != b"\x7fELF\x01\x01\x01"
            or struct.unpack_from("<HHI", library, 16) != (3, 42, 1)
            or struct.unpack_from("<H", library, 40)[0] != 52):
        raise ValueError("expected an ELF32 little-endian SH shared library")


def revision():
    def git(*args):
        return subprocess.check_output(["git", *args], cwd=ROOT, text=True).strip()
    if git("status", "--porcelain"):
        return "uncommitted"
    try:
        return git("rev-parse", "--verify", "--quiet", "HEAD")
    except subprocess.CalledProcessError:
        return "uncommitted"


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def verify(folder):
    expected = {ZIP, "SHA256SUMS", "metadata.json"}
    if {p.name for p in folder.iterdir()} != expected or any(
        p.is_symlink() or not p.is_file() for p in folder.iterdir()
    ):
        raise ValueError("unexpected candidate contents")
    archive = folder / ZIP
    sha = digest(archive)
    if (folder / "SHA256SUMS").read_text() != f"{sha}  {ZIP}\n":
        raise ValueError("archive checksum mismatch")
    meta = json.loads((folder / "metadata.json").read_text())
    if (not isinstance(meta, dict)
            or set(meta) != {"version", "revision", "sha256", "sdk", "compiler"}
            or not all(isinstance(v, str) and v for v in meta.values())
            or meta["sha256"] != sha or meta["version"] != VERSION
            or not re.fullmatch(r"uncommitted|[a-f0-9]{40}", meta["revision"])
            or not re.fullmatch(r"[a-f0-9]{64}", meta["sdk"])):
        raise ValueError("invalid candidate metadata")
    with zipfile.ZipFile(archive) as z:
        if sorted(z.namelist()) != sorted([PREFIX + "plugin.ini", PREFIX + LIB]):
            raise ValueError("unexpected or duplicate USB path")
        for item in z.infolist():
            if (item.external_attr >> 16) & 0o170000 not in (0, 0o100000):
                raise ValueError("non-file USB entry")
        validate(z.read(PREFIX + "plugin.ini"), z.read(PREFIX + LIB))
    return meta


def build(library):
    out = ROOT / "out"
    out.mkdir(exist_ok=True)
    dest = out / "candidate"
    if dest.exists():
        shutil.rmtree(dest)
    source = revision()
    manifest = (ROOT / "plugin.ini").read_bytes()
    payload = library.read_bytes()
    validate(manifest, payload)
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        stage = Path(tmp) / "candidate"
        stage.mkdir()
        with zipfile.ZipFile(stage / ZIP, "x") as z:
            for name, data in [("plugin.ini", manifest), (LIB, payload)]:
                z.writestr(zipfile.ZipInfo(PREFIX + name), data)
        sha = digest(stage / ZIP)
        meta = dict(version=VERSION, revision=source, sha256=sha,
                    sdk=os.environ.get("CFW_SDK_SHA256", ""),
                    compiler=(ROOT / ".cic-dev/image.txt").read_text().strip())
        (stage / "metadata.json").write_text(json.dumps(meta, indent=2) + "\n")
        (stage / "SHA256SUMS").write_text(f"{sha}  {ZIP}\n")
        verify(stage)
        stage.rename(dest)
    return dest


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("build", "verify"))
    parser.add_argument("path", type=Path)
    args = parser.parse_args()
    try:
        folder = build(args.path) if args.command == "build" else args.path
        print(f"Verified {folder / ZIP} ({verify(folder)['revision']})")
    except (OSError, ValueError, zipfile.BadZipFile, subprocess.CalledProcessError) as exc:
        parser.exit(1, f"Package failed: {exc}\n")
