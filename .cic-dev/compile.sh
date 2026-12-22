#!/bin/sh
set -eu
export PATH="/opt/qnx6-sh4/bin:$PATH"
cd /out
trap 'rm -f module.tmp' EXIT
if [ "$1" = probe ]; then
    set -- /tools/probe.c
else
    set -- /src/module.c /src/readings.c
fi
qnx6-sh4-gcc --version > report.txt
qnx6-sh4-gcc -std=gnu99 -Os -Wall -Wextra -Werror -fPIC -fvisibility=hidden \
    -ffreestanding -fno-stack-protector -nostdlib -shared -I/sdk \
    -Wl,-soname,cic_data_display.so,-z,defs,--hash-style=sysv "$@" -o module.tmp
qnx6-sh4-readelf -h -d --dyn-syms -W module.tmp >> report.txt
cat report.txt
grep -q 'Class:.*ELF32' report.txt
grep -q 'Data:.*little endian' report.txt
grep -q 'Machine:.*SuperH' report.txt
grep -q 'Type:.*DYN' report.txt
grep -Eq 'FUNC +GLOBAL +DEFAULT +[0-9]+ +cicfw_module_query$' report.txt
if grep -Eq 'NEEDED|UND +[^ ]' report.txt; then
    echo "Unexpected runtime dependency or import" >&2
    exit 1
fi
mv module.tmp cic_data_display.so
