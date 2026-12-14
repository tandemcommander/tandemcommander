# Implementation Plan: SFTP - the approved host key is the only key a later round accepts

**Branch**: `487-sftp-hostkey-approval` | **Date**: 2026-12-14 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/487-sftp-hostkey-approval/spec.md`

## Summary

`CSFTPSession::Connect` (SFTP plug-in) repeats a non-interactive connect attempt on a worker thread
and services, on the UI thread, what the attempt asked for (host key, passphrase, password). After
the user answered the host-key dialog with *Trust* or *Once* it set `BOOL TrustHostKeyOnce`, and
`EvaluateHostKey` then accepted *any* key the trust store did not match for every later round of the
connect - measured: a server that presents key A and then key B receives the password on B.

The fix replaces the flag by an **approval**: the whole base64 key blob, the host and the port the
user was shown (`ApprovedHostKeyB64`, `ApprovedHost`, `ApprovedPort`, plus the fingerprint for the
log and the warning). `EvaluateHostKey` accepts without a question only a key the store matches
exactly or that the pure rule `SalSshHostKeyApprovalCovers` (new header-only
`src/common/salsshhostkey.h`, saltests) says equals the approval. Any other key brings the question
back in the existing warning variant ("host key has changed"), with the approved key's fingerprint
as the previous one, and a log line - nothing is sent on that connection. The key the dialog is
about is kept whole on the heap (`PendingHostKeyB64`, ownership moved from `EvaluateHostKey`) and is
what *Trust* stores and what the approval holds - no longer the dialog's 4096-character copy.

Maintainer decisions followed: none (the item has none). Autonomous choices: spec *Clarifications*.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: vendored libssh2 (unchanged), Salamander plug-in API (unchanged)
**Storage**: none new - the trust store (`HostKeys`, registry of the plug-in) is unchanged
**Testing**: `saltests` (pure rule), GUI probe `specs/487-sftp-hostkey-approval/probe/sftp487_probe.ps1` with the paramiko server `swapsftp.py` on the hidden desktop
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (`sftp.spl`)
**Performance Goals**: n/a (one string compare per round)
**Constraints**: no new UI strings (no `.slt` refresh); plug-in ABI untouched; English-only log text
**Scale/Scope**: `session.h`, `session.cpp` of the SFTP plug-in; one new header; one saltests `.inc`

## Constitution Check

| Principle | Check |
|---|---|
| I. Build reproducibility | no new dependency; header-only rule; builds with `build.cmd` |
| II. Backward compatibility | the trust store format and registry layout unchanged; a server with one key behaves as before (probe SAME rows) |
| III. Incremental modernization | a local change of the connect state, no rewrite |
| IV. Windows commitment | n/a |
| V. Plug-in architecture | no plug-in API change (`spl_*.h`, `LAST_VERSION_OF_SALAMANDER` untouched) |
| VI. UI consistency | the existing dialog and its warning variant reused; no new text |

Gate: PASS (pre- and post-design).

## Project Structure

### Documentation (this feature)

```text
specs/487-sftp-hostkey-approval/
├── plan.md, research.md, data-model.md, quickstart.md
├── contracts/hostkey-approval.md
├── probe/ (sftp487_probe.ps1, swapsftp.py, result_*.txt)
├── fix-log.md
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salsshhostkey.h            new: SalSshHostKeyApprovalCovers, SalSshHostKeyAskAsChanged
src/saltests/sshhostkey487_tests.inc  new: checks of the rule (+ include and call in saltests.cpp)
src/plugins/sftp/session.h            TrustHostKeyOnce -> approval + pending key; KeyB64 array removed
src/plugins/sftp/session.cpp          ctor / dtor, EvaluateHostKey, Connect
```

**Structure Decision**: the existing plug-in files; the pure rule in `src/common/` (CLAUDE.md
*Working method*; header-only because plug-ins compile no `.cpp` of `src/common`).

## Complexity Tracking

None.
