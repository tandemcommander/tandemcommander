---
title: The plug-in service check can overlook a call after a wide character constant or in a macro
type: tech-debt
status: new
severity: 2
area: build-release
source: review:527
who: agent
created: 2026-12-22
updated: 2026-12-22
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# The plug-in service check can overlook a call after a wide character constant or in a macro

## Problem

The build script that refuses a plug-in call of an old code-page service (feature 527) can overlook such a call. It takes the apostrophe of a wide character constant for a digit separator, so constants of a blank, a backslash or a quote hide what follows on the line. A call made through a macro or with a qualified name is not seen either. Nothing is hidden in the tree today; a later change could slip through and bring back texts with question marks.

## Evidence

Third review of feature 527: tools/check_plugin_services.py, function strip: an apostrophe directly after a letter or digit is not taken as the start of a character constant (meant for 1'000), which is also true for the prefixes L, u, U and u8. The pattern CALL needs an object, an arrow or a dot and the name of the service. All 1599 files were scanned again with the prefixes handled: 0 further findings.

## Expected

An apostrophe after a letter prefix starts a character constant, one between digits stays a separator; a qualified call is found; calls in macros are found or the limit is stated in the script. A self-test with one line of each kind fails on the script before the change.

## Log

- 2026-12-22 — created (source review:527)
