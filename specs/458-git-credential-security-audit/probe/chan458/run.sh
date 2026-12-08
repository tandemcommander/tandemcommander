#!/bin/bash
# 458 G2: runs the chan458 tests against <plug-in folder> (a Debug gitclient.spl + tcgitaskpass.exe)
# usage: CH=<chan458.exe> W=<scratch work folder> run.sh <plug-in folder> [tests...]; output to stdout
#   tests: label flood_low flood_med served restart allowed askwatch askwatch_notice purge (all by default)
PLUG=$(cygpath -w "$1"); shift
CH="${CH:?CH=<chan458.exe>}"
W="${W:?W=<scratch work folder>}"
mkdir -p "$W"
export GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL="$W/gitconfig" HOME="$W/home" GIT_TERMINAL_PROMPT=0
mkdir -p "$HOME"
printf '[user]\n\tname = g2\n\temail = g2@example.invalid\n[init]\n\tdefaultBranch = main\n' > "$GIT_CONFIG_GLOBAL"
TESTS="${*:-label flood_low flood_med served restart allowed askwatch askwatch_notice purge}"
for t in $TESTS; do
    echo "===== $t"
    case $t in
    label) timeout 60 "$CH" "$PLUG\\gitclient.spl" label ;;
    flood_low) timeout 120 "$CH" "$PLUG\\gitclient.spl" flood 1000 1 ;;
    flood_med) timeout 120 "$CH" "$PLUG\\gitclient.spl" flood 1000 0 ;;
    served) timeout 60 "$CH" "$PLUG\\gitclient.spl" served ;;
    restart) timeout 60 "$CH" "$PLUG\\gitclient.spl" restart ;;
    allowed)
        rm -rf "$W/repo"
        git init -q "$W/repo"
        git -C "$W/repo" remote add origin "ssh://alice@git.example.test:2222/team/repo.git"
        git -C "$W/repo" remote add up "https://up.example.test/team/repo.git"
        git -C "$W/repo" config lfs.url "https://lfs.example.test/team/repo.git/info/lfs"
        git -C "$W/repo" config remote.up.lfsurl "ssh://git@lfs-ssh.example.test/team/repo.git"
        git -C "$W/repo" config remote.up.lfspushurl "https://lfs-push.example.test/x"
        echo "-- trusted, 1 thread"
        timeout 60 "$CH" "$PLUG\\gitclient.spl" allowed 'C:\Program Files\Git\cmd\git.exe' "$(cygpath -w "$W/repo")" 0 1
        echo "-- untrusted, 1 thread"
        timeout 60 "$CH" "$PLUG\\gitclient.spl" allowed 'C:\Program Files\Git\cmd\git.exe' "$(cygpath -w "$W/repo")" 1 1
        echo "-- trusted, 2 threads at once"
        timeout 60 "$CH" "$PLUG\\gitclient.spl" allowed 'C:\Program Files\Git\cmd\git.exe' "$(cygpath -w "$W/repo")" 0 2
        echo "-- trusted, 4 threads at once"
        timeout 60 "$CH" "$PLUG\\gitclient.spl" allowed 'C:\Program Files\Git\cmd\git.exe' "$(cygpath -w "$W/repo")" 0 4 ;;
    askwatch) timeout 60 "$CH" "$PLUG\\gitclient.spl" askwatch ;;
    askwatch_notice) timeout 60 "$CH" "$PLUG\\gitclient.spl" askwatch_notice ;;
    purge) timeout 60 "$CH" "$PLUG\\gitclient.spl" purge ;;
    esac
    echo "(exit $?)"
done
