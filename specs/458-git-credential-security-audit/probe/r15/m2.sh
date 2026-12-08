W=$(cygpath -m "$1"); O="$W/out"
export HOME="$W/home" GIT_CONFIG_GLOBAL="$W/home/gc" GIT_CONFIG_NOSYSTEM=1 XDG_CONFIG_HOME="$W/home/.config"
export GIT_TERMINAL_PROMPT=0 GCM_INTERACTIVE=never MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*'
unset GIT_ASKPASS SSH_ASKPASS GIT_SSH GIT_SSH_COMMAND GIT_EDITOR GIT_PAGER
cd "$W/r" || exit 1
fill() { printf 'protocol=https\nhost=127.0.0.1\n\n' | git "$@" credential fill >/dev/null; }
fill -c $'credential.helper=!export T=S3CRET\nf15' -c 'credential.helper=!f15' 2>"$O/B4.err"
fill -c $'credential.helper=!export T=S3CRET\nf15' -c 'credential.helper=!f15 --verbose' 2>"$O/B5.err"
git -c $'core.sshCommand=export T=S3CRET\nmyssh15' -c ssh.variant=ssh ls-remote ssh://git@127.0.0.1:9/x.git >/dev/null 2>"$O/B6a.err"
for f in B4 B5; do echo "== $f"; cat -A $O/$f.err; done
