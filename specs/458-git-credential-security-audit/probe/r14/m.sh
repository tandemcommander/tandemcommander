#!/bin/bash
# reviewer round 13: real Git 2.51.1 stderr of cases outside the matrix. Usage: m.sh <work>
W=$(cygpath -m "$1")
rm -rf "$W"
mkdir -p "$W/home/bin" "$W/out"
export HOME="$W/home" GIT_CONFIG_GLOBAL="$W/home/gc" GIT_CONFIG_NOSYSTEM=1 XDG_CONFIG_HOME="$W/home/.config"
export GIT_TERMINAL_PROMPT=0 GCM_INTERACTIVE=never MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*'
unset GIT_ASKPASS SSH_ASKPASS GIT_SSH GIT_SSH_COMMAND GIT_EDITOR GIT_PAGER
: >"$GIT_CONFIG_GLOBAL"
git config --global user.name t
git config --global user.email t@t
git config --global credential.helper ""
git init -q "$W/r"
cd "$W/r" || exit 1
echo base >a.dat
printf '*.dat diff=x\n' >.gitattributes
git add . && git commit -qm base
echo changed >a.dat
O="$W/out"
# L1: "Executing: " on an earlier line of an alias
git -c $'alias.zz=!export TOK=S3CRET\necho Executing: deploy >&2\nnosuch13 --x' zz 2>"$O/L1.err"
# L1b: the same in a credential helper
printf 'protocol=https\nhost=127.0.0.1\n\n' | git -c $'credential.helper=!export TOK=S3CRET\necho Executing: deploy >/dev/null\nnosuch13 --x' credential fill >/dev/null 2>"$O/L1b.err"
# L2: a quoted phrase on line 2 (textconv)
git -c $'diff.x.textconv=export TOK=S3CRET\necho \'textconv command \' >/dev/null\nnosuch13 --x' diff -- a.dat >/dev/null 2>"$O/L2.err"
# L3: CRLF in the command
git -c $'alias.zz=!export TOK=S3CRET\r\nnosuch13' zz 2>"$O/L3.err"
# L4: a function from a sourced file
printf 'x=1\n\n\n\n\nf() {\n  nosuch13 --y\n}\n' >"$W/home/lib.sh"
git -c "alias.zz=!. ~/lib.sh; f --token=S3CRET" zz 2>"$O/L4.err"
# L5: askpass with an argument (no shell)
printf 'protocol=https\nhost=127.0.0.1\n\n' | GIT_ASKPASS="C:/nosuch13/askpass --token=S3CRET" git credential fill >/dev/null 2>"$O/L5.err"
# L6: core.askPass with an argument
printf 'protocol=https\nhost=127.0.0.1\n\n' | git -c "core.askPass=C:/nosuch13/askpass --token=S3CRET" credential fill >/dev/null 2>"$O/L6.err"
# L7: a helper without "!" (an absolute path, positional secret)
printf 'protocol=https\nhost=127.0.0.1\n\n' | git -c "credential.helper=C:/nosuch13/helper.exe S3CRET" credential fill >/dev/null 2>"$O/L7.err"
# L8: UTF-8 secret, path-like rooted command
printf 'protocol=https\nhost=127.0.0.1\n\n' | git -c "credential.helper=!C:/nosuch13/helper.exe P\xc3\xa1sS3CRET\xc5\xa1" credential fill >/dev/null 2>"$O/L8.err"
# L9: direct exec (no shell metacharacter): a one-word program
git -c "alias.zz=!nosuch13S3CRET" zz 2>"$O/L9.err"
git -c "core.sshCommand=nosuch13S3CRET" -c ssh.variant=ssh ls-remote ssh://git@127.0.0.1:9/x.git >/dev/null 2>"$O/L9b.err"
# L10: a here-doc in the command
git -c $'alias.zz=!cat <<EOF >/dev/null\nS3CRET\nEOF\nnosuch13 --x' zz 2>"$O/L10.err"
# L11: secret in a line that looks like bash's marker
git -c $'alias.zz=!export TOK=S3CRET\n: a: line 1: b\nnosuch13 --x' zz 2>"$O/L11.err"
# O: a hook's lint output then "bash -c ... --" ($0 = --)
mkdir -p "$W/hooks"
printf '#!/bin/sh\necho "src/a.c:3: lint warning" >&2\necho "1 problem" >&2\nbash -c '"'"'shellcheck13 "$@"'"'"' -- a.sh\n' >"$W/hooks/pre-commit"
chmod +x "$W/hooks/pre-commit"
echo x >>a.dat
git -c core.hooksPath="$W/hooks" commit -qam m 2>"$O/O1.err"
printf '#!/bin/sh\necho "src/a.c:3: lint warning" >&2\necho "1 problem" >&2\nfind . -maxdepth 1 -name a.dat -exec sh -c '"'"'shellcheck13 "$0"'"'"' {} \\;\n' >"$W/hooks/pre-commit"
git -c core.hooksPath="$W/hooks" commit -qam m 2>"$O/O2.err"
printf '#!/bin/sh\necho "src/a.c:3: lint warning" >&2\necho "1 problem" >&2\nxargs -0 sh -c '"'"'shellcheck13 "$@"'"'"' _ </dev/null\n' >"$W/hooks/pre-commit"
git -c core.hooksPath="$W/hooks" commit -qam m 2>"$O/O3.err"
for f in "$O"/*.err; do echo "=== $(basename "$f")"; cat -A "$f" | sed "s#$(cygpath -m "$W")#<W>#g" | head -12; done
