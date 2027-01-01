# Implementation Plan: SFTP - libssh instead of libssh2, and the post-quantum key exchange

**Branch**: `573-sftp-libssh` | **Date**: 2027-01-01 | **Spec**: [spec.md](spec.md)

## Summary

The SFTP plug-in gets another SSH library: libssh 0.12.2, its client only, as sources linked statically into `sftp.spl`, on the OpenSSL that feature 572 brought. A new class of ours,
`CSshLink`, holds the connection, the login, the waiting and the SFTP protocol; `CSFTPSession` keeps its interface and calls it. With the library comes the exchange
`mlkem768x25519-sha256`. libssh2 leaves in a commit of its own at the end.

**Maintainer decisions followed**: libssh instead of libssh2; the post-quantum exchange is part of this change; done directly after 572.

The risk check of the item (its Approach, step 1) came before this plan: [fix-log.md](fix-log.md). Result: eight patches, 383 lines added, none deep (a ninth, three lines, came with the review of the finished diff); every suite passes. The design questions,
among them **why the SFTP client is our own and not the library's**, its size, the patches with their lines and the cost of the next update: [research.md](research.md).

## Technical Context

**Language/Version**: C (libssh, OpenSSL), C++20 (plug-in, test programs), Python 3 (import script, test servers, probes), PowerShell (probe of the program)
**Primary Dependencies**: libssh 0.12.2 (new, LGPL 2.1+), OpenSSL 3.5.10; libssh2 1.11.1 removed
**Storage**: unchanged (stored host keys, bookmarks)
**Testing**: `run_hostile_packets.cmd` (four runs), `run_hostile_open.cmd`, `run_keyauth.cmd`, `build_and_run.cmd`, `matrix572.py`, `openssh573.py`, `openssh564.py`, a probe of the program, `build.cmd`, `saltests`
**Target Platform**: Windows 11 x64
**Performance Goals**: at most 10 % slower than 572 (SC-006); cancel within 1.5 s (SC-003)
**Constraints**: no new shipped file; build without CMake or any download; no known hosts, configuration, environment; unloadable plug-in; plug-in interface and stored data unchanged
**Scale/Scope**: 67 C files vendored, 24 out; about 2,000 new lines of ours; `session.cpp` loses its waiting loops

## Constitution Check

| Principle | Result |
|---|---|
| I Build reproducibility | PASS - sources in the repository, SHA-256 and signature recorded, `--check` says that the tree is release plus patches |
| II Backward compatibility | PASS - stored keys and bookmarks unchanged, the order of the host key types too; every server and key of the matrix of 572 |
| III Incremental modernization | PASS - one library behind the same class of the plug-in |
| IV Windows commitment | PASS |
| V Plug-in architecture | PASS - interface of the plug-ins unchanged |
| VI UI consistency | PASS - one text changed (the About text that names the library) |

Re-checked after the design: PASS. The licence: LGPL 2.1 or later fits GPLv3 (table of feature 571).

## Structure

- `src/common/dep/libssh/` (new) - sources with the patches applied, `patches/`, `vcxproj/`, `readme.txt`; `tools/libssh/import_libssh.py` (new)
- `src/plugins/sftp/sshlink.h/.cpp`, `sshkey.h/.cpp` (new), `sshalgs.h`, `session.h/.cpp`, `fs.cpp`, `operats.cpp`, `keyload.h/.cpp`, `sftputils.*`, `precomp.h`, `vcxproj/`, `lang/lang.rc2`
- `src/plugins/sftp/test/` - `hostile_packets.cpp` (instead of `.c`), `link_load.cpp` (new), the other clients over `CSshLink`, `libssh_lib.cmd`
- `src/common/dep/libssh2/` - removed; `src/vcxproj/salamand.sln`, `gen_plugins_filter.ps1`, `build.cmd`
- `tools/build_vendored_notices.py`, `check_vendored_versions.py`, `check_third_party_notices.py`, `sbom/components.json` and their tests; `doc/third_party.txt`, `doc/license/`
- `PRIVACY.md`, `CHANGELOG.md`, `README.md`, `architecture/`, `translations/*/sftp.*`
- `specs/573-sftp-libssh/probe/` - `openssh573.py`, `Dockerfile`, `library573.py`, `sftp573_probe.ps1`

## Order of work

1. (done) Library, import script, connection layer, key files, hostile suite, risk check.
2. `CSFTPSession` over `CSshLink`; the callers; project files. Prove: builds, the program works with the OpenSSH container.
3. The other test clients.
4. The program measured against 572: cancel, silent server, rename, trust, several panels, unload, leak, speed.
5. libssh2 out, in its own commit; records, notices, list of components, public texts, translations.
6. Full builds, the soak of 1,500, reviews.

See [quickstart.md](quickstart.md) for the checks. No data model and no contract: nothing stored and no interface changes.
