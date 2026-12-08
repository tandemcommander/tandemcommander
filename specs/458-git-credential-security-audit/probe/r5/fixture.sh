#!/bin/bash
# 458 review round 5: review round 4's findings through the Debug gitclient.spl's test seams (no Tandem
# Commander). Private Git environment (GIT_CONFIG_NOSYSTEM=1, HOME / GIT_CONFIG_GLOBAL in the work folder,
# GIT_TERMINAL_PROMPT=0); the SSH server is the audit's logging server (evidence/R5/sshsrv.py, 127.0.0.1).
# usage: fixture.sh <folder with gitclient.spl + tcgitaskpass.exe> <work folder> [tests...]
#   (seam.exe - probe/g4/seam.cpp - and holder.exe - probe/r5/holder.cpp - in <work folder>/../bin)
#   v44fg / v44bg  V4-4: a foreground / background fetch with core.sshCommand ssh and a sign-in session whose
#                  channel's server is stopped once Git is admitted (seam flag 8192): the askpass cannot reach
#                  it - the empty passwords (password and keyboard-interactive) the server got
#   v44fgenv / v44bgenv  review round 8: the same with SSH_ASKPASS_PROMPT=confirm inherited from the user's
#                  environment (it made the askpass take every question for ssh's notice and end nothing)
#   v43            V4-3: a conflict, the run without a job (Debug fault 16: only Git is ended), a tool that saves
#                  into the file 2 s after the cancel at 4 s (flag 2048): its BACKUP must stay
#   v43held        V4-3 measure: a merge tool whose shell is held for 8 s after it was ended (holder.exe, a
#                  debugger that holds the process's exit), the step cancelled after 4 s (flag 2048): what the
#                  job counts (jobactive-first) while the process still exists
#   v43c           V4-3 control: cancelled after 4 s, the job empties at once: BACKUP removed
#   v45            V4-5: five conflicted files in two folders, cancelled: the folder listings of the run
PLUG=$(cygpath -w "$1"); W="$2"; shift 2
TESTS="${*:-v44fg v44bg v43 v43held v43c v45}"
HERE=$(cd "$(dirname "$0")" && pwd)
EVID="$HERE/../../evidence"
BIN="$W/../bin"
SEAM="$BIN/seam.exe"
GITEXE='C:\Program Files\Git\cmd\git.exe'
PORT=${PORT:-22959}
mkdir -p "$W/home/.ssh"
export GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL="$W/gitconfig" HOME="$W/home" USERPROFILE="$(cygpath -w "$W/home")"
export GIT_TERMINAL_PROMPT=0
unset SSH_AUTH_SOCK GIT_SSH GIT_SSH_COMMAND GIT_ASKPASS SSH_ASKPASS SSH_ASKPASS_REQUIRE DISPLAY
printf '[user]\n\tname = r5\n\temail = r5@example.invalid\n[init]\n\tdefaultBranch = main\n[protocol "file"]\n\tallow = always\n' > "$GIT_CONFIG_GLOBAL"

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
v44() { # <name> <flags>
    rm -rf "$W/r"; git init -q "$W/r"
    git -C "$W/r" remote add origin "$URL"
    git -C "$W/r" config core.sshCommand ssh
    : > "$SRVLOG"
    out=$(seam "$W/r" 1 "$2" fetch origin)
    echo "$out" | grep -a "^exit=" | cut -c1-120
    echo "$out" | sed -n '/^stderr:/,$p' | head -8 | sed 's/^/   /'
    echo "RESULT $1: empty-attempts=$(empties) attempts=$(grep -c 'PASSWORD\|KBD-INT' "$SRVLOG") connections=$(grep -c ' connect ' "$SRVLOG") $(echo "$out" | grep -ao 'started=[0-9]* starterror=[0-9]*')"
}
mkconflict() { # <folder> <files...>: each file in conflict (main vs other)
    local d="$1"; shift
    rm -rf "$d"; git init -q "$d"
    (cd "$d" && for f in "$@"; do mkdir -p "$(dirname "$f")"; printf 'a\n' > "$f"; done && git add -A && git commit -qm base &&
        git checkout -qb other && for f in "$@"; do printf 'b\n' > "$f"; done && git commit -qam other &&
        git checkout -q main && for f in "$@"; do printf 'c\n' > "$f"; done && git commit -qam main &&
        git merge -q other >/dev/null 2>&1
        git config merge.tool slow && git config mergetool.slow.cmd 'cat /proc/$$/winpid > "$PIDF"; sleep 30')
}
v43() { # <name> <hold ms> <flags> [tool command]
    local M="$W/mt_$1"
    mkconflict "$M" f.txt
    [ -n "$4" ] && git -C "$M" config mergetool.slow.cmd "$4"
    export PIDF="$(cygpath -w "$W/tool.pid")"; rm -f "$W/tool.pid"
    : > "$W/holder.log"
    HPID=
    if [ "$2" -gt 0 ]; then "$BIN/holder.exe" "$PIDF" "$2" > "$W/holder.log" 2>&1 & HPID=$!; fi
    out=$(GC458_CANCELMS=4000 seam "$M" 1 "$3" mergetool --no-prompt -- f.txt)
    [ -n "$HPID" ] && wait $HPID 2>/dev/null
    sleep 4 # (a tool left running may save into the file meanwhile)
    [ -s "$W/tool.pid" ] && taskkill //F //T //PID "$(tr -d '\r\n' < "$W/tool.pid")" > /dev/null 2>&1 # (the orphan of a run without a job)
    echo "   $(echo "$out" | grep -a '^exit=' | grep -ao 'jobemptied=[0-9]* jobactive-first=[-0-9]* jobwait-ms=[-0-9]* cancelled=[0-9]* ms=[0-9]*') holder: $(tr '\n' ';' < "$W/holder.log")"
    echo "RESULT $1: backup-kept=$(cd "$M" && ls | grep -cE '^f_BACKUP_[0-9]+\.txt$') others-left=$(cd "$M" && ls | grep -cE '^f_(BASE|LOCAL|REMOTE)_[0-9]+\.txt$') still-conflicted=$(git -C "$M" diff --name-only --diff-filter=U | grep -c '^f.txt$') file=$(head -c 40 "$M/f.txt" | tr '\n' '|') $(echo "$out" | grep -ao 'toolstopped=[0-9]*')"
}

for t in $TESTS; do
    case $t in
    v44fg) needsrv; echo "== v44fg: foreground fetch, core.sshCommand ssh, the channel's server stopped once Git is admitted"; v44 v44fg $((4 | 8192)) ;;
    v44bg) needsrv; echo "== v44bg: background fetch, core.sshCommand ssh, the channel's server stopped once Git is admitted"; v44 v44bg $((1 | 8192)) ;;
    v44fgenv) needsrv; echo "== v44fgenv: v44fg with SSH_ASKPASS_PROMPT=confirm inherited from the user's environment"; SSH_ASKPASS_PROMPT=confirm v44 v44fgenv $((4 | 8192)) ;;
    v44bgenv) needsrv; echo "== v44bgenv: v44bg with SSH_ASKPASS_PROMPT=confirm inherited from the user's environment"; SSH_ASKPASS_PROMPT=confirm v44 v44bgenv $((1 | 8192)) ;;
    v43)
        echo "== v43: mergetool cancelled after 4 s, no job for the run (Debug fault 16): the tool goes on and saves at 6 s"
        v43 v43 0 $((2048 | 16)) 'cat /proc/$$/winpid > "$PIDF"; sleep 6; echo saved-late > "$MERGED"; sleep 30' ;;
    v43held) echo "== v43held: cancelled after 4 s, the tool's shell held 8 s after its end (a debugger holds its exit)"; v43 v43held 8000 2048 ;;
    v43c) echo "== v43c: control - cancelled after 4 s, the job empties at once"; v43 v43c 0 2048 ;;
    v45)
        mkconflict "$W/m5" a.txt b.txt c.txt sub/d.txt sub/e.txt
        export PIDF="$(cygpath -w "$W/tool5.pid")"
        echo "== v45: mergetool of five files in two folders, cancelled after 3 s"
        out=$(GC458_CANCELMS=3000 seam "$W/m5" 1 2048 mergetool --no-prompt -- a.txt b.txt c.txt sub/d.txt sub/e.txt)
        echo "RESULT v45: $(echo "$out" | grep -ao 'toollistings=[0-9]*') temp-files-left=$(cd "$W/m5" && find . -name '*_BASE_*' -o -name '*_LOCAL_*' -o -name '*_REMOTE_*' -o -name '*_BACKUP_*' | wc -l) $(echo "$out" | grep -ao 'toolstopped=[0-9]*')"
        ;;
    esac
done
[ -n "$SRVPID" ] && kill $SRVPID 2>/dev/null
exit 0
