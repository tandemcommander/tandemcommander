#!/bin/sh
# private Git environment for the R3 audit: no system / user config, no terminal prompts
R3="$(cd "$(dirname "$0")" && pwd)"
export GIT_CONFIG_NOSYSTEM=1
export GIT_CONFIG_GLOBAL="$R3/gitconfig"
export HOME="$R3/home"
export GIT_TERMINAL_PROMPT=0
unset GIT_ASKPASS SSH_ASKPASS GCM_INTERACTIVE
export GIT_ASKPASS="$R3/askpass.sh"
export NO_PROXY='*'
unset HTTP_PROXY HTTPS_PROXY http_proxy https_proxy ALL_PROXY
H="!'$R3/helper.sh'"
exec timeout 30 git -c credential.helper= -c "credential.helper=$H" "$@"
