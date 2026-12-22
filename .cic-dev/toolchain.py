"""Prepare only SDK headers and run the pinned Linux ARM64 compiler."""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import subprocess
import tempfile
import urllib.request
import zipfile

ROOT = Path(__file__).resolve().parents[1]
DEV = ROOT / ".cic-dev"
IMAGE = (DEV / "image.txt").read_text().strip()
LOCAL = ROOT / ".local"
LOCK = ROOT / "sdk.lock.json"
LIB = "cic_data_display.so"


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
        inventory = kit.read(inventories[0])
        json.loads(inventory)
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
        if PurePosixPath("cicfw/module.h") not in headers:
            raise ValueError("SDK missing include/cicfw/module.h")
    return headers, {"archive_sha256": expected, "sdk_sha256": sha(inventory), "min_framework": 2}


def sdk(fetch=False, pin=False):
    lock = json.loads(LOCK.read_text()) if LOCK.exists() and not pin else {}
    expected = os.getenv("CFW_SDK_SHA256") or lock.get("archive_sha256")
    if not expected or not re.fullmatch("[a-f0-9]{64}", expected):
        raise ValueError("Set CFW_SDK_SHA256 to the approved CFW-sdk.zip digest (see README)")
    if lock and expected != lock["archive_sha256"]:
        raise ValueError("Configured SDK digest differs from sdk.lock.json")
    path = Path(os.environ["CFW_SDK"]).expanduser() if os.getenv("CFW_SDK") else LOCAL / (expected + ".zip")
    if fetch and not path.exists() and not os.getenv("CFW_SDK"):
        url = os.getenv("CFW_SDK_URL", "")
        if not url.startswith("https://"):
            raise ValueError("Set CFW_SDK to a local archive or CFW_SDK_URL to an HTTPS asset")
        LOCAL.mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(dir=LOCAL) as tmp:
            downloaded = Path(tmp) / "kit.zip"
            with urllib.request.urlopen(url, timeout=60) as response, downloaded.open("wb") as stream:
                shutil.copyfileobj(response, stream)
            headers, info = read_sdk(downloaded, expected)
            downloaded.replace(path)
    else:
        headers, info = read_sdk(path, expected)
    if lock and info != lock:
        raise ValueError("SDK inventory differs from sdk.lock.json")
    if pin:
        LOCK.write_text(json.dumps(info, indent=2) + "\n")
    return headers, expected


def docker(*args):
    subprocess.run(["docker", *args], check=True)


def doctor():
    errors = []
    checks = [
        ("host C compiler", lambda: subprocess.run([os.getenv("CC", "cc"), "--version"], check=True)),
        ("SDK", sdk),
        ("Docker server", lambda: docker("version", "--format", "{{.Server.Version}}")),
        ("pinned ARM64 image", check_image),
    ]
    for name, check in checks:
        try:
            check()
            print("OK", name)
        except (OSError, ValueError, subprocess.CalledProcessError, zipfile.BadZipFile) as exc:
            errors.append(f"{name}: {exc}")
    if errors:
        raise ValueError("\n".join(errors))


def check_image():
    arch = subprocess.check_output(["docker", "image", "inspect", "--format",
                                    "{{.Os}}/{{.Architecture}}", IMAGE], text=True).strip()
    if arch != "linux/arm64":
        raise ValueError(f"Expected linux/arm64, found {arch}")


def build(probe):
    out = ROOT / "out" / ("probe" if probe else "target")
    out.mkdir(parents=True, exist_ok=True)
    for name in (LIB, "report.txt", "sdk.sha256"):
        (out / name).unlink(missing_ok=True)
    headers, digest = sdk()
    check_image()
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        include = Path(tmp)
        for name, data in headers.items():
            dst = include / name
            dst.parent.mkdir(parents=True, exist_ok=True)
            dst.write_bytes(data)
        docker("run", "--rm", "--platform", "linux/arm64", "--network", "none",
               "--cap-drop", "ALL", "--user", f"{os.getuid()}:{os.getgid()}",
               "-v", f"{ROOT / 'src'}:/src:ro", "-v", f"{include}:/sdk:ro",
               "-v", f"{DEV}:/tools:ro", "-v", f"{out}:/out",
               "--entrypoint", "/bin/sh", IMAGE, "/tools/compile.sh", "probe" if probe else "build")
    (out / "sdk.sha256").write_text(digest + "\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["pin", "setup", "doctor", "build", "probe"])
    action = parser.parse_args().action
    try:
        if action == "doctor":
            doctor()
        elif action in ("pin", "setup"):
            sdk(fetch=True, pin=action == "pin")
            if action == "setup":
                docker("pull", "--platform", "linux/arm64", IMAGE)
        else:
            build(action == "probe")
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError, zipfile.BadZipFile) as exc:
        parser.exit(1, f"{action} failed: {exc}\n")
