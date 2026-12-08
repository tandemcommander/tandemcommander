# R5 T4: tcgitaskpass.exe run directly - argument parsing and exit codes without a channel
A='D:\Projects\tandemcommander\build\tandemcommander\Debug_x64\plugins\gitclient\tcgitaskpass.exe'
unset TC_GITCLIENT_ASKPASS
t() { local label="$1"; shift; timeout 30 "$@" < /dev/null > t4.tmp; local c=$?; echo "$label -> exit=$c bytes=$(wc -c < t4.tmp)"; }
t "askpass, no env" "$A" "alice@host's password: "
t "askpass, empty prompt" "$A" ""
t "askpass 'credential' (argc 2)" "$A" credential
t "no args" "$A"
t "three args not helper" "$A" a b
t "credential list" "$A" credential list
t "credential get extra" "$A" credential get x
t "credential GET (case)" "$A" credential GET
export TC_GITCLIENT_ASKPASS='bad'
t "malformed env" "$A" "Password for 'https://h': "
export TC_GITCLIENT_ASKPASS='\\.\pipe\TandemGitClient-4-0123456789abcdef0123456789abcdef|0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef'
s=$(date +%s%N)
t "well-formed env, pipe missing (pid 4)" "$A" "Password for 'https://h': "
e=$(date +%s%N); echo "   took $(( (e-s)/1000000 )) ms"
t "helper get, pipe missing" sh -c "printf 'protocol=https\nhost=h\n\n' | '$A' credential get"
export TC_GITCLIENT_ASKPASS='\\server\pipe\TandemGitClient-4-0123456789abcdef0123456789abcdef|0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef'
t "remote pipe name refused" "$A" "x"
