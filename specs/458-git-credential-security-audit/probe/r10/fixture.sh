#!/bin/bash
# 458 review round 10: what the Git Client's command log keeps, end to end through the Debug gitclient.spl's
# test seam (seam.exe -> GcTest458Run: the plug-in's own GcRun, GcCommandText and log) - the keys round 10
# adds (submodule.<name>.update, imap.tunnel, instaweb.httpd, sendemail.smtpServer, a tool's path, secret
# names "key" / "auth" / "credentials"), a multi-line alias whose next line looks like an entry, a subsection
# with a space, Git 2.46's "config list" / "config get" forms and clone's -c / --config / submodule foreach.
# Counts the secrets in the log's entries (commands and outputs) and checks that ordinary values stay readable.
# Private Git environment, no server (the clone is of the local repository).
# usage: fixture.sh <folder with gitclient.spl> <work folder>   (seam.exe in <work folder>/../bin)
PLUG=$(cygpath -w "$1"); W="$2"
SEAM="${SEAM:-$W/../bin/seam.exe}"
GITEXE='C:\Program Files\Git\cmd\git.exe'
mkdir -p "$W/home"
export GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL="$W/gitconfig" HOME="$W/home" USERPROFILE="$(cygpath -w "$W/home")"
export GIT_TERMINAL_PROMPT=0
unset GIT_SSH GIT_SSH_COMMAND GIT_ASKPASS SSH_ASKPASS SSH_ASKPASS_REQUIRE
printf '[user]\n\tname = r10user\n\temail = r10@example.invalid\n[init]\n\tdefaultBranch = main\n' > "$GIT_CONFIG_GLOBAL"
seam() { # <dir> <class> <flags> <args...>
    local d="$1" c="$2" f="$3"; shift 3
    "$SEAM" "$PLUG\\gitclient.spl" "$GITEXE" "$(cygpath -w "$d")" "$c" "$f" - -- "$@"
}
R="$W/r10repo"
rm -rf "$R" "$W/r10clone"*; git init -q "$R"
git -C "$R" commit -q --allow-empty -m init
git -C "$R" config submodule.lib.update '!docker login -u bob -p r10SEK01 reg'
git -C "$R" config imap.tunnel 'openssl s_client -connect h:993 -pass pass:r10SEK02'
git -C "$R" config instaweb.httpd 'docker login -u bob -p r10SEK03'
git -C "$R" config sendemail.smtpServer '/usr/bin/msmtp -u bob -p r10SEK04'
git -C "$R" config openai.key 'r10SEK05'
git -C "$R" config foo.auth 'r10SEK06'
git -C "$R" config foo.credentials 'r10SEK07'
git -C "$R" config mergetool.bc.path 'C:/tools/r10SEK08/bc.exe'
git -C "$R" config alias.ml '!f() {
foo.bar -u bob -p r10SEK09
}; f'
git -C "$R" config 'diff.my drv.textconv' 'cmd -p r10SEK10'
git -C "$R" config http.https://h.example/.extraHeader 'Authorization: Basic r10SEK11'
git -C "$R" config remote.origin.url "https://h.example/x.git"
git -C "$R" config branch.main.merge refs/heads/main
secrets() { sed -n '/^log:/,$p' | grep -ao 'r10SEK[0-9]*' | wc -l; }
for q in "config|-z|--list" "config|--list" "config|list" "config|list|-z" "config|list|--show-origin" \
    "config|get|--regexp|^alias\\." "config|get|--all|--regexp|--show-names|^alias\\." "config|get|--all|openai.key" \
    "config|get|--url=https://h.example/x|http" "config|--get-urlmatch|http|https://h.example/x" \
    "clone|-c|core.sshCommand=plink -pw r10SEK21|.|../r10clone1" "clone|--config|alias.zz=!docker login -p r10SEK22|.|../r10clone2" \
    "clone|--config=imap.pass=r10SEK23|.|../r10clone3" "submodule|foreach|echo r10SEK24"; do
    IFS='|' read -ra qa <<< "$q"
    out=$(seam "$R" 0 512 "${qa[@]}")
    echo "$out" | sed -n '/^log:/,$p' | head -4
    echo "RESULT r10 ${qa[*]}: exit=$(echo "$out" | grep -ao '^exit=[0-9-]*' | cut -d= -f2) secrets-in-log=$(echo "$out" | secrets)"
done
# controls: ordinary values stay readable in the log (the old and the new listing)
for q in "config|-z|--list" "config|list"; do
    IFS='|' read -ra qa <<< "$q"
    log=$(seam "$R" 0 512 "${qa[@]}" | sed -n '/^log:/,$p')
    echo "RESULT r10 controls ${qa[*]}: user-name-readable=$(echo "$log" | grep -ac 'r10user') user-email-readable=$(echo "$log" | grep -ac 'r10@example.invalid') remote-url-readable=$(echo "$log" | grep -c 'https://h.example/x.git') branch-merge-readable=$(echo "$log" | grep -c 'refs/heads/main')"
done
