from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

import deps
import toolchain

DEST = deps.ROOT / "stick/standard"
DASHBOARD_DEST = deps.ROOT / "stick/dashboard"    # the same app, and CFW with our change
DASHBOARD_VERSION = "0.5.0-rc.1"    # higher than the version in plugin.ini, which is that of the standard stick
APP = "cic-data-display"
PICTURES = ("engine-normal.png", "engine-red.png", "gauge.png", *(f"icon-{name}{red}.png" for name in ("engine", "air", "filter")
                                                      for red in ("", "-red")))
CHANGED = ("runtime.so", "slot.xml")       # both on the hard disk. What goes into the flash is as released
NOTICES = ("LICENSE.md", "NOTICE.md")


def stage(dashboard=False):
    dest = DASHBOARD_DEST if dashboard else DEST
    if dest.exists() and not (dest / "SHA256SUMS").is_file():
        raise ValueError(f"{dest} was not made by this script. Move it away first")
    pins = deps.lock()
    cfw = pins["cfw"]
    installer = deps.fetch_installer(cfw)
    deps.unpack()
    reader = deps.reader_files(pins["reader"])
    with tempfile.TemporaryDirectory(dir=deps.LOCAL) as tmp:
        built = toolchain.build(deps.sdk_headers(), reader, pins["reader"]["sources"])
        usb = Path(tmp) / "usb"
        app = usb / "plugins" / APP
        app.mkdir(parents=True)
        with zipfile.ZipFile(installer) as z:
            if set(z.namelist()) != set(cfw["installer"]["files"]):
                raise ValueError("Unexpected files in the CFW installer")
            z.extractall(usb)
        manifest = (deps.ROOT / "plugin.ini").read_text()
        if dashboard:
            manifest = re.sub(r"(?m)^version=.*$", f"version={DASHBOARD_VERSION}", manifest)
        (app / "plugin.ini").write_text(manifest)
        for picture in PICTURES:
            shutil.copyfile(deps.ROOT / "assets" / picture, app / picture)
        if dashboard:
            changed = toolchain.build_cfw(deps.CFW)
            for name in CHANGED:
                shutil.copyfile(changed / name, usb / "CFW" / name)
        for name in (toolchain.LIB, toolchain.COLLECTOR):
            shutil.copyfile(built / name, app / name)
        (app / toolchain.COLLECTOR).chmod(0o755)
        for name in NOTICES:
            shutil.copyfile(deps.ROOT / name, app / name)
        shutil.copyfile(deps.ROOT / "NOTICE.md", usb / "NOTICE.md")
        shutil.copyfile(deps.ROOT / "docs/install.md", usb / "INSTALL.md")
        sums = {p.relative_to(usb).as_posix(): deps.sha(p.read_bytes()) for p in usb.rglob("*") if p.is_file()}
        (usb / "SHA256SUMS").write_text("".join(f"{sums[name]}  {name}\n" for name in sorted(sums)))
        if dest.exists():
            shutil.rmtree(dest)
        dest.parent.mkdir(exist_ok=True)
        usb.rename(dest)
    print(f"Ready: copy everything inside {dest} to the root of a FAT32 stick")


if __name__ == "__main__":
    try:
        stage(dashboard=sys.argv[1:] == ["--dashboard"])
    except (ValueError, OSError, subprocess.CalledProcessError, zipfile.BadZipFile) as exc:
        raise SystemExit(f"USB build blocked: {exc}")
