#!/bin/bash
# reviewer round 17: Git 2.51.1 stderr of candidate bypasses. Usage: m.sh <work> </dev/null
W=$(cygpath -m "$1")
rm -rf "$W"
mkdir -p "$W/home" "$W/out"
export HOME="$W/home" GIT_CONFIG_GLOBAL="$W/home/gc" GIT_CONFIG_NOSYSTEM=1 XDG_CONFIG_HOME="$W/home/.config"
export GIT_TERMINAL_PROMPT=0 GCM_INTERACTIVE=never MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*' GIT_SSH_VARIANT=ssh
unset GIT_ASKPASS SSH_ASKPASS GIT_SSH GIT_SSH_COMMAND GIT_EDITOR GIT_PAGER
: >"$GIT_CONFIG_GLOBAL"
git config --global user.name t
git config --global user.email t@t
git config --global credential.helper ""
git init -q "$W/r"
cd "$W/r" || exit 1
echo base >a.dat
git add . && git commit -qm base
O="$W/out"
fill() { printf 'protocol=https\nhost=127.0.0.1\n\n' | git "$@" credential fill >/dev/null; }
# G1: a command line of Git's own form ("remote: ") before the failing line
git -c $'core.sshCommand=remote: SSHPASS=S3CRET\nnosuch17 -e' ls-remote ssh://127.0.0.1:1/x 2>"$O/G1.err"
# G2: a here-document line of the progress form (a numeric secret) in a credential helper
fill -c $'credential.helper=!f() { cat <<EOF\nusername=bob\nPin: 31415926\nEOF\nnosuch17; }; f' 2>"$O/G2.err"
# G3: the last line of $0 begins "remote: " (the marker line itself is taken as a server line)
git -c $'core.sshCommand=export SSHPASS=S3CRET\nremote: x' ls-remote ssh://127.0.0.1:1/x 2>"$O/G3.err"
# G4: a heredoc line "error: ..." holding the secret
fill -c $'credential.helper=!f() { cat <<EOF\nerror: token S3CRET\nEOF\nnosuch17; }; f' 2>"$O/G4.err"
# G5: a filter whose command quotes Git's end text "' failed" inside double quotes (premature end of the phrase)
printf '*.dat filter=x\n' >.gitattributes
echo y >b.dat
git -c $'filter.x.clean=echo "it won\' failed" >/dev/null\nexport T=S3CRET\nexit 3' add b.dat 2>"$O/G5.err"
git rm -q --cached b.dat 2>/dev/null; rm -f .gitattributes
# G6: many files through a failing filter of several lines - the plug-in keeps the first 1 MiB of stderr only
mkdir -p many
for i in $(seq 1 6000); do echo $i >many/f$i.dat; done
printf '*.dat filter=y\n' >.gitattributes
git -c $'filter.y.clean=export T=S3CRET_THE_PASSWORD_OF_THE_FILTER_PADDING_PADDING_PADDING_PADDING_PADDING_PADDING\nnosuch17 x' add many 2>"$O/G6.err"
git reset -q 2>/dev/null; rm -rf many .gitattributes
ls -l "$O"
