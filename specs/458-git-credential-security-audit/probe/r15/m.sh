#!/bin/bash
# reviewer round 15: real Git 2.51.1 stderr of cases outside the matrix. Usage: m.sh <work>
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
git add . && git commit -qm base
O="$W/out"
fill() { printf 'protocol=https\nhost=127.0.0.1\n\n' | git "$@" credential fill >/dev/null; }
# A1: a default-valued variable fails on line 2, the last line names the program literally (|| exit: never reached)
fill -c $'credential.helper=!export VAULT_TOKEN=S3CRET\n"${VAULT:-vault15}" login || exit 1\nvault15 read -field=password secret/git' 2>"$O/A1.err"
# A2: "command <prog>" on line 2, the last line names it
fill -c $'credential.helper=!export VAULT_TOKEN=S3CRET\ncommand vault15 login || exit 1\nvault15 read x' 2>"$O/A2.err"
# A3: the last line is reached and fails too (the pair should repair the text sinks)
fill -c $'credential.helper=!export VAULT_TOKEN=S3CRET\n"${VAULT:-vault15}" login\nvault15 read x' 2>"$O/A3.err"
# A4: alias with a variable program on line 2
git -c $'alias.zz=!export TOK=S3CRET\nP=vault15; $P login || exit 1\nvault15 read' zz 2>"$O/A4.err"
# B1: two helpers whose commands share their last lines; the later one is shorter (pair undo)
fill -c $'credential.helper=!export T=S3CRET\nexport U=x\nf15' -c $'credential.helper=!export U=x\nf15' 2>"$O/B1.err"
# B2: same helper twice in a row (get through two urls) - should hide both
fill -c $'credential.helper=!export T=S3CRET\nf15' -c $'credential.helper=!export T=S3CRET\nf15' 2>"$O/B2.err"
# B3: the shorter command first, then the longer (same tail)
fill -c $'credential.helper=!export U=x\nf15' -c $'credential.helper=!export T=S3CRET\nexport U=x\nf15' 2>"$O/B3.err"
# C1: bash's line number of a multi-line simple command (continued) - continuation with a quote over lines
git -c $'alias.zz=!export TOK=S3CRET\nnosuch15 --data "\nline\n" --x' zz 2>"$O/C1.err"
# C2: a while loop body
git -c $'alias.zz=!export TOK=S3CRET\nfor i in 1; do\n  nosuch15 $i\ndone' zz 2>"$O/C2.err"
# C3: a case statement
git -c $'alias.zz=!export TOK=S3CRET\ncase x in\n x) nosuch15 ;;\nesac' zz 2>"$O/C3.err"
# C4: subshell over lines
git -c $'alias.zz=!export TOK=S3CRET\n(\n nosuch15\n)' zz 2>"$O/C4.err"
# C5: a here-doc then the failure on the next line
git -c $'alias.zz=!cat >/dev/null <<EOF\nS3CRET\nEOF\nnosuch15 x' zz 2>"$O/C5.err"
# C6: a here-doc fed to the failing program, word in it
git -c $'alias.zz=!export T=S3CRET\nnosuch15 <<EOF\nnosuch15\nEOF' zz 2>"$O/C6.err"
# C7: failure within a $( ) over lines
git -c $'alias.zz=!export T=S3CRET\nx=$(\nnosuch15\n)' zz 2>"$O/C7.err"
# C8: tab-indented continuation
git -c $'alias.zz=!export T=S3CRET &&\n\tnosuch15 --x' zz 2>"$O/C8.err"
# C9: CRLF everywhere, last line fails
git -c $'alias.zz=!export T=S3CRET\r\nnosuch15 x\r' zz 2>"$O/C9.err"
# C10: alias calling another alias (shell alias -> git alias -> failing)
git -c $'alias.inner=!export T=S3CRET\nnosuch15' -c 'alias.outer=!git inner' outer 2>"$O/C10.err"
# C11: alias with sh -c and the secret
git -c $'alias.zz=!sh -c \'export T=S3CRET\nnosuch15\' x' zz 2>"$O/C11.err"
# C12: eval
git -c $'alias.zz=!export T=S3CRET\neval "nosuch15 --x"' zz 2>"$O/C12.err"
# C13: signal (kill self) and exit code with own output
git -c $'alias.zz=!export T=S3CRET\necho "own output" >&2\nkill -9 $$' zz 2>"$O/C13.err"
# C14: GIT_SSH_COMMAND multi-line from the environment
GIT_SSH_COMMAND=$'export T=S3CRET\nnosuch15 -i ~/.ssh/id -o "ProxyCommand=x"' git -c ssh.variant=ssh ls-remote ssh://git@127.0.0.1:9/x.git >/dev/null 2>"$O/C14.err"
# C15: store --file with a secret path? (no shell) plus a failing directory
fill -c 'credential.helper=store --file=C:/nosuch15/dir/S3CRET.txt' 2>"$O/C15.err"
# C16: a function defined over lines, failure inside, called on the last line
git -c $'alias.zz=!f() {\n  export T=S3CRET\n  nosuch15\n}\nf' zz 2>"$O/C16.err"
# C17: the failure is on line 1 indirectly and the literal is on line 3 after exit
git -c $'alias.zz=!"${P:-nosuch15}" S3CRET || exit 2\necho ok\nnosuch15' zz 2>"$O/C17.err"
for f in "$O"/*.err; do echo "=== $(basename "$f")"; cat -A "$f" | sed "s#$(cygpath -m "$W")#<W>#g" | head -14; done
