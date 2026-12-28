---
title: The full build stops in the menu check when the build folder has a long path
type: bug
status: new
severity: 2
area: build-release
source: measure:561
who: agent
created: 2026-12-28
updated: 2026-12-28
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# The full build stops in the menu check when the build folder has a long path

## Problem

With OPENSAL_BUILD_DIR set to a deep folder, build.cmd full release ends with BUILD FAILED in the menu check of the translations: translator.exe -quiet-export-slt does not exit. The default folder build is not affected. All binaries are built before that step.

## Evidence

Measured 2026-12-28 at f770fb980 with a build folder of about 90 characters below the user temporary folder: Export-EnglishTemplates in src/vcxproj/build_langs.ps1 timed out after 30 s for each of the first 7 modules, then the build was stopped by hand. The build reports that the translator probably opened a message box; its text was not read.

## Expected

The full build works in a build folder of any length the compiler accepts, or refuses at the start with a clear message.

## Notes

Not verified: that the length of the path is the cause. A shorter build folder was not tried in the same measurement; read the text of the message box first.

## Log

- 2026-12-28 — created (source measure:561)
