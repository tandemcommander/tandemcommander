#!/bin/sh
# marker askpass: logs the prompt, answers testuser / testpw
d="$(dirname "$0")"
echo "== askpass [$1]" >> "$d/helper.log"
case "$1" in
  Username*) echo "testuser" ;;
  *) echo "testpw" ;;
esac
exit 0
