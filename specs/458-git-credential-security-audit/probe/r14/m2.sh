#!/bin/bash
# reviewer round 13: a program's own output before an echo of the same command (not in the matrix). Usage: m2.sh <work>
W=$(cygpath -m "$1")
rm -rf "$W"
mkdir -p "$W/home/bin" "$W/out"
export HOME="$W/home" GIT_CONFIG_GLOBAL="$W/home/gc" GIT_CONFIG_NOSYSTEM=1 XDG_CONFIG_HOME="$W/home/.config"
export GIT_TERMINAL_PROMPT=0 GCM_INTERACTIVE=never MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*'
unset GIT_ASKPASS SSH_ASKPASS GIT_SSH GIT_SSH_COMMAND GIT_EDITOR GIT_PAGER
export PATH="$(cygpath -u "$W")/home/bin:$PATH"
printf '#!/bin/sh\necho "vault13: the vault is locked, run vault13 unlock" >&2\nexit 3\n' >"$W/home/bin/vault13"
chmod +x "$W/home/bin/vault13"
: >"$GIT_CONFIG_GLOBAL"
git config --global user.name t
git config --global user.email t@t
git config --global credential.helper ""
git init -q "$W/r"
cd "$W/r" || exit 1
O="$W/out"
cin() { printf 'protocol=https\nhost=127.0.0.1\n\n'; }
# P1: one line - the program's diagnostic, then a later command of the same line fails
cin | git -c 'credential.helper=!f() { vault13 get || nosuch13 --token=S3CRET; }; f' credential fill >/dev/null 2>"$O/P1.err"
# P2: several lines - the program runs on line 1, a syntax error on the last line
cin | git -c $'credential.helper=!vault13 get\nexport T=S3CRET; f )' credential fill >/dev/null 2>"$O/P2.err"
# P3: several lines - the program's diagnostic, then line 2 fails (no secret on the failed line)
cin | git -c $'credential.helper=!vault13 get --token=S3CRET\nnosuch13 --x' credential fill >/dev/null 2>"$O/P3.err"
for f in "$O"/*.err; do echo "=== $(basename "$f")"; cat -A "$f" | head -12; done
