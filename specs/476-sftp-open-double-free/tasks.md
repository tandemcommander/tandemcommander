# Tasks: SFTP no longer frees a server's reply twice (CVE-2026-66032)

**Input**: `specs/476-sftp-open-double-free/` - spec.md, plan.md, research.md, quickstart.md
**Tests**: requested by the spec (FR-005): the hostile-server regression, before and after.

## Phase 1: Setup

- [ ] T001 Start `specs/476-sftp-open-double-free/fix-log.md` with the measurement at 44e46444 (6 / 8, the `okbad` double free, the `okdrop` finding and its two failed attempts) and save the before output to `specs/476-sftp-open-double-free/probe/result_before.txt` by running `src/plugins/sftp/test/run_hostile_open.cmd` on the unpatched tree

## Phase 2: Foundational

- [ ] T002 Audit `src/common/dep/libssh2/src/sftp.c` for every free of a reply followed by a wait into the same pointer; record the result in `specs/476-sftp-open-double-free/fix-log.md` (research R4)

## Phase 3: User Story 1 - a hostile server cannot corrupt the heap (P1)

**Goal**: the FX_OK reply is freed exactly once on every path of `sftp_open()`.
**Independent test**: `run_hostile_open.cmd` rows `okbad` and `okdrop` PASS.

- [ ] T003 [US1] Apply upstream commit 5e477614 in `src/common/dep/libssh2/src/sftp.c` `sftp_open()`: `data = NULL;` right after `LIBSSH2_FREE(session, data);` in the FX_OK branch, with a "Tandem Commander local patch (feature 476)" comment naming CVE-2026-66032
- [ ] T004 [US1] Record the patch in `src/common/dep/libssh2/readme.txt` *Local patches* (CVE, GHSA, upstream commit, drop it when a release containing the fix is vendored) and name the regression harness
- [ ] T005 [US1] Run `src/plugins/sftp/test/run_hostile_open.cmd` on the patched tree; save the output to `specs/476-sftp-open-double-free/probe/result_after.txt` (expected 8 / 8)
- [ ] T006 [US1] Negative control: the libssh2 tree of the parent of the fix commit in a worktree under the scratchpad, `run_hostile_open.cmd <that libssh2 folder>`; save to `specs/476-sftp-open-double-free/probe/result_negative.txt` (expected 6 / 8, `okbad` double free)

## Phase 4: User Story 2 - real servers keep working (P1)

**Goal**: the quirk (FX_OK then HANDLE) and plain refusals behave as before.
**Independent test**: rows `okhandle` and `nofile` PASS; the plug-in builds.

- [ ] T007 [US2] Confirm rows `okhandle` / `nofile` PASS in `specs/476-sftp-open-double-free/probe/result_after.txt`, and `.\build.cmd` builds `sftp.spl` from the patched `src/common/dep/libssh2/src/sftp.c` (`BUILD SUCCEEDED`)

## Phase 5: Polish

- [ ] T008 Finding on the way (severity 2): list the local patches of feature 217 (`session.c` host-key destructor, `wincng.c` bignum trim, CNG handles) in `src/common/dep/libssh2/readme.txt` *Local patches*
- [ ] T009 [P] `python tools/check_encoding.py --strict` → `TOTAL: 0 finding(s)`; `saltests` is not needed (no core or `src/common` code outside the vendored library changed) - record in `specs/476-sftp-open-double-free/fix-log.md`
- [ ] T010 Complete `specs/476-sftp-open-double-free/fix-log.md` (before / after, commands, results)

## Dependencies

T001 → T002 → T003 → T004 → T005 → T006 → T007; T008 any time before T005; T009, T010 last.
US2 depends on US1's build only (the same file).

## Parallel opportunities

T008 and T004 touch the same file (sequential); T009 can run with T010.

## Implementation strategy

MVP = US1 (T003-T006): the one-line fix with its before / after proof; US2 is the regression guard on the same run.
