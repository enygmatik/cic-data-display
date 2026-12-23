"""Compile the app for the CIC with the pinned Linux ARM64 compiler image."""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
DEV = ROOT / ".cic-dev"
IMAGE = (DEV / "image.txt").read_text().strip()
LOCAL = ROOT / ".local"
LIB = "cic_data_display.so"
RENDERER = "renderer"
COLLECTOR = "n57-collect"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read_sdk(path, expected):
    with path.open("rb") as stream:
        digest = hashlib.file_digest(stream, "sha256").hexdigest()
    if digest != expected:
        raise ValueError("SDK archive does not match the approved SHA-256")
    with zipfile.ZipFile(path) as kit:
        inventories = [n for n in kit.namelist() if PurePosixPath(n).name == "sdk.json"]
        if len(inventories) != 1:
            raise ValueError("Expected one sdk.json in CFW-sdk.zip")
        json.loads(kit.read(inventories[0]))
        headers = {}
        for member in kit.infolist():
            name = PurePosixPath(member.filename)
            if name.suffix != ".h" or "include" not in name.parts:
                continue
            if name.is_absolute() or ".." in name.parts:
                raise ValueError("Unsafe SDK path")
            rel = PurePosixPath(*name.parts[name.parts.index("include") + 1:])
            if rel in headers:
                raise ValueError(f"Duplicate SDK header: {rel}")
            headers[rel] = kit.read(member)
        for name in ("cicfw/module.h", "cicfw/gfx.h"):
            if PurePosixPath(name) not in headers:
                raise ValueError(f"SDK missing include/{name}")
    return headers


def docker(*args):
    subprocess.run(["docker", *args], check=True)


def check_image():
    arch = subprocess.check_output(["docker", "image", "inspect", "--format",
                                    "{{.Os}}/{{.Architecture}}", IMAGE], text=True).strip()
    if arch != "linux/arm64":
        raise ValueError(f"Expected linux/arm64, found {arch}")


def build(monitor, archive, digest):
    """Compiles src/ and the engine reader in monitor. Returns the folder with the results."""
    out = ROOT / "out/target"
    out.mkdir(parents=True, exist_ok=True)
    for name in (LIB, RENDERER, COLLECTOR, "report.txt", "renderer.txt", "collector.txt"):
        (out / name).unlink(missing_ok=True)
    headers = read_sdk(archive, digest)
    check_image()
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        include = Path(tmp)
        for name, data in headers.items():
            dst = include / name
            dst.parent.mkdir(parents=True, exist_ok=True)
            dst.write_bytes(data)
        docker("run", "--rm", "--platform", "linux/arm64", "--network", "none",
               "--cap-drop", "ALL", "--user", f"{os.getuid()}:{os.getgid()}",
               "-v", f"{ROOT / 'src'}:/src:ro", "-v", f"{include}:/sdk:ro", "-v", f"{monitor}:/monitor:ro",
               "-v", f"{DEV}:/tools:ro", "-v", f"{out}:/out",
               "--entrypoint", "/bin/sh", IMAGE, "/tools/compile.sh")
    return out


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["setup"], help="download the compiler image")
    parser.parse_args()
    try:
        docker("pull", "--platform", "linux/arm64", IMAGE)
    except (OSError, subprocess.CalledProcessError) as exc:
        parser.exit(1, f"setup failed: {exc}\n")
