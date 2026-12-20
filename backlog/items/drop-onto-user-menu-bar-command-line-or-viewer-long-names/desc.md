---
title: Dropping a long name onto user menu bar, command line or viewer is unsafe
type: bug
status: open
severity: 7
area: long-paths
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-20
verified: -
effort: M
feature: -
related: [paste-and-drop-of-our-own-files-keep-a-code-page-fallback, forbid-code-page-windows-file-calls-in-the-core]
depends-on: []
reason: -
---

# Dropping a long name onto user menu bar, command line or viewer is unsafe

## Problem

Three drop targets read the dropped path into a 260-byte buffer. The user menu bar copies a code-page
path without a length check, so a longer one overwrites the stack. All three fall back to a lossy
code-page conversion or a cut path when the UTF-8 form does not fit, so a name of about 87 Chinese
letters is refused or may lead to another file.

## Evidence

By reading at f48b4167:

- `src/toolbar5.cpp`, `GetPathFromDataObject`: `strcpy(path, fileA)` into the caller's
  `char[MAX_PATH]` when the data has narrow names (`fWide` = 0). The wide branch falls back to
  `WideCharToMultiByte(CP_ACP, ...)`.
- `src/editwnd.cpp`, around line 1374: paths of 260 and more units are ignored; the same code-page
  fallback.
- `src/viewer3.cpp`, `WM_DROPFILES`: `DragQueryFileW` into `WCHAR[MAX_PATH]` returns a cut name that
  is not recognised as cut; `DragQueryFile` (A) is the fallback.

The overflow needs a source program that offers narrow names; not driven.

## Expected

All three take the whole wide path of any length the program supports, or refuse it with a message.
Nothing is cut or converted through the code page, and a malformed or narrow data block cannot write
past a buffer.

## Decisions

- Path and name lengths follow Windows: count UTF-16 units as Windows does, never UTF-8 bytes, and apply the limit Windows has at that place. Compatibility with Windows has priority over every other reason to keep a limit (2026-12-20)

## Approach

One shared reader of the first path of a `CF_HDROP` block into a heap string, bounded by the size of the
memory block, with a pure part tested in `saltests`.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — relations added
- 2026-12-20 — moved to Next
- 2026-12-20 — maintainer decision 2026-12-20 recorded: lengths follow Windows
