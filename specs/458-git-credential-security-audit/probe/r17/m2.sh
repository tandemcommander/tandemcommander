#!/bin/bash
# reviewer round 17: a failing filter of two lines whose first line is long (a 2 KB token), 400 files. Usage: m2.sh <work>
W=$(cygpath -m "$1")
rm -rf "$W"
mkdir -p "$W/home" "$W/out"
export HOME="$W/home" GIT_CONFIG_GLOBAL="$W/home/gc" GIT_CONFIG_NOSYSTEM=1 XDG_CONFIG_HOME="$W/home/.config"
export GIT_TERMINAL_PROMPT=0 GCM_INTERACTIVE=never MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*'
unset GIT_ASKPASS SSH_ASKPASS GIT_SSH GIT_SSH_COMMAND GIT_EDITOR GIT_PAGER
: >"$GIT_CONFIG_GLOBAL"
git config --global user.name t
git config --global user.email t@t
git init -q "$W/r"
cd "$W/r" || exit 1
mkdir -p many
for i in $(seq 1 400); do echo $i >many/f$i.dat; done
printf '*.dat filter=y\n' >.gitattributes
TOK="S3CRET$(head -c 1500 /dev/zero | tr '\0' 'J')"
git -c "filter.y.clean=export TOKEN=$TOK"$'\nnosuch17 x' add many 2>"$W/out/G6b.err"
ls -l "$W/out"
