# Tasks: The SFTP plug-in is safe against a hostile server

**Input**: [spec.md](spec.md), [plan.md](plan.md), [research.md](research.md), [quickstart.md](quickstart.md)

## Phase 1: Setup

- [X] T001 Store the hostile server, the client and the runner in src/plugins/sftp/test/ and record the result against the unpatched library in specs/538-sftp-libssh2-fixes/fix-log.md (FR-007)

## Phase 2: User Story 1 - connecting is safe (P1)

**Independent test**: the rows of the connection and the login

- [X] T002 [US1] Take over the transport and cipher fixes in src/common/dep/libssh2/src/transport.c, crypt.c, mac.c, cipher-chachapoly.c (FR-002, FR-005)
- [X] T003 [US1] Take over the packet, session and key exchange fixes in packet.c, session.c, kex.c, hostkey.c (FR-004, FR-005)
- [X] T004 [US1] Take over the login and key file fixes in userauth.c, userauth_kbd_packet.c, pem.c, misc.c, bcrypt_pbkdf.c (FR-004, FR-005)
- [X] T005 [US1] Take over the fixes of the Windows backend in wincng.c (FR-004, FR-005)

## Phase 3: User Story 2 - working is safe (P1)

**Independent test**: the rows of the channel and of SFTP

- [X] T006 [US2] Take over the channel fixes in channel.c (FR-004, FR-005)
- [X] T007 [US2] Take over the SFTP fixes, with the length of a link reply, in sftp.c (FR-003, FR-004, FR-005)
- [X] T008 [US2] Compare the length checks of every reply the plug-in reads in sftp.c, packet.c and channel.c and add rows for what is found (FR-004)

## Phase 4: User Story 3 - every fix is accounted for (P2)

- [X] T009 [US3] Record the patches and the fixes not taken over in src/common/dep/libssh2/readme.txt (FR-001)
- [X] T010 [US3] Write the verdict on every later commit into specs/538-sftp-libssh2-fixes/research.md (FR-001)

## Phase 5: Checks

- [X] T011 Run the new regression on both trees, run_hostile_open, run_keyauth, sftp_smoke, build_and_run, the encoding guard, build.cmd and the SFTP window probe; record them in specs/538-sftp-libssh2-fixes/fix-log.md (FR-006, FR-007)

## Dependencies

T001 first; T002 to T007 in this order (later upstream fixes build on earlier ones); T008 after T007; T009 to T011 last.
