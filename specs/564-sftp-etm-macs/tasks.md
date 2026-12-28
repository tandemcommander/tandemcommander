# Tasks: SFTP connects to a server that offers only ETM MACs

**Input**: [plan.md](plan.md), [spec.md](spec.md), [research.md](research.md), [quickstart.md](quickstart.md)
**Tests**: asked for by the specification (FR-008); written first and run against the code before the change

## Phase 1: Setup

- [ ] T001 Record the measurements of the state before (suite, hostile server and OpenSSH with the MACs of the issue) in specs/564-sftp-etm-macs/fix-log.md
- [ ] T002 [P] Keep a copy of the portable Debug edition built before the change, outside the repository, for specs/564-sftp-etm-macs/probe/sftp564_probe.ps1

## Phase 2: Foundational

- [ ] T003 One place for the lists of algorithms: src/plugins/sftp/sshalgs.h, used by src/plugins/sftp/session.cpp (vcxproj/sftp.vcxproj, filters) and src/plugins/sftp/test/hostile_packets.c, still with today's MACs
- [ ] T004 The test server negotiates its MACs, knows ETM and hmac-sha2-512, checks the client's MACs, has strict key exchange and `--macs` in src/plugins/sftp/test/hostile_packets_server.py; third argument of src/plugins/sftp/test/run_hostile_packets.cmd
- [ ] T005 The test client prints what was agreed, takes `macs=` and can let one MAC computation fail in src/plugins/sftp/test/hostile_packets.c

## Phase 3: User Story 1 - Work with a hardened server (P1)

**Goal**: a server with only ETM MACs works. **Independent test**: OpenSSH set as in the issue.

- [ ] T006 [US1] Rows for the issue, the transfers, the renewals and changes in src/plugins/sftp/test/hostile_packets_server.py; run before the change - they fail
- [ ] T007 [US1] The two ETM MACs at the end of the list in src/plugins/sftp/sshalgs.h
- [ ] T008 [P] [US1] specs/564-sftp-etm-macs/probe/openssh564.py: MACs of the issue and each one alone, AES-CTR and chacha20, 50 MB both ways with renewals, password and keys
- [ ] T009 [US1] specs/564-sftp-etm-macs/probe/sftp564_probe.ps1: the plug-in in the program (portable edition, hidden desktop) lists, downloads and uploads on a server set as in the issue; the build before shows the message

## Phase 4: User Story 2 - Nothing changes for other servers (P1)

**Goal**: the same algorithms as in 0.7.0. **Independent test**: what is agreed with a server that has all four MACs.

- [ ] T010 [US2] Rows that compare what is agreed in src/plugins/sftp/test/hostile_packets_server.py; the same comparison of the old and the new list against OpenSSH in specs/564-sftp-etm-macs/probe/openssh564.py

## Phase 5: User Story 4 - ETM is as safe as the rest (P1)

**Goal**: no crash, leak or accepted forgery. **Independent test**: the hostile rows and the old library as a negative control.

- [ ] T011 [US4] Rows with damaged, cut and dribbled ETM packets, strict key exchange, a MAC that cannot be computed in src/plugins/sftp/test/hostile_packets_server.py; run before the change
- [ ] T012 [US4] fullpacket() refuses a packet whose MAC could not be computed in src/common/dep/libssh2/src/transport.c
- [ ] T013 [US4] Negative control: the rows against the library as it was before feature 538

## Phase 6: User Story 3 - A message that says what is missing (P2)

**Goal**: the kind is named. **Independent test**: servers with nothing in common in one kind.

- [ ] T014 [US3] Rows for the five kinds, a damaged list, a refused renewal in src/plugins/sftp/test/hostile_packets_server.py; run before the change
- [ ] T015 [US3] The reason is recorded and kept in src/common/dep/libssh2/src/kex.c and src/common/dep/libssh2/src/session.c
- [ ] T016 [US3] A renewal that fails at once is reported in src/common/dep/libssh2/src/packet.c

## Phase 7: Polish

- [ ] T017 [P] The patches in src/common/dep/libssh2/readme.txt
- [ ] T018 All suites: the hostile one with the ordinary MAC and with each ETM MAC alone, also optimised without assert; run_hostile_open.cmd, run_keyauth.cmd, build_and_run.cmd; results in specs/564-sftp-etm-macs/fix-log.md
- [ ] T019 build.cmd, encoding guard, saltests, translator.vcxproj (Release|Win32) from scratch
- [ ] T020 Independent review, consultations; findings in specs/564-sftp-etm-macs/fix-log.md
- [ ] T021 CHANGELOG.md with issue #46, specs/FEATURE-HISTORY.md, closing report, answer for the issue in specs/564-sftp-etm-macs/reply.md

## Dependencies

T003-T005 before all stories. US1 needs T007; US2 is checked with it; US4 and US3 do not depend on each other. T017-T021 last.

## Parallel execution

T008 can be written beside T007; the suites of T018 run at the same time (own ports and folders). Builds into one folder never do.

## Implementation strategy

MVP: phases 1 to 3. Then the safety rows, then the message.
