# Tasks: SFTP - libssh instead of libssh2, and the post-quantum key exchange

**Input**: [spec.md](spec.md), [plan.md](plan.md), [research.md](research.md), [quickstart.md](quickstart.md). Tests are asked for by the item, so they are tasks.
`[P]` = can be done beside others. Results go into [fix-log.md](fix-log.md).

## Phase 1: Setup

- [X] T001 Download and check libssh 0.12.2 (SHA-256, signature); `tools/libssh/import_libssh.py` makes `src/common/dep/libssh/` from it
- [X] T002 Library project `src/common/dep/libssh/vcxproj/libssh.vcxproj` with `config.h`, `tc_libssh_env.h`, `tc_libssh_memory.c`; builds in Debug and Release
- [X] T003 `src/common/dep/libssh/readme.txt`: version, signature, patches with what proves them, how to update (FR-018)

## Phase 2: Foundational - the connection layer and its tests (blocks everything)

- [X] T004 `src/plugins/sftp/sshlink.h/.cpp`: connection, login, waiting with cancel and time-out, SFTP version 3
- [X] T005 `src/plugins/sftp/sshkey.h/.cpp`: key files with the limits of 572
- [X] T006 `src/plugins/sftp/sshalgs.h`: the lists, `mlkem768x25519-sha256` first
- [X] T007 `src/plugins/sftp/test/hostile_packets.cpp` and `hostile_packets_server.py`: the suite of 538-572 against the new layer, memory refusals, stop, post-quantum rows; reasons of changed expectations in `fix-log.md`
- [X] T008 `src/plugins/sftp/test/link_load.cpp`, `specs/573-sftp-libssh/probe/openssh573.py`, `Dockerfile`: threads, several steps, slow line, random stops
- [X] T009 Patches `src/common/dep/libssh/patches/01..08`, each taken away once to see what fails; decision to go on in `fix-log.md`
- [X] T010 `src/plugins/sftp/vcxproj/sftp.vcxproj`, `sftp.props`, `src/vcxproj/salamand.sln`, `gen_plugins_filter.ps1`: build with libssh

## Phase 3: User Story 1 - everything that works goes on working (P1)

**Goal**: `CSFTPSession` over `CSshLink`. **Independent test**: matrix of 572, the program with a container and a key stored by 0.8.0.

- [X] T011 [US1] `src/plugins/sftp/session.h/.cpp`: connect worker, host key, login in steps, prompts, messages, log line of the agreed algorithms
- [X] T012 [US1] `src/plugins/sftp/session.h/.cpp`: operations of files and folders, keepalive, link targets, owner and group from the listing, open files released with the session
- [X] T013 [US1] `src/plugins/sftp/fs.cpp`, `operats.cpp`, `sftputils.h/.cpp`, `keyload.h/.cpp`, `precomp.h`: no type and number of libssh2
- [X] T014 [US1] `InitSSH` / `ReleaseSSH` in `session.cpp`: start and end of libssh and OpenSSL, threads
- [X] T015 [P] [US1] `src/plugins/sftp/test/`: `hostile_open`, `key_auth`, `sftp_smoke`, `harness.cpp`, `run_*.cmd`, `libssh_lib.cmd`, over the new layer
- [X] T016 [US1] Run: `matrix572.py` (50), `openssh564.py --mb 20`, `run_hostile_open.cmd`, `run_keyauth.cmd`, `build_and_run.cmd`
- [X] T017 [US1] `specs/573-sftp-libssh/probe/sftp573_probe.ps1`: connect with an entry and a key of 0.8.0 (no question), list, copy both ways, delete, move, attributes, several panels, disconnect; compared with the build of 572
- [X] T018 [US1] Speed in the program against the build of 572: 200 MB both ways, fast line and 60 ms (SC-006)

## Phase 4: User Story 2 - a recorded connection stays secret (P1)

**Goal**: the exchange is used and never fails. **Independent test**: OpenSSH 10 and the hostile rows `kex-mlkem-*`.

- [X] T019 [US2] The agreed exchange in the session log; row in `sftp573_probe.ps1` against `tandem-sftp-test-10`
- [X] T020 [US2] `openssh573.py soak`: 1,500 connections, 0 failures (SC-002), on the final code

## Phase 5: User Story 3 - no file is lost by a rename (P1)

- [X] T021 [US3] `Rename` in `session.cpp` and its callers in `fs.cpp`, `operats.cpp`: the replacing request only after the user's agreement
- [X] T022 [US3] Rows of `sftp573_probe.ps1`: existing target with and without `posix-rename`, agreed and not (FR-007)

## Phase 6: User Story 4 - cancel works at once (P1)

- [X] T023 [US4] The stop function of the session: connect dialog, wait window, the caller's cancel; no more waiting loops in `session.cpp`
- [X] T024 [US4] `sftp573_probe.ps1` with a server that goes silent in connect, login, listing, download, upload: time from cancel to the end (SC-003), time-out without cancel (SC-004), the same with the build of 572; a cancel at an answering server keeps the connection

## Phase 7: User Story 5 - hostile server or key file (P1)

- [X] T025 [US5] `run_hostile_packets.cmd` in all four runs on the final code; key files with absurd costs in the program (`matrix572.py` rows, FR-011)
- [X] T026 [US5] `specs/573-sftp-libssh/probe/library573.py`: no known hosts, configuration, environment, no file written, no program started (FR-013), weak algorithms not offered (FR-012), wiping (FR-016)
- [X] T027 [US5] Listing with empty, too long and not UTF-8 names in the program or the test client

## Phase 8: User Story 6 - updates instead of rewriting (P2)

- [X] T028 [US6] `import_libssh.py --check` on the final tree: 0 differences
- [X] T029 [US6] libssh2 out of `src/common/dep/libssh2/`, projects, `build.cmd`, in a commit of its own
- [X] T030 [P] [US6] Notices and lists: `doc/third_party.txt`, `doc/license/`, `tools/build_vendored_notices.py`, `check_vendored_versions.py`, `check_third_party_notices.py`, `tools/sbom/components.json` and their tests

## Phase 9: Polish

- [X] T031 `PRIVACY.md`, `CHANGELOG.md`, `README.md` (FR-017); `architecture/04`, `05`, `10`, `12`, `13`; comments that name libssh2 as today's library
- [X] T032 `src/plugins/sftp/lang/lang.rc2` About text, `translations/` by the two-stage refresh
- [X] T033 Unload and load again, leak report of Debug, several panels with one stalled (FR-014, SC-007)
- [X] T034 Full Debug and Release build (Release in an own folder), `translator.vcxproj` from scratch when `src/common` shared code changed, `saltests`, encoding guard, binary hardening
- [X] T035 The related items `sftp-session-leak-after-partial-send-or-disconnect`, `sftp-key-exchange-soak-1500-connections`: note in `closing-report.md` whether they still exist
- [X] T036 Both consultants on the finished diff, then the independent review

## Order

T010-T014 in this order; T015 beside them. US1 first, the other stories use its session and probe. T029 after everything passes. T030-T032 after T029. Everything of phase 9 last.

**First usable step**: phases 1-3.
