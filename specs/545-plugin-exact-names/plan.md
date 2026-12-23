# Implementation Plan: Plug-ins act on exactly the chosen item when a name ends with a dot or a space

**Branch**: `545-plugin-exact-names` | **Date**: 2026-12-23 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `/specs/545-plugin-exact-names/spec.md`

## Summary

The shipped plug-ins act on exactly the chosen item or refuse. Every Windows file, shell and process call of their sources gets a path in the
exact form (`\\?\`), or the call is not made and a message says why, or the call carries a mark with the reason why a plain path is right.
A check that runs with every build enforces this and prints the list of all places.

Decisions of the item this plan follows (word for word in the spec, *Maintainer decisions*):

- PictView and the Git Client are done together, in one feature, never split.
- All shipped plug-ins are gone through and the build check is part of this feature.
- Every further place where a path or a name leads to another file is fixed here, whatever its severity; so are other defects of the code gone
  through. The Inbox is only for what lies outside that code or needs the maintainer's decision.
- Not followed as a decision (it is about the procedure): ten attempts and ten review rounds. The maintainer's batch instructions set the same.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143; Python 3 for the check
**Primary Dependencies**: Win32 only; Git for Windows as an external program of the Git Client
**Storage**: files of the user; no stored setting changes
**Testing**: `saltests` (pure rules), the self-test of the check, a Windows Sandbox probe on the builds before and after
**Target Platform**: Windows 11, x64
**Project Type**: desktop application with plug-ins
**Performance Goals**: no visible cost; the check runs in seconds; the guard before a Git command adds at most one read-only Git call to the two sweep commands
**Constraints**: the plug-in interface (113) does not change; no network, no stored data, no public claim changes; a path is never cut
**Scale/Scope**: 21 shipped plug-ins, two helper programs, the shell extension and `src/plugins/shared`; about 430 calls

## Constitution Check

| Principle | Result |
|---|---|
| I Build reproducibility | PASS - the check is Python only, reads the tree, needs no network |
| II Backward compatibility | PASS - ordinary names behave as before; no interface or configuration change |
| III Incremental modernization | PASS - each plug-in is a commit of its own; the rule lives in one header |
| IV Windows commitment | PASS - Win32 only |
| V Plugin architecture | PASS - no change of `spl_*.h`; `src/plugins/shared` helpers are header-only |
| VI UI consistency | PASS - message boxes of the plug-ins only, no new dialog templates |

Checked again after the design: no change.

## Design

1. **The rule** stays in `src/common/salexactpath.h`. Wide variants are added beside the UTF-8 ones (`SalPathWin32AltersW`,
   `SalExactPathWAlloc` always gives the exact form of a full path), so the plug-ins that keep UTF-16 paths judge by the same rule.
2. **Reading and writing**: a call takes the exact form always (as `SplU8ToWExtAlloc` does), not only for altered or long names.
3. **The shell** (Recycle Bin, menus, icons, default program) cannot take the exact form. An altered name is deleted by the plug-in itself after
   a question with No as the default; any other shell command on it is refused with a message.
4. **Git** gets names, not paths. A pure rule (`src/common/salgitrules.h`) says which steps touch the work tree by name; such a step with an
   altered name is refused before it runs. `add -A` and `stash` with untracked files first ask Git for the untracked names. A repository whose
   folder is altered is refused where it is opened, created or cloned, and again in the one place that starts Git.
5. **Another program**: exact form where it was measured to work (`reg.exe`), else not started.
6. **The check** `tools/check_plain_paths.py`: contract in [contracts/plain-path-mark.md](contracts/plain-path-mark.md).

## Project Structure

### Documentation (this feature)

```text
specs/545-plugin-exact-names/
├── spec.md, plan.md, research.md, quickstart.md, tasks.md
├── contracts/plain-path-mark.md
├── places.md            # the list of FR-006, written by the check
├── fix-log.md, closing-report.md
└── probe/               # Windows Sandbox probe
```

### Source Code (repository root)

```text
src/common/salexactpath.h, salgitrules.h      the rules
src/plugins/shared/                           shared helpers of the plug-ins
src/plugins/<shipped plug-in>/                the corrected places and the marks
src/vcxproj/saltests (src/tests)              checks of the rules
tools/check_plain_paths.py, build.cmd         the check
translations/<language>/<module>.slt          the new messages
```

**Structure Decision**: no new project; one new header helper file at most, one new script.

There is no `data-model.md`: the feature stores no data.

## Complexity Tracking

No violations.
