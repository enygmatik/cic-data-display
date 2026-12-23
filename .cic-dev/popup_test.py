"""Build the separate popup test for the CIC. See popup-test/README.md. Never touches a device."""
import os
from pathlib import Path
import shutil
import tempfile

import live_build
import toolchain

SOURCE = toolchain.ROOT / "popup-test"
OUT = toolchain.ROOT / "out/popup-test"
NAME = "cic_popup_test.so"
SCRIPT = f"""set -eu
export PATH="/opt/qnx6-sh4/bin:$PATH"
qnx6-sh4-gcc -std=gnu99 -Wall -Wextra -Werror -fno-stack-protector -isystem /sdk -Os -fPIC -fvisibility=hidden \\
    -ffreestanding -nostdlib -shared -Wl,-soname,{NAME},-z,defs,--hash-style=sysv /src/popup.c -lc -lgcc -o /out/{NAME}
qnx6-sh4-readelf -h -d --dyn-syms -W /out/{NAME} > /out/report.txt
grep -Eq 'Machine:.*SuperH' /out/report.txt
grep -Eq 'FUNC +GLOBAL +DEFAULT +[0-9]+ +cicfw_module_query$' /out/report.txt
if grep NEEDED /out/report.txt | grep -Ev '\\[libc\\.so(\\.[0-9]+)?\\]'; then echo "Unexpected dependency" >&2; exit 1; fi
"""


def main():
    archive = live_build.fetch(live_build.SDK, toolchain.LOCAL / "upstream")
    headers = toolchain.read_sdk(archive, live_build.PINNED[live_build.SDK][1])
    toolchain.check_image()
    app = OUT / "plugins/cic-popup-test"
    app.mkdir(parents=True, exist_ok=True)
    (app / NAME).unlink(missing_ok=True)
    with tempfile.TemporaryDirectory(dir=toolchain.ROOT / "out") as tmp:
        for name, data in headers.items():
            path = Path(tmp) / "sdk" / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        built = Path(tmp) / "built"
        built.mkdir()
        toolchain.docker("run", "--rm", "--platform", "linux/arm64", "--network", "none", "--cap-drop", "ALL",
                         "--user", f"{os.getuid()}:{os.getgid()}", "-v", f"{SOURCE}:/src:ro",
                         "-v", f"{Path(tmp) / 'sdk'}:/sdk:ro", "-v", f"{built}:/out",
                         "--entrypoint", "/bin/sh", toolchain.IMAGE, "-c", SCRIPT)
        shutil.copyfile(built / NAME, app / NAME)
        shutil.copyfile(built / "report.txt", OUT / "report.txt")
    shutil.copyfile(SOURCE / "plugin.ini", app / "plugin.ini")
    print(f"Ready: {app}")


if __name__ == "__main__":
    main()
