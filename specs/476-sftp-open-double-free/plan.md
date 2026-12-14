# Implementation Plan: SFTP no longer frees a server's reply twice (CVE-2026-66032)

**Branch**: `476-sftp-open-double-free` | **Date**: 2026-12-14 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/476-sftp-open-double-free/spec.md`

## Summary

The vendored libssh2 1.11.1 `sftp_open()` frees the STATUS FX_OK reply and then waits for a HANDLE
into the same pointer; when that wait fails with an error other than EAGAIN / BUFFER_TOO_SMALL the
stale pointer is freed again (CVE-2026-66032). The fix is upstream's one line (commit
5e4776146552d898b9c0e1b313cd093fa8dc92d0, `data = NULL;` after the free), applied as a marked local
patch and listed in `src/common/dep/libssh2/readme.txt` *Local patches*. The proof is the
hostile-server regression `src/plugins/sftp/test/run_hostile_open.cmd` (committed at the start of
the feature): 6 / 8 at the unpatched tree (`okbad` rows: double free), 8 / 8 after.

Maintainer decisions followed: none (the item has none).

Finding on the way (severity 2, fixed here): the readme's *Local patches* list does not name the
local patches of feature 217 (`session.c` host-key destructor, `wincng.c` bignum trim and CNG
handles) - a future update could drop them unknowingly.

## Technical Context

**Language/Version**: C (libssh2, compiled as C by MSVC v143), Python 3 for the test server
**Primary Dependencies**: vendored libssh2 1.11.1 (WinCNG backend); paramiko (test server only, not shipped)
**Storage**: N/A
**Testing**: `src/plugins/sftp/test/run_hostile_open.cmd` (8 rows); `build.cmd` (the sftp plug-in compiles the same sources)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application, plug-in (`sftp.spl`)
**Performance Goals**: N/A (one pointer assignment)
**Constraints**: the plug-in ABI and settings are untouched; no UI strings change
**Scale/Scope**: one line in `sftp.c`, readme entries, test harness

## Constitution Check

- I. Build Reproducibility: the vendored source stays in the tree, the patch is marked and listed; PASS.
- II. Backward Compatibility: real servers behave as before (control rows `okhandle`, `nofile`); PASS.
- III. Incremental Modernization: a minimal patch now, the library update stays its own item; PASS.
- IV. Windows Platform Commitment: unchanged; PASS.
- V. Plugin Architecture Preservation: no plug-in interface change; PASS.
- VI. UI Consistency: no UI change; PASS.

## Project Structure

### Documentation (this feature)

```text
specs/476-sftp-open-double-free/
├── spec.md, plan.md, research.md, quickstart.md, tasks.md
├── fix-log.md
├── probe/          # outputs of the regression (before / after / negative control)
└── checklists/requirements.md
```

No data model and no contracts: the feature changes no data and no interface.

### Source Code (repository root)

```text
src/common/dep/libssh2/src/sftp.c        # the one-line local patch in sftp_open()
src/common/dep/libssh2/readme.txt        # Local patches: feature 476 (and the missing 217 entries)
src/plugins/sftp/test/hostile_open.c     # regression client (tracking allocator)
src/plugins/sftp/test/hostile_open_server.py  # hostile SFTP server + runner
src/plugins/sftp/test/run_hostile_open.cmd    # build + run (optional libssh2 folder for a negative control)
```

**Structure Decision**: the test harness lives next to the existing libssh2 harnesses of the plug-in
(`run_keyauth.cmd`), with the same compile settings.

## Complexity Tracking

None.
