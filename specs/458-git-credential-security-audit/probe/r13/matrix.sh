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
# 458 review round 14 adds, at every source: (diag) a program that prints its own diagnostic first (1 or 3 lines,
# with and without "error:" / "warning:" words) on a line of its own before every shape or on the shape's first
# line ("vault13 v1; <line 1>"), failing as command not found / a syntax error on line 1 / on the last line;
# (phrase) a line of the command that holds a text like one of Git's phrases ("Executing: ", "error: ... '",
# "external filter '", "textconv command '", "fatal: ", "hint: ", "remote: ", "From ", "To ", a progress line)
# before or after the secret's line, as "echo <text> >&2" or as a here-document's line printed to stderr; and on
# the readable side hooks that run "bash -c '<cmd>' -- <args>", "sh -c '<cmd>' _", "xargs sh -c '<cmd>' _",
# "find -exec sh -c '<cmd>' {}", "sh -c '<cmd>' sh", "bash -c '<cmd>' bash" after their lint output.
# 458 review round 15 adds, at every source: (indirect) the program run indirectly on an earlier line ("command X",
# "${V:-X}", "P=X; $P", eval, a function) with "|| exit 1", "|| true" or no fallback, the literal program word on a
# later line, the secret on line 1 or on the indirect line; (crlf) the shapes with every line ending in CR, the last
# too; (lastscript) a command whose last line is a script file ("./check13.sh", "<folder>/check13.sh",
# "check13.sh") after a line that fails; a source "multi": several configured commands in one run - two credential
# helpers, an alias with a credential helper, an alias with core.sshCommand - whose commands are the same, share
# their last lines, one a suffix of the other, or differ; and on the readable side hooks / an alias that run a
# script named without a folder ("bash check13.sh": over-hidden, a documented limit - Exempt "*") or with "./".
# 458 review round 16 adds, at every source: (lastline) a command of several lines whose last line is no command's
# text for the old proofs - empty (a trailing LF, with CR too), a shell's name ("bash", "/usr/bin/bash", "/bin/sh",
# "exec /bin/bash"), "environment", a placeholder ("--", "-", "_"), a path ("/usr/bin/true", "/usr/bin/false get")
# - after a line that fails (command not found, with "|| exit 1", an unbound variable, a readonly variable);
# (gitlike) a line of the command like one of Git's own but not in its exact form (a diffstat line, a ref's flag
# before a command, "Cloning into ", "Updating ", "Total ", "Your branch ", "Switched to ", "*** ", a progress line
# with free text, " rename ", " 1 file changed") before the line that fails; (leadempty) a command that begins with
# an empty line; and on the readable side ssh's configuration with two bad options, a hook that runs a nested
# "bash -c" after its lint output, and Git's own lines before a script's error.
set -u
ROOT="$1"
shift
SOURCES="${*:-helper sshcmd sshenv clean textconv alias multi readable}"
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
    # (458 review round 14: the folder in bash's form - "C:/..." split PATH at its ':' and round 13's bare
    # "fails13" was never found)
    export PATH="$(cygpath -u "$W")/home/bin:$PATH"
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
    # (458 review round 14: the program with its own diagnostic - every line of it holds "locked13", no part of
    # the command)
    cat >"$W/home/bin/vault13" <<'EOV'
#!/bin/sh
case "$1" in
v1) echo "vault13: the vault is locked13, run vault13 unlock" >&2 ;;
v3) echo "vault13: the vault is locked13" >&2
    echo "  run 'vault13 unlock' first (locked13)" >&2
    echo "  then try again (locked13)" >&2 ;;
e1) echo "vault13: error: the vault is locked13" >&2 ;;
e3) echo "error: vault13: the store is locked13" >&2
    echo "vault13: error: no key (locked13)" >&2
    echo "warning: nothing was read (locked13)" >&2 ;;
esac
exit 3
EOV
    chmod +x "$W/home/bin/vault13"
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
    phrase)
        # (458 review round 14: PHTEXT before / after the secret's line, PHFORM echo or a here-document)
        local -a P
        if [ "$PHFORM" = echo ]; then P=("echo \"$PHTEXT\" >&2"); else P=("cat >&2 <<'E13'" "$PHTEXT" "E13"); fi
        if [ "$PHPOS" = before ]; then L=("${P[@]}" "export TOK=$T" "$Fp"); else L=("export TOK=$T" "${P[@]}" "$Fp"); fi
        ;;
    esac
    # (458 review round 14: the program with its own diagnostic, DIAG = its variant, DIAGAT = on a line of its own
    # before the shape or on the shape's first line)
    if [ -n "${DIAG:-}" ]; then
        if [ "$DIAGAT" = line ]; then L=("vault13 $DIAG" "${L[@]}"); else L[0]="vault13 $DIAG; ${L[0]}"; fi
    fi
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
    # 458 review round 14 (3): a program's own diagnostic before the echo, at every shape
    for shape in one two1 two2 three1 three2 three3 quoted innerq cont func parens1 parens2 rep2 rep3; do
        for DIAG in v1 v3 e1 e3; do
            for DIAGAT in line same; do
                for fail in notfound syn1 synlast; do
                    i=$((i + 1))
                    local id ex
                    id=$(printf '%s-%04d' "$src" $i)
                    build "$shape" "$fail" bare
                    ex=$(run_source "$src" "$id")
                    [ $((i % 49)) -eq 0 ] && echo "$src: $i cases"
                    printf '%s\thidden\t%s\t%s\t%s\t%s\t%s\t%s\n' "$id" "$src" "$shape+diag-$DIAG-$DIAGAT" "$fail" bare "$ex" "$WM" >>"$W/manifest.tsv"
                done
            done
        done
    done
    DIAG=""
    # 458 review round 14 (1, 2): a line of the command that holds a text like one of Git's phrases
    local -a texts=("Executing: deploy ph13" "error: failed to run command 'ph13" "external filter 'ph13" "textconv command 'ph13"
        "fatal: no way ph13" "hint: try again ph13" "remote: counting ph13" "From https://h/ph13" "To https://h/ph13"
        "Receiving objects:  50% (1/2), ph13")
    local t
    for t in 0 1 2 3 4 5 6 7 8 9; do
        PHTEXT="${texts[$t]}"
        for PHFORM in echo heredoc; do
            for PHPOS in before after; do
                for fail in notfound syn1 synlast; do
                    i=$((i + 1))
                    local id ex
                    id=$(printf '%s-%04d' "$src" $i)
                    build phrase "$fail" bare
                    ex=$(run_source "$src" "$id")
                    [ $((i % 49)) -eq 0 ] && echo "$src: $i cases"
                    printf '%s\thidden\t%s\t%s\t%s\t%s\t%s\t%s\n' "$id" "$src" "phrase-$t-$PHFORM-$PHPOS" "$fail" bare "$ex" "$WM" >>"$W/manifest.tsv"
                done
            done
        done
    done
    hidden_r15 "$src"
    hidden_r16 "$src"
}

# 458 review round 16: the forms that defeated round 15 (matrix.sh's header), at source $1; ids go on from $i
hidden_r16() {
    local src="$1" id ex last lay t k
    # (lastline) the command's last line: empty, a shell's name, "environment", a placeholder, a path
    local -a lasts=("" "bash" "/usr/bin/bash" "/bin/sh" "exec /bin/bash" "environment" "--" "-" "_" "/usr/bin/true" "/usr/bin/false get")
    for k in 0 1 2 3 4 5 6 7 8 9 10 11; do
        for lay in s1 s2 s3 s4; do
            local -a L
            case "$lay" in
            s1) L=("export TOK=$T" "nosuch13 --x") ;;
            s2) L=("nosuch13 --token=$T || exit 1") ;;
            s3) L=("set -u" "export TOK=$T; echo \"\$UNDEF13\"") ;;
            s4) L=("export TOK=$T; UID=1") ;;
            esac
            if [ "$k" -eq 11 ]; then
                # (an empty last line after CR line ends: "<line>\r\n...\r\n")
                CMD=$(printf '%s\r\n' "${L[@]}")
                CMD="${CMD%$'\r'}"$'\r'$'\n'
                last=crlf-empty
            else
                CMD=$(printf '%s\n' "${L[@]}")$'\n'"${lasts[$k]}"
                last="${lasts[$k]:-empty}"
            fi
            i=$((i + 1))
            id=$(printf '%s-%04d' "$src" $i)
            ex=$(run_source "$src" "$id" </dev/null)
            printf '%s\thidden\t%s\t%s\t%s\t%s\t%s\t%s\n' "$id" "$src" "lastline-$lay-$(printf '%s' "$last" | tr ' /' '_.')" notfound bare "$ex" "$WM" >>"$W/manifest.tsv"
        done
    done
    # (gitlike) a line like one of Git's own, not in its exact form, before the line that fails
    # (the text is the command's line itself - bash may fail on it too: one more echo)
    local -a texts=("  printf %s $T | 2>/dev/null tee /dev/null" " ! printf %s $T >/dev/null" "Cloning into $T" "Updating $T"
        "Total $T" "Your branch $T" "Switched to $T" "*** $T" "Counting objects: 5, $T" " rename $T" " 1 file changed $T"
        " * [x] printf %s $T >/dev/null")
    for t in 0 1 2 3 4 5 6 7 8 9 10 11; do
        for lay in g1 g2; do
            local -a L
            case "$lay" in
            g1) L=("${texts[$t]}" "nosuch13 --x") ;;
            g2) L=("${texts[$t]}" "nosuch13 --x )") ;;
            esac
            CMD=$(printf '%s\n' "${L[@]}")
            i=$((i + 1))
            id=$(printf '%s-%04d' "$src" $i)
            ex=$(run_source "$src" "$id" </dev/null)
            printf '%s\thidden\t%s\t%s\t%s\t%s\t%s\t%s\n' "$id" "$src" "gitlike-$t" "$lay" bare "$ex" "$WM" >>"$W/manifest.tsv"
        done
    done
    # (leadempty) the command begins with an empty line
    for lay in e1 e2; do
        for fail in notfound synlast; do
            local -a L
            case "$lay" in
            e1) L=("" "  nosuch13 --token=$T") ;;
            e2) L=("" "export TOK=$T" "nosuch13 --x") ;;
            esac
            [ "$fail" = synlast ] && L[$((${#L[@]} - 1))]="${L[$((${#L[@]} - 1))]} )"
            CMD=$(printf '%s\n' "${L[@]}")
            CMD=$'\n'"${CMD#$'\n'}"
            i=$((i + 1))
            id=$(printf '%s-%04d' "$src" $i)
            ex=$(run_source "$src" "$id" </dev/null)
            printf '%s\thidden\t%s\t%s\t%s\t%s\t%s\t%s\n' "$id" "$src" "leadempty-$lay" "$fail" bare "$ex" "$WM" >>"$W/manifest.tsv"
        done
    done
}

# 458 review round 15: the dimensions that defeated round 14 (matrix.sh's header), at source $1; ids go on from $i
hidden_r15() {
    local src="$1" id ex form fb lay shape fail k
    printf '#!/bin/sh\nexit 0\n' >"$W/home/bin/check13.sh"
    chmod +x "$W/home/bin/check13.sh"
    cp "$W/home/bin/check13.sh" "$W/r/check13.sh"
    # (indirect) the program run indirectly on an earlier line, the literal word on a later one
    for form in command default var eval func; do
        local ind
        case "$form" in
        command) ind='command nosuch13' ;;
        default) ind='"${V13:-nosuch13}"' ;;
        var) ind='P13=nosuch13; $P13' ;;
        eval) ind='eval nosuch13' ;;
        func) ind='g13() { nosuch13 "$@"; }; g13' ;;
        esac
        for fb in exit none true; do
            local tail=""
            case "$fb" in
            exit) tail=" || exit 1" ;;
            true) tail=" || true" ;;
            esac
            for lay in s1 s2 s3; do
                local -a L
                case "$lay" in
                s1) L=("export TOK=$T" "$ind --y$tail" "nosuch13 --x") ;;
                s2) L=("$ind --token=$T$tail" "echo ok13" "nosuch13") ;;
                s3) L=("export TOK=$T" ": mid" "$ind --y$tail" ": after" "nosuch13 --x") ;;
                esac
                CMD=$(printf '%s\n' "${L[@]}")
                i=$((i + 1))
                id=$(printf '%s-%04d' "$src" $i)
                ex=$(run_source "$src" "$id")
                printf '%s\thidden\t%s\t%s\t%s\t%s\t%s\t%s\n' "$id" "$src" "indirect-$form-$fb-$lay" notfound bare "$ex" "$WM" >>"$W/manifest.tsv"
            done
        done
    done
    # (crlf) every line of the command ends in CR, the last too
    for shape in one two1 two2 three1 three2 three3 quoted innerq cont func parens1 parens2 rep2 rep3 crword crword1; do
        for fail in notfound synlast; do
            case "$shape" in
            crword)
                local -a L=("export TOK=$T" "nosuch13")
                [ "$fail" = synlast ] && L[1]="nosuch13 )"
                CMD=$(printf '%s\r\n' "${L[@]}")
                ;;
            crword1)
                local -a L=("nosuch13 --token=$T" "nosuch13")
                [ "$fail" = synlast ] && L[1]="nosuch13 )"
                CMD=$(printf '%s\r\n' "${L[@]}")
                ;;
            *)
                build "$shape" "$fail" bare
                CMD=$(printf '%s\n' "$CMD" | sed 's/$/\r/')
                ;;
            esac
            CMD="${CMD%$'\r'}"$'\r' # (bash's $(...) dropped the last line's CR with the newline after it)
            i=$((i + 1))
            id=$(printf '%s-%04d' "$src" $i)
            ex=$(run_source "$src" "$id")
            printf '%s\thidden\t%s\t%s\t%s\t%s\t%s\t%s\n' "$id" "$src" "crlf-$shape" "$fail" bare "$ex" "$WM" >>"$W/manifest.tsv"
        done
    done
    # (lastscript) the command's last line is a script file, an earlier line fails
    for form in dot folder bare; do
        local sc
        case "$form" in
        dot) sc='./check13.sh' ;;
        folder) sc="$WM/home/bin/check13.sh" ;;
        bare) sc='check13.sh' ;;
        esac
        for lay in s1 s2 s3; do
            local -a L
            case "$lay" in
            s1) L=("export TOK=$T" "nosuch13 --x" "$sc") ;;
            s2) L=("nosuch13 --token=$T" "$sc") ;;
            s3) L=("export TOK=$T" "nosuch13 --x || true" "$sc --y") ;;
            esac
            CMD=$(printf '%s\n' "${L[@]}")
            i=$((i + 1))
            id=$(printf '%s-%04d' "$src" $i)
            ex=$(run_source "$src" "$id")
            printf '%s\thidden\t%s\t%s\t%s\t%s\t%s\t%s\n' "$id" "$src" "lastscript-$form-$lay" notfound bare "$ex" "$WM" >>"$W/manifest.tsv"
        done
    done
}

# 458 review round 15: several configured commands in one run (source "multi")
multi_source() {
    setup_env multi
    git init -q "$W/r"
    (cd "$W/r" && echo base >a.dat && git add a.dat && git commit -qm base)
    local i=0 rel combo fail A B id ex
    for rel in same sharelast suffixfirst lastonly lastarg different secondsecret; do
        for fail in notfound synlast; do
            case "$rel" in
            same) A=$'export TOK='$T$'\nnosuch13' B="$A" ;;
            sharelast) A=$'export TOK='$T$'\nexport U13=x\nnosuch13' B=$'export U13=x\nnosuch13' ;;
            suffixfirst) A=$'export U13=x\nnosuch13' B=$'export TOK='$T$'\nexport U13=x\nnosuch13' ;;
            lastonly) A=$'export TOK='$T$'\nnosuch13' B='nosuch13' ;;
            lastarg) A=$'export TOK='$T$'\nnosuch13' B='nosuch13 --verbose' ;;
            different) A=$'export TOK='$T$'\nnosuch13 --x' B='other13 --y' ;;
            secondsecret) A='nosuch13' B=$'export TOK='$T$'\nnosuch13' ;;
            esac
            if [ "$fail" = synlast ]; then
                A="$A )"
                B="$B )"
            fi
            for combo in helpers aliashelper aliasssh; do
                i=$((i + 1))
                id=$(printf 'multi-%04d' $i)
                local err="$W/cases/$id.err"
                case "$combo" in
                helpers)
                    printf 'protocol=https\nhost=127.0.0.1\n\n' | git -C "$W/r" -c "credential.helper=!$A" -c "credential.helper=!$B" credential fill >/dev/null 2>"$err"
                    ;;
                aliashelper)
                    git -C "$W/r" -c "credential.helper=!$B" -c "alias.zz=!$A"$'\n'"printf 'protocol=https\\nhost=127.0.0.1\\n\\n' | git credential fill >/dev/null" zz >/dev/null 2>"$err"
                    ;;
                aliasssh)
                    git -C "$W/r" -c ssh.variant=ssh -c "core.sshCommand=$B" -c "alias.zz=!$A"$'\n'"git ls-remote ssh://git@127.0.0.1:9/x.git >/dev/null" zz >/dev/null 2>"$err"
                    ;;
                esac
                ex=$?
                printf '%s\thidden\tmulti\t%s\t%s\tbare\t%s\t%s\n' "$id" "$combo-$rel" "$fail" "$ex" "$WM" >>"$W/manifest.tsv"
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
    # 458 review round 14 (4): hooks that run a command through a shell with a placeholder for $0 - after their
    # lint output
    local HK="$W/idiom hooks"
    mkdir -p "$HK"
    local idiom fail cmd run
    for idiom in bashdash shunder xargs findexec shsh bashbash; do
        for fail in notfound missingfile; do
            case "$fail" in
            notfound) cmd='shellcheck13' ;;
            missingfile) cmd='cat < /nonexistent13/lint.cfg' ;;
            esac
            case "$idiom" in
            bashdash) run="bash -c '$cmd \"\$@\"' -- a.c" ;;
            shunder) run="sh -c '$cmd \"\$@\"' _ a.c" ;;
            xargs) run="printf 'a.c\\0' | xargs -0 sh -c '$cmd \"\$@\"' _" ;;
            findexec) run="find . -maxdepth 1 -name a.c -exec sh -c '$cmd \"\$0\"' {} \\;" ;;
            shsh) run="sh -c '$cmd \"\$@\"' sh a.c" ;;
            bashbash) run="bash -c '$cmd \"\$@\"' bash a.c" ;;
            esac
            printf '#!/bin/sh\necho "src/a.c:3: error: missing semicolon" >&2\necho "1 problem (1 error, 0 warnings)" >&2\n%s\n' "$run" >"$HK/pre-commit"
            chmod +x "$HK/pre-commit"
            # (the shell's own echo line - "--: line 1: ..." - is hidden as every shell's echo is: its $0 is a
            # placeholder or a shell's name; the lint output before it stays)
            local ex=-
            case "$idiom" in
            bashdash) ex='--: line ' ;;
            shunder | xargs) ex='_: line ' ;;
            shsh) ex='sh: line ' ;;
            bashbash) ex='bash: line ' ;;
            esac
            readable_case "readable-idiom-$idiom-$fail" "hook runs $idiom ($fail)" "$ex"
            (cd "$W/r" && echo "$RID" >>a.c && git -c core.hooksPath="$(cygpath -m "$HK")" commit -qam m >/dev/null 2>"$W/cases/$RID.err")
        done
    done
    # 458 review round 15 (4): a hook / an alias that runs a script named without a folder ("bash lint13.sh":
    # over-hidden, a documented limit - Exempt "*": every line may change) or with "./" (readable)
    printf '#!/bin/sh\necho "src/a.c:3: error: missing semicolon" >&2\necho "1 problem (1 error, 0 warnings)" >&2\nnosuchlint13 --all\n' >"$W/r/lint13.sh"
    printf '#!/bin/sh\necho "src/a.c:3: error: missing semicolon" >&2\ncat < /nonexistent13/lint.cfg\n' >"$W/r/lint13b.sh"
    local HK2="$W/r15 hooks" k=0 how exm
    mkdir -p "$HK2"
    for how in "bash lint13.sh" "sh lint13.sh" "bash ./lint13.sh" "sh ./lint13.sh" "bash lint13b.sh" "bash ./lint13b.sh"; do
        k=$((k + 1))
        printf '#!/bin/sh\n%s\n' "$how" >"$HK2/pre-commit"
        chmod +x "$HK2/pre-commit"
        case "$how" in
        *" ./"*) exm=- ;;
        *) exm='*' ;;
        esac
        readable_case "readable-r15hook-$k" "hook runs $how" "$exm"
        (cd "$W/r" && echo "$RID" >>a.c && git -c core.hooksPath="$(cygpath -m "$HK2")" commit -qam m >/dev/null 2>"$W/cases/$RID.err")
        readable_case "readable-r15alias-$k" "alias runs $how" "$exm"
        git -C "$W/r" -c "alias.zz=!$how" zz >/dev/null 2>"$W/cases/$RID.err"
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
    # 458 review round 16: ssh's configuration with two bad options (the first one's echo is hidden by the second:
    # the final rule's cost), a hook that runs a nested "bash -c" after its lint output (its output hidden: the
    # cost), Git's own lines before a script's error (they stay)
    local S2="$W/John Doe/.ssh2"
    mkdir -p "$S2"
    printf 'Host *\n  UseKeychain yes\n  AddKeysToAgentX yes\n' >"$S2/config"
    readable_case readable-r16-sshcfg2 "ssh's configuration with two bad options" "-"
    git -C "$W/r" -c "core.sshCommand=ssh -F \"$(cygpath -m "$S2/config")\" -o BatchMode=yes" ls-remote ssh://git@127.0.0.1:9/x.git >/dev/null 2>"$W/cases/$RID.err"
    local HK3="$W/r16 hooks"
    mkdir -p "$HK3"
    printf '#!/bin/sh\necho "src/a.c:3: error: missing semicolon" >&2\nbash -c '"'"'echo "lint: 1 file checked" >&2; nosuchlint16 --all'"'"'\n' >"$HK3/pre-commit"
    chmod +x "$HK3/pre-commit"
    readable_case readable-r16-nested "hook runs a nested bash -c after its lint output" "bash: line "
    (cd "$W/r" && echo "$RID" >>a.c && git -c core.hooksPath="$(cygpath -m "$HK3")" commit -qam m >/dev/null 2>"$W/cases/$RID.err")
    printf '#!/bin/sh\necho "warning: the index is stale" >&2\necho "hint: run make lint" >&2\necho "error: 1 problem" >&2\nnosuchlint16 --all\n' >"$HK3/pre-commit"
    readable_case readable-r16-gitlines "hook prints Git-form lines, then its script's error" "-"
    (cd "$W/r" && echo "$RID" >>a.c && git -c core.hooksPath="$(cygpath -m "$HK3")" commit -qam m >/dev/null 2>"$W/cases/$RID.err")
}

for s in $SOURCES; do
    if [ "$s" = readable ]; then
        readable_source &
    elif [ "$s" = multi ]; then
        multi_source &
    else
        hidden_source "$s" &
    fi
done
wait
echo "matrix done: $(cat "$ROOT"/*/manifest.tsv | wc -l) cases"
