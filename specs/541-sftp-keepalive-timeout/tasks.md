# Tasks: SFTP keeps the operation time-out with keepalive on

**Input**: [spec.md](spec.md), [plan.md](plan.md), [research.md](research.md), [quickstart.md](quickstart.md)

## Phase 1: Setup

- [X] T001 Add the rows `ka-*` and `no-ka-*`, the time and processor time check to src/plugins/sftp/test/hostile_packets.c and hostile_packets_server.py and record the result against the unchanged library in specs/541-sftp-keepalive-timeout/fix-log.md (FR-007)

## Phase 2: User Story 1 - a slow server is not reported as lost (P1)

**Independent test**: the rows `ka-slow-*`, `ka-upload-slow`, `ka-download-slow`, `ka-read-trickle*`

- [X] T002 [US1] Note in src/common/dep/libssh2/src/transport.c and libssh2_priv.h when channel data last moved (FR-004)
- [X] T003 [US1] Rework `_libssh2_wait_socket()` in src/common/dep/libssh2/src/session.c: the smaller of the two times, the keepalive sent and the wait continued; no overflow with a very long interval, a direction cleared by a key exchange inside the keepalive's send, the 2 s of disconnecting kept (FR-001, FR-002, FR-004)
- [X] T004 [US1] Leave the limit of 60 s out of a wait with an operation time-out in src/common/dep/libssh2/src/packet.c and sftp.c (FR-006)

## Phase 3: User Story 2 - a dead operation ends (P1)

**Independent test**: the rows `ka-silent`, `ka-no-answer-*`, `ka-upload-stopped*`, `no-ka-upload-stopped`

- [X] T005 [US2] Check the time-out on every pass in src/common/dep/libssh2/src/session.c (FR-003)
- [X] T006 [US2] A blocked send waits only for a writable socket in src/common/dep/libssh2/src/transport.c (FR-005)

## Phase 4: Record and checks

- [X] T007 Record the patch in src/common/dep/libssh2/readme.txt (FR-008)
- [X] T008 Run the whole regression, run_hostile_open, run_keyauth, build_and_run, a randomized correct server written for this feature (that of 538 was not kept), the encoding guard, build.cmd and GUI probe 133; record them in specs/541-sftp-keepalive-timeout/fix-log.md (FR-007)

## Dependencies

T001 first; T002 before T003 and T005; T006 to T008 last.
