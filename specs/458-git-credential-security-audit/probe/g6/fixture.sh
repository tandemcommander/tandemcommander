#!/bin/bash
# 458 G6: the secrets hygiene of the Debug gitclient.spl (sec.exe -> the test exports GcTest458Secrets
# and GcTest458Run flag 128). Private Git environment (GIT_CONFIG_NOSYSTEM, HOME / GIT_CONFIG_GLOBAL in
# the work folder); the runs are "git config" reads only - no credential helper, no server, the real
# Git Credential Manager is never run.
# usage: fixture.sh <gitclient.spl> <work folder>   (sec.exe in <work folder>/../bin)
SPL=$(cygpath -w "$1"); W="$2"
SEC="$W/../bin/sec.exe"
GITEXE='C:\Program Files\Git\cmd\git.exe'
rm -rf "$W"; mkdir -p "$W/home"
export GIT_CONFIG_NOSYSTEM=1 GIT_TERMINAL_PROMPT=0 HOME="$W/home" USERPROFILE="$(cygpath -w "$W/home")"
export GIT_CONFIG_GLOBAL="$W/home/.gitconfig"
unset GIT_ASKPASS SSH_ASKPASS XDG_CONFIG_HOME
: > "$GIT_CONFIG_GLOBAL"
git init -q "$W/repo"
SECRET="RunSecret_7f3a9c1e5b2d8046aa11"
# the secret, XOR 0x5A, as hex (the plug-in's process never holds it in plain text but in the run's output)
export GC458_SECRET=$(printf '%s' "$SECRET" | od -An -tu1 -v | tr -s ' \n' '\n' | grep -v '^$' | while read b; do printf '%02x' $((b ^ 0x5A)); done)
REPO=$(cygpath -w "$W/repo")

for op in control conv form; do
    echo "== secrets $op"
    "$SEC" "$SPL" secrets $op
done

echo "== R6-2 small: a credential run whose whole output is one read (git config --get)"
git -C "$W/repo" config credential.username "$SECRET"
"$SEC" "$SPL" run "$GITEXE" "$REPO" "config|--get|credential.username" | head -1

echo "== R6-2 large: the secret first, then 4000 more entries (many reads; the output grows past 64 KiB)"
{
    for i in $(seq 1 4000); do
        printf '[credential "https://h%04d.example.com"]\n\tusername = user-%04d-padding-padding-padding\n' $i $i
    done
} >> "$W/repo/.git/config"
"$SEC" "$SPL" run "$GITEXE" "$REPO" "config|--get-regexp|^credential" | head -1
