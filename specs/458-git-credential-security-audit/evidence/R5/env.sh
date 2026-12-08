# R5: the private environment of every Git run of this audit, plus what GcEnvironment gives a run
# WITHOUT a sign-in session (a command outside GcCredWants / GcMayRunSsh): SSH_ASKPASS_REQUIRE=force,
# SSH_ASKPASS=<the plug-in's tcgitaskpass.exe>, no TC_GITCLIENT_ASKPASS, no GIT_SSH_COMMAND.
R5=/c/Users/pavel/AppData/Local/Temp/claude/s/475274651813/scratchpad/audit/R5
export GIT_CONFIG_NOSYSTEM=1
export GIT_CONFIG_GLOBAL="$R5/gitconfig"
export HOME="$R5/home"
export USERPROFILE="C:\\Users\\pavel\\AppData\\Local\\Temp\\claude\\s\\475274651813\\scratchpad\\audit\\R5\\home"
export GIT_TERMINAL_PROMPT=0
export LC_ALL=C LANGUAGE=C GIT_EDITOR=false GIT_SEQUENCE_EDITOR=false GIT_PAGER=cat PAGER=cat
unset SSH_AUTH_SOCK GIT_SSH GIT_SSH_COMMAND GIT_ASKPASS TC_GITCLIENT_ASKPASS DISPLAY
export SSH_ASKPASS_REQUIRE=force
export SSH_ASKPASS='D:\Projects\tandemcommander\build\tandemcommander\Debug_x64\plugins\gitclient\tcgitaskpass.exe'
