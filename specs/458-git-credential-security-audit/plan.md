# Implementation Plan: Git Client sign-in and password storage after an independent security audit

**Branch**: `458-git-credential-security-audit` | **Date**: 2026-12-08 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/458-git-credential-security-audit/spec.md`

## Summary

Fix every Git Client finding of the eight-reviewer audit (`evidence/FINDINGS.md`, ~60 ids) inside
the existing design of features 455 / 457, each with a test that fails on the code at `25a60858`
and passes after. No new functionality, no plug-in ABI change, no askpass protocol change.

Decisions followed (all of `decisions.md`, made by the run's decision agent for the AFK
maintainer): Q1 R3-5 not a defect; Q2 pipe label at the server's own integrity level, no protocol
change; Q3 per-computer portable store name with a one-time adoption; Q4 in-memory pause of a
tab's background fetch after a refusal, no refused mark on 403; Q5 one refusal function - network
/ background runs end the job, write runs answer "no" for https and end only verified asking ssh
processes; Q6 thread-modal sign-in question; Q7 only this audit's findings; Q8 wipe every
conversion, forms read secrets only when asked, 457 contracts corrected in place; Q9 per-finding
refinements (R3-5, R6-8, R8-7 mechanism, R8-8 b, the "Stored for" user name are not defects).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143, pure WinAPI
**Primary Dependencies**: Git for Windows 2.51 (external program), OpenSSH (Git's 10.2, Windows' 9.5), DPAPI (`CryptProtectData`), named pipes, job objects
**Storage**: the plug-in's DPAPI store file (`credentials.dat`; portable: per account and computer), the user's Git configuration files (written only by Git)
**Testing**: `saltests` (pure rules in `src/common/salgitcred.h` / `salgitrules.h`, new `src/saltests/git458_tests.inc`); standalone harnesses from `evidence/R*` rebuilt against the fixed sources (store, channel, heap); Git fixture runs with marker helpers and the local logging SSH / 401 HTTP servers; hidden-desktop GUI probes (`probe/probe458.ps1`) for window behaviour
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (`gitclient.spl`) + its askpass program (`tcgitaskpass.exe`)
**Performance Goals**: at most one extra short Git process per local write run (FR-001); the Git window answers within 1 s while a helper hangs (SC-005)
**Constraints**: CLAUDE.md standing rules (UTF-8 / WTF-8, never cut a path, never lose data, safe replace, plug-in ABI append-only, rules 143 / 421 for modal loops and idle decisions); constitution backward compatibility (existing stores keep working; the entropy and description never change)
**Scale/Scope**: ~60 findings in 9 source files + 1 header + the askpass program; 6 implementation groups

## Constitution Check

| Principle | Check | Result |
|---|---|---|
| I Build reproducibility | no new dependency; vendored only; `build.cmd` unchanged | PASS |
| II Backward compatibility (0.1.0 baseline) | store format, entropy and description unchanged; the portable store's new per-computer name adopts the old file once when it decrypts (457 is not yet released - 0.5.0 carries 430-456); settings unchanged | PASS |
| III Incremental modernization | fixes inside the existing design; no rewrite | PASS |
| IV Windows commitment | WinAPI only (integrity labels, job objects, NtQueryInformationProcess) | PASS |
| V Plug-in architecture preservation | no `LAST_VERSION_OF_SALAMANDER` change; no ABI change; askpass ships with the plug-in | PASS |
| VI UI consistency | new strings in free slots of the plug-in's string table, `.slt` refresh by the run; Fluent / Classic icons untouched | PASS |
| Public claims | `PRIVACY.md` changes in the same change (portable store per computer; FAT recovery made true) | PASS (FR-070) |

Re-check after design: PASS (no design element violates a principle).

## Project Structure

### Documentation (this feature)

```text
specs/458-git-credential-security-audit/
├── plan.md, research.md, data-model.md, quickstart.md, decisions.md
├── contracts/refusal-and-channel.md   # the refusal function, the pipe label, store rules
├── evidence/                         # FINDINGS.md, QUESTIONS.md, R1..R8 harnesses
├── probe/                            # probe458.ps1 and results
├── fix-log.md, tasks.md, closing-report.md
```

### Source Code (repository root)

```text
src/common/salgitcred.h               # G1 pure rules
src/saltests/git458_tests.inc         # G1.. tests (new), registered in saltests.cpp
src/plugins/gitclient/gccred.cpp/.h   # G2 channel, G3 store, G4 handlers / refusal
src/plugins/gitclient/askpass/tcgitaskpass.cpp   # G2 (no protocol change)
src/plugins/gitclient/gcprocess.cpp/.h           # G4 ssh / batch / untrusted / env
src/plugins/gitclient/gcsignin.cpp/.h            # G5 dialog, question, Passwords page (G3 parts)
src/plugins/gitclient/gcframe.cpp, gcprogress.cpp, gcdialogs.cpp, gcform.cpp, gitclient.cpp  # G5 / G6
src/plugins/gitclient/gitclient.rh2, lang/lang.rc2  # new strings (free slots)
PRIVACY.md, help/src/hh/salamand/*gitclient*.htm    # G6 documents
specs/457-git-sign-in-credentials/contracts/*.md, research.md  # G6 corrections in place
```

**Structure Decision**: implementation in six sequential groups (order G1, G4, G2, G3, G5, G6), each by one implementation agent
on this branch, each committing its own work with its tests, the next starting from the previous
commit (files overlap between groups, so no parallel work on the sources):

| Group | Findings | Main files | Tests |
|---|---|---|---|
| **G1 pure rules** | R3-1, R3-2 / R3-6 / R4-2, R3-3, R3-9, R4-5, R4-6, R4-10, R5-5, R5-1 / R8-3 (rule "may reach a remote"), Q5 refusal action rule, R2-2 name rule, R6-3 `SalGitCredEraseWiped`, R2-7 shared size limit | `salgitcred.h` (+ callers only as far as signatures need) | `git458_tests.inc`: each row fails on the old header (shown by building the tests first) |
| **G2 channel** | R1-1, R1-2, R1-3, R1-4, R7-3, R5-4, R8-8 a | `gccred.cpp` (server), `gcprocess.cpp` (env wipe), `gcframe.cpp` (drain), `tcgitaskpass.cpp` (no protocol change) | `evidence/R1/r1.cpp` rebuilt as `probe/chan458.cpp` against the real `GcOwnerOnlySd` / server code paths; Low-IL open refused, squat refused for a lower level, stalled clients freed |
| **G3 store** | R2-1, R2-2, R2-3, R2-4, R2-5 (store side), R2-6, R2-7, R2-8, R6-3 / R6-4 / R6-5 call sites, R3-7, R3-9 call site | `gccred.cpp` (store), `gcsignin.cpp` (Passwords page) | `evidence/R2/store.cpp` re-extracted from the fixed `gccred.cpp` (`probe/store458.cpp`): S2 / S3 / S4 / S5 / S6 fail before, pass after; R2-2 adoption rows |
| **G4 process / refusal** | R5-1 / R8-3, R5-2 / R5-3 / R8-4 / R8-2 (refusal function, ssh ancestor end), R5-6, R8-5, R4-4 | `gcprocess.cpp`, `gccred.cpp` (handlers), `gccred.h` | Git fixture runs against `evidence/R5/sshsrv.py` (0 empty attempts; 6 / 78 before) and `evidence/R8/killwrite` (no `index.lock`); saltests for the pure rules |
| **G5 dialogs and windows** | R4-1, R4-3, R4-7, R4-8, R4-9, R7-1, R7-2, R7-4, R8-1, R8-6, R3-4, R3-8, R6-6, R6-7, R2-5 (UI) | `gcsignin.cpp`, `gcframe.cpp`, `gcprogress.cpp`, `gcdialogs.cpp`, `gcform.cpp` | `evidence/R4/test*.ps1` Git rows; GUI rows in `probe/probe458.ps1` (slow helper, thread-modal, clone close / cancel, resize) |
| **G6 secrets and documents** | R6-1, R6-2, R2-9, F2 / R8-7 comments, PRIVACY.md, help, 457 contract corrections | `gitclient.cpp`, `gcform.cpp`, `gcprocess.cpp`, documents | `evidence/R6/heap.cpp` against the real `GcU8` / `GcW`; memory-scan probe row |

Then by the run itself: translations (`.slt` refresh of `gitclient`), `build.cmd full`, saltests,
encoding guard, the GUI probe `probe458.ps1` with the 457 regression probes, refute-first reviews.

## Complexity Tracking

| Item | Why needed | Simpler alternative rejected because |
|---|---|---|
| ssh ancestor walk (Q5) | ends ssh without killing a write step's Git | killing the job leaves `index.lock` and a half checkout (R8-2, reproduced) |
| per-computer portable store name (Q3) | DPAPI keys are per computer | documenting only leaves stores set aside and passwords dropped |
