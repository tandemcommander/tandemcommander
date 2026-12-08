#!/bin/sh
# marker credential helper: logs the operation and Git's stdin; a "get" answers nothing
d="$(dirname "$0")"
{
  echo "== helper $1"
  cat
} >> "$d/helper.log"
exit 0
