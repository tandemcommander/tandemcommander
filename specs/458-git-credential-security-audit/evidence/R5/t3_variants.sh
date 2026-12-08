# R5 T3: which ssh command lines send empty passwords when the askpass answers nothing (exit 1):
#  A GIT_SSH_COMMAND="ssh -o BatchMode=yes"               (GcRun without a session: the 457 fix)
#  B GIT_SSH_COMMAND="ssh -o KbdInteractiveAuthentication=no"  (SshAsk with a session, the answer
#    ok=0 - an abandoned question, a background session)
#  C core.sshCommand=ssh (the user chose the command: GcMayRunSsh returns false / "chosen")
#  D core.sshCommand=Windows OpenSSH (a common Windows setting, for the Windows ssh-agent)
R5=/c/Users/pavel/AppData/Local/Temp/claude/s/475274651813/scratchpad/audit/R5
. "$R5/env.sh"
mkdir -p "$R5/home/.ssh"
cp "$R5/home/.ssh/known_hosts" "$R5/home/.ssh/known_hosts.win" 2>/dev/null
URL=ssh://alice@127.0.0.1:22922/repo.git
run() {
  : > "$R5/srv.log"
  echo "== $1"
  shift
  timeout 60 "$@" 2>&1 | grep -v "post-quantum\|store now\|pq.html"
  echo "   attempts: $(grep -c 'PASSWORD\|KBD-INT' "$R5/srv.log")  empty: $(grep -c "password=''\|responses=\[''\]" "$R5/srv.log")"
}
run "A BatchMode=yes" env GIT_SSH_COMMAND="ssh -o BatchMode=yes" git ls-remote $URL
run "B KbdInteractiveAuthentication=no" env GIT_SSH_COMMAND="ssh -o KbdInteractiveAuthentication=no" git ls-remote $URL
run "C core.sshCommand=ssh" git -c core.sshCommand=ssh ls-remote $URL
WINSSH='C:/Windows/System32/OpenSSH/ssh.exe -o IdentityAgent=none -o IdentitiesOnly=yes -o UserKnownHostsFile=C:/Users/pavel/AppData/Local/Temp/claude/s/475274651813/scratchpad/audit/R5/home/.ssh/known_hosts'
run "D core.sshCommand=Windows OpenSSH 9.5" git -c "core.sshCommand=$WINSSH" ls-remote $URL
run "E Windows OpenSSH, SSH_ASKPASS unset (control)" env -u SSH_ASKPASS -u SSH_ASKPASS_REQUIRE git -c "core.sshCommand=$WINSSH" ls-remote $URL
