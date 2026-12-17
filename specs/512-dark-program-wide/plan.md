# Implementation Plan: Dark theme - Code View and MD View chrome, submenu arrows, one dark look across the program

**Branch**: `512-dark-program-wide` | **Date**: 2026-12-17 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/512-dark-program-wide/spec.md`

## Summary

Remove the light menu-bar line of Code View and MD View, draw the submenu arrows of the plug-ins'
own dark menus (Code View, MD View, Git Client) in the item's text colour, and bring the controls
of the core and the shipped plug-ins into one Dark palette - checkboxes in the monochrome family of
the dark radio buttons, calm rest / focus borders of text and combo boxes, visible group box
frames, plus whatever the independent UI review of the whole program finds under the palette's
rules. Default, High Contrast and the Classic icon set stay unchanged.

The maintainer's decisions this plan follows (spec *Maintainer decisions*):

1. **The system of independent agents** (decision 1) - *The system* below: material agents, three
   independent UI reviewers, one coordinator with the palette table, implementation agents, UI
   checkers in iterations with the original material, the original report, the new material and a
   report of how each finding was addressed. It adds to the run's own steps (measuring first, the
   refute-first review of step 7, the probes, `fix-log.md`).
2. **Program-wide scope** (decision 2) - the material covers the core and every shipped plug-in.
3. **The related 511 items** (decision 3) - the reviewers get them by name; the closing report says
   per item whether it is fixed; the backlog items themselves are not changed by the run.
4. **File Comparator's Colors page** (decision 4) - recorded, not fixed (Next #2).
5. **Before / after screenshots in several iterations** (decision 5) - at least two checker
   iterations, until no finding of severity 4+ is returned.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143; PowerShell 5 probes
**Primary Dependencies**: WinAPI, uxtheme (`SetWindowTheme`), comctl32 subclassing - all in the tree
**Storage**: N/A (no stored setting changes)
**Testing**: `saltests` (pure rules in `src/common/themes_controls.h`), hidden-desktop probes
(`specs/512-dark-program-wide/probe/`), UI agents' reviews of the captures
**Target Platform**: Windows 11 (measured on 10.0.26300), x64
**Project Type**: desktop application + plug-ins
**Performance Goals**: no visible paint cost; no repaint loop (idle CPU, GDI objects stable - a probe row)
**Constraints**: plug-in ABI unchanged; Default pixel-identical; UTF-8 rules untouched (no text work)
**Scale/Scope**: the core's main window, menus, Configuration and ~20 dialogs; 21 shipped plug-ins

## Constitution Check

| Principle | Check |
|---|---|
| I Build reproducibility | no new dependency; one new header in `src/common/`; `build.cmd` unchanged |
| II Backward compatibility | no ABI change, no stored-data change; Default identical (probe rows) |
| III Incremental modernization | targeted Dark paint fixes; the classic / themed code stays for Default |
| IV Windows commitment | WinAPI only |
| V Plugin architecture | plug-ins keep the existing theme services; their own dark menus are fixed in their own code; header-only shared rules |
| VI UI consistency | the feature's point: one palette, one rule per control kind (palette table) |

Gate: PASS (pre- and post-design).

## The system (maintainer decision 1)

Roles and artefacts (formats in `contracts/`). Every agent is a separate `general-purpose` agent
with only the brief and the files named; none sees another's report unless its role says so.

| Phase | Role | Agents | Input | Output |
|---|---|---|---|---|
| M | (a) material | M1 core, M2 plug-ins | the catalogue (`fix-log.md`), 511's probe and libraries | probe scripts `probe/dark512_core.ps1`, `probe/dark512_plugins.ps1`; captures `probe/captures_<label>/` + `index.tsv` (contract `material.md`) |
| R | (b) UI review | R-A, R-B, R-C, independent | the before captures + index, the Dark palette, the maintainer's report and screenshots, the three related 511 items | `review/reviewer_<A/B/C>.md`, findings named per contract `findings.md` |
| C | (c) coordinator | C1 | the three reviews, the captures, the palette source | `review/consolidated.md`: findings F-nn with severity and owner package, the **palette table** (one rule per control kind), the limits |
| I | (d) implementation | I1 viewer menus (Code View, MD View, Git Client), I2 core controls (`src/themes.cpp`, `themes_controls.h`, saltests), I3 plug-in-specific findings if any | `consolidated.md` (their package), the palette table | commits in their own worktrees; a short report of what each F-nn got |
| V | (e) UI check, iterations 1..n | V-x, V-y per iteration (2) | before captures, `consolidated.md`, after captures, `review/addressed_<n>.md` | `review/check_<n>_<x>.md`: per finding DONE / RETURN with reason, plus new defects seen |

Rules of the system:

- **One probe at a time.** Every probe takes the mutex `Local\Tandem512Probe`, backs up the
  product's registry key, restores and verifies it, and stops (without touching the key) when a
  foreign `tandemcommander.exe` runs or appears during the run.
- **The coordinator guards consistency**: a fix that would give one control kind two looks is not
  allowed; a reviewer's wish that contradicts the palette is decided in the table with the reason.
- **Iterations**: after each iteration the run (with I agents when needed) fixes every RETURN of
  severity 4+, captures again and starts the next iteration with fresh checker agents. End: at least
  two iterations and no RETURN of severity 4+ (spec FR-014). Severity 1-3 leftovers: Inbox.
- The run itself orchestrates: builds, merges, probe runs, `fix-log.md`, and the step-7
  refute-first review afterwards.

## Project Structure

### Documentation (this feature)

```text
specs/512-dark-program-wide/
├── plan.md, research.md, data-model.md, quickstart.md, tasks.md
├── contracts/material.md        # capture index, labels, probe rules
├── contracts/findings.md        # reviewer / coordinator / checker report formats
├── fix-log.md                   # catalogue, system, palette table, measurements, reviews
├── probe/                       # dark512_core.ps1, dark512_plugins.ps1, captures_*, result_*
└── review/                      # reviewer_*.md, consolidated.md, addressed_*.md, check_*.md
```

### Source Code (repository root)

```text
src/common/themes_controls.h            # new: pure Dark rules (checkbox / field border / arrow)
src/themes.cpp                          # checkbox overlay, edit / combo borders, group box, tabs DPI
src/saltests/saltests.cpp               # TestDarkControls512 (the rules of themes_controls.h)
src/plugins/codeview/darkmenu.cpp, viewer.cpp     # arrow, menu-bar line
src/plugins/mdview/darkmenu.cpp, viewer.cpp       # arrow, menu-bar line
src/plugins/gitclient/gcdarkmenu.cpp              # arrow
src/plugins/<other>/...                           # per consolidated findings (I3)
```

**Structure Decision**: existing layout; one new header.

## Complexity Tracking

None.
