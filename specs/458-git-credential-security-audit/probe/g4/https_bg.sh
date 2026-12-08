#!/bin/bash
# 458 G4: an https question refused without the user (a background fetch, an untrusted repository's
# fetch) - Git's own message ("could not read Username for '...'") must stay: the Git Client names the
# server from it (457: the band's "sign in" note, IDS_SI_F_BG / IDS_SI_F_UNTRUSTED); an https question
# never makes Git send an empty password.
# usage: https_bg.sh <folder with gitclient.spl> <work folder>
PLUG=$(cygpath -w "$1"); W="$2/https"
HERE=$(cd "$(dirname "$0")" && pwd)
SEAM="${SEAM:-$2/../bin/seam.exe}"
LPORT=${LPORT:-18760}
rm -rf "$W"; mkdir -p "$W/home"
export GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL="$W/gitconfig" HOME="$W/home"
printf '[user]\n\tname = g4\n\temail = g4@example.invalid\n[init]\n\tdefaultBranch = main\n' > "$GIT_CONFIG_GLOBAL"
git init -q "$W/repo" && git -C "$W/repo" remote add origin "http://127.0.0.1:$LPORT/x.git"
cp "$HERE/../../evidence/R4/srv401.py" "$W/srv401.py"
python "$W/srv401.py" $LPORT 2>/dev/null &
SP=$!
sleep 1.5
for f in 1 2; do
    [ $f = 1 ] && what="background fetch" || what="untrusted fetch"
    out=$("$SEAM" "$PLUG\\gitclient.spl" 'C:\Program Files\Git\cmd\git.exe' "$(cygpath -w "$W/repo")" 1 $f - -- fetch origin)
    echo "== $what: $(echo "$out" | head -1 | cut -d' ' -f1)"
    echo "$out" | sed -n '/^stderr:/,$p' | grep -a -i "fatal\|could not" | head -2
    echo "RESULT $what: git-message=$(echo "$out" | grep -a -c "could not read Username")"
done
kill $SP 2>/dev/null
