#!/bin/bash
# reviewer round 12: ordinary failures the user needs, measured with Git 2.51.1 (private configuration)
W="$1"
rm -rf "$W"; mkdir -p "$W/home"
export HOME="$W/home" GIT_CONFIG_GLOBAL="$W/home/gc" GIT_CONFIG_NOSYSTEM=1
: > "$GIT_CONFIG_GLOBAL"
git config --global user.name t; git config --global user.email t@t
# O1 a hook under a folder with parentheses (core.hooksPath of a tool in "Program Files (x86)")
H="$W/Program Files (x86)/Tool/hooks"; mkdir -p "$H"
printf '#!/bin/sh\necho "src/a.c:3: error: missing semicolon" >&2\nnosuchlint_q --all\n' > "$H/pre-commit"
chmod +x "$H/pre-commit"
cd "$W" && git init -q r && cd r && echo a > a.c && git add a.c
git -c core.hooksPath="$H" commit -qm m 2> "$W/O1.err"; echo "=== O1 exit $?"; cat "$W/O1.err"
# O2 the same hook under a folder with a space only (control: readable since round 12)
H2="$W/my tools/hooks"; mkdir -p "$H2"; cp "$H/pre-commit" "$H2/"
git -c core.hooksPath="$H2" commit -qm m 2> "$W/O2.err"; echo "=== O2 exit $?"; cat "$W/O2.err"
# O3 LFS filter configured but git-lfs missing
echo "*.bin filter=lfs" > .gitattributes; echo x > b.bin
git -c filter.lfs.process="git-lfs filter-process" -c filter.lfs.required=true add b.bin 2> "$W/O3.err"; echo "=== O3 exit $?"; cat "$W/O3.err"
rm -f .gitattributes b.bin
# O4 push rejected by a server hook (local bare repository)
git init -q --bare "$W/srv.git"
printf '#!/bin/sh\necho "policy: commit message must reference a ticket" >&2\nexit 1\n' > "$W/srv.git/hooks/pre-receive"; chmod +x "$W/srv.git/hooks/pre-receive"
git -c core.hooksPath=/nonexistent commit -qm m2 2>/dev/null
git push "$W/srv.git" HEAD:main 2> "$W/O4.err"; echo "=== O4 exit $?"; cat "$W/O4.err"
# O5 ssh to a closed local port
git -c core.sshCommand="ssh -o BatchMode=yes -p 1" ls-remote ssh://git@127.0.0.1/x.git 2> "$W/O5.err"; echo "=== O5 exit $?"; cat "$W/O5.err"
# O6 merge conflict output (stderr part)
git checkout -qb b2; echo b > a.c; git -c core.hooksPath=/nonexistent commit -qam b 2>/dev/null; git checkout -q -; echo c > a.c; git -c core.hooksPath=/nonexistent commit -qam c 2>/dev/null
git merge b2 > "$W/O6.err" 2>&1; echo "=== O6 exit $?"; cat "$W/O6.err"
