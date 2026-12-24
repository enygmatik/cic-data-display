#!/bin/sh
set -eu
export PATH="/opt/qnx6-sh4/bin:$PATH"
cd /out
trap 'rm -f module.tmp renderer.tmp collector.tmp' EXIT
flags="-std=gnu99 -Wall -Wextra -Werror -fno-stack-protector -isystem /sdk"
qnx6-sh4-gcc --version > report.txt
qnx6-sh4-gcc $flags -Os -fPIC -fvisibility=hidden -ffreestanding -nostdlib -shared \
    -Wl,-soname,cic_data_display.so,-z,defs,--hash-style=sysv \
    -I/monitor/include /src/app.c /src/live.c /src/telemetry.c /src/ui.c /src/readings.c \
    -lsocket -lc -lgcc -o module.tmp
qnx6-sh4-readelf -h -d --dyn-syms -W module.tmp >> report.txt
check() { grep -Eq "$1" "$2" || { echo "Missing in $2: $1" >&2; exit 1; }; }
# HmiMain and the renderer process may only use the QNX system libraries.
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
libraries report.txt 'c|socket'
qnx6-sh4-gcc $flags -O2 /src/renderer.c /src/draw.c /src/gauges.c /src/widgets.c /src/canvas.c /src/ui.c /src/readings.c \
    -Wl,--hash-style=sysv -lsocket -lm -o renderer.tmp
qnx6-sh4-readelf -h -l -d --dyn-syms -W renderer.tmp > renderer.txt
check 'Machine:.*SuperH' renderer.txt
check 'Type:.*EXEC' renderer.txt
libraries renderer.txt 'c|m|socket'
# The engine reader, with its own production flags.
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
