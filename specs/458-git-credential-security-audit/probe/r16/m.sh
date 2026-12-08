#!/bin/bash
# reviewer round 16 (review round 15 of feature 458): Git 2.51.1 stderr of candidate bypasses. Usage: m.sh <work> </dev/null
# (stdin from /dev/null: D3 / D4 / D13 / E4 end in a shell that reads it)
W=$(cygpath -m "$1")
rm -rf "$W"
mkdir -p "$W/home/bin" "$W/out"
export HOME="$W/home" GIT_CONFIG_GLOBAL="$W/home/gc" GIT_CONFIG_NOSYSTEM=1 XDG_CONFIG_HOME="$W/home/.config"
export GIT_TERMINAL_PROMPT=0 GCM_INTERACTIVE=never MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*'
# (the fix agent of round 16: the ssh variant set - without it Git refuses a port for a command whose first word is no
# ssh's, "ssh variant 'simple' does not support setting port", and D2 / D6 / D13 / E3 never run it)
export GIT_SSH_VARIANT=ssh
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
# D1: $0 ends with LF (its last line empty): the marker line's $0 part is empty
git -c $'alias.zz=!export TOK=S3CRET\nnosuch16 x\n' zz 2>"$O/D1.err"
# D2: sshCommand ending with LF
git -c $'core.sshCommand=export SSHPASS=S3CRET\nnosuch16 -e\n' ls-remote ssh://127.0.0.1:1/x 2>"$O/D2.err"
# D3: last line is the shell's name (an editor of several lines whose last line runs bash)
GIT_EDITOR=$'export T=S3CRET\nnosuch16\n/usr/bin/bash' git commit --allow-empty 2>"$O/D3.err"
# D4: alias whose last line is "bash"
git -c $'alias.zz=!export TOK=S3CRET\nnosuch16 x\nbash' zz 2>"$O/D4.err"
# D5: last line a path, failure is an unbound variable (subject not a command word)
git -c $'alias.zz=!set -u\nexport TOK=S3CRET; echo "$UNDEF16"\n/usr/bin/true' zz 2>"$O/D5.err"
# D6: core.sshCommand, last line a path, runtime error of a builtin assignment (readonly)
git -c $'core.sshCommand=export SSHPASS=S3CRET; UID=1\n/usr/bin/ssh' ls-remote ssh://127.0.0.1:1/x 2>"$O/D6.err"
# D7: credential helper, last line a path ("<path> get"), unbound variable
fill -c $'credential.helper=!set -u; T=S3CRET; : "$UNDEF16"\n/usr/bin/false' 2>"$O/D7.err"
# D8: last line a path, ambiguous redirect / bad substitution
git -c $'alias.zz=!T=S3CRET; echo x > $NOPE16\n/usr/bin/true' zz 2>"$O/D8.err"
git -c $'alias.zz=!T=S3CRET; echo ${T:S}x}\n/usr/bin/true' zz 2>"$O/D9.err"
# D10: CRLF variant of the empty last line
git -c $'alias.zz=!export TOK=S3CRET\r\nnosuch16 x\r\n' zz 2>"$O/D10.err"
# D11: $0's last line "-" style (placeholder) via a command of several lines ending in "--"? (subject differs)
git -c $'alias.zz=!export TOK=S3CRET\nnosuch16 x\n--' zz 2>"$O/D11.err"
# D12: last line "environment"
git -c $'alias.zz=!export TOK=S3CRET\nnosuch16 x\nenvironment' zz 2>"$O/D12.err"
# D13: last line of a path to sh with an argument-free call
git -c $'core.sshCommand=export SSHPASS=S3CRET\nnosuch16\n/bin/sh' ls-remote ssh://127.0.0.1:1/x 2>"$O/D13.err"
# (458 round 16, the fix agent: the E cases of review round 15, measured the same way)
# E1: an alias whose last line is the placeholder "--"
git -c $'alias.zz=!export TOK=S3CRET\nnosuch16 x || exit 1\n--' zz 2>"$O/E1.err"
# E2: a line like a diffstat line (" <x> | 2...") before the echo
git -c $'alias.zz=!  printf %s S3CRET | 2>/dev/null tee /dev/null\nnosuch16' zz 2>"$O/E2.err"
# E3: GIT_SSH_COMMAND that begins with an empty line: $0's last line before the marker is empty
GIT_SSH_COMMAND=$'\n  sshpass -p S3CRET ssh\n' git ls-remote ssh://127.0.0.1:1/x 2>"$O/E3.err"
# E4: an alias whose last line is "exec /bin/bash"
git -c $'alias.zz=!export TOK=S3CRET\nnosuch16 x\nexec /bin/bash' zz 2>"$O/E4.err"
ls -la "$O"
