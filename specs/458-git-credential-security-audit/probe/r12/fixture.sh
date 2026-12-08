#!/bin/bash
# 458 review round 12: end to end through the Debug gitclient.spl's test seam (seam.exe -> GcTest458Run: the
# plug-in's own GcRun, its command log - "  err:" - and the run's message - "message:"), Git 2.51.1 for Windows:
# - SHOULD 4: a clean filter whose command goes on over two lines and holds a quote on the first one
#   ("sh -c 'cat >/dev/null'<LF>curl -s -u bob:<secret> http://127.0.0.1:1/ ; exit 1"): Git prints
#   "error: external filter '<command>' failed 1" over two lines - the secret must not reach the log or the message;
# - SHOULD 1: a commit-msg hook in a repository under a folder with a space ("my repo") runs a script that prints
#   lint output and then fails ("<path>/scripts/check.sh: line 2: nosuchtool_y: command not found"): the lint
#   output, the script's path and its error stay readable; 458 review round 16 (the maintainer's final rule): the
#   lint output before the script's echo and the echo's failed word are hidden - the accepted cost; expected now
#   lint-readable=0 script-error-readable=0 script-path-readable=2 ("<path>/scripts/check.sh: line 3: ***: command
#   not found" in the log and the message) hidden-lines=4;
# - SHOULD 2: ssh's message about its configuration file in a home folder with a space ("John Doe/.ssh/config:
#   line 2: Bad configuration option: usekeychain") stays readable.
# Private Git environment, 127.0.0.1 only (a closed port). usage: fixture.sh <folder with gitclient.spl> <work folder>
# (seam.exe - probe/g4/seam.cpp - with its .manifest in <work>/../bin)
PLUG=$(cygpath -w "$1"); W="$2"
SEAM="${SEAM:-$W/../bin/seam.exe}"
GITEXE='C:\Program Files\Git\cmd\git.exe'
mkdir -p "$W/home"
export GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL="$W/gitconfig" HOME="$W/home" USERPROFILE="$(cygpath -w "$W/home")"
export GIT_TERMINAL_PROMPT=0 GCM_INTERACTIVE=never
unset GIT_SSH GIT_SSH_COMMAND GIT_ASKPASS SSH_ASKPASS SSH_ASKPASS_REQUIRE
printf '[user]\n\tname = r12user\n\temail = r12@example.invalid\n[init]\n\tdefaultBranch = main\n' > "$GIT_CONFIG_GLOBAL"
seam() { # <dir> <class> <flags> <args...>
    local d="$1" c="$2" f="$3"; shift 3
    "$SEAM" "$PLUG\\gitclient.spl" "$GITEXE" "$(cygpath -w "$d")" "$c" "$f" - -- "$@"
}
logpart() { sed -n '/^log:/,$p'; }
R="$W/my repo/r12repo"
rm -rf "$W/my repo"; mkdir -p "$W/my repo"; git init -q "$R"
echo '*.t filter=sek' > "$R/.gitattributes"; echo a > "$R/a.t"
git -C "$R" add .gitattributes; git -C "$R" commit -q -m init
# SHOULD 4
git -C "$R" config filter.sek.clean "sh -c 'cat >/dev/null'
curl -s -u bob:r12SEK01 http://127.0.0.1:1/ ; exit 1"
git -C "$R" config filter.sek.required true
out=$(seam "$R" 2 512 add a.t)
echo "$out" | logpart | head -14
echo "RESULT r12 filter-two-lines (add): exit=$(echo "$out" | grep -ao '^exit=[0-9-]*' | cut -d= -f2) secrets-in-log=$(echo "$out" | logpart | grep -ao 'r12SEK01' | wc -l) echoed-by-git=$(echo "$out" | sed -n '/^stderr:/,/^log:/p' | grep -ao 'r12SEK01' | wc -l)"
git -C "$R" config --unset filter.sek.required; git -C "$R" config --unset filter.sek.clean
# SHOULD 1
mkdir -p "$R/scripts"
printf '#!/bin/sh\necho "src/a.js: 3 problems (3 errors, 0 warnings)"\nnosuchtool_y --fix\n' > "$R/scripts/check.sh"
printf '#!/bin/sh\nsh "$(git rev-parse --show-toplevel)/scripts/check.sh"\n' > "$R/.git/hooks/commit-msg"
chmod +x "$R/.git/hooks/commit-msg"
echo b > "$R/b.txt"; git -C "$R" add b.txt
out=$(seam "$R" 2 512 commit -m r12)
echo "$out" | logpart | head -14
lg=$(echo "$out" | logpart)
echo "RESULT r12 hook-script-in-my-repo (commit): exit=$(echo "$out" | grep -ao '^exit=[0-9-]*' | cut -d= -f2) lint-readable=$(echo "$lg" | grep -c 'src/a.js: 3 problems') script-error-readable=$(echo "$lg" | grep -c 'my repo/r12repo/scripts/check.sh: line 3: nosuchtool_y: command not found') script-path-readable=$(echo "$lg" | grep -c 'my repo/r12repo/scripts/check.sh: line 3: \*\*\*: command not found') hidden-lines=$(echo "$lg" | grep -c '\*\*\*')"
rm -f "$R/.git/hooks/commit-msg"
# SHOULD 2
H2="$W/John Doe"; mkdir -p "$H2/.ssh"
printf 'Host *\n  UseKeychain yes\n' > "$H2/.ssh/config"
out=$(HOME="$H2" seam "$R" 1 516 ls-remote ssh://127.0.0.1:1/x)
echo "$out" | logpart | head -10
lg=$(echo "$out" | logpart)
echo "RESULT r12 ssh-config-in-John-Doe (ls-remote): exit=$(echo "$out" | grep -ao '^exit=[0-9-]*' | cut -d= -f2) ssh-message-raw=$(echo "$out" | sed -n '/^stderr:/,/^log:/p' | grep -c 'Bad configuration option') ssh-message-readable=$(echo "$lg" | grep -c 'John Doe/.ssh/config: line 2: Bad configuration option: usekeychain') hidden-lines=$(echo "$lg" | grep -c '\*\*\*')"
