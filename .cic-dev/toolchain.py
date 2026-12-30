"""Compile the app and our change to CFW for the CIC with the pinned Linux ARM64 compiler image."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile

import deps

ROOT = deps.ROOT
DEV = ROOT / ".cic-dev"
IMAGE = deps.lock()["toolchain"]["image"]
LIB = "cic_data_display.so"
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
    for name in (LIB, COLLECTOR, "report.txt", "collector.txt"):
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


def build_cfw(tree):
    """runtime.so and slot.xml of CFW with our change, from its patched source in tree."""
    out = ROOT / "out/cfw"
    out.mkdir(parents=True, exist_ok=True)
    for name in ("runtime.so", "runtime.txt", "slot.xml"):
        (out / name).unlink(missing_ok=True)
    check_image()
    ask = ("import sys; sys.path.insert(0, sys.argv[1]); sys.dont_write_bytecode = True; import build; "
           "ids = build.reserved_ids()[3]; page = build.slot_xml(ids); problems = build.check_dashboard(page, ids); "
           "sys.exit(str(problems)) if problems else None; open(sys.argv[2], 'wb').write(page); "
           "print(*build.RUNTIME_SOURCES)")
    sources = subprocess.run([sys.executable, "-I", "-c", ask, str(tree / "tools"), str(out / "slot.xml")],
                             check=True, stdout=subprocess.PIPE, text=True).stdout.strip()
    docker("run", "--rm", "--platform", "linux/arm64", "--network", "none", "--cap-drop", "ALL",
           "--user", f"{os.getuid()}:{os.getgid()}", "-e", f"RUNTIME_SOURCES={sources}",
           "-v", f"{tree}:/cfw:ro", "-v", f"{DEV}:/tools:ro", "-v", f"{out}:/out",
           "--entrypoint", "/bin/sh", IMAGE, "/tools/compile-cfw.sh")
    return out


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["setup"], help="download the compiler image")
    parser.parse_args()
    try:
        docker("pull", "--platform", "linux/arm64", IMAGE)
    except (OSError, subprocess.CalledProcessError) as exc:
        parser.exit(1, f"setup failed: {exc}\n")
