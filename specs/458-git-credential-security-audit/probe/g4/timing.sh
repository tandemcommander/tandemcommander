#!/bin/bash
# 458 G4 (T013): the wall time of a stage ("add") and a commit as the plug-in runs them (seam.exe ->
# GcRun, a Git window present: a trusted run in the foreground), N times each; prints the median and
# the Git processes per run.
# usage: timing.sh <folder with gitclient.spl> <work folder> [N]
PLUG=$(cygpath -w "$1"); W="$2/timing"; N=${3:-15}
SEAM="${SEAM:-$2/../bin/seam.exe}"
GITEXE='C:\Program Files\Git\cmd\git.exe'
rm -rf "$W"; mkdir -p "$W/home"
export GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL="$W/gitconfig" HOME="$W/home"
printf '[user]\n\tname = g4\n\temail = g4@example.invalid\n[init]\n\tdefaultBranch = main\n' > "$GIT_CONFIG_GLOBAL"
git init -q "$W/repo"
R=$(cygpath -w "$W/repo")
add=(); commit=(); procs=""
for i in $(seq 1 $N); do
    echo "line $i" >> "$W/repo/f.txt"
    out=$("$SEAM" "$PLUG\\gitclient.spl" "$GITEXE" "$R" 2 4 - -- add -- f.txt | head -1)
    add+=($(echo "$out" | sed -n 's/.* ms=\([0-9]*\).*/\1/p')); procs="$(echo "$out" | sed -n 's/.*gitprocesses=\([0-9]*\).*/\1/p')"
    out=$("$SEAM" "$PLUG\\gitclient.spl" "$GITEXE" "$R" 2 4 - -- commit -q -m "c $i" | head -1)
    commit+=($(echo "$out" | sed -n 's/.* ms=\([0-9]*\).*/\1/p'))
done
med() { printf '%s\n' "$@" | sort -n | awk '{a[NR]=$1} END {print a[int((NR+1)/2)]}'; }
echo "stage: median $(med "${add[@]}") ms (runs: ${add[*]}); commit: median $(med "${commit[@]}") ms (runs: ${commit[*]}); Git processes per run: $procs"
echo "commits made: $(git -C "$W/repo" rev-list --count HEAD)"
