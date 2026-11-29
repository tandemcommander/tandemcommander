---
title: Markdown Viewer: reload the file (F5, auto refresh), keep the scroll position
type: feature
status: in-progress
severity: 4
area: other-plugins
source: github#35
who: agent
created: 2026-11-29
updated: 2026-11-29
verified: 2026-11-29 fa700a08
effort: L
feature: 430
related: [markdown-viewer-a-scheme-width-or-view-source-change-shows]
depends-on: []
reason: -
---

# Markdown Viewer: reload the file (F5, auto refresh), keep the scroll position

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

- *View > Refresh* (F5) reads the file from disk again and shows the new content.
- An option *Automatic refresh* (global for the Markdown Viewer, persisted in the plug-in's configuration): when on, a change of the open file on disk reloads the view by itself shortly after the change; a burst of writes is coalesced into one reload, and a file caught half-written or locked is retried, not reported as an error.
- Every reload (F5 and automatic) and every other rebuild of the page (color scheme, Follow System Theme, View Source, Load Remote Images, a new find term, Page Width) keeps the vertical scroll offset (`scrollY`), clamped to the new document height; it never jumps to the top.
- If the file is gone or unreadable, the viewer says so and keeps the last content shown.
- The page still runs without document scripts; the host addition follows `architecture/11-webview2-integration.md` and the Code Viewer builds and works unchanged.
- A hidden-desktop probe opens a long file, scrolls it down, appends text from outside and checks that F5 and the automatic mode show the new text with the scroll offset unchanged; it checks the same after a scheme change and after View Source.
- *Automatic refresh* is switched by *View > Automatic Refresh* (checked item) and by a checkbox in *Configuration*; it is off by default; a change applies at once to every open viewer window.
- An automatic reload comes 300 ms after the last change notification; a burst of writes gives one reload; an unreadable file is retried 3 times, 300 ms apart, before the error is shown.

## Decisions

- The Markdown Viewer gets *View > Refresh* (F5), which reads the open file from disk again and shows the new content - the reporter's and the maintainer's request (2026-11-29)
- The viewer gets an option *Automatic refresh*, global for the whole Markdown Viewer (all its windows, kept in the plug-in's configuration); when it is on, the viewer watches the open file and reloads it by itself when the file changes on disk - live preview while the source is edited in an external editor or written by an agent (2026-11-29)
- Every reload, by F5 or automatic, keeps the current scroll position; a reload never shows the document from the top - otherwise live preview is unusable (2026-11-29)
- This item also solves the scroll position for every other rebuild of the page (color scheme, Follow System Theme, View Source, Load Remote Images, a new find term, Page Width) with the same mechanism; it covers the item `markdown-viewer-a-scheme-width-or-view-source-change-shows` - one mechanism, not two (2026-11-29)
- The mechanism may extend the shared host `CTcWebHost` (`src/common/webhost/`), for example a host-side `ExecuteScript` that reads and sets the scroll position while document scripts stay off; it is added once, as a coordinated change under `architecture/11-webview2-integration.md`, and the Code Viewer keeps building and working - the binding contract forbids a copy in the plug-in (2026-11-29)
- "Keep the scroll position" means the same vertical pixel offset (`scrollY`), clamped to the new document height - text added below the reading place must not move the view, as a fraction would (2026-11-29)
- An automatic reload starts 300 ms after the last change notification for the file; every new notification within that time restarts the wait - one reload per burst of writes, still a live preview (2026-11-29)
- If the file cannot be read at an automatic reload (locked, being written), the viewer retries 3 times, 300 ms apart, and only then reports the error and keeps the last content - a save in progress is not an error (2026-11-29)
- *Automatic refresh* is switched by a checked item *View > Automatic Refresh* and by the same checkbox in the plug-in's *Configuration* dialog; both control the one global setting, and a change in one window applies at once to every open Markdown Viewer window - one setting, no per-window state (2026-11-29)
- *Automatic refresh* is off by default - the viewer never starts watching files unless the user turns it on (2026-11-29)

## Approach

- Measure first: does a host-side `ExecuteScript` run on the locked-down page (scripts off, feature 021, `MdConfigureHost` in `src/plugins/mdview/webglue.cpp`)? If not, compare the DevTools protocol (`Runtime.evaluate`) with `Reload`. Record the result in the fix-log before choosing.
- Before each rebuild, read `scrollY`. After `NavigationCompleted` of the new document (`viewer.cpp` `ShowDocument` / `Web->Navigate(DocVersion, ...)`), set it back. A rebuild that already has a fragment (a find match) keeps the fragment's behaviour.
- Reload: read the file again through the same path the first open uses, then `SetDocument` and a rebuild. On a read error, keep the old text and show a message.
- Watch: a change notification on the file's folder, filtered to the file's name with `SalNameEqualOrdinalCI`, debounced with a timer. A save done by renaming a temporary file must also be caught, because editors often save that way. Stop the watch when the window closes or the option goes off.
- Risk: the shared host is used by the Code Viewer too, so read `specs/FEATURE-HISTORY.md` entries for webhost/mdview (021, 081, 085, 314) first.

## Notes

Severity 4: importance of a usual request - the workaround (close and reopen) exists but costs
the reading position every time; the reporter and the maintainer both need it; GitHub labels:
enhancement, ai backlog.
This item covers `markdown-viewer-a-scheme-width-or-view-source-change-shows` (see *Decisions*);
the maintainer closes that item when this one is done. The Code Viewer (`src/plugins/codeview/`)
has the same gap; it is not part of this item. New menu and dialog strings need the two-stage
`.slt` refresh (084), done by the run itself. The scroll position on a real screen, driven by the
wheel, is a person's check: a line of the *Manual checks owed before the next release* item.

## Log

- 2026-11-29 — created (source github#35)
- 2026-11-29 — fields set from the issue text and labels
- 2026-11-29 — moved to Next position 1
- 2026-11-29 — blocked: being planned
- 2026-11-29 — planning conversation: The maintainer's decisions from this conversation.
- 2026-11-29 — planning conversation: The option is decided, no longer optional; scroll keeping is part of the finished state.
- 2026-11-29 — planning conversation: Scope widened to all rebuilds; position semantics fixed.
- 2026-11-29 — planning conversation: The maintainer agreed to both recommendations.
- 2026-11-29 — planning conversation: Give the run an approach and what to measure first.
- 2026-11-29 — planning conversation: The related item is now covered; the Code Viewer is out of scope; the person check goes where the rules put it.
- 2026-11-29 — planning conversation: The maintainer agreed to the debounce and retry recommendation.
- 2026-11-29 — planning conversation: Title within 80 characters; the scope now includes the shared-host scroll mechanism for all rebuilds.
- 2026-11-29 — planning conversation: The maintainer agreed to the recommendation on where the option lives and its default.
- 2026-11-29 — planning conversation: Make the toggle, its default, the debounce and the retries testable.
- 2026-11-29 — unblocked: planned
- 2026-11-29 — verified at fa700a08: still present at fa700a08: no F5 accelerator or reload command, no file watch, every rebuild navigates to a new doc version that opens at the top (viewer.cpp ShowDocument); host has no script call
- 2026-11-29 — run started, feature 430
