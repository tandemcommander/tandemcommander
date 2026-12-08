#!/bin/bash
# 458 review round 13: the generated matrix of configured commands that fail, measured with real bash and Git
# (Git for Windows 2.51.1, its bash 5.2). Usage: matrix.sh <work folder> [source ...]
#   <work folder>/<source>/cases/<id>.err  Git's stderr of the case
#   <work folder>/<source>/manifest.tsv    id, kind (hidden / readable), dimensions, exit code, the work folder
# Private environment only: HOME, GIT_CONFIG_GLOBAL and XDG_CONFIG_HOME in the work folder, GIT_CONFIG_NOSYSTEM=1,
# GIT_TERMINAL_PROMPT=0, no askpass, no credential helper but the case's own (never "manager"), ssh only to
# 127.0.0.1 (the configured command fails before anything connects; ssh's own runs read only the case's -F file).
# Dimensions (hidden side, every combination): where the command comes from (credential.helper '!', core.sshCommand,
# GIT_SSH_COMMAND, filter clean, textconv, alias '!') x its shape (one line; 2 / 3 lines with the secret first /
# middle / last; quoted secret; an inner quote on line 1; a '\' continuation; a function body; parentheses on one
# line and over two lines; the same program again on a later line, after the secret's line or after an export) x how it fails (command not found; a directory; permission denied; a missing input
# file; non-zero exit with its own output; a syntax error on line 1; on the last line) x the program word (bare
# name, ~/path, C:/ path, C:\ path, an escaped space, a quoted path with a space, a quoted path with parentheses).
# Readable side ("readable" source): hooks / scripts under folders with spaces, parentheses, backslashes and
# "OneDrive - Contoso" that print lint output and fail, a script run by an alias or as a credential helper, ssh's
# configuration errors under such homes, ordinary Git errors. mkmatrix.py turns the result into saltests data.
set -u
ROOT="$1"
shift
SOURCES="${*:-helper sshcmd sshenv clean textconv alias readable}"
T=SEKRET13

setup_env() {
    W="$ROOT/$1"
    rm -rf "$W"
    mkdir -p "$W/home/bin" "$W/home/.config" "$W/cases" "$W/bin" "$W/Program Files/bin" "$W/Tools (x86)/bin"
    export HOME="$W/home" GIT_CONFIG_GLOBAL="$W/home/gc" GIT_CONFIG_NOSYSTEM=1 XDG_CONFIG_HOME="$W/home/.config"
    export GIT_TERMINAL_PROMPT=0 GCM_INTERACTIVE=never
    # (MSYS would rewrite "~/bin/x", "/nonexistent13/in", ... in git.exe's arguments and environment: never)
    export MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*' MSYS2_ENV_CONV_EXCL='*' 
    unset GIT_ASKPASS SSH_ASKPASS GIT_SSH GIT_SSH_COMMAND GIT_EDITOR GIT_PAGER
    export PATH="$W/home/bin:$PATH"
    : >"$GIT_CONFIG_GLOBAL"
    git config --global user.name t
    git config --global user.email t@t
    git config --global init.defaultBranch main
    git config --global credential.helper ""
    for d in "$W/home/bin" "$W/bin" "$W/Program Files/bin" "$W/Tools (x86)/bin"; do
        mkdir -p "$d/dir13"
        printf '#!/bin/sh\necho "fails13: cannot reach the server" >&2\nexit 3\n' >"$d/fails13"
        chmod +x "$d/fails13"
    done
    echo x >"$W/ro13.txt"
    chmod 444 "$W/ro13.txt"
    WM=$(cygpath -m "$W")
    WW=$(cygpath -w "$W")
    : >"$W/manifest.tsv"
}

# the program word of a case: <word form> <program name>
word() {
    case "$1" in
    bare) printf '%s' "$2" ;;
    tilde) printf '%s' "~/bin/$2" ;;
    cfwd) printf '%s' "$WM/bin/$2" ;;
    cback) printf '%s' "$WW\\bin\\$2" ;;
    escsp) printf '%s' "$WM/Program\\ Files/bin/$2" ;;
    quotsp) printf '%s' "\"$WM/Program Files/bin/$2\"" ;;
    parens) printf '%s' "\"$WM/Tools (x86)/bin/$2\"" ;;
    esac
}

# the command of a case: <shape> <failure> <word form>; sets CMD
build() {
    local shape="$1" fail="$2" wf="$3" name=nosuch13 suffix=""
    case "$fail" in
    isdir) name=dir13 ;;
    owncode) name=fails13 ;;
    permdenied) suffix=" > $WM/ro13.txt" ;;
    missingfile) suffix=" < /nonexistent13/in" ;;
    esac
    local P
    P=$(word "$wf" "$name")
    local F="$P --token=$T$suffix" Fp="$P --x$suffix" Fq="$P --token='$T'$suffix"
    local -a L
    case "$shape" in
    one) L=("$F") ;;
    two1) L=("export TOK=$T" "$Fp") ;;
    two2) L=(": start" "$F") ;;
    three1) L=("export TOK=$T" ": mid" "$Fp") ;;
    three2) L=(": a" "export TOK=$T" "$Fp") ;;
    three3) L=(": a" ": b" "$F") ;;
    quoted) L=("$Fq") ;;
    innerq) L=("printf '%s' '$T' >/dev/null" "$Fp") ;;
    cont) L=("$P --user bob \\" "--token=$T$suffix") ;;
    func) L=("f() {" "  $F" "}; f") ;;
    parens1) L=("($F)") ;;
    parens2) L=("(export TOK=$T" "$Fp)") ;;
    rep2) L=("$F" "$Fp") ;;
    rep3) L=("export TOK=$T" "$Fp" "$Fp") ;;
    esac
    local n=${#L[@]}
    case "$fail" in
    syn1) L[0]="${L[0]} )" ;;
    synlast) L[$((n - 1))]="${L[$((n - 1))]} )" ;;
    esac
    CMD=$(printf '%s\n' "${L[@]}")
}

# runs CMD from source $1 into cases/$2.err; prints the exit code
run_source() {
    local src="$1" id="$2" err="$W/cases/$2.err"
    case "$src" in
    helper)
        printf 'protocol=https\nhost=127.0.0.1\n\n' | git -C "$W/r" -c "credential.helper=!$CMD" credential fill >/dev/null 2>"$err"
        ;;
    sshcmd)
        git -C "$W/r" -c ssh.variant=ssh -c "core.sshCommand=$CMD" ls-remote ssh://git@127.0.0.1:9/x.git >/dev/null 2>"$err"
        ;;
    sshenv)
        GIT_SSH_VARIANT=ssh GIT_SSH_COMMAND="$CMD" git -C "$W/r" ls-remote ssh://git@127.0.0.1:9/x.git >/dev/null 2>"$err"
        ;;
    clean)
        echo "hello $id" >"$W/r/f$id.txt"
        git -C "$W/r" -c "filter.x.clean=$CMD" -c filter.x.required=true add "f$id.txt" >/dev/null 2>"$err"
        ;;
    textconv)
        echo "changed $id" >"$W/r/a.dat"
        git -C "$W/r" -c "diff.x.textconv=$CMD" diff -- a.dat >/dev/null 2>"$err"
        ;;
    alias)
        git -C "$W/r" -c "alias.zz=!$CMD" zz >/dev/null 2>"$err"
        ;;
    esac
    echo $?
}

hidden_source() {
    local src="$1"
    setup_env "$src"
    git init -q "$W/r"
    (
        cd "$W/r" || exit 1
        printf '*.txt filter=x\n*.dat diff=x\n' >.gitattributes
        echo base >a.dat
        git add .gitattributes a.dat && git commit -qm base
    )
    local i=0
    for shape in one two1 two2 three1 three2 three3 quoted innerq cont func parens1 parens2 rep2 rep3; do
        for fail in notfound isdir permdenied missingfile owncode syn1 synlast; do
            for wf in bare tilde cfwd cback escsp quotsp parens; do
                i=$((i + 1))
                local id
                id=$(printf '%s-%04d' "$src" $i)
                build "$shape" "$fail" "$wf"
                local ex
                ex=$(run_source "$src" "$id")
                [ $((i % 49)) -eq 0 ] && echo "$src: $i cases"
                printf '%s\thidden\t%s\t%s\t%s\t%s\t%s\t%s\n' "$id" "$src" "$shape" "$fail" "$wf" "$ex" "$WM" >>"$W/manifest.tsv"
            done
        done
    done
}

# a readable case: <id> <description> <exempt line prefix or -> - then the command runs with stderr to the case file
readable_case() {
    RID="$1"
    printf '%s\treadable\treadable\t%s\t-\t-\t%s\t%s\n' "$1" "$2" "$3" "$WM" >>"$W/manifest.tsv"
}

readable_source() {
    setup_env readable
    git init -q "$W/r"
    (cd "$W/r" && echo a >a.c && git add a.c && git commit -qm base)
    local n=0
    # hooks and scripts under such folders: lint output, then the script's own error
    for dir in "my repo" "Program Files (x86)/Tool" "project (1)" "OneDrive - Contoso/repo" "plain" "John Doe/x (old)"; do
        n=$((n + 1))
        local H="$W/$dir/hooks"
        mkdir -p "$H"
        local hp
        for fail in notfound missingfile exit isdir; do
            case "$fail" in
            notfound) body='nosuchlint13 --all' ;;
            missingfile) body='cat < /nonexistent13/lint.cfg' ;;
            exit) body='exit 1' ;;
            isdir) body='/usr/bin --x' ;;
            esac
            printf '#!/bin/sh\necho "src/a.c:3: error: missing semicolon" >&2\necho "1 problem (1 error, 0 warnings)" >&2\n%s\n' "$body" >"$H/pre-commit"
            chmod +x "$H/pre-commit"
            cp "$H/pre-commit" "$H/check.sh"
            for form in mixed windows; do
                if [ "$form" = mixed ]; then hp=$(cygpath -m "$H"); else hp=$(cygpath -w "$H"); fi
                readable_case "readable-hook-$n-$fail-$form" "hook under $dir ($fail, $form path)" "-"
                (cd "$W/r" && echo "$RID" >>a.c && git -c core.hooksPath="$hp" commit -qam m >/dev/null 2>"$W/cases/$RID.err")
                # a script the user's alias runs by its path (quoted: the path may hold a space)
                readable_case "readable-alias-$n-$fail-$form" "alias runs a script under $dir ($fail, $form path)" "-"
                git -C "$W/r" -c "alias.zz=!\"$hp/check.sh\"" zz >/dev/null 2>"$W/cases/$RID.err"
                readable_case "readable-aliassh-$n-$fail-$form" "alias runs sh <script> under $dir ($fail, $form path)" "-"
                git -C "$W/r" -c "alias.zz=!sh \"$hp/check.sh\"" zz >/dev/null 2>"$W/cases/$RID.err"
                # a credential helper that is a script file (its own error)
                readable_case "readable-helper-$n-$fail-$form" "credential helper script under $dir ($fail, $form path)" "-"
                printf 'protocol=https\nhost=127.0.0.1\n\n' | git -C "$W/r" -c "credential.helper=!\"$hp/check.sh\"" credential fill >/dev/null 2>"$W/cases/$RID.err"
            done
        done
        # ssh's configuration errors in a home under such a folder (ssh -F <the file>: never the real ~/.ssh)
        local S="$W/$dir/.ssh"
        mkdir -p "$S"
        printf 'Host *\n  UseKeychain yes\n' >"$S/config"
        for form in mixed windows; do
            local sp
            if [ "$form" = mixed ]; then sp=$(cygpath -m "$S/config"); else sp=$(cygpath -w "$S/config"); fi
            readable_case "readable-sshcfg-$n-$form" "ssh's configuration error under $dir ($form path)" "-"
            git -C "$W/r" -c "core.sshCommand=ssh -F \"$sp\" -o BatchMode=yes" ls-remote ssh://git@127.0.0.1:9/x.git >/dev/null 2>"$W/cases/$RID.err"
        done
    done
    # ordinary Git errors
    readable_case readable-git-notrepo "not a repository" "-"
    mkdir -p "$W/norepo"
    GIT_CEILING_DIRECTORIES="$WM" git -C "$W/norepo" status >/dev/null 2>"$W/cases/$RID.err"
    readable_case readable-git-pathspec "a pathspec that matches nothing" "-"
    git -C "$W/r" add nosuchfile13 >/dev/null 2>"$W/cases/$RID.err"
    readable_case readable-git-revision "an unknown revision" "-"
    git -C "$W/r" log nosuchrev13 >/dev/null 2>"$W/cases/$RID.err"
    readable_case readable-git-noremote "a remote that is no repository" "-"
    git -C "$W/r" fetch nosuchremote13 >/dev/null 2>"$W/cases/$RID.err"
    readable_case readable-git-sshrefused "ssh to a closed port" "-"
    git -C "$W/r" -c "core.sshCommand=ssh -F /dev/null -o BatchMode=yes" ls-remote ssh://git@127.0.0.1:9/x.git >/dev/null 2>"$W/cases/$RID.err"
    readable_case readable-git-username "no user name (prompts disabled)" "-"
    printf 'protocol=https\nhost=127.0.0.1\n\n' | git -C "$W/r" credential fill >/dev/null 2>"$W/cases/$RID.err"
    git -C "$W/r" checkout -q -- a.c
    git init -q --bare "$W/srv.git"
    git -C "$W/r" push -q "$W/srv.git" HEAD:main 2>/dev/null
    (cd "$W/r" && git checkout -qb b2 && echo b >a.c && git -c core.hooksPath=/nonexistent commit -qam b && git checkout -q main &&
        echo c >a.c && git -c core.hooksPath=/nonexistent commit -qam c)
    readable_case readable-git-conflict "a merge conflict" "-"
    git -C "$W/r" merge b2 >"$W/cases/$RID.err" 2>&1
    git -C "$W/r" merge --abort 2>/dev/null
    git -C "$W/r" push -q "$W/srv.git" b2:main 2>/dev/null
    readable_case readable-git-rejected "a rejected push" "-"
    git -C "$W/r" push "$W/srv.git" main:main >/dev/null 2>"$W/cases/$RID.err"
    printf '#!/bin/sh\necho "policy: commit message must reference a ticket" >&2\nnosuchpolicy13 --strict\n' >"$W/srv.git/hooks/pre-receive"
    chmod +x "$W/srv.git/hooks/pre-receive"
    readable_case readable-git-serverhook "a server's hook declines" "-"
    git -C "$W/r" push "$W/srv.git" main:other >/dev/null 2>"$W/cases/$RID.err"
    readable_case readable-git-badconfig "a bad configuration line" "-"
    printf '[core\n' >"$W/r/.git/config.bad"
    git -C "$W/r" config -f .git/config.bad --list >/dev/null 2>"$W/cases/$RID.err"
}

for s in $SOURCES; do
    if [ "$s" = readable ]; then
        readable_source &
    else
        hidden_source "$s" &
    fi
done
wait
echo "matrix done: $(cat "$ROOT"/*/manifest.tsv | wc -l) cases"
