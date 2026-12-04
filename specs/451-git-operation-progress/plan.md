# Implementation Plan: Git Client — a progress window for long-running Git operations

**Branch**: `451-git-operation-progress` | **Date**: 2026-12-04 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/451-git-operation-progress/spec.md`

## Summary

The Git Client (449) shows a running operation as one line at the bottom of its window. That line
stands still while Git prints no counters, drops counts and speed, never names the step, and offers
a *Cancel* that some steps ignore and others obey unsafely (D3, D5).

This feature adds a **modeless progress window** owned by the Git window. It shows the steps, the
phase in words, a per-phase bar, counts / amount / speed, the elapsed time, the live output and the
outcome. The window belongs to its tab. The strip at the bottom becomes its collapsed form, and the
Git window's taskbar button mirrors the progress.

Cancelling is decided **per step**: network and read steps can be cancelled, local writes never.
Steps that bring back the user's put-aside changes run even after a cancel. A pull runs as **two
steps** (fetch, then merge or rebase) when a pure rule proves the result equal to one `git pull`;
otherwise it runs as one non-cancellable step.

The maintainer's decisions it follows (spec *Clarifications*):

| Decision | What it means |
|---|---|
| Q1 | no time estimate |
| Q2 | two-step pull |
| Q3 | a commit is not cancellable |
| clarify 1 | one non-cancellable pull when equality is not proven |
| clarify 2 | the window belongs to its tab |
| clarify 3 | the error view never takes the focus |
| clarify 4 | taskbar progress |

The defaults settled in the spec also apply: modeless, 1.5 s / 0.4 s delays, *Run in Background*
default, Esc never cancels, the success auto-close, no message box on cancel.

Approach and evidence: [research.md](research.md) (D1–D19), the UI contract
[contracts/progress-window.md](contracts/progress-window.md), the step / cancel / pull contract
[contracts/git-steps.md](contracts/git-steps.md), [data-model.md](data-model.md).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143, pure WinAPI (no MFC)
**Primary Dependencies**:
- the Git Client plug-in's own widgets (`gcwidgets`, `gcui`, `gcform`);
- the core's theming through `SalamanderGeneral` (`ThemeApplyToDialog`, `MultiMonCenterWindow`);
- comctl32 v6 (`msctls_progress32`);
- `ITaskbarList3` (shell);
- `IAccPropServices` (oleacc);
- the system's `git.exe` (≥ 2.41, the probe machine has 2.51.1).

**Storage**: one new option `ShowProgressWindow` in the plug-in's existing options (`gcconfig.cpp`); everything else in memory
**Testing**:
- `saltests`: the pure rules of `src/common/salgitprogress.h`;
- hidden-desktop GUI probe `specs/451-git-operation-progress/probe/probe451.ps1`, with fixtures: a slowed `ext::` remote, slow hooks, two tabs;
- the 449 probes I1–I4 as a regression.

**Target Platform**: Windows 11, x64, per-monitor DPI v2
**Project Type**: desktop application plug-in (`gitclient.spl`)
**Performance Goals**: UI updates ≤ 10/s, the Git window answers input within 100 ms during an operation (SC-006), cancel → processes gone within 5 s (SC-003)
**Constraints**:
- the plug-in interface is unchanged (`LAST_VERSION_OF_SALAMANDER` stays);
- no network communication added;
- Git argument safety (`--end-of-options`, untrusted neutralising) kept;
- UTF-8 / WTF-8 names; a name is never cut silently.

**Scale/Scope**: about 1,500–2,000 new lines in the plug-in (one new window class and the run model); about 300 lines of pure rules and checks; 60 new strings in 8 languages

## Constitution Check

*GATE: checked before Phase 0 and again after Phase 1 — PASS.*

| Principle | Status |
|---|---|
| I. Build reproducibility | PASS: no new dependency (comctl32, shell and oleacc are system libraries already linked or loaded by the plug-in); the new icon is generated from the pinned Fluent package by the existing script, and its output is committed |
| II. Backward compatibility (baseline 0.1.0) | PASS: no stored data is changed; the new option defaults to the new behaviour, and an old configuration without it reads the default; the plug-in ABI is untouched |
| III. Incremental modernization | PASS: the strip, the job model and the command log of 449 are extended, not replaced |
| IV. Windows platform commitment | PASS: WinAPI, `ITaskbarList3`, MSAA / UIA live regions |
| V. Plugin architecture preservation | PASS: everything inside `gitclient`; the shared rule is a header-only file under `src/common/` (CLAUDE.md: projects that cannot compile a `src/common` `.cpp` use header-only rules) |
| VI. UI consistency | PASS: the window is a dialog built like the plug-in's other dialogs (`Segoe UI` 9 pt template as `CGcForm`, the house style of the Git Client since 449), themed by the core's `ThemeApplyToDialog`, standard controls, no process-wide visual change, no own manifest, no `ICC_STANDARD_CLASSES` |

No violations, so *Complexity Tracking* is empty.

## Project Structure

### Documentation (this feature)

```text
specs/451-git-operation-progress/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md, tasks.md
├── research/        current-state.md, ux-design-proposal.md, pull-two-step.md, ux-review-*.md
├── contracts/       progress-window.md, git-steps.md
├── checklists/      requirements.md
├── probe/           probe451.ps1, slow_transport.py, result_*.txt, shots/
├── fix-log.md       (running log from the first measurement)
└── closing-report.md
```

### Source Code (repository root)

```text
src/common/salgitprogress.h          NEW   pure rules: progress classification, output buffer,
                                            elapsed format, timing decisions, the pull plan rule
src/common/saltests.cpp              EDIT  checks of salgitprogress.h
src/plugins/gitclient/
├── gcprogress.h / gcprogress.cpp    NEW   CGcOpRun (the run model), CGcProgressWnd (the window),
│                                          the taskbar mirror, the strip renderer helpers
├── gcprocess.h / gcprocess.cpp      EDIT  CGcRun::OnLine (every output piece), CGcRunWatch (job handle)
├── gcops.h / gcops.cpp              EDIT  CGcJobStep Class / Title / Restores; GcRunJob drives a run;
│                                          stash steps write-class; restore after cancel / network failure
├── gccommands.cpp                   EDIT  two-step pull; step titles; Esc no longer cancels;
│                                          CM_B_CANCEL guarded; CM_PROGRESS_SHOW (View menu, strip Details)
├── gcframe.h / gcframe.cpp          EDIT  runs per tab, the 100 ms timer, the strip renderer, tab
│                                          switch, F6, RunOp / RunOpSeq on the run model, message loop
│                                          IsDialogMessage, test seams
├── gcdialogs.cpp                    EDIT  clone as a run; Options check box
├── gcconfig.h / gcconfig.cpp        EDIT  ShowProgressWindow
├── gccmds.h                         EDIT  new command ids
├── gcwidgets.h / gcwidgets.cpp      EDIT  band item kind gbiBar (the strip's small bar)
├── gcicons.h, res/icons/*.svg, icons.rc2   REGENERATED  + Success (light / dark)
├── gitclient.rh2, lang/lang.rc2     EDIT  new string ids and texts
└── vcxproj/gitclient.vcxproj(.filters)  EDIT  the new source file
translations/*/gitclient.slt, .origin, ui-overrides.json   the two-stage refresh
tools/brand/fluent-icons/gen_fluent_git.py                 EDIT  MAP + Success
specs/451-git-operation-progress/probe/                    NEW   probe and fixtures
```

**Structure Decision**: the existing plug-in layout. One new translation unit for the window and the
run model keeps `gcframe.cpp` (2,647 lines) from growing further.

## Phases

1. **Measure** (`fix-log.md`). Run the probe on the build before the change. Its new rows must
   FAIL (negative control). Screenshots show the static `Pull...` strip during the slow transfer,
   the commit with a slow hook, and *Cancel* on a write step.
2. **Pure rules** (`salgitprogress.h` + saltests): classification, output buffer, elapsed time,
   timing, the pull plan rule from `research/pull-two-step.md`.
3. **Process and steps**: `OnLine`, `CGcRunWatch`, step classes, restore after cancel, `RunOp`
   cancel, Esc.
4. **The run model and the window**: `CGcOpRun`, `CGcProgressWnd`, the timer, the strip, the
   taskbar, the tab switch, F6, the message loop, the clone.
5. **Two-step pull and progress switches** (`contracts/git-steps.md` §5–§6).
6. **Option, icon, strings**, then the `.slt` refresh.
7. **Probes and reviews**: probe451 after the change, the 449 probes I1–I4, independent UX/UI
   reviews with screenshots (FR-031), and refute-first code reviews (implement skill step 7).
8. **Close**: FEATURE-HISTORY, CHANGELOG, closing report, the release checklist lines.

## Complexity Tracking

None.
