# Implementation Plan: Repeatable test of long paths and Unicode names in the running program

**Branch**: `523-regression-suite` | **Date**: 2026-12-21 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/523-regression-suite/spec.md` (backlog item `long-path-and-unicode-regression-suite`)

## Summary

A new tool folder `tools/regression/` holds one host command, `run-regression.ps1`, that starts Windows
Sandbox headless (`wsb start` with a configuration: no network, no clipboard / printer / audio / video
redirection), shares the Release build read-only and an output folder writable, opens the sandbox's user
session through `wsb connect` on a hidden desktop (`tools/run_on_hidden_desktop.ps1`, as feature 464), and
runs the suite in four states: code page 1250 and 65001 (each set in the registry and the sandbox restarted),
each with `LongPathsEnabled` 1 and 0 (per process, no restart). Inside the sandbox `sbx-state.ps1` generates the
test data (`make_testdata.ps1`, the attachment translated to English and extended with an unpaired
surrogate and an escaped manifest), runs `suite.ps1` (the attachment's tests limited to the ten operations of
the item, driven by window messages through a self-contained native helper `native.cs`) and copies the
Application event log, WER dumps and the program's bug reports to the output folder. Every row's verdict
counts crashes (process ended, unresponsive, crash window, bug report, dump, Application-log event of the
program - checked after the suite closed the program) and the disk (manifest verification). The host prints
PASS / FAIL / KNOWN per row and state and exits with the number of FAIL rows.

Maintainer decisions followed: both decisions of the item are procedure (never split; ten attempts / ten
reviews); the run keeps them as the batch's rules. Not added to the release steps - a `decision` item asks the
maintainer (item *Approach*).

## Technical Context

**Language/Version**: Windows PowerShell 5.1 (inside the sandbox and on the host; no PowerShell 7 in a fresh sandbox), C# 5 through `Add-Type`
**Primary Dependencies**: Windows Sandbox and its `wsb` CLI (Windows 11 24H2+), `tools/run_on_hidden_desktop.ps1`, a Release build of the program
**Storage**: files in the output folder (results JSON lines, text summaries, logs, captures, event logs, dumps)
**Testing**: the suite itself; negative controls: the 0.6.1 portable build (515 crash) and a manifest with an added item (missing-item detection); host checks before/after (registry key hash, clipboard, no foreign sandbox)
**Target Platform**: Windows 11 host with Windows Sandbox
**Project Type**: developer tool (scripts), nothing shipped
**Performance Goals**: four states within two hours (SC-005)
**Constraints**: never touch the host's registry key, clipboard or visible desktop; one sandbox at a time; Release build only (no debug runtime in the sandbox)
**Scale/Scope**: ~10 operation groups, ~30 rows per state, ~400 generated items

## Constitution Check

| Principle | Check | Result |
|---|---|---|
| I. Build reproducibility | no change to the build, project files or vendored code; scripts only | PASS |
| II. Backward compatibility | no product change; tests the shipped behaviour | PASS |
| III. Incremental modernization | adds a test tool, no rewrite | PASS |
| IV. Windows commitment | Windows Sandbox, Windows code pages and long-path setting | PASS |
| V. Plugin architecture | the plug-ins (ZIP for pack/unpack) are exercised, not changed | PASS |
| VI. UI consistency | no UI change | PASS |
| Release documentation | no release step added without the maintainer (decision item) | PASS |

## Project Structure

### Documentation (this feature)

```text
specs/523-regression-suite/
├── plan.md, research.md, data-model.md, quickstart.md
├── contracts/command.md        # the host command, its options, outputs, exit codes
├── contracts/results.md        # result line format, verdict rules, known-failures file
├── fix-log.md
└── probe/                      # runs of the suite kept as evidence (summaries)
```

### Source Code (repository root)

```text
tools/regression/
├── README.md               # what, how to run, what fails a test, how to read results
├── run-regression.ps1      # host command (FR-001, FR-006..FR-010)
├── sbx-state.ps1           # inside the sandbox: one state (data, suite, evidence collection)
├── suite.ps1               # the tests (FR-003, FR-004, FR-005)
├── lib.ps1                 # window driving, verdicts, crash evidence
├── native.cs               # Win32 helpers (windows, messages, \\?\ file ops, list view read, capture)
├── make_testdata.ps1       # data generator + manifest + verifier (FR-002, FR-005)
└── known-failures.json     # KNOWN rows (FR-012), empty or with owning slugs
```

**Structure Decision**: a tool folder beside `tools/portable`, `tools/release`; the in-sandbox parts are read
from the mapped repository (`C:\map\repo\tools\regression`).

## Complexity Tracking

None.
