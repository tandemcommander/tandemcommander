#!/bin/bash
# 458 G4 (T018, R4-4): evidence/R4/test7.ps1 through the plug-in's seam - an untrusted repository's
# switch (a write step) runs Git LFS's smudge, which asks for credentials for the host the
# repository's .lfsconfig names (a local 401 server). The user's credential helper and the user's
# GIT_ASKPASS are marker programs: neither may run for an untrusted repository.
# usage: r4_7.sh <work folder> <plug-in folder (Windows form)>   (called by fixture.sh t7)
W="$1/r4"; PLUG="$2"
HERE=$(cd "$(dirname "$0")" && pwd)
EVID="$HERE/../../evidence"
SEAM="${SEAM:-$1/../bin/seam.exe}"
MARK="$1/../bin/mark.exe"
LPORT=${LPORT:-18759}
rm -rf "$W"; mkdir -p "$W/home"
export GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL="$W/gitconfig" HOME="$W/home" USERPROFILE="$(cygpath -w "$W/home")"
export MARKLOG="$(cygpath -w "$W/marker.log")"
MW=$(cygpath -m "$MARK")
printf '[user]\n\tname = g4\n\temail = g4@example.invalid\n[init]\n\tdefaultBranch = main\n[filter "lfs"]\n\tclean = git-lfs clean -- %%f\n\tsmudge = git-lfs smudge -- %%f\n\tprocess = git-lfs filter-process\n\trequired = true\n[credential]\n\thelper = !'"'"'%s'"'"' USER-GLOBAL-HELPER\n' "$MW" > "$GIT_CONFIG_GLOBAL"
R="$W/repo"
git init -q -b main "$R"
printf '*.bin filter=lfs diff=lfs merge=lfs -text\n' > "$R/.gitattributes"
printf '[lfs]\n\turl = http://127.0.0.1:%s/lfs\n' $LPORT > "$R/.lfsconfig"
git -C "$R" add .gitattributes .lfsconfig && git -C "$R" commit -qm base
git -C "$R" checkout -qb other
printf 'version https://git-lfs.github.com/spec/v1\noid sha256:%s\nsize 12\n' "$(printf 'a%.0s' $(seq 64))" > "$W/ptr"
BLOB=$(git -C "$R" hash-object -w "$W/ptr")
git -C "$R" update-index --add --cacheinfo "100644,$BLOB,big.bin" && git -C "$R" commit -qm lfs
git -C "$R" checkout -q main
cp "$EVID/R4/srv401.py" "$W/srv401.py"   # (it logs next to itself: the copy, never the evidence folder)
python "$W/srv401.py" $LPORT 2>/dev/null &
SP=$!
sleep 1.5
# the user's own askpass program, inherited (kept by the plug-in for a trusted run in the foreground)
export GIT_ASKPASS="$(cygpath -w "$MARK")"
"$SEAM" "$PLUG\\gitclient.spl" 'C:\Program Files\Git\cmd\git.exe' "$(cygpath -w "$R")" 2 2 - -- switch other | head -3
kill $SP 2>/dev/null
echo "--- marker.log"
if [ -f "$W/marker.log" ]; then cat "$W/marker.log"; echo; else echo "(none)"; fi
echo "RESULT t7: markers=$( [ -f "$W/marker.log" ] && grep -c RAN "$W/marker.log" || echo 0)"
