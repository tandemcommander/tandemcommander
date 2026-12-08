#!/bin/bash
# 458 review round 4: the round's findings through the Debug gitclient.spl's test seams (no Tandem
# Commander). Private Git environment (GIT_CONFIG_NOSYSTEM=1, HOME / GIT_CONFIG_GLOBAL in the work folder,
# GIT_TERMINAL_PROMPT=0); the SSH server is the audit's logging server (evidence/R5/sshsrv.py, 127.0.0.1).
# usage: fixture.sh <folder with gitclient.spl [+ tcgitaskpass.exe]> <work folder> [tests...]
#   (seam.exe, chain.exe and r4.exe in <work folder>/../bin; the hang shim's git.exe in <work folder>/../shim)
#   v31fg / v31bg  V3-1: a foreground (a Git window) / background fetch with core.sshCommand - run it with a
#                  plug-in folder WITHOUT tcgitaskpass.exe: no session; the empty passwords the server got,
#                  started / the start error / the message's id
#   v31chan        V3-1: the same foreground fetch with tcgitaskpass.exe present but the sign-in channel's
#                  server failing to start (Debug fault flag 1024)
#   v31own         V3-1 control: Git's own ssh (no ssh command of the user's) without a session: batch mode
#   v31userask     V3-1 control: the user's own SSH_ASKPASS (kept in the foreground): the run starts
#   v31retry       V3-1: GcCredServerEnsure after a failed start (r4.exe: failstart 1, start, sleep, start)
#   v33            V3-3: a conflict, a merge tool that sleeps, the step cancelled after 4 s (flag 2048); the
#                  untracked <stem>_(BASE|LOCAL|REMOTE|BACKUP)_<pid><ext> files left; a pre-existing
#                  untracked file of the same pattern (negative control) must stay
#   v33b           V3-3: the tool wrote into the conflicted file before it was stopped - its BACKUP stays
#   na            note a: "config -z --list" of a large configuration (not Secret, flag 4096) and the trust
#                  scan (GcTest458Trust): freed heap blocks that still hold a secret of the configuration
#   nb             note b: GcGitOwnSsh with a Git shim that does not answer once
PLUG=$(cygpath -w "$1"); W="$2"; shift 2
TESTS="${*:-v31fg v31bg v31chan v31own v31userask v31retry v33 v33b na nb}"
HERE=$(cd "$(dirname "$0")" && pwd)
EVID="$HERE/../../evidence"
BIN="$W/../bin"
SEAM="$BIN/seam.exe"
R4="$BIN/r4.exe"
GITEXE='C:\Program Files\Git\cmd\git.exe'
PORT=${PORT:-22958}
mkdir -p "$W/home/.ssh"
export GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL="$W/gitconfig" HOME="$W/home" USERPROFILE="$(cygpath -w "$W/home")"
export GIT_TERMINAL_PROMPT=0
unset SSH_AUTH_SOCK GIT_SSH GIT_SSH_COMMAND GIT_ASKPASS SSH_ASKPASS SSH_ASKPASS_REQUIRE DISPLAY
printf '[user]\n\tname = r4\n\temail = r4@example.invalid\n[init]\n\tdefaultBranch = main\n[protocol "file"]\n\tallow = always\n' > "$GIT_CONFIG_GLOBAL"

SRVLOG="$W/srv.log"
needsrv() {
    if ! (echo > /dev/tcp/127.0.0.1/$PORT) 2>/dev/null; then
        python "$EVID/R5/sshsrv.py" $PORT "$(cygpath -w "$SRVLOG")" "$(cygpath -w "$W/hostkey.pem")" 2>"$W/srvpy.err" &
        SRVPID=$!
        sleep 3
    fi
    ssh-keyscan -t rsa -p $PORT 127.0.0.1 2>/dev/null > "$W/home/.ssh/known_hosts"
}
URL="ssh://alice@127.0.0.1:$PORT/repo.git"
seam() { # <dir> <class> <flags> <args...>
    local d="$1" c="$2" f="$3"; shift 3
    "$SEAM" "$PLUG\\gitclient.spl" "$GITEXE" "$(cygpath -w "$d")" "$c" "$f" - -- "$@"
}
empties() { grep -c "PASSWORD user='alice' password=''\|KBD-INT responses=\[''\]" "$SRVLOG"; }
mkpartial() {
    rm -rf "$W/src" "$W/pc"
    git init -q "$W/src" && (cd "$W/src" && git config uploadpack.allowFilter true && git config uploadpack.allowAnySHA1InWant true &&
        echo one > a.txt && git add a.txt && git commit -qm one)
    git clone -q --no-local --filter=blob:none "file://$W/src" "$W/pc" 2>/dev/null
    git -C "$W/pc" remote set-url origin "$URL"
}
v31() { # <name> <flags> [core.sshCommand value]
    mkpartial
    [ -n "$3" ] && git -C "$W/pc" config core.sshCommand "$3"
    : > "$SRVLOG"
    out=$(seam "$W/pc" 1 "$2" fetch origin)
    echo "$out" | grep -a "^exit=\|^question\|SSH_ASKPASS=\|GIT_SSH_COMMAND="
    echo "RESULT $1: empty-attempts=$(empties) connections=$(grep -c ' connect ' "$SRVLOG") $(echo "$out" | grep -ao 'started=[0-9]* starterror=[0-9]*') $(echo "$out" | grep -ao 'starttext=[0-9]*')"
}
# the secret of note a, XOR 0x5A as hex (GC458_SECRET: the seams search the freed blocks for it)
SECRET="R4ListSecret_5e1c7a90d3b2"
export GC458_SECRET=$(printf '%s' "$SECRET" | od -An -tu1 -v | tr -s ' \n' '\n' | grep -v '^$' | while read b; do printf '%02x' $((b ^ 0x5A)); done)

for t in $TESTS; do
    case $t in
    v31fg) needsrv; echo "== v31fg: foreground fetch (a Git window), core.sshCommand ssh"; v31 v31fg 4 ssh ;;
    v31bg) needsrv; echo "== v31bg: background fetch, core.sshCommand ssh"; v31 v31bg 1 ssh ;;
    v31chan) needsrv; echo "== v31chan: foreground fetch, core.sshCommand ssh, the sign-in channel cannot start"; v31 v31chan 1028 ssh ;;
    v31own) needsrv; echo "== v31own: foreground fetch, Git's own ssh (no ssh command chosen)"; v31 v31own 4 ;;
    v31userask)
        needsrv
        echo "== v31userask: foreground fetch, core.sshCommand ssh, the user's own SSH_ASKPASS (chain.exe: answers nothing)"
        CHAINLOG="$(cygpath -w "$W/chain.log")" SSH_ASKPASS="$(cygpath -w "$BIN/chain.exe")" v31 v31userask 4 ssh ;;
    v31retry)
        echo "== v31retry: the sign-in channel's server fails to start once; is it started at a later run?"
        "$R4" "$PLUG\\gitclient.spl" GcTest458Chan failstart 1 start - start - sleep 1500 start - | sed 's/pipe=[^ ]*/pipe=<name>/'
        ;;
    v33)
        rm -rf "$W/mt"; git init -q "$W/mt"
        (cd "$W/mt" && printf 'a\n' > f.txt && git add f.txt && git commit -qm base && git checkout -qb other &&
            printf 'b\n' > f.txt && git commit -qam other && git checkout -q main && printf 'c\n' > f.txt && git commit -qam main &&
            git merge -q other >/dev/null 2>&1
            git config merge.tool slow && git config mergetool.slow.cmd 'sleep 30' && git config mergetool.slow.trustExitCode true)
        printf 'mine\n' > "$W/mt/f_BASE_99999.txt" # (negative control: an untracked file of the pattern that was there before)
        echo "== v33: mergetool with a tool that sleeps, cancelled after 4 s"
        out=$(GC458_CANCELMS=4000 seam "$W/mt" 1 2048 mergetool --no-prompt -- f.txt)
        echo "$out" | grep -a "^exit="
        left=$(cd "$W/mt" && ls | grep -E '^f_(BASE|LOCAL|REMOTE|BACKUP)_[0-9]+\.txt$' | grep -v '^f_BASE_99999\.txt$' | wc -l)
        echo "   status: $(git -C "$W/mt" status --porcelain | tr '\n' ';')"
        echo "RESULT v33: cancelled=$(echo "$out" | grep -ao 'cancelled=[0-9]*' | head -1 | cut -d= -f2) temp-files-left=$left control-kept=$(test -f "$W/mt/f_BASE_99999.txt" && echo yes || echo no) still-conflicted=$(git -C "$W/mt" diff --name-only --diff-filter=U | grep -c '^f.txt$') $(echo "$out" | grep -ao 'toolstopped=[0-9]*')"
        ;;
    v33b)
        # the tool saved something into the conflicted file before it was stopped: its BACKUP (the file as it
        # was) is the only copy of that content and must stay; BASE / LOCAL / REMOTE go
        rm -rf "$W/mt"; git init -q "$W/mt"
        (cd "$W/mt" && printf 'a\n' > f.txt && git add f.txt && git commit -qm base && git checkout -qb other &&
            printf 'b\n' > f.txt && git commit -qam other && git checkout -q main && printf 'c\n' > f.txt && git commit -qam main &&
            git merge -q other >/dev/null 2>&1
            git config merge.tool slow && git config mergetool.slow.cmd 'echo half-done > "$MERGED"; sleep 30')
        echo "== v33b: mergetool whose tool wrote into the file, then sleeps; cancelled after 4 s"
        out=$(GC458_CANCELMS=4000 seam "$W/mt" 1 2048 mergetool --no-prompt -- f.txt)
        echo "   status: $(git -C "$W/mt" status --porcelain | tr '\n' ';')"
        echo "RESULT v33b: backup-kept=$(cd "$W/mt" && ls | grep -cE '^f_BACKUP_[0-9]+\.txt$') others-left=$(cd "$W/mt" && ls | grep -cE '^f_(BASE|LOCAL|REMOTE)_[0-9]+\.txt$') file=$(cat "$W/mt/f.txt") $(echo "$out" | grep -ao 'toolstopped=[0-9]*')"
        ;;
    na)
        rm -rf "$W/na"; git init -q "$W/na"
        git -C "$W/na" config credential.helper "!f() { echo password=$SECRET; }; f"
        { for i in $(seq 1 3000); do printf '[branch "b%04d"]\n\tremote = origin\n\tmerge = refs/heads/padding-padding-padding-%04d\n' $i $i; done; } >> "$W/na/.git/config"
        echo "== na: config -z --list (a read, not Secret) of a configuration past 64 KiB, the secret first"
        seam "$W/na" 0 4096 config -z --list | head -1 | grep -ao 'out-bytes=[0-9]* freed-with-secret=[0-9]* sizes=[0-9,]*' | sed 's/^/RESULT na-list: /'
        echo "== na: the trust scan of the same repository"
        "$R4" "$PLUG\\gitclient.spl" GcTest458Trust trustscan "$(cygpath -w "$W/na")|$GITEXE" | sed 's/^/RESULT na-trust: /'
        ;;
    nb)
        SH="$(cygpath -w "$W/../shim/git.exe")"
        : > "$W/../shim/hang"
        echo "== nb: GcGitOwnSsh with a Git shim that does not answer once (the first call times out)"
        "$R4" "$PLUG\\gitclient.spl" GcTest458Chan ownssh "$SH" ownssh "$SH" ownsshretry 0 ownssh "$SH" | sed 's/^/   /'
        rm -f "$W/../shim/hang"
        ;;
    esac
done
[ -n "$SRVPID" ] && kill $SRVPID 2>/dev/null
exit 0
