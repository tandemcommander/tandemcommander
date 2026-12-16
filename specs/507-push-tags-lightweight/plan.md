# Implementation Plan: Git Client - Push with tags pushes every new tag of the branch and says which

**Branch**: `507-push-tags-lightweight` | **Date**: 2026-12-16 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/507-push-tags-lightweight/spec.md`

## Summary

The Push dialog's tags option added `--follow-tags`, which pushes only annotated tags: a tag made
without a message stayed local while the push reported success. Now the push step's `Prepare` lists,
right before the push, the local tags contained in the pushed branch and names them explicitly
(`refs/tags/<name>`) in the same `git push`; Git itself skips those the remote has and refuses a
clashing one, which ends the run as failed with a headline naming the tag. A success that pushed new
tags keeps the progress window with a note naming them. A list too long for the command line uses
the exclusion form (all tags except the others), else the push is refused with a message.

Maintainer decisions followed: none recorded (the item has no `## Decisions`). The run's own choices
are the spec's *Clarifications* (autonomous run).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: WinAPI; the system's `git.exe` (floor 2.41; measured 2.51.1)
**Storage**: N/A (nothing stored)
**Testing**: `saltests` (pure rules in `src/common/salgitrules.h`, new `src/saltests/git507_tests.inc`); a GUI probe on the hidden desktop (`specs/507-push-tags-lightweight/probe/probe507.ps1`, on `gc_probe_lib.ps1` of 449 and the session helpers of probe 461)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (Git Client, `src/plugins/gitclient`)
**Performance Goals**: two local `for-each-ref` reads before a push (milliseconds)
**Constraints**: the Windows command line (32,767 characters); one connection per push; Git floor 2.41
**Scale/Scope**: 5 source files of the plug-in, 1 common header, 4 new + 1 changed UI string

## Constitution Check

| Principle | Check |
|---|---|
| I Build reproducibility | no new dependency; vendored tree unchanged - PASS |
| II Backward compatibility | the option keeps its place and default (off); no stored setting; the branch-less push, quick sync, commit-and-push, *New Tag*'s push and *Push Tag* unchanged - PASS |
| III Incremental modernization | a local change in the plug-in, pure rules in a header with saltests - PASS |
| IV Windows commitment | WinAPI only - PASS |
| V Plug-in architecture | no `spl_*.h` change, `LAST_VERSION_OF_SALAMANDER` unchanged - PASS |
| VI UI consistency | the dialog's checkbox text changed in user terms with a free access key; notes in the progress window's existing note area; strings in an existing bundle (rule 084), `.slt` refresh - PASS |

Public claims: no network change beyond what the user asks Git to push (the same remote, the same
connection); `PRIVACY.md` unaffected. Post-design re-check: PASS.

## Project Structure

### Documentation (this feature)

```text
specs/507-push-tags-lightweight/
├── plan.md  research.md  data-model.md  quickstart.md  contracts/push-tags.md
├── fix-log.md  closing-report.md (later)
├── probe/probe507.ps1, result_*.txt
└── tasks.md
```

### Source Code

```text
src/common/salgitrules.h            SalGitPushTagPlan, SalGitPushNewTags, sgfTagExists in SalGitFailureHeadline
src/saltests/git507_tests.inc        TestGit507 (+ include and call in saltests.cpp)
src/plugins/gitclient/gccommands.cpp GcPushTagsStep (Prepare) used by CM_PUSH and GcForcePush
src/plugins/gitclient/gcops.h/.cpp   CGcJobStep::ReportsTags -> CGcRunStep::ReportsTags
src/plugins/gitclient/gcprogress.h/.cpp  CGcRunStep::ReportsTags, CGcOpRun::TagsPushed, FinishRun, GcPwNote, headline
src/plugins/gitclient/gitclient.rh2, lang/lang.rc2   strings (contracts C3)
translations/*/gitclient.slt (.origin)   the two-stage refresh
```

**Structure Decision**: existing plug-in layout; the testable decisions are header-only in
`salgitrules.h` (shared rule for code that cannot compile a `.cpp` from `src/common`).

## Complexity Tracking

| Addition | Why needed | Simpler alternative rejected because |
|---|---|---|
| exclusion form of the tag refspecs | a branch with more tags than one command line holds would otherwise be refused | refusing is a regression for repositories `--follow-tags` served |
