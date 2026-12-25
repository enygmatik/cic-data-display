#!/bin/sh
set -eu
export PATH="/opt/qnx6-sh4/bin:$PATH"
cd /out
trap 'rm -f module.tmp renderer.tmp collector.tmp' EXIT
flags="-std=gnu99 -Wall -Wextra -Werror -fno-stack-protector -isystem /sdk -I/src"
qnx6-sh4-gcc --version > report.txt
qnx6-sh4-gcc $flags -Os -fPIC -fvisibility=hidden -ffreestanding -nostdlib -shared \
    -Wl,-soname,cic_data_display.so,-z,defs,--hash-style=sysv \
    -I/monitor/include /src/adapters/cfw/module.c /src/adapters/cfw/session.c /src/adapters/cfw/screen.c /src/adapters/os/os.c /src/adapters/reader/live.c /src/adapters/reader/telemetry.c /src/core/ui.c /src/core/readings.c \
    -lsocket -lc -lgcc -o module.tmp
qnx6-sh4-readelf -h -d --dyn-syms -W module.tmp >> report.txt
check() { grep -Eq "$1" "$2" || { echo "Missing in $2: $1" >&2; exit 1; }; }
libraries() {
    if grep NEEDED "$1" | grep -Ev "\[lib($2)\.so(\.[0-9]+)?\]"; then
        echo "Unexpected dependency" >&2
        exit 1
    fi
}
check 'Class:.*ELF32' report.txt
check 'Data:.*little endian' report.txt
check 'Machine:.*SuperH' report.txt
check 'Type:.*DYN' report.txt
check 'FUNC +GLOBAL +DEFAULT +[0-9]+ +cicfw_module_query$' report.txt
if grep -E 'FUNC +GLOBAL +DEFAULT +[0-9]+ ' report.txt | grep -v ' cicfw_module_query$'; then
    echo "Unexpected export" >&2
    exit 1
fi
libraries report.txt 'c|socket'
qnx6-sh4-gcc $flags -O2 /src/adapters/renderer/renderer.c /src/drawing/draw.c /src/drawing/gauges.c /src/drawing/widgets.c /src/drawing/canvas.c /src/core/ui.c /src/core/readings.c \
    -Wl,--hash-style=sysv -lsocket -lm -o renderer.tmp
qnx6-sh4-readelf -h -l -d --dyn-syms -W renderer.tmp > renderer.txt
check 'Machine:.*SuperH' renderer.txt
check 'Type:.*EXEC' renderer.txt
libraries renderer.txt 'c|m|socket'
cd /monitor
qnx6-sh4-gcc -std=gnu99 -Os -fno-stack-protector -Iinclude -D_QNX_SOURCE -DN57_PRODUCTION \
    src/core.c src/control.c src/ipc.c src/storage.c src/profile.c src/transport.c src/moip.c src/collector.c \
    -Wl,--hash-style=sysv -lm -lsocket -o /out/collector.tmp
cd /out
qnx6-sh4-readelf -h -d -W collector.tmp > collector.txt
check 'Machine:.*SuperH' collector.txt
check 'Type:.*EXEC' collector.txt
libraries collector.txt 'c|m|socket'
cat report.txt
mv renderer.tmp renderer
mv collector.tmp n57-collect
mv module.tmp cic_data_display.so
