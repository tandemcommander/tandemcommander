#!/bin/sh
c=$(cat)
case "$c" in *3*) sleep 60;; esac
printf "%s
" "$c"
