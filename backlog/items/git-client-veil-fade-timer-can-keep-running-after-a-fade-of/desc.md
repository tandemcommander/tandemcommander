---
title: Git Client veil fade timer can keep running after a fade of length zero
type: bug
status: new
severity: 2
area: git-client
source: review:503
who: agent
created: 2026-12-16
updated: 2026-12-16
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Git Client veil fade timer can keep running after a fade of length zero

## Problem

The veil of feature 503 fades with a 15 ms timer. `FadeTo` sets the fade length to 0 when the
target already equals the current opacity, and the timer is stopped only when the length is not 0,
so a timer started by an earlier fade keeps running. It happens when `Place` brings the veil in
and `Hide` runs before the first tick, or `Hide` and then `Place` run within 15 ms (Ctrl+Tab held
across a locked tab: key messages are handled before timer messages). Then
`SetLayeredWindowAttributes` is called about 66 times a second until the next complete fade stops
the timer - CPU only, nothing breaks.

## Evidence

Independent regression check after 503 (2026-12-16, code read of `git diff 6fb95fc3..87c13cf4 -- src/`
at `87c13cf4`): `src/plugins/gitclient/gcveil.cpp:63-95` `CGcVeil::FadeTo` / `StepFade` - the
length-0 branch returns without `KillTimer`. Not measured with a probe.

## Expected

A fade of length 0 stops a running fade timer; no timer runs while the veil's opacity is at its
target.

## Notes

Severity 2: no function is affected, only idle CPU while the timer runs. Fix suggested by the
check: in `FadeTo`, stop timer 1 when the new length is 0; a saltests or probe row that counts the
`SetLayeredWindowAttributes` calls after a quick Place / Hide would prove it.

## Log

- 2026-12-16 — created (source review:503)
