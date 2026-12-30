from pathlib import Path
import shutil
import subprocess
import tempfile
import zipfile

import deps
import toolchain

DEST = deps.ROOT / "stick/standard"
APP = "cic-data-display"
NOTICES = ("LICENSE.md", "NOTICE.md")


def stage():
    if DEST.exists() and not (DEST / "SHA256SUMS").is_file():
        raise ValueError(f"{DEST} was not made by this script. Move it away first")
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
        shutil.copyfile(deps.ROOT / "plugin.ini", app / "plugin.ini")
        for name in (toolchain.LIB, toolchain.COLLECTOR):
            shutil.copyfile(built / name, app / name)
        (app / toolchain.COLLECTOR).chmod(0o755)
        for name in NOTICES:
            shutil.copyfile(deps.ROOT / name, app / name)
        shutil.copyfile(deps.ROOT / "NOTICE.md", usb / "NOTICE.md")
        shutil.copyfile(deps.ROOT / "docs/install.md", usb / "INSTALL.md")
        sums = {p.relative_to(usb).as_posix(): deps.sha(p.read_bytes()) for p in usb.rglob("*") if p.is_file()}
        (usb / "SHA256SUMS").write_text("".join(f"{sums[name]}  {name}\n" for name in sorted(sums)))
        if DEST.exists():
            shutil.rmtree(DEST)
        DEST.parent.mkdir(exist_ok=True)
        usb.rename(DEST)
    print(f"Ready: copy everything inside {DEST} to the root of a FAT32 stick")


if __name__ == "__main__":
    try:
        stage()
    except (ValueError, OSError, subprocess.CalledProcessError, zipfile.BadZipFile) as exc:
        raise SystemExit(f"USB build blocked: {exc}")
