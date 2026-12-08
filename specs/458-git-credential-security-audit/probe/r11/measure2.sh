#!/bin/bash
# 458 review round 11, part 2: submodule update with a "!command", bisect run, remote.<name>.uploadpack,
# a multi-line command whose error is reported on an earlier line, a credential helper with "quit" over
# several lines. Same private environment as measure.sh.
# usage: measure2.sh <work folder>
W="$1"
mkdir -p "$W/home"
export GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL="$W/gitconfig" HOME="$W/home" USERPROFILE="$(cygpath -w "$W/home")"
export GIT_TERMINAL_PROMPT=0 GCM_INTERACTIVE=never
unset GIT_SSH GIT_SSH_COMMAND GIT_ASKPASS SSH_ASKPASS SSH_ASKPASS_REQUIRE GIT_EDITOR GIT_PAGER EDITOR VISUAL
printf '[user]\n\tname = r11user\n\temail = r11@example.invalid\n[init]\n\tdefaultBranch = main\n[protocol "file"]\n\tallow = always\n' > "$GIT_CONFIG_GLOBAL"
show() { # <name> then the command; prints its stderr (E|) and stdout (O|) lines
    local n="$1"; shift
    echo "=== $n"
    { "$@" 2>&1 1>&3 3>&- | sed 's/^/E| /'; } 3>&1 1>&2 </dev/null | sed 's/^/O| /'
}
S="$W/sub2"; P="$W/super2"; rm -rf "$S" "$P"
git init -q "$S"; git -C "$S" commit -q --allow-empty -m s1
git init -q "$P"; cd "$P"; git submodule add -q "$S" lib; git commit -q -m sub
git -C "$S" commit -q --allow-empty -m s2; git -C lib fetch -q; git -C lib checkout -q origin/HEAD 2>/dev/null || git -C lib checkout -q FETCH_HEAD
git commit -q -am bump
git -C lib checkout -q HEAD~1
show "submodule.update" git -c 'submodule.lib.update=!nonexistent-su --pw SEK53' submodule update
git -C lib checkout -q HEAD~1 2>/dev/null
show "submodule.update-exit" git -c 'submodule.lib.update=!f() { exit 3; }; f SEK54' submodule update
show "remote.uploadpack" env -u X git -c "remote.o.url=$S" -c 'remote.o.uploadpack=nonexistent-up --pw SEK56' ls-remote o
for i in 1 2 3; do git commit -q --allow-empty -m "c$i"; done
git bisect start -q HEAD HEAD~3 >/dev/null 2>&1 || git bisect start HEAD HEAD~3 >/dev/null 2>&1
show "bisect-run" git bisect run sh -c 'echo SEK61 >/dev/null; exit 200'
git bisect reset -q >/dev/null 2>&1
show "credential-quit-multiline" sh -c "printf 'protocol=https\nhost=127.0.0.1\n\n' | git -c 'credential.helper=!f() {
echo quit=1; }; f --token SEK62' credential fill"
show "alias-3lines-error-line2" git -c 'alias.zz=!f() { echo SEK63
nonexistent-al --pw x
}; f' zz
show "filter-multiline" sh -c "echo x > m.t; git -c 'filter.ml.clean=f() { echo SEK64
nonexistent-cl; }; f' -c 'filter.ml.required=false' -c core.attributesFile=/dev/null add m.t 2>&1; echo '*.t filter=ml' > .gitattributes; git -c 'filter.ml.clean=f() { echo SEK64
nonexistent-cl; }; f' add m.t"
