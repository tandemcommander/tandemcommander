#!/bin/bash
# reviewer round 12: Git 2.51.1 stderr of configured commands that may slip through the round-12 rules
W="$1"
rm -rf "$W"; mkdir -p "$W/home"
export HOME="$W/home" GIT_CONFIG_GLOBAL="$W/home/gc" GIT_CONFIG_NOSYSTEM=1
: > "$GIT_CONFIG_GLOBAL"
cd "$W" && git init -q r && cd r
git config user.name t; git config user.email t@t
echo "*.txt filter=x" > .gitattributes
run() { # name, filter command
  echo "hello" > "f$1.txt"
  git -c "filter.x.clean=$2" -c filter.x.required=true add "f$1.txt" 2> "$W/$1.err"
  echo "=== $1 (exit $?)"; cat -A "$W/$1.err" | head -12
}
# T1 tilde path with a positional secret: bash prints the expanded path as the failed word
run T1 '~/bin/myhelper SEKRET77'
# T2 escaped space in a rooted path
run T2 'C:/Program\ Files/nosuch/helper.exe SEKRET77'
# T3 two lines: syntax error on line 1, plain last line
run T3 $'f() { curl -u bob:SEKRET77 x; ) \necho done'
# T4 two lines: a program name with a space on line 1, plain last line
run T4 $'"my tool" SEKRET77\necho done'
# T5 two lines: env on line 1, tilde path on the last line
run T5 $'export TOK=SEKRET77\n~/bin/myhelper'
# T6 two lines: env on line 1, backslash Windows path on the last line
run T6 $'export TOK=SEKRET77\nC:\\nosuch\\helper.exe'
# T7 two lines: secret on line 1, last line fails with "Permission denied" (a directory)
run T7 $'export TOK=SEKRET77\n/usr/bin'
# T8 CRLF in the command
run T8 $'export TOK=SEKRET77\r\nnosuchprog'
