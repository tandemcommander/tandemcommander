#!/bin/bash
# 458 review round 11: what Git 2.51.1 (and the shell it runs commands with) prints on stderr when a configured
# command fails - every form that may echo the command text. Private Git environment (no system / global
# configuration of the user), servers only on 127.0.0.1 (a closed port), never the user's helpers.
# usage: measure.sh <work folder>
W="$1"
mkdir -p "$W/home"
export GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL="$W/gitconfig" HOME="$W/home" USERPROFILE="$(cygpath -w "$W/home")"
export GIT_TERMINAL_PROMPT=0 GCM_INTERACTIVE=never
unset GIT_SSH GIT_SSH_COMMAND GIT_ASKPASS SSH_ASKPASS SSH_ASKPASS_REQUIRE GIT_EDITOR GIT_PAGER EDITOR VISUAL
printf '[user]\n\tname = r11user\n\temail = r11@example.invalid\n[init]\n\tdefaultBranch = main\n' > "$GIT_CONFIG_GLOBAL"
show() { # <name> then the command; prints its stderr lines
    local n="$1"; shift
    echo "=== $n"
    "$@" 2>&1 >/dev/null </dev/null | sed 's/^/E| /'
}
cred() { printf 'protocol=https\nhost=127.0.0.1\n\n' | git -c credential.helper= -c "credential.helper=$1" credential fill 2>&1 >/dev/null | sed 's/^/E| /'; }
for h in '!f() { echo username=bob; echo password=SEK01; ; f' \
         '!f() { curl -u bob:SEK02 https://x; }; f; )' \
         '!nonexistent-tool --password SEK03' \
         'nonexistent-helper --password SEK04' \
         '!f() { echo quit=1; }; f --token SEK05' \
         '!f() { echo username=bob
echo password=SEK06; ; }; f' \
         '!echo "unterminated SEK07' \
         '!f() { cat /nonexistent/SEK08; }; f' \
         '!f() { exit 3; }; f SEK09' \
         '!/nonexistent/dir/tool --pw SEK10' \
         '!f() { echo username=bob; echo password=SEK11; }; f > /nonexistent/x' \
         '!f() { ${SEK12; }; f'; do
    echo "=== credential.helper=$h"
    cred "$h"
done
for s in 'sshpass -p SEK21 ssh (' 'nonexistent-ssh -pw SEK22' '/nonexistent/plink -pw SEK23' 'nonexistentssh' \
         'ssh -o ProxyCommand="echo SEK24 (" ' 'plink -pw SEK25 -batch' 'f() { echo SEK26
; }; f'; do
    show "core.sshCommand=$s" git -c ssh.variant=ssh -c "core.sshCommand=$s" ls-remote ssh://127.0.0.1:1/x
done
show "GIT_SSH_COMMAND" env GIT_SSH_COMMAND='sshpass -p SEK27 ssh (' git -c ssh.variant=ssh ls-remote ssh://127.0.0.1:1/x
show "core.gitProxy" git -c "core.gitProxy=nonexistent-proxy --pw SEK28" ls-remote git://127.0.0.1:1/x
# filters, textconv, merge driver, gpg, editor, pager, askpass, submodule update, hook, fsmonitor, trailer
R="$W/repo"; rm -rf "$R"; git init -q "$R"; cd "$R"
echo '*.t filter=sek diff=sek merge=sek' > .gitattributes; echo a > a.t; git add .gitattributes; git commit -q -m init
show "filter.clean" git -c 'filter.sek.clean=nonexistent-clean --pw SEK31' add a.t
show "filter.clean-syntax" git -c 'filter.sek.clean=sed -e s/SEK32/x/ (' add a.t
show "filter.clean-required" git -c 'filter.sek.clean=nonexistent-clean --pw SEK33' -c filter.sek.required=true add a.t
show "filter.process" git -c 'filter.sek.process=nonexistent-proc --pw SEK34' add a.t
show "filter.process-required" git -c 'filter.sek.process=nonexistent-proc --pw SEK35' -c filter.sek.required=true add a.t
git add a.t; git commit -q -m a; echo b > a.t
show "filter.smudge" git -c 'filter.sek.smudge=nonexistent-smudge --pw SEK36' checkout -- a.t
echo c > a.t
show "textconv" git -c 'diff.sek.textconv=nonexistent-tc --pw SEK37' diff
show "textconv-syntax" git -c 'diff.sek.textconv=cat SEK38 (' diff
show "diff.command" git -c 'diff.sek.command=nonexistent-dc --pw SEK39' diff
show "diff.external" git -c 'diff.external=nonexistent-de --pw SEK40' diff --ext-diff
git checkout -q -- a.t
show "gpg.program" git -c 'gpg.program=nonexistent-gpg --passphrase SEK41' commit -q --allow-empty -S -m s
show "gpg.program-noargs" git -c 'gpg.program=nonexistentgpg' commit -q --allow-empty -S -m s
show "gpg.ssh.program" git -c gpg.format=ssh -c user.signingKey=x -c 'gpg.ssh.program=nonexistent-sk --pw SEK42' commit -q --allow-empty -S -m s
show "gpg.ssh.defaultKeyCommand" git -c gpg.format=ssh -c 'gpg.ssh.defaultKeyCommand=nonexistent-kc --pw SEK43' commit -q --allow-empty -S -m s
show "core.editor" git -c 'core.editor=nonexistent-ed --pw SEK44' commit --allow-empty
show "core.editor-syntax" git -c 'core.editor=ed SEK45 (' commit --allow-empty
show "core.pager" git -c 'core.pager=nonexistent-pg --pw SEK46' -p log -1
show "core.askPass" git -c 'core.askPass=nonexistent-ap --pw SEK47' -c credential.helper= ls-remote http://127.0.0.1:1/x
show "core.fsmonitor" git -c 'core.fsmonitor=nonexistent-fsm --pw SEK48' status
show "trailer.cmd" git -c 'trailer.sek.cmd=nonexistent-tr --pw SEK49' interpret-trailers --trailer sek=x </dev/null
show "hook.command" git -c 'hook.h.command=nonexistent-hk --pw SEK50' -c hook.h.event=pre-commit commit -q --allow-empty -m h
show "hook.command-run" git -c 'hook.h.command=nonexistent-hk --pw SEK51' -c hook.h.event=pre-commit hook run pre-commit
# a merge driver
git checkout -q -b side; echo s > a.t; git commit -q -am s; git checkout -q main; echo m > a.t; git commit -q -am m
show "merge.driver" git -c 'merge.sek.driver=nonexistent-md --pw SEK52 %O %A %B' merge side -m x
git merge --abort 2>/dev/null; git reset -q --hard
# a submodule whose update is a command
S="$W/sub"; rm -rf "$S"; git init -q "$S"; git -C "$S" commit -q --allow-empty -m s
git -c protocol.file.allow=always submodule add -q "$S" lib 2>/dev/null; git commit -q -m sub
show "submodule.update" git -c protocol.file.allow=always -c 'submodule.lib.update=!nonexistent-su --pw SEK53' submodule update --init
show "submodule.update-syntax" git -c protocol.file.allow=always -c 'submodule.lib.update=!echo SEK54 (' submodule update --init
show "submodule.foreach" git submodule foreach 'nonexistent-fe --pw SEK55'
show "remote.uploadpack" git -c 'remote.origin.uploadpack=nonexistent-up --pw SEK56' ls-remote "$S"
show "ls-remote --upload-pack" git ls-remote --upload-pack='nonexistent-up --pw SEK57' "$S"
show "alias" git -c 'alias.zz=!nonexistent-al --pw SEK58' zz
show "alias-syntax" git -c 'alias.zz=!echo SEK59 (' zz
show "rebase-exec" git rebase -x 'nonexistent-rx --pw SEK60' HEAD~1
git rebase --abort 2>/dev/null
# controls
show "control-repo-not-found" git ls-remote "$W/nonexistent-repo"
show "control-resolve" git ls-remote https://nonexistent.invalid/x
show "control-connect" git -c credential.helper= ls-remote http://127.0.0.1:1/x
show "control-ssh-publickey" git -c ssh.variant=ssh -c 'core.sshCommand=echo Permission denied \(publickey\). >&2; exit 255; :' ls-remote ssh://127.0.0.1:1/x
