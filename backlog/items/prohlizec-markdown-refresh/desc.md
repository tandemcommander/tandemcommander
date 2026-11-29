---
title: Markdown Viewer: reload the open file (F5, optionally on change on disk)
type: feature
status: new
severity: 4
area: other-plugins
source: github#35
who: agent
created: 2026-11-29
updated: 2026-11-29
verified: -
effort: M
feature: -
related: [markdown-viewer-a-scheme-width-or-view-source-change-shows]
depends-on: []
reason: -
---

# Markdown Viewer: reload the open file (F5, optionally on change on disk)

## Problem

A user reads a Markdown file in the Markdown Viewer while another program (for example an AI
agent) keeps writing to it. The viewer shows the file as it was when opened; there is no command
to load it again, so the user has to close the viewer and open the file once more to see the new
text. The reporter asks for *Refresh* (F5) in the menu; the maintainer meets the same need and
considers reloading automatically when the file changes on disk.

## Evidence

GitHub issue #35 (https://github.com/tandemcommander/tandemcommander/issues/35), opened
2026-11-29, version not stated (0.3.0 current; the maintainer confirmed in a comment). At
a8f3c7fc, by reading: the viewer's accelerator table (`InitViewer`,
`src/plugins/mdview/viewer.cpp:97`) has no F5 entry and the plug-in has no command that reads the
file again nor any file-change watch (no `ReadDirectoryChangesW` / `FindFirstChangeNotification`
in `src/plugins/mdview/`); `Web->Navigate(DocVersion)` (`viewer.cpp:772`) only re-renders the text
already loaded.

## Expected

The Markdown Viewer has *View > Refresh* (F5) that reads the file from disk again and shows the
new content, keeping the reading position when the document still has it; if the file is gone or
unreadable, the viewer says so and keeps the last content. Optionally (an option, decided in the
feature) the viewer reloads by itself shortly after the file changes on disk, coalescing a burst
of writes and never reading a half-written file twice in a row as an error. A hidden-desktop probe
appends to an open file and checks that F5 (and the automatic mode, if built) shows the new text.

## Notes

Severity 4: importance of a usual request - the workaround (close and reopen) exists but costs
the reading position every time; the reporter and the maintainer both need it; GitHub labels:
enhancement, ai backlog.
Keeping the position on reload meets the same mechanism as
`markdown-viewer-a-scheme-width-or-view-source-change-shows` (every rebuild shows the document
from the top) - solve them together or in order. The Code Viewer (`src/plugins/codeview/`) has
the same gap; whether it gets F5 too is the feature's decision. A new menu string needs the
two-stage `.slt` refresh (084).

## Log

- 2026-11-29 — created (source github#35)
- 2026-11-29 — fields set from the issue text and labels
