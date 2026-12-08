#!/bin/sh
# R5: a logging askpass (what OpenSSH passes; then it refuses like tcgitaskpass without a channel)
R5=/c/Users/pavel/AppData/Local/Temp/claude/s/475274651813/scratchpad/audit/R5
{
  printf 'argc=%s SSH_ASKPASS_PROMPT=[%s] prompt=[' "$#" "$SSH_ASKPASS_PROMPT"
  printf '%s' "$1"
  printf ']\n'
} >> "$R5/askpass.log"
exit 1
