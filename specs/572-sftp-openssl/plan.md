# Implementation Plan: SFTP - Ed25519 keys and servers, Curve25519 and AES-GCM

**Branch**: `572-sftp-openssl` | **Date**: 2027-01-01 | **Spec**: [spec.md](spec.md)

## Summary

The bundled SSH library libssh2 1.11.1 is compiled with its OpenSSL backend instead of the Windows CNG one. OpenSSL 3.5.10 comes into the tree as sources with the
files its Configure generates, cut down to what the plug-in needs, and a static library project linked into `sftp.spl`. The backend file `openssl.c` of libssh2 is
**rewritten for OpenSSL 3 only**, with the fixes upstream made after 1.11.1 and our own, and proved by our hostile-server suite; then come the algorithm lists, the key
files, the SHA-1 rule and the texts.

Why a rewrite and not the file of the release with fixes ported one by one, and what it costs at the next update of libssh2: [research.md](research.md), decision 3.

Maintainer decisions followed: OpenSSL instead of CNG; OpenSSL 3.5 linked statically; the generated sources stored and built by our MSBuild; no SHA-1 signature of RSA
user keys; no post-quantum exchange here (ML-KEM stays in the library for the next item, the plug-in does not offer it).

## Technical Context

**Language/Version**: C (libssh2, OpenSSL, test client), MASM (`ml64`), C++20 (plug-in), Python 3 (import script, test server), Perl only for who imports a new OpenSSL (the one of Git for Windows is enough)
**Primary Dependencies**: libssh2 1.11.1 with local patches; OpenSSL 3.5.10 (new)
**Storage**: unchanged (stored host keys, bookmarks)
**Testing**: `run_hostile_packets.cmd` (three runs), `run_hostile_open.cmd`, `run_keyauth.cmd`, `build_and_run.cmd`, `probe/matrix572.py`, OpenSSH probe of 564, GUI probe, `build.cmd`, `saltests`, `check_binary_hardening.py`
**Target Platform**: Windows 11 x64
**Constraints**: no new shipped file; no Perl / NASM in the build; no environment, registry, configuration file, console; unloadable plug-in; plug-in interface and stored data unchanged
**Scale/Scope**: about 750 C files and 32 assembler files vendored; one file of libssh2 rewritten (5,225 lines to about 1,720), five small own changes in others; one string changed, two new, one removed

## Constitution Check

| Principle | Result |
|---|---|
| I Build reproducibility | PASS - everything in the repository, version and SHA-256 recorded, the generated files reproducible by a script |
| II Backward compatibility | PASS - stored host keys keep matching (the old types stay first); every key that works today works (DSA, which the lists already exclude, is refused with a text) |
| III Incremental modernization | PASS - one library behind the same API of libssh2 |
| IV Windows commitment | PASS |
| V Plug-in architecture | PASS - interface unchanged |
| VI UI consistency | PASS - texts only |

Re-checked after the design: PASS.

## Structure

- `src/common/dep/openssl/` (new) - the trimmed sources in upstream's layout with the generated files in place; `readme.txt` (version, SHA-256, switches, how to update), `LICENSE.txt`, `vcxproj/openssl.vcxproj` and the generated list `openssl_files.props`, `vcxproj/tc_openssl_env.h`
- `tools/openssl/import_openssl.py` (new) - archive -> tree: checks the SHA-256, runs Configure, makes the generated files, takes the closure of sources and headers, writes the list; `--check` says whether the tree equals what it makes
- `src/common/dep/libssh2/src/openssl.c` (rewritten), `mac.c`, `transport.c`, `userauth.c`, `libssh2_priv.h`, `include/libssh2.h` (small patches: a leak, a length check, the SHA-1 rule); `readme.txt`
- `src/plugins/sftp/` - `vcxproj/sftp.vcxproj`, `sftp.props`, `sshalgs.h`, `keyload.cpp/.h`, `session.cpp`, `lang/lang.rc2`; `translations/*/sftp.*`
- `src/plugins/sftp/test/` - the suites built with OpenSSL (a shared `openssl_lib.cmd` builds the library once), new rows
- `src/vcxproj/salamand.sln`, `gen_plugins_filter.ps1` (no OpenSSL when the plug-in is off); `tools/build_vendored_notices.py`, `check_vendored_versions.py`, `sbom/components.json`, `doc/third_party.txt`, `doc/license/`
- `architecture/04`, `12`, `13`, `README.md`, `CHANGELOG.md`

## Order of work

1. Import script and library project; prove: builds in Debug and Release, no environment / registry / console / loader function among its imports.
2. The backend of libssh2; prove: the three runs of the hostile suite.
3. Plug-in: project, life cycle (threads, unload), lists, keys, SHA-1 rule, texts.
4. New rows, matrix, host key trust, GUI probe, OpenSSH probe.
5. Records, translations, full Debug and Release build, reviews.

See [research.md](research.md) for the decisions and [quickstart.md](quickstart.md) for the checks. No data model and no contract: nothing stored and no interface changes.
