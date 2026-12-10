# Implementation Plan: Git Client operations — mandatory progress window, repository lock, auto-close

**Branch**: `461-git-progress-autoclose` | **Date**: 2026-12-10 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/461-git-progress-autoclose/spec.md`

## Summary

Every Git operation of the Git Client locks its repository's tab (and the tab's diff windows) from
its start; from 0.3 s a theme-coloured veil covers the views and the mandatory progress window sits
above it. A clean success closes the window at once (status-bar note "✓ … finished." for 4 s); a
failure, a cancel, a message, a question during the run, or the new option "Close the progress
window when an operation succeeds" off keep it until the user closes it — the only inputs. The
pointer, activation, scrolling and expansion no longer decide anything. Technical approach: the
pure rules in `src/common/salgitprogress.h` are rewritten (saltests), the window code in
`gcprogress.cpp` follows them, the lock is an input filter in the Git window thread's message loop
plus a layered child "veil" window, an operation started during a background fetch is deferred
instead of refused (research R1–R10).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: Win32 API only (layered child windows, `SetLayeredWindowAttributes`);
the plug-in's own widgets (`gcwidgets`, `gcform`)
**Storage**: the Git Client's options in the plug-in's registry configuration (`GcConfig`,
`AutoCloseProgress` DWORD, default 1; `ShowProgressWindow` no longer read or written)
**Testing**: `saltests` (pure rules), GUI probe `probe/probe461.ps1` on the hidden desktop (slow
transport fixture of 451), regression of 451's probe rows that still apply
**Target Platform**: Windows 10/11 x64
**Project Type**: desktop application plug-in (`gitclient.spl`)
**Performance Goals**: window + veil at 0.3 s ± 0.1 s; window gone ≤ 0.2 s after a clean end;
the 100 ms UI timer unchanged
**Constraints**: no focus change for runs < 0.3 s; no change of the plug-in ABI; no new network
traffic; UTF-8 sources with BOM, clang-format
**Scale/Scope**: ~8 source files of the plug-in, 1 shared header, 6 new / 5 removed strings × 8
languages, 1 help page

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

| Principle | Check | Result |
|---|---|---|
| I. Build reproducibility | no new dependency; vendored only; translations committed | PASS |
| II. Backward compatibility | plug-in ABI untouched; an old configuration's `ShowProgressWindow` is ignored, `AutoCloseProgress` missing = on | PASS |
| III. Incremental modernization | changes confined to the Git Client and its pure header | PASS |
| IV. Windows commitment | layered child windows (Windows 8+; manifest declares 10/11) | PASS |
| V. Plugin architecture preservation | no core change | PASS |
| VI. UI consistency | no process-wide visual change; dialogs via the plug-in's existing form builder; veil drawn by the plug-in | PASS |
| Public claims (`PRIVACY.md`) | no network, storage-location or credential change (one more option value in the same key) | PASS — no update needed |

Post-design re-check (after Phase 1): unchanged — PASS.

## Project Structure

### Documentation (this feature)

```text
specs/461-git-progress-autoclose/
├── spec.md
├── plan.md                 # this file
├── research.md             # R1-R10
├── data-model.md
├── quickstart.md
├── contracts/
│   └── progress-window-461.md
├── checklists/requirements.md
├── research/               # investigation + measurements of 2026-12-10
├── probe/                  # probe461.ps1 and results (implementation)
├── fix-log.md              # implementation
└── tasks.md                # /speckit-tasks
```

### Source Code (repository root)

```text
src/common/salgitprogress.h              # pure rules (rewritten window / strip rules, new ones)
src/common/... saltests                  # the rules' checks (tests file of salgitprogress)
src/plugins/gitclient/
├── gcprogress.h / gcprogress.cpp        # CGcOpRun fields, window, TickRuns, FinishRun, strip, status note
├── gcveil.h / gcveil.cpp                # NEW: the veil window
├── gcframe.h / gcframe.cpp              # lock state, LockFilter, Layout (veil rect), BeginOp deferral,
│                                        #   background fetch hand-off, tab marks, status bar note
├── gcchrome.cpp                         # CmdEnabled under the lock
├── gccommands.cpp                       # OnCommand gate
├── gcops.cpp                            # GcRunJob: Asked around After, deferred start; Undo
├── gcsignin.cpp                         # sign-in question: owner = Git window, marks Asked
├── gcform.cpp                           # CGcForm::Show notes a question
├── gcdiffwnd.cpp / gcdiffwnd.h          # veil + lock of the diff windows
├── gcconfig.h / gcconfig.cpp            # AutoCloseProgress
├── gcdialogs.cpp                        # Options check box
├── gcwidgets.h / gcwidgets.cpp          # tab "result waits" mark
├── gitclient.rh2, lang/lang.rc2         # strings
└── vcxproj/gitclient.vcxproj(.filters)  # gcveil.cpp
translations/<lang>/gitclient.slt (+ .origin), translations/ui-overrides.json
help/src/hh/salamand/plugins_gitclient.htm
CHANGELOG.md (Unreleased), specs/FEATURE-HISTORY.md
```

**Structure Decision**: the existing plug-in layout; one new source pair for the veil.

## Complexity Tracking

No violations.
