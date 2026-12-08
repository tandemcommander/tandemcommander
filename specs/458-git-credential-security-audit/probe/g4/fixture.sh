#!/bin/bash
# 458 G4 (T019): Git fixtures run through the Debug plug-in's test seam (seam.exe -> GcTest458Run: the
# plug-in's own GcRun, arguments and environment) against the local logging SSH server of the audit
# (evidence/R5/sshsrv.py, 127.0.0.1 only). Counts the empty passwords / keyboard-interactive answers
# the server received per test and checks for a left index.lock.
# usage: fixture.sh <folder with gitclient.spl + tcgitaskpass.exe> <work folder> [tests...]
#   tests: t1 (checkout, partial clone, no window), t2 (reset --hard, LFS clone, no window),
#          t3 (background fetch, core.sshCommand), t4 (pull = write step, LFS over ssh, Cancel),
#          t5 (checkout, partial clone, Cancel), t6 (mergetool environment), t7 (untrusted switch, R4-4),
#          t8 (ssh_config alias), t9 (credential reject), t10 / t11 (R8-4 fault seams), t10head,
#          t12 (G2 L2: the user's ssh command, no job); review round 1: t14 (N2 config write: no
#          session), t15 (V1-3 a finished clone is kept), t16 (N6 what the command log keeps of config)
PLUG=$(cygpath -w "$1"); W="$2"; shift 2
TESTS="${*:-t1 t2 t3 t4 t5}"
HERE=$(cd "$(dirname "$0")" && pwd)
EVID="$HERE/../../evidence"
SEAM="${SEAM:-$W/../bin/seam.exe}"
GITEXE='C:\Program Files\Git\cmd\git.exe'
PORT=${PORT:-22958}
mkdir -p "$W/home/.ssh"
export GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL="$W/gitconfig" HOME="$W/home" USERPROFILE="$(cygpath -w "$W/home")"
export GIT_TERMINAL_PROMPT=0
unset SSH_AUTH_SOCK GIT_SSH GIT_SSH_COMMAND GIT_ASKPASS SSH_ASKPASS SSH_ASKPASS_REQUIRE DISPLAY
printf '[user]\n\tname = g4\n\temail = g4@example.invalid\n[init]\n\tdefaultBranch = main\n[protocol "file"]\n\tallow = always\n' > "$GIT_CONFIG_GLOBAL"
GIT_LFS_SKIP_SMUDGE=0 git lfs install --skip-repo >/dev/null 2>&1

SRVLOG="$W/srv.log"
if ! (echo > /dev/tcp/127.0.0.1/$PORT) 2>/dev/null; then
    python "$EVID/R5/sshsrv.py" $PORT "$(cygpath -w "$SRVLOG")" "$(cygpath -w "$W/hostkey.pem")" 2>"$W/srvpy.err" &
    SRVPID=$!
    sleep 3
fi
ssh-keyscan -t rsa -p $PORT 127.0.0.1 2>/dev/null > "$W/home/.ssh/known_hosts"
URL="ssh://alice@127.0.0.1:$PORT/repo.git"

seam() { # <dir> <class> <flags> <args...>
    local d="$1" c="$2" f="$3"; shift 3
    "$SEAM" "$PLUG\\gitclient.spl" "$GITEXE" "$(cygpath -w "$d")" "$c" "$f" - -- "$@"
}
empties() { grep -c "PASSWORD user='alice' password=''\|KBD-INT responses=\[''\]" "$SRVLOG"; }
report() { # <name>
    echo "RESULT $1: empty-attempts=$(empties) connections=$(grep -c ' connect ' "$SRVLOG") index.lock=$2"
}

mkpartial() {
    rm -rf "$W/src" "$W/pc"
    git init -q "$W/src" && (cd "$W/src" && git config uploadpack.allowFilter true && git config uploadpack.allowAnySHA1InWant true &&
        echo one > a.txt && git add a.txt && git commit -qm one && git checkout -qb other && echo two > b.txt && git add b.txt &&
        git commit -qm two && git checkout -q main)
    git clone -q --no-local --filter=blob:none "file://$W/src" "$W/pc" 2>/dev/null
    git -C "$W/pc" remote set-url origin "$URL"
}
mklfs() {
    rm -rf "$W/lsrc" "$W/lc"
    git init -q "$W/lsrc" && (cd "$W/lsrc" && git lfs track "*.bin" >/dev/null && git add .gitattributes && git commit -qm attrs &&
        head -c 2000 /dev/urandom > big.bin && git add big.bin && git commit -qm lfs)
    GIT_LFS_SKIP_SMUDGE=1 git clone -q "file://$W/lsrc" "$W/lc" 2>/dev/null
    git -C "$W/lc" remote set-url origin "$URL"
    rm -f "$W/lc/big.bin"
}

for t in $TESTS; do
    : > "$SRVLOG"
    case $t in
    t1)
        mkpartial
        echo "== t1: checkout other in a partial clone (write step, no Git window)"
        seam "$W/pc" 2 0 checkout other
        echo; report t1 "$(test -e "$W/pc/.git/index.lock" && echo yes || echo no)" ;;
    t2)
        mklfs
        echo "== t2: reset --hard in an LFS clone (write step, no Git window)"
        seam "$W/lc" 2 0 reset --hard
        echo; report t2 "$(test -e "$W/lc/.git/index.lock" && echo yes || echo no)" ;;
    t3)
        mkpartial
        git -C "$W/pc" config core.sshCommand ssh
        echo "== t3: background fetch with core.sshCommand (the user's ssh command)"
        seam "$W/pc" 1 1 fetch origin
        echo; report t3 "$(test -e "$W/pc/.git/index.lock" && echo yes || echo no)" ;;
    t4)
        rm -rf "$W/lsrc" "$W/lc"
        git init -q "$W/lsrc" && (cd "$W/lsrc" && git lfs track "*.bin" >/dev/null && git add .gitattributes && git commit -qm attrs)
        git clone -q "file://$W/lsrc" "$W/lc" 2>/dev/null
        git -C "$W/lc" config lfs.url "$URL"
        (cd "$W/lsrc" && for i in 1 2 3; do echo "plain $i" > p$i.txt; done && head -c 2000 /dev/urandom > big.bin &&
            git add . && git commit -qm lfs)
        echo "== t4: pull (a write step with a session) - the LFS smudge's ssh question is cancelled"
        seam "$W/lc" 2 4 pull --ff-only
        echo; report t4 "$(test -e "$W/lc/.git/index.lock" && echo yes || echo no)"
        echo "   HEAD: $(git -C "$W/lc" log -1 --format=%s) ; next write: $(git -C "$W/lc" switch -q -c next 2>&1 | head -1)" ;;
    t13)
        rm -rf "$W/clonedir"
        echo "== t13 (G5, R8-1): clone over ssh, its password question cancelled (flag 4); then the Git window's"
        echo "   cleanup of a clone that did not finish (flag 64, GcCloneRemoveLeft)"
        seam "$W" 1 68 clone --progress "$URL" "$(cygpath -w "$W/clonedir")" | grep -v "^  env:\|^run:"
        echo; echo "RESULT t13: folder-left=$(test -e "$W/clonedir" && echo yes || echo no)" ;;
    t5)
        mkpartial
        echo "== t5: checkout other in a partial clone (write step, a Git window that cancels the question)"
        seam "$W/pc" 2 4 checkout other
        echo; report t5 "$(test -e "$W/pc/.git/index.lock" && echo yes || echo no)" ;;
    t6)
        mkpartial
        echo "== t6: mergetool's environment (network class: the step can be cancelled)"
        seam "$W/pc" 1 0 mergetool --no-prompt -- a.txt | grep -i "run:\|env:" ;;
    t7)
        echo "== t7: untrusted switch in an LFS repository whose .lfsconfig names a 401 server (R4-4)"
        bash "$HERE/r4_7.sh" "$W" "$PLUG" ;;
    t8)
        mkpartial
        # an ssh_config alias in the private HOME: the password question names 127.0.0.1, the remote "g4alias"
        printf 'Host g4alias\n\tHostName 127.0.0.1\n\tPort %s\n\tUser alice\n' $PORT > "$W/home/.ssh/config"
        git -C "$W/pc" remote set-url origin "g4alias:repo.git"
        echo "== t8: fetch from an ssh_config alias (network step, a Git window that cancels the question)"
        seam "$W/pc" 1 4 fetch origin | grep -a "^exit=\|^question"
        rm -f "$W/home/.ssh/config"
        echo; report t8 "$(test -e "$W/pc/.git/index.lock" && echo yes || echo no)" ;;
    t10)
        mkpartial
        echo "== t10: fetch whose job cannot be made (Debug fault flag 16), a Git window present"
        seam "$W/pc" 1 20 fetch origin | grep -a "^exit=\|^question\|GIT_SSH_COMMAND\|TC_GITCLIENT"
        echo; report t10 "$(test -e "$W/pc/.git/index.lock" && echo yes || echo no)" ;;
    t10head)
        mkpartial
        # the environment HEAD gave such a run: SshAsk without an admitted session - the askpass's
        # channel answers nothing (the server refused the unadmitted session; here: no server)
        echo "== t10head: the same fetch with HEAD's environment (session never admitted)"
        GIT_SSH_COMMAND="ssh -o KbdInteractiveAuthentication=no" SSH_ASKPASS="$PLUG\\tcgitaskpass.exe" SSH_ASKPASS_REQUIRE=force \
            TC_GITCLIENT_ASKPASS='\\.\pipe\TandemGitClient-1-00000000000000000000000000000000|00' git -C "$W/pc" fetch origin 2>&1 | grep -v "post-quantum\|store now\|pq.html"
        echo; report t10head no ;;
    t11)
        mkpartial
        echo "== t11: fetch whose process cannot be put in its job (Debug fault flag 8), a Git window present"
        seam "$W/pc" 1 12 fetch origin | grep -a "^exit="
        echo; report t11 no ;;
    t12)
        mkpartial
        # 458 G2 (leftover L2): the user chose the ssh command (core.sshCommand) and the job cannot be made -
        # no session, so the askpass that answers nothing would ask: ssh sent empty passwords
        git -C "$W/pc" config core.sshCommand ssh
        echo "== t12: fetch with core.sshCommand whose job cannot be made (Debug fault flag 16), a Git window present"
        seam "$W/pc" 1 20 fetch origin | grep -a "^exit=\|^question\|SSH_ASKPASS=\|TC_GITCLIENT"
        echo; report t12 "$(test -e "$W/pc/.git/index.lock" && echo yes || echo no)" ;;
    t9)
        mkpartial
        # the Sign In dialog's "git credential reject" (a write step) keeps Git's own helpers only
        echo "== t9: credential reject (write step): no session, no helper of the Git Client"
        printf 'protocol=https\nhost=example.invalid\nusername=u\n\n' > "$W/rej.txt"
        out=$(seam "$W/pc" 2 4 credential reject < "$W/rej.txt")
        echo "$out" | grep -a "^exit="
        echo "RESULT t9: credential.helper options on its command line: $(echo "$out" | grep -a "^run:" | grep -o "credential\.helper=" | wc -l)" ;;
    t14)
        mkpartial
        # review round 1 (N2): Use Git Credential Manager's "git config --file ... --replace-all" (a write
        # step, as GcSiGcmApply runs it): git config never reaches a remote - no session, no extra query
        # (session-vars counts the session's channel variable: every run, a session or not, gets the
        # plug-in's askpass as SSH_ASKPASS - without a session it refuses)
        echo "== t14: a config write (write step, a Git window present)"
        out=$(seam "$W/pc" 2 4 config --file "$(cygpath -w "$W/t14.cfg")" --replace-all credential.helper manager)
        echo "$out" | grep -a "^exit=\|^run:"
        echo "RESULT t14: gitprocesses=$(echo "$out" | grep -ao 'gitprocesses=[0-9]*' | cut -d= -f2) session-vars=$(echo "$out" | grep -a '^  env:' | grep -c 'TC_GITCLIENT_ASKPASS=') written=$(git config --file "$W/t14.cfg" --get credential.helper)" ;;
    t15)
        # review round 1 (V1-3): a clone that finished although one of its questions was cancelled (flag 256
        # marks the run's question cancelled; flag 64 the Git window's cleanup): its folder must stay
        rm -rf "$W/src15" "$W/clone15"
        git init -q "$W/src15" && (cd "$W/src15" && echo one > a.txt && git add a.txt && git commit -qm one)
        echo "== t15: a local clone that finished, a question of its run cancelled; the cleanup (GcCloneRemoveLeft)"
        seam "$W" 1 320 clone --progress "$(cygpath -w "$W/src15")" "$(cygpath -w "$W/clone15")" | grep -a "^exit="
        echo; echo "RESULT t15: finished-clone-left=$(test -e "$W/clone15/a.txt" && echo yes || echo no)" ;;
    t16)
        mkpartial
        # review round 1 (N6): the pull's "git config -z --list" (455) - an inline helper that prints a
        # password and an http.extraHeader token in the configuration: what the command log keeps
        git -C "$W/pc" config credential.helper '!f() { echo password=g4LOGSECRETg4; }; f'
        git -C "$W/pc" config http.extraHeader 'Authorization: Bearer g4LOGTOKENg4'
        echo "== t16: config -z --list (a read) with the command log"
        out=$(seam "$W/pc" 0 512 config -z --list)
        echo "$out" | grep -a "^log:\|^  out:" | sed 's/|/\n      /g' | grep -a "log:\|credential\|extraheader"
        echo "RESULT t16: secrets-in-log=$(echo "$out" | sed -n '/^log:/,$p' | grep -ao 'g4LOGSECRETg4\|g4LOGTOKENg4' | wc -l)"
        for q in "config|--get-regexp|-z|^remote\\..*\\.url\$" "config|--local|--list|-z|--includes"; do
            IFS='|' read -ra qa <<< "$q"
            out=$(seam "$W/pc" 0 512 "${qa[@]}")
            echo "RESULT t16 ${qa[*]}: secrets-in-log=$(echo "$out" | sed -n '/^log:/,$p' | grep -ao 'g4LOGSECRETg4\|g4LOGTOKENg4' | wc -l)"
        done ;;
    t17)
        mkpartial
        # review round 2 (V2-1): a token in a url.<base>.insteadOf / pushInsteadOf key and an API key's value
        git -C "$W/pc" config 'url.https://g4URLTOKENg4@h.example/.insteadOf' 'https://h.example/'
        git -C "$W/pc" config 'url.https://g4PUSHTOKENg4@h.example/.pushInsteadOf' 'https://h.example/'
        git -C "$W/pc" config foo.apiKey g4APIKEYg4
        echo "== t17: config -z --list and config --list (reads) with the command log"
        for q in "config|-z|--list" "config|--list" "config|--get-regexp|^url\\."; do
            IFS='|' read -ra qa <<< "$q"
            out=$(seam "$W/pc" 0 512 "${qa[@]}")
            echo "$out" | sed -n '/^log:/,$p' | sed 's/|/\n      /g' | grep -a "insteadof\|apikey" | head -4
            echo "RESULT t17 ${qa[*]}: secrets-in-log=$(echo "$out" | sed -n '/^log:/,$p' | grep -ao 'g4URLTOKENg4\|g4PUSHTOKENg4\|g4APIKEYg4' | wc -l)"
        done ;;
    esac
done
[ -n "$SRVPID" ] && kill $SRVPID 2>/dev/null
exit 0
