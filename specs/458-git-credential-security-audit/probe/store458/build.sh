#!/bin/bash
# build.sh <before|head|after> <out folder>: extracts the store code of gccred.cpp ("// secrets" up to
# "// sessions") - before: from the commit a8916bd1 (HEAD before G3), after: from the working tree -
# into <out folder>/store_code.inc and builds <out folder>/store458.exe with cl (vcvars64).
set -e
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../../../.." && pwd)
mode=$1
out=$2
mkdir -p "$out"
if [ "$mode" = head ]; then # (review round 1: the store code of HEAD, with the G3 rows)
    git -C "$repo" show HEAD:src/plugins/gitclient/gccred.cpp | awk '/^\/\/ secrets$/{on=1} /^\/\/ sessions$/{on=0} on' > "$out/store_code.inc"
    def=-DG3_AFTER
elif [ "$mode" = before ]; then
    git -C "$repo" show a8916bd1:src/plugins/gitclient/gccred.cpp | awk '/^\/\/ secrets$/{on=1} /^\/\/ sessions$/{on=0} on' > "$out/store_code.inc"
    def=
else
    awk '/^\/\/ secrets$/{on=1} /^\/\/ sessions$/{on=0} on' "$repo/src/plugins/gitclient/gccred.cpp" > "$out/store_code.inc"
    def=-DG3_AFTER
fi
cmd //c "$(cygpath -w "$here/cl.cmd")" "$(cygpath -w "$out")" "$(cygpath -w "$repo")" $def
