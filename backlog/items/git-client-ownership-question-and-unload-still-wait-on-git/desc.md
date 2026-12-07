---
title: Git Client: ownership question and unload still wait on Git on the window thread
type: tech-debt
status: new
severity: 2
area: git-client
source: review:455
who: agent
created: 2026-12-07
updated: 2026-12-07
verified: -
effort: S
feature: -
related: [git-client-audit-stabilization]
depends-on: []
reason: -
---

# Git Client: ownership question and unload still wait on Git on the window thread

## Problem

Two small leftovers the first independent review of feature 455 reported (severity 2 each):

1. The repository-ownership question (H2 / P7 of 455) still runs two Git calls on the Git
   window's thread: reading `config --global --get-all safe.directory` and the answer's
   `config --global --add safe.directory`. Feature 455 moved only the discovery to a worker; with a
   slow disk or a slow global configuration the window does not answer for the length of these
   calls.
2. A normal unload or exit of the plug-in now waits up to 10 s on the main thread for a running
   background fetch to end, where before 455 it cancelled the fetch at once.

## Evidence

Review round 1 of feature 455 (`specs/455-git-client-audit/fix-log.md`, *Review*), at `b87ee95b`:

- `src/plugins/gitclient/gcdialogs.cpp:140` and `:147` - `GcRunPlain` for the `safe.directory`
  read and add, on the window thread (the ownership dialog);
- `src/plugins/gitclient/gitclient.cpp:471` - `GcWorkersStop(10000, FALSE)` in the plug-in's
  release (before 455 the background fetch was cancelled).

Not measured by a probe; the reviewer read the code.

## Expected

- The ownership question's Git calls run on a worker (`GcRunPumped` / `GcPumped`), the window
  answers while they run (a probe row with the slow-git wrapper of 455).
- A normal unload cancels a background fetch (as before 455) and waits only for its end, not for
  the fetch to finish; a forced unload unchanged.

## Notes

Severity 2: no data is lost and nothing runs that the user did not allow; a short wait of the window or of the exit. Collected in one item because each is a small change in the same plug-in. The review's third severity-2 finding (an unresolved submodule of an untrusted repository entered by diffs) was fixed in 455 itself (`diff.ignoreSubmodules=dirty` in the neutralizing values).

## Log

- 2026-12-07 — created (source review:455)
