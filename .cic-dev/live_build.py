"""Build the real app and lay out usb/ for copying to a stick. Never touches a device.

Downloads the pinned upstream files when they are missing from .local/. Everything
downloaded or built stays in ignored folders. NOTICE.md lists whose work it is."""
from pathlib import Path, PurePosixPath
import shutil
import subprocess
import tempfile
import urllib.request
import zipfile

import toolchain

DEST = toolchain.ROOT / "usb"
APP = "cic-data-display"
GITHUB = "https://github.com/josemalm32/"
CFW, SDK, MONITOR = "CFW-0.9.2-usb.zip", "CFW-sdk.zip", "cic-live-monitor-0.5.7.zip"
COMMIT = "9366ddc1aa4a412f42cf3953f8c55cc4a1beb554"   # 0.5.7 has no release yet
PINNED = {
    CFW: (GITHUB + "cic-plugin-framework/releases/download/v0.9.2/" + CFW,
          "153c846ee962ef5a66b8d1ae96a5a3132a1c3aae09ff72f00cb624b490bbe220"),
    SDK: (GITHUB + "cic-plugin-framework/releases/download/v0.9.2/" + SDK,
          "62b8251b3ea6b3df83a5fd35d07df5e5b833d26ef78137da5ec1296673783926"),
    MONITOR: ("https://codeload.github.com/josemalm32/cic-live-monitor/zip/" + COMMIT,
              "a2e20da8cbd40b32aa04451cc1b1acc824879444876360f63cab411d27116abc"),
}
NOTICES = {"LICENSE.md": "LICENSE.md", "NOTICE.md": "NOTICE.md",
           "PTSans-OFL.txt": "licenses/PTSans-OFL.txt", "Arimo-OFL.txt": "licenses/Arimo-OFL.txt"}
CFW_FILES = {"copie_scr.sh", "LEEME.TXT", *("CFW/" + name for name in (
    "CFW.manifest", "CFW.so", "CFW.xml", "LVGL-LICENCE.txt", "cfwsplash", "cfwtool", "libcicfw-gfx.so",
    "pkg.sh", "runtime.so", "slot.manifest", "slot.xml", "slots.sh"))}


def fetch(name, folder):
    """Returns the pinned file, downloading it once. The digest is checked every time."""
    url, digest = PINNED[name]
    path = folder / name
    if not path.exists():
        folder.mkdir(parents=True, exist_ok=True)
        with urllib.request.urlopen(url, timeout=60) as response:
            data = response.read()
        if toolchain.sha(data) != digest:
            raise ValueError(f"Downloaded {name} does not match its pinned SHA-256")
        path.write_bytes(data)
    elif toolchain.sha(path.read_bytes()) != digest:
        raise ValueError(f"{path} does not match its pinned SHA-256")
    return path


def sources(path, folder):
    """Unpacks what the collector is built from."""
    with zipfile.ZipFile(path) as z:
        for item in z.namelist():
            name = PurePosixPath(item).relative_to(f"cic-live-monitor-{COMMIT}")
            if item.endswith("/") or ".." in name.parts:
                continue
            if name.parts[0] in ("src", "include") or str(name) in ("profiles/ef.inc", "NOTICE.md", "LICENSE.md"):
                target = folder / name
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(z.read(item))


def check_notices(monitor):
    """A new pin may bring other terms. Ours must repeat them exactly."""
    ours = (toolchain.ROOT / "NOTICE.md").read_text(encoding="utf-8")
    required = [line.strip() for line in (monitor / "NOTICE.md").read_text(encoding="utf-8").splitlines()
                if line.startswith("Required Notice:")]
    if not required or any(line not in ours for line in required) or COMMIT not in ours:
        raise ValueError("NOTICE.md does not match the notice of the pinned engine reader")
    if not (toolchain.ROOT / "LICENSE.md").read_bytes().endswith((monitor / "LICENSE.md").read_bytes()):
        raise ValueError("The license of the engine reader has changed. Review it first")


def stage():
    # Only a folder this script made may be replaced.
    if DEST.exists() and not (DEST / "SHA256SUMS").is_file():
        raise ValueError(f"{DEST} was not made by this script. Move it away first")
    downloads = toolchain.LOCAL / "upstream"
    files = {name: fetch(name, downloads) for name in PINNED}
    toolchain.LOCAL.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=toolchain.LOCAL) as tmp:
        monitor = Path(tmp) / "monitor"
        sources(files[MONITOR], monitor)
        check_notices(monitor)
        built = toolchain.build(monitor, files[SDK], PINNED[SDK][1])
        usb = Path(tmp) / "usb"
        app = usb / "plugins" / APP
        app.mkdir(parents=True)
        with zipfile.ZipFile(files[CFW]) as z:
            if set(z.namelist()) != CFW_FILES:
                raise ValueError("Unexpected files in the CFW installer")
            z.extractall(usb)
        shutil.copyfile(toolchain.ROOT / "plugin.ini", app / "plugin.ini")
        for name in (toolchain.LIB, toolchain.RENDERER, toolchain.COLLECTOR):
            shutil.copyfile(built / name, app / name)
        for name in (toolchain.RENDERER, toolchain.COLLECTOR):
            (app / name).chmod(0o755)
        for name, source in NOTICES.items():
            shutil.copyfile(toolchain.ROOT / source, app / name)
        shutil.copyfile(toolchain.ROOT / "NOTICE.md", usb / "NOTICE.md")
        shutil.copyfile(toolchain.ROOT / "docs/install.md", usb / "INSTALL.md")
        sums = {p.relative_to(usb).as_posix(): toolchain.sha(p.read_bytes()) for p in usb.rglob("*") if p.is_file()}
        (usb / "SHA256SUMS").write_text("".join(f"{sums[name]}  {name}\n" for name in sorted(sums)))
        if DEST.exists():
            shutil.rmtree(DEST)
        usb.rename(DEST)
    print(f"Ready: copy everything inside {DEST} to the root of a FAT32 stick")


if __name__ == "__main__":
    try:
        stage()
    except (ValueError, OSError, subprocess.CalledProcessError, zipfile.BadZipFile) as exc:
        raise SystemExit(f"USB build blocked: {exc}")
