#!/bin/bash
# round 17, met on the way: a filter command whose own line ends in Git's end text exactly (a here-document's or a
# comment's "x' failed") - the phrase ends there, the command's later lines follow as ordinary lines. Usage: fe.sh <work>
W=$(cygpath -m "$1")
rm -rf "$W"
mkdir -p "$W/home" "$W/out"
export HOME="$W/home" GIT_CONFIG_GLOBAL="$W/home/gc" GIT_CONFIG_NOSYSTEM=1 XDG_CONFIG_HOME="$W/home/.config"
export GIT_TERMINAL_PROMPT=0 MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*'
: >"$GIT_CONFIG_GLOBAL"
git config --global user.name t
git config --global user.email t@t
git init -q "$W/r"
cd "$W/r" || exit 1
printf '*.dat filter=x\n' >.gitattributes
echo y >b.dat
git -c $'filter.x.clean=cat <<E >/dev/null\nx\' failed\nE\nexport T=S3CRET\nexit 3' add b.dat 2>"$W/out/F1.err"
git -c $'filter.x.clean=true # x\' failed\nexport T=S3CRET\nexit 3' add b.dat 2>"$W/out/F2.err"
ls -l "$W/out"
