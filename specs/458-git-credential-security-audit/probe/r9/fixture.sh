#!/bin/bash
# 458 review round 9 (R8-S1): what the Git Client's command log keeps of a command key's value, end to end
# through the Debug gitclient.spl's test seam (seam.exe -> GcTest458Run: the plug-in's own GcRun and log).
# A local repository (no server) whose configuration holds the reviewer's 15 forms of a secret in a command
# under alias.* and core.sshCommand; the plug-in reads it as it does (config -z --list, --list, --get-regexp,
# --get) and runs commands whose own arguments carry such a value ("-c core.sshCommand=...", "config alias.x
# <value>"). Counts the secrets in the log's entries (commands and outputs) and checks that ordinary values
# stay readable.
# usage: fixture.sh <folder with gitclient.spl> <work folder>   (seam.exe in <work folder>/../bin)
PLUG=$(cygpath -w "$1"); W="$2"
SEAM="${SEAM:-$W/../bin/seam.exe}"
GITEXE='C:\Program Files\Git\cmd\git.exe'
mkdir -p "$W/home"
export GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL="$W/gitconfig" HOME="$W/home" USERPROFILE="$(cygpath -w "$W/home")"
export GIT_TERMINAL_PROMPT=0
unset GIT_SSH GIT_SSH_COMMAND GIT_ASKPASS SSH_ASKPASS SSH_ASKPASS_REQUIRE
printf '[user]\n\tname = r9user\n\temail = r9@example.invalid\n[init]\n\tdefaultBranch = main\n' > "$GIT_CONFIG_GLOBAL"
seam() { # <dir> <class> <flags> <args...>
    local d="$1" c="$2" f="$3"; shift 3
    "$SEAM" "$PLUG\\gitclient.spl" "$GITEXE" "$(cygpath -w "$d")" "$c" "$f" - -- "$@"
}
R="$W/r9repo"
rm -rf "$R"; git init -q "$R"
forms=("!docker login -u bob -p r9SEKRET01" "!az login -u bob -p r9SEKRET02" "!curl -H 'X-Password: r9SEKRET03' https://h"
    "!curl -H 'X-Secret: r9SEKRET04' https://h" "!export AWS_SECRET_ACCESS_KEY=r9SEKRET05; aws s3 ls" "!OPENAI_API_KEY=r9SEKRET06 tool"
    "!export GH_PAT=r9SEKRET07" "!curl 'https://api.example/x?api_key=r9SEKRET08'" "!curl 'https://api.example/x?key=r9SEKRET09'"
    "!tool --key r9SEKRET10" "!tool --pat r9SEKRET11" "!tool --credentials bob:r9SEKRET12" "!smbclient //h/s -U bob%r9SEKRET13"
    "!curl -u :r9SEKRET14 https://h" "!openssl enc -d -k r9SEKRET15")
i=0
for f in "${forms[@]}"; do
    i=$((i + 1))
    git -C "$R" config "alias.f$i" "$f"
done
git -C "$R" config core.sshCommand "plink -batch -hostkey x -pw r9SEKRET16"
git -C "$R" config remote.origin.url "https://h.example/x.git"
git -C "$R" config branch.main.merge refs/heads/main
secrets() { sed -n '/^log:/,$p' | grep -ao 'r9SEKRET[0-9]*' | wc -l; }
for q in "config|-z|--list" "config|--list" "config|--get-regexp|^alias\\." "config|-z|--get-regexp|^core\\.sshcommand\$" \
    "config|--get|alias.f5" "config|--get|core.sshCommand" \
    "-c|core.sshCommand=plink -pw r9SEKRET17|status|--short" "-c|alias.zz=!docker login -p r9SEKRET18|status|--short" \
    "config|alias.f16|!tool --pat r9SEKRET19" "config|set|alias.f17|!tool --pat r9SEKRET20"; do
    IFS='|' read -ra qa <<< "$q"
    out=$(seam "$R" 0 512 "${qa[@]}")
    echo "$out" | sed -n '/^log:/,$p' | sed 's/|/\n      /g' | grep -a "log:\|alias\.f1\b\|alias\.f1\$\|sshcommand\|user\.name\|remote\.origin\.url\|branch\.main" | head -6
    echo "RESULT r9 ${qa[*]}: exit=$(echo "$out" | grep -ao '^exit=[0-9-]*' | cut -d= -f2) secrets-in-log=$(echo "$out" | secrets)"
done
# controls: ordinary values stay readable in the log
out=$(seam "$R" 0 512 config -z --list)
log=$(echo "$out" | sed -n '/^log:/,$p')
echo "RESULT r9 controls: user-name-readable=$(echo "$log" | grep -ac 'r9user') remote-url-readable=$(echo "$log" | grep -c 'https://h.example/x.git') branch-merge-readable=$(echo "$log" | grep -c 'refs/heads/main')"
