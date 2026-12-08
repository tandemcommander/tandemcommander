#!/bin/bash
# R6: what Git prints about a URL with a password and with GIT_CURL_VERBOSE (private environment)
D="$(cd "$(dirname "$0")" && pwd)"
export GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL="$D/gitconfig" HOME="$D/home" GIT_TERMINAL_PROMPT=0
unset GIT_ASKPASS SSH_ASKPASS
mkdir -p "$D/home"; : > "$D/gitconfig"
P=18661
timeout 60 python -I "$D/srv401.py" $P 50 2> "$D/srv.log" &
SP=$!
sleep 1
echo "=== 1 ls-remote with user:password in the URL"
timeout 20 git ls-remote "http://alice:Sekr3tPw@127.0.0.1:$P/x.git" 2>&1
echo "=== 2 the same with GIT_CURL_VERBOSE=1"
GIT_CURL_VERBOSE=1 timeout 20 git ls-remote "http://alice:Sekr3tPw@127.0.0.1:$P/x.git" 2>&1 | grep -i -E "authori|Sekr3t|alice|unable|fatal"
echo "=== 3 GIT_CURL_VERBOSE=1 and an http.extraHeader bearer"
GIT_CURL_VERBOSE=1 timeout 20 git -c "http.extraHeader=Authorization: Bearer TOKXYZ123" ls-remote "http://127.0.0.1:$P/x.git" 2>&1 | grep -i -E "authori|TOKXYZ|fatal"
echo "=== 4 https token as user name"
timeout 20 git ls-remote "http://ghp_TOKENAAAA@127.0.0.1:$P/x.git" 2>&1
echo "=== 5 GIT_CURL_VERBOSE with GIT_TRACE_REDACT=0 (control: the product drops GIT_TRACE_REDACT)"
GIT_TRACE_REDACT=0 GIT_CURL_VERBOSE=1 timeout 20 git ls-remote "http://alice:Sekr3tPw@127.0.0.1:$P/x.git" 2>&1 | grep -i -E "authori" | head -3
echo "=== 6 GIT_CURL_VERBOSE: anything that looks like base64 of alice:Sekr3tPw"
GIT_CURL_VERBOSE=1 timeout 20 git ls-remote "http://alice:Sekr3tPw@127.0.0.1:$P/x.git" 2>&1 | grep -c "YWxpY2U6U2VrcjN0UHc="
kill $SP 2>/dev/null
echo "=== server saw"
cat "$D/srv.log" | sort | uniq -c
