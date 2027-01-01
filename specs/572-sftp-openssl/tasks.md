# Tasks: SFTP - Ed25519 keys and servers, Curve25519 and AES-GCM

**Input**: [spec.md](spec.md), [plan.md](plan.md), [research.md](research.md), [quickstart.md](quickstart.md). Tests are asked for by the specification (FR-010).

## Phase 1: Setup

- [X] T001 Measure the state before: `specs/572-sftp-openssl/probe/matrix572.py` with the client of HEAD (12 of 32)
- [X] T002 Write `tools/openssl/import_openssl.py` (checks the SHA-256, Configure, generated files, closure of sources and headers, `--check`)
- [X] T003 Make the tree `src/common/dep/openssl/` with `vcxproj/openssl.vcxproj` and `vcxproj/tc_openssl_env.h`; add the project to `src/vcxproj/salamand.sln`, skip it in `src/vcxproj/gen_plugins_filter.ps1` when the plug-in is off

## Phase 2: Foundational

- [X] T004 Rewrite `src/common/dep/libssh2/src/openssl.c` for OpenSSL 3 (bounds, results, allocators, passphrase codes)
- [X] T005 [P] Small patches of libssh2: `src/common/dep/libssh2/src/mac.c` (leak), `src/transport.c` (AES-GCM length)
- [X] T006 Build the plug-in with it: `src/plugins/sftp/vcxproj/sftp.props`, `sftp.vcxproj`; start, end and threads in `src/plugins/sftp/session.cpp`
- [X] T007 Build the suites with OpenSSL: `src/plugins/sftp/test/openssl_lib.cmd`, `run_hostile_packets.cmd`, `run_hostile_open.cmd`, `run_keyauth.cmd`; leak counter for the blocks of OpenSSL in `hostile_packets.c`

## Phase 3: User Story 1 - modern servers (P1)

Independent test: rows `host-*`, `kex-*`, `cipher-*` of the matrix.

- [X] T008 [US1] Offer Curve25519, AES-GCM and `ssh-ed25519` in `src/plugins/sftp/sshalgs.h`
- [X] T009 [US1] Hostile rows for the new algorithms in `src/plugins/sftp/test/hostile_packets_server.py`
- [X] T010 [US1] The same against a real OpenSSH in `specs/564-sftp-etm-macs/probe/openssh564.py`
- [ ] T011 [US1] Download speed against the CNG client (SC-005), recorded in `specs/572-sftp-openssl/fix-log.md`

## Phase 4: User Story 2 - the key one has (P1)

Independent test: rows `key-*`, `wrong-pass-*`, `no-pass-*` of the matrix.

- [X] T012 [US2] Accept PKCS#8, classic ECDSA and Ed25519, refuse `.ppk`, `sk-*`, DSA with a text: `src/plugins/sftp/keyload.cpp`, `keyload.h`, rules in `test/harness.cpp`
- [X] T013 [US2] Texts in `src/plugins/sftp/lang/lang.rc2`, `lang.rh`; passphrase question only for a passphrase error in `session.cpp`

## Phase 5: User Story 3 - known servers stay known (P1)

Independent test: a server with RSA, ECDSA and Ed25519 keys and an entry stored by 0.8.0.

- [X] T014 [US3] `ssh-ed25519` last in `src/plugins/sftp/sshalgs.h`; order proved in `openssh564.py`
- [X] T015 [US3] The same in the program, with the unload and the second load of the plug-in and the empty leak report of the Debug build (FR-011): `specs/572-sftp-openssl/probe/sftp572_probe.ps1`

## Phase 6: User Story 4 - no SHA-1 signature (P2)

Independent test: rows `sign-*` of the hostile suite.

- [X] T016 [US4] The choice of the signature and the second try in `src/common/dep/libssh2/src/userauth.c`, `libssh2_priv.h`, `include/libssh2.h`
- [X] T017 [US4] The two messages in `src/plugins/sftp/session.cpp`

## Phase 7: User Story 5 - anybody builds it (P2)

Independent test: a build from a fresh clone without Perl and NASM on the path.

- [ ] T018 [US5] Build a fresh clone of the branch with a path without Perl and NASM; `import_openssl.py --check`
- [X] T019 [US5] `src/common/dep/openssl/readme.txt`: version, switches and why, how to update, what to run after it

## Phase 8: Polish

- [X] T020 [P] `specs/572-sftp-openssl/probe/library572.py`: what the library imports, `OPENSSL_CONF` ignored, no path of the build machine
- [X] T021 [P] `src/common/dep/libssh2/readme.txt`: the OpenSSL build, the patches of `wincng.c` not compiled any more, how a fix of upstream's `openssl.c` is carried over
- [X] T022 [P] Records: `tools/sbom/components.json`, `tools/build_vendored_notices.py`, `tools/check_vendored_versions.py`, `doc/third_party.txt`, `doc/license/`
- [X] T023 [P] Documents: `architecture/02`, `04`, `12`, `13`, `CLAUDE.md` (number of projects), `README.md`, `CHANGELOG.md`
- [X] T024 Translations of the changed texts: `translations/*/sftp.slt`, `sftp.origin`, `translations/ui-overrides.json`
- [ ] T025 All checks of `quickstart.md` and of step 6 of the run (encoding guard, `build.cmd full`, `saltests`, hardening, translator from scratch)
- [ ] T026 Second opinion on the diff, independent review with the comparison of `openssl.c` function by function, findings fixed

## Dependencies

Phase 1, then 2, then the stories; T011, T015, T018 need the finished code, T025 everything before it, T026 the results of T025. US1 to US4 can be tested alone.
Parallel: T019 to T023 (different files). Smallest useful part: phases 1 to 3.
