#!/bin/bash
# 458 G5: the Sign In dialog's Git calls through the Debug plug-in's test seam (si.exe ->
# GcTest458SignIn: the dialog's own functions, no window) in a private Git environment
# (GIT_CONFIG_NOSYSTEM, HOME / GIT_CONFIG_GLOBAL in the work folder); servers: none (127.0.0.1 only).
# usage: fixture.sh <folder with gitclient.spl> <work folder> [cases...]
#   cases: d (R4-1 path-scoped helper), a (R4-3 included / URL-scoped helpers), a2 (R4-8 a failed
#          change keeps the helpers), c (R4-7 HOME unset), wt (R4-7 linked worktree), remotes (R4-9 /
#          R6-7), inline (R6-6), limit (R7-1 a hung helper read); review round 1: wb (V1-1 approve /
#          fill through the wait box: freed copies of the secret), case (N4 a host with capitals)
# needs si.exe and mark.exe (evidence/R4/mark.cpp) in <work folder>/../bin
PLUG=$(cygpath -w "$1"); W="$2"; shift 2
CASES="${*:-d a a2 c wt remotes inline limit}"
mkdir -p "$W"
BIN="$W/../bin"
SI="$BIN/si.exe"
GITEXE='C:\Program Files\Git\cmd\git.exe'
LANGM="$(cygpath -w "${LANGM:-/d/Projects/tandemcommander/build/tandemcommander/Debug_x64/plugins/gitclient/lang/english.slg}")"
MARK="$(cygpath -m "$BIN/mark.exe")"
export GIT_CONFIG_NOSYSTEM=1 GIT_TERMINAL_PROMPT=0
unset GIT_ASKPASS SSH_ASKPASS GIT_CONFIG_GLOBAL XDG_CONFIG_HOME
export MARKSTDIN=1

si() { # <repo> <op> [arg]
    "$SI" "$PLUG\\gitclient.spl" "$GITEXE" "$LANGM" "$(cygpath -w "$1")" "$2" "$3"
}
fresh() { # <name>: a new HOME and repository
    rm -rf "$W/$1"; mkdir -p "$W/$1/home"
    export HOME="$W/$1/home" USERPROFILE="$(cygpath -w "$W/$1/home")" MARKLOG="$(cygpath -w "$W/$1/marker.log")"
    git init -q "$W/$1/repo"
}
marks() { test -f "$MARKLOG" && grep -c RAN "$MARKLOG" || echo 0; }

for c in $CASES; do
    case $c in
    d)
        fresh d
        printf '[credential "https://example.com/org"]\n\thelper = "!%s PATH-ORG"\n' "$MARK" > "$HOME/.gitconfig"
        echo "== d (R4-1): a helper scoped to https://example.com/org, credential.useHttpPath off"
        for op in fill approve reject; do
            rm -f "$MARKLOG"
            si "$W/d/repo" $op "https://example.com/org/repo.git" | grep "request:\|exit=\|fill:"
            echo "RESULT d-$op: helper-ran=$(marks)"
        done ;;
    a)
        fresh a
        printf '[credential]\n\thelper = "!%s STORE-VIA-INCLUDE"\n' "$MARK" > "$HOME/creds.inc"
        printf '[include]\n\tpath = creds.inc\n[credential]\n\thelper = "!%s STORE-GENERIC"\n[credential "https://github.com"]\n\thelper = "!%s STORE-URL-SCOPED"\n' "$MARK" "$MARK" > "$HOME/.gitconfig"
        echo "== a (R4-3): Use Git Credential Manager with an included and a URL-scoped helper"
        si "$W/a/repo" gcm global,apply
        # (Git's reading order of the helpers for github.com afterwards - listed, never run: running
        # "credential fill" would start the real Git Credential Manager against the user's store)
        order=$(git -C "$W/a/repo" config --includes --get-regexp '^credential\..*helper$' | sed 's/^[^ ]* //;s/.*mark.exe //')
        echo "  Git's order of the helpers afterwards:"; echo "$order" | sed 's/^/     /'
        before_gcm=$(echo "$order" | sed '/^manager$/,$d' | grep -c STORE-)
        echo "  ~/.gitconfig now:"; sed 's/^/     /' "$HOME/.gitconfig"
        echo "RESULT a: asked-before-gcm=$before_gcm named-in-confirmation=$(si "$W/a/repo" gcm global | grep "^earlier" | grep -c "STORE-\|a command written")" ;;
    a2)
        fresh a2
        printf '[credential]\n\thelper = "!%s HOME-HELPER"\n' "$MARK" > "$HOME/.gitconfig"
        echo "== a2 (R4-8): Git refuses the write to the file it writes (Debug fault GC458_FAILWRITE)"
        GC458_FAILWRITE=1 si "$W/a2/repo" gcm global,apply | grep "apply:\|^file:"
        echo "RESULT a2: helper-kept=$(grep -c HOME-HELPER "$HOME/.gitconfig")" ;;
    c)
        fresh c
        HD="$(cygpath -w "$W/c/homedrive")"; mkdir -p "$W/c/homedrive" "$W/c/profile"
        echo "== c (R4-7): HOME not set, HOMEDRIVE+HOMEPATH=$HD, USERPROFILE=$(cygpath -w "$W/c/profile")"
        named=$(env -u HOME HOMEDRIVE="${HD:0:2}" HOMEPATH="${HD:2}" USERPROFILE="$(cygpath -w "$W/c/profile")" \
            "$SI" "$PLUG\\gitclient.spl" "$GITEXE" "$LANGM" "$(cygpath -w "$W/c/repo")" gcm global,apply | sed -n 's/^file: //p')
        echo "  the confirmation names: $named"
        wrote=$(cd "$W/c" && find homedrive profile -name .gitconfig)
        echo "  Git wrote: $wrote"
        reads=$(env -u HOME HOMEDRIVE="${HD:0:2}" HOMEPATH="${HD:2}" USERPROFILE="$(cygpath -w "$W/c/profile")" git -C "$W/c/repo" config --global --get credential.helper)
        echo "  git config --global --get credential.helper: $reads"
        echo "RESULT c: git-reads=$reads names-the-file-git-wrote=$(case "$named" in *homedrive*) test "${wrote#homedrive}" != "$wrote" && echo yes || echo no;; *profile*) test "${wrote#profile}" != "$wrote" && echo yes || echo no;; *) echo no;; esac)" ;;
    wt)
        fresh wt
        (cd "$W/wt/repo" && git -c user.name=g5 -c user.email=g5@example.invalid commit -q --allow-empty -m one && git worktree add -q "$W/wt/linked" 2>/dev/null)
        echo "== wt (R4-7): this repository only, from a linked worktree"
        named=$(si "$W/wt/linked" gcm local,apply | sed -n 's/^file: //p')
        echo "  the confirmation names: $named"
        echo "  manager in: $(cd "$W/wt" && grep -l "helper = manager" repo/.git/config repo/.git/worktrees/linked/config 2>/dev/null)"
        echo "RESULT wt: names-common-config=$(case "$named" in *worktrees*) echo no;; *) echo yes;; esac)" ;;
    remotes)
        fresh remotes
        git -C "$W/remotes/repo" config url.https://real.example/.insteadOf short:
        git -C "$W/remotes/repo" remote add origin short:org/repo.git
        git -C "$W/remotes/repo" config remote.origin.pushurl https://push.example/org/repo.git
        git -C "$W/remotes/repo" remote add tok https://ghp_g5TOKENg5@github.com/org/x.git
        echo "== remotes (R4-9 / R6-7)"
        out=$(si "$W/remotes/repo" remotes); echo "$out" | grep "item:"
        echo "RESULT remotes: rewritten=$(echo "$out" | grep -c "item: origin .*https://real.example/org/repo.git") push=$(echo "$out" | grep -c "https://push.example") token-shown=$(echo "$out" | grep "item:" | grep -c g5TOKEN)" ;;
    inline)
        fresh inline
        git -C "$W/inline/repo" config credential.helper '!f() { echo password=g5SECRETg5; }; f'
        echo "== inline (R6-6)"
        out=$(si "$W/inline/repo" storage '!f() { echo password=g5SECRETg5; }; f'; si "$W/inline/repo" readconfig)
        echo "$out" | grep "storage:\|out:"
        echo "RESULT inline: secret-shown=$(echo "$out" | grep -c g5SECRET)" ;;
    limit)
        fresh limit
        # a store helper whose file is a pipe that never answers: "git credential fill" waits for ever
        git -C "$W/limit/repo" config credential.helper 'store --file=//./pipe/g5hang'
        powershell -NoProfile -Command '$s = New-Object System.IO.Pipes.NamedPipeServerStream("g5hang", [System.IO.Pipes.PipeDirection]::InOut, 4); $s.WaitForConnection(); Start-Sleep 75' &
        PS=$!
        sleep 2
        echo "== limit (R7-1): the dialog's fill against a helper that never answers (limit $GC458_LIMITMS ms)"
        out=$(timeout 90 "$SI" "$PLUG\\gitclient.spl" "$GITEXE" "$LANGM" "$(cygpath -w "$W/limit/repo")" fill https://example.com/x.git)
        echo "$out" | grep "fill:\|ms="
        kill $PS 2>/dev/null
        echo "RESULT limit: ms=$(echo "$out" | sed -n 's/^ms=//p') timedout=$(echo "$out" | sed -n 's/.*timedout=\([01]\).*/\1/p')" ;;
    wb)
        # review round 1 (V1-1): approve and fill through the dialog's waiting path (GcRunWaitBox); the
        # debug heap's freed blocks are searched for the secret (the password approve sends, the
        # password fill reads back from Git's store helper)
        fresh wb
        SECRET="WbSecret_4c2e9a7f1b3d5e60cc22"
        export GC458_SECRET=$(printf '%s' "$SECRET" | od -An -tu1 -v | tr -s ' \n' '\n' | grep -v '^$' | while read b; do printf '%02x' $((b ^ 0x5A)); done)
        git -C "$W/wb/repo" config credential.helper "store --file=$(cygpath -m "$W/wb/store.txt")"
        echo "== wb (review 1, V1-1): the waiting path's freed copies of a secret"
        out=$(si "$W/wb/repo" wbapprove "https://example.com/x.git"); echo "$out" | grep "wbapprove:\|freed"
        echo "RESULT wb-approve: $(echo "$out" | grep -o 'freed-with-secret=[0-9]*') stored=$(grep -c "$SECRET" "$W/wb/store.txt")"
        out=$(si "$W/wb/repo" wbfill "https://example.com/x.git"); echo "$out" | grep "wbfill:\|freed"
        echo "RESULT wb-fill: $(echo "$out" | grep -o 'freed-with-secret=[0-9]*') $(echo "$out" | grep -o 'yes=[01]')"
        unset GC458_SECRET ;;
    case)
        # found on the way in review round 1 (N4): the dialog's request to Git keeps the host as the remote
        # writes it - Git's own fetch asks its helpers for that host, and Git's store helper compares hosts
        # byte for byte (measured with Git 2.51.1)
        fresh case
        git -C "$W/case/repo" config credential.helper "store --file=$(cygpath -m "$W/case/store.txt")"
        echo "== case (review 1, N4): Enter for a remote written https://Example.com/x.git"
        si "$W/case/repo" approve "https://Example.com/x.git" | grep "request:\|exit="
        found=$(printf 'url=https://Example.com/x.git\n\n' | timeout 20 git -C "$W/case/repo" -c 'credential.helper=!f() { echo username=nobody; echo password=none; }; f' credential fill 2>/dev/null | sed -n 's/^username=//p')
        echo "RESULT case: stored-line=$(cat "$W/case/store.txt") git-fetch-finds=$( [ "$found" = u ] && echo yes || echo no)" ;;
    failcase)
        # review round 2 (V2-5): a refused run for a remote written https://Example.com/...: the outcome
        # names the helper Git asked for that address (a partial pattern, compared as written)
        fresh failcase
        git -C "$W/failcase/repo" config credential.Example.com.helper "store --file=$(cygpath -m "$W/failcase/case-store.txt")"
        out=$(si "$W/failcase/repo" failure "remote: Invalid username or password.
fatal: Authentication failed for 'https://Example.com/a/b.git/'")
        echo "$out" | grep "^failure:"
        echo "RESULT failcase: names-the-helper=$(echo "$out" | grep "^failure:" | grep -c "case-store.txt")" ;;
    cfgscan)
        # review round 3 (H): the dialog's configuration reads (its records, the helpers for the remote,
        # the user's levels, the Git Credential Manager plan) with an inline helper that embeds a password
        # - in the repository's and in the user's configuration: the freed heap blocks that held it
        fresh cfgscan
        SECRET="CfgSecret_9b1d7e3a5c2f4086dd33"
        export GC458_SECRET=$(printf '%s' "$SECRET" | od -An -tu1 -v | tr -s ' \n' '\n' | grep -v '^$' | while read b; do printf '%02x' $((b ^ 0x5A)); done)
        git -C "$W/cfgscan/repo" config credential.https://example.com.helper "!f() { echo username=u; echo password=$SECRET; }; f"
        git config --file "$HOME/.gitconfig" credential.helper "!f() { echo password=$SECRET; }; f"
        out=$(si "$W/cfgscan/repo" cfgscan "https://example.com/x.git"); echo "$out" | grep "cfgscan:"
        echo "RESULT cfgscan: $(echo "$out" | grep -o 'records=[0-9]* helpers=[0-9]* user-records=[0-9]*') $(echo "$out" | grep -o 'freed-with-secret=[0-9]*')"
        unset GC458_SECRET ;;
    esac
done
