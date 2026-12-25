"""Compile the app for the CIC with the pinned Linux ARM64 compiler image."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

import deps

ROOT = deps.ROOT
DEV = ROOT / ".cic-dev"
IMAGE = deps.lock()["toolchain"]["image"]
LIB = "cic_data_display.so"
RENDERER = "renderer"
COLLECTOR = "n57-collect"


def docker(*args):
    subprocess.run(["docker", *args], check=True)


def check_image():
    arch = subprocess.check_output(["docker", "image", "inspect", "--format",
                                    "{{.Os}}/{{.Architecture}}", IMAGE], text=True).strip()
    if arch != "linux/arm64":
        raise ValueError(f"Expected linux/arm64, found {arch}")


def build(sdk_headers, reader_files, collector_sources):
    out = ROOT / "out/target"
    out.mkdir(parents=True, exist_ok=True)
    for name in (LIB, RENDERER, COLLECTOR, "report.txt", "renderer.txt", "collector.txt"):
        (out / name).unlink(missing_ok=True)
    check_image()
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        sdk, reader = Path(tmp) / "sdk", Path(tmp) / "reader"
        for folder, files in ((sdk, sdk_headers), (reader, reader_files)):
            for name, data in files.items():
                deps.save(folder / name, data)
        docker("run", "--rm", "--platform", "linux/arm64", "--network", "none",
               "--cap-drop", "ALL", "--user", f"{os.getuid()}:{os.getgid()}",
               "-v", f"{ROOT / 'src'}:/src:ro", "-v", f"{sdk}:/sdk:ro", "-v", f"{reader}:/reader:ro",
               "-e", "READER_SOURCES=" + " ".join(collector_sources),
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
