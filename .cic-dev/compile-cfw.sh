#!/bin/sh
# The main program of CFW with our change. The options are those of its own build, tools/build.py.
# That one uses gcc 3.3.5, which does not assume strict aliasing. Our headers lack O_CLOEXEC: 0x2000 is
# the value in the released program.
set -eu
export PATH="/opt/qnx6-sh4/bin:$PATH"
cd /cfw
trap 'rm -f /out/runtime.tmp' EXIT
qnx6-sh4-gcc -std=gnu99 -Os -fPIC -fno-stack-protector -fno-strict-aliasing \
    -D_QNX_SOURCE -DO_CLOEXEC=0x2000 -DCF_ROUTES -Iinclude -Isrc -include stdio.h \
    -shared -nostdlib -Wl,-soname,runtime.so,-z,defs,--hash-style=sysv \
    $RUNTIME_SOURCES -lc -lgcc -o /out/runtime.tmp
cd /out
qnx6-sh4-readelf -h -d --dyn-syms -W runtime.tmp > runtime.txt
check() { grep -Eq "$1" runtime.txt || { echo "Missing in runtime.so: $1" >&2; exit 1; }; }
check 'Machine:.*SuperH'
check 'Type:.*DYN'
check 'FUNC +GLOBAL +DEFAULT +[0-9]+ +cicfw_runtime_query$'
check 'FUNC +GLOBAL +DEFAULT +[0-9]+ +cf_dash_show$'
if grep NEEDED runtime.txt | grep -Fv '[libc.so.2]'; then echo "Unexpected dependency" >&2; exit 1; fi
mv runtime.tmp runtime.so
