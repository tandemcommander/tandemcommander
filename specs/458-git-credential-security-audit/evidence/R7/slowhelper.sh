#!/bin/sh
# R7: a credential helper that takes 8 s for every operation (a helper waiting for its own UI or
# the network); shows that "git credential approve / reject" waits for it with no limit of Git's own
sleep 8
cat >/dev/null
exit 0
