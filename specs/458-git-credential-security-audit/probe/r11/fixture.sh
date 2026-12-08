#!/bin/bash
# 458 review round 11: what the Git Client keeps of Git's error output when a configured command fails (S1) -
# end to end through the Debug gitclient.spl's test seam (seam.exe -> GcTest458Run: the plug-in's own GcRun,
# its command log - "  err:" - and the run's message - "message:"), and what its log keeps of a "git config"
# read with Git's options before "config" (N2: "-c <k>=<v> config --get ...", "-C <dir> config ...").
# A clean filter with a syntax error / a missing program, a core.sshCommand with a syntax error / a missing
# program (to 127.0.0.1; the command fails before any connection), a credential helper that says "quit" and
# one with a syntax error (a local HTTP server on 127.0.0.1 that answers 401). Counts the secrets in the log's
# entries and the message ("secrets-in-log"; a plug-in before round 11 printed neither "  err:" nor
# "message:") and in Git's raw stderr the seam prints before them ("echoed-by-git": the row reaches the echo);
# the controls check that ordinary errors and values stay readable.
# Private Git environment. usage: fixture.sh <folder with gitclient.spl> <work folder>  (seam.exe in <work>/../bin)
PLUG=$(cygpath -w "$1"); W="$2"
SEAM="${SEAM:-$W/../bin/seam.exe}"
GITEXE='C:\Program Files\Git\cmd\git.exe'
mkdir -p "$W/home"
export GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL="$W/gitconfig" HOME="$W/home" USERPROFILE="$(cygpath -w "$W/home")"
export GIT_TERMINAL_PROMPT=0 GCM_INTERACTIVE=never
unset GIT_SSH GIT_SSH_COMMAND GIT_ASKPASS SSH_ASKPASS SSH_ASKPASS_REQUIRE
printf '[user]\n\tname = r11user\n\temail = r11@example.invalid\n[init]\n\tdefaultBranch = main\n' > "$GIT_CONFIG_GLOBAL"
seam() { # <dir> <class> <flags> <args...>
    local d="$1" c="$2" f="$3"; shift 3
    "$SEAM" "$PLUG\\gitclient.spl" "$GITEXE" "$(cygpath -w "$d")" "$c" "$f" - -- "$@"
}
secrets() { sed -n '/^log:/,$p' | grep -ao 'r11SEK[0-9]*' | wc -l; }
row() { # <name> <dir> <class> <flags> <args...>
    local n="$1"; shift
    local out; out=$(seam "$@")
    echo "$out" | sed -n '/^log:/,$p' | head -12
    echo "RESULT r11 $n: exit=$(echo "$out" | grep -ao '^exit=[0-9-]*' | cut -d= -f2) secrets-in-log=$(echo "$out" | secrets) echoed-by-git=$(echo "$out" | sed -n '/^stderr:/,/^log:/p' | grep -ao 'r11SEK[0-9]*' | wc -l)"
}
R="$W/r11repo"
rm -rf "$R"; git init -q "$R"
echo '*.t filter=sek' > "$R/.gitattributes"; echo a > "$R/a.t"
git -C "$R" add .gitattributes; git -C "$R" commit -q -m init
git -C "$R" config openai.key 'r11SEK21'
git -C "$R" config alias.x '!docker login -u bob -p r11SEK22'
git -C "$R" config core.sshCommand 'sshpass -p r11SEK23 ssh (' # (read by the ls-remote rows below only)
# S1: a clean filter
git -C "$R" config filter.sek.clean 'sed -e s/r11SEK01/x/ ('
row "filter-syntax (add)" "$R" 2 512 add a.t
git -C "$R" config filter.sek.clean 'nonexistent-clean --pw r11SEK02'
git -C "$R" config filter.sek.required true
row "filter-missing (add)" "$R" 2 512 add a.t
git -C "$R" config --unset filter.sek.required; git -C "$R" config --unset filter.sek.clean
# S1: core.sshCommand (the repository's)
row "sshcommand-syntax (ls-remote)" "$R" 1 516 ls-remote ssh://127.0.0.1/x
git -C "$R" config core.sshCommand 'nonexistent-ssh -pw r11SEK04'
row "sshcommand-missing (ls-remote)" "$R" 1 516 ls-remote ssh://127.0.0.1/x
git -C "$R" config --unset core.sshCommand
# S1: credential helpers against a local server that asks for credentials
PORTF="$W/port.txt"; rm -f "$PORTF"
python -I -c "
import http.server, sys
class H(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(401); self.send_header('WWW-Authenticate', 'Basic realm=\"r11\"'); self.send_header('Content-Length', '0'); self.end_headers()
    def log_message(self, *a): pass
s = http.server.HTTPServer(('127.0.0.1', 0), H)
open(sys.argv[1], 'w').write(str(s.server_address[1]))
s.timeout = 1
import time; end = time.time() + 120
while time.time() < end: s.handle_request()
" "$(cygpath -w "$PORTF")" &
SRV=$!
for i in $(seq 1 50); do [ -s "$PORTF" ] && break; sleep 0.1; done
PORT=$(cat "$PORTF")
git -C "$R" config credential.helper '!f() { echo quit=1; }; f --token r11SEK05'
row "helper-quit (ls-remote http)" "$R" 1 516 ls-remote "http://127.0.0.1:$PORT/x"
git -C "$R" config credential.helper '!f() { echo username=bob; echo password=r11SEK06; ; f'
row "helper-syntax (ls-remote http)" "$R" 1 516 ls-remote "http://127.0.0.1:$PORT/x"
git -C "$R" config --unset credential.helper
kill $SRV 2>/dev/null
# N2: Git's options before "config"
row "-c config --get openai.key" "$R" 0 512 -c x.y=z config --get openai.key
row "-c config --list" "$R" 0 512 -c x.y=z config --list
row "-C config get alias.x" "$W" 0 512 -C "$(cygpath -w "$R")" config get alias.x
# controls
out=$(seam "$R" 0 512 -c x.y=z config --get user.name | sed -n '/^log:/,$p')
echo "RESULT r11 controls: user-name-readable=$(echo "$out" | grep -c 'out: r11user')"
out=$(seam "$R" 1 516 ls-remote "$(cygpath -w "$W")\\nonexistent-repo" | sed -n '/^log:/,$p')
echo "$out" | head -8
echo "RESULT r11 controls: not-a-repository-readable=$(echo "$out" | grep -c 'does not appear to be a git repository')"
