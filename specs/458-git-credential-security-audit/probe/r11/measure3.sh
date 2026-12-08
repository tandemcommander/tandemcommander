#!/bin/bash
# 458 review round 11, part 3: a script file's own error (a hook, a credential helper that is a script file:
# bash's $0 is the file's path) and ordinary Git output that must stay readable (controls: progress, a
# rejected push, a conflict, local changes, a pathspec, not a repository, a refused merge). Same private
# environment as measure.sh.
# usage: measure3.sh <work folder>
W="$1"
mkdir -p "$W/home"
export GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL="$W/gitconfig" HOME="$W/home" USERPROFILE="$(cygpath -w "$W/home")"
export GIT_TERMINAL_PROMPT=0 GCM_INTERACTIVE=never
unset GIT_SSH GIT_SSH_COMMAND GIT_ASKPASS SSH_ASKPASS SSH_ASKPASS_REQUIRE GIT_EDITOR GIT_PAGER EDITOR VISUAL
printf '[user]\n\tname = r11user\n\temail = r11@example.invalid\n[init]\n\tdefaultBranch = main\n[protocol "file"]\n\tallow = always\n' > "$GIT_CONFIG_GLOBAL"
show() {
    local n="$1"; shift
    echo "=== $n"
    "$@" 2>&1 >/dev/null </dev/null | sed 's/^/E| /'
}
R="$W/repo3"; B="$W/bare3.git"; C="$W/clone3"; rm -rf "$R" "$B" "$C"
git init -q "$R"; cd "$R"; echo a > a.txt; git add a.txt; git commit -q -m a
printf '#!/bin/sh\nnonexistent-lint --fix\nexit 1\n' > .git/hooks/pre-commit
show "control-script-hook-pre-commit" git commit -q --allow-empty -m h
rm .git/hooks/pre-commit
printf '#!/bin/sh\nnonexistent-cred-tool get\n' > "$W/cred-script.sh"
show "control-script-credential-helper" sh -c "printf 'protocol=https\nhost=127.0.0.1\n\n' | git -c credential.helper= -c 'credential.helper=$W/cred-script.sh' credential fill"
git clone -q --bare "$R" "$B"
show "control-clone-progress" git clone --progress "$B" "$C"
git -C "$C" commit -q --allow-empty -m c; git commit -q --allow-empty -m r; git push -q "$B" main
show "control-push-rejected" git -C "$C" push "$B" main
git checkout -q -b side; echo s > a.txt; git commit -q -am s; git checkout -q main; echo m > a.txt; git commit -q -am m
show "control-merge-conflict" sh -c "git merge side -m x 1>&2"
git merge --abort; echo local > a.txt
show "control-local-changes" git checkout side
git checkout -q -- a.txt
show "control-pathspec" git add nonexistent-file
mkdir -p "$W/plain"; show "control-not-a-repo" env GIT_CEILING_DIRECTORIES="$(cygpath -w "$W")" git -C "$W/plain" status
show "control-unrelated" git pull --no-rebase "$W/sub2" HEAD
show "control-lf-crlf" sh -c "printf 'x\n' > l.txt; git -c core.autocrlf=true add l.txt"
