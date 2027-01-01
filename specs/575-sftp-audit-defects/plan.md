# Implementation Plan: SFTP - the defects found by the audit

**Branch**: `575-sftp-audit-defects` | **Date**: 2027-01-01 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/575-sftp-audit-defects/spec.md` (backlog item `sftp-defects-found-by-the-audit-of-libssh-openssl-and-window`)

## Summary

28 points of an audit, in one feature, in the order data (1-10), security and crashes (11-15, 22), the rest (16-21, 23-28). Every point is shown, repaired and
shown again. The item has no decisions of the maintainer. The decisions of the run are in the spec (*Clarifications*) and, as design, in [research.md](research.md).

Three layers change:

1. **libssh**: new files `patches/12-*.patch` and following, one for each subject; the tree is written by `tools/libssh/import_libssh.py`.
2. **The link and the session** (`sshlink`, `sshkey`, `session`): names, limits, dates behind the writes, an expired password, the check of Ed25519 keys.
3. **The operations and the panel** (`operats`, `transfer`, `fs`, `listing`, `dialogs`): what is written, replaced, removed and asked.

Outside the plug-in only `src/gui.cpp` (point 28) and headers of pure rules in `src/common/`.

## Technical Context

**Language/Version**: C++20 (MSVC v143), C for the library; Python 3 and PowerShell for tests
**Primary Dependencies**: libssh 0.12.2, OpenSSL 3.5.10 (both vendored, static)
**Storage**: no change of what is stored; the number `KeepAliveStopAfter` stays where it is and is not shown any more
**Testing**: `hostile_packets_server.py` (library and link), `build_and_run.cmd` (pure rules of the plug-in), `saltests` (`src/common`), a probe of the program with a
server written for it (`probe/server575.py`), the probes of 572, 573, 574
**Target Platform**: Windows 11, x64
**Project Type**: plug-in of a desktop program
**Performance Goals**: the eight speed cases of 574 within 10 %
**Constraints**: no change of the plug-in interface, of the network claims, of the lists of algorithms; the window answers within 250 ms at a silent server
**Scale/Scope**: about 15 sources of the plug-in, 10 of the library, 15-25 new texts in 11 languages

## Constitution Check

| Principle | How it is kept |
|---|---|
| I Build reproducibility | the library stays "release + patches", checked by `--check`; nothing is downloaded by the build |
| II Backward compatibility | no interface change; no stored value changes its meaning; a server without the atomic rename keeps the way of 138 / 139 |
| III Incremental modernization | functions are changed where they are; no new framework |
| IV Windows commitment | paths in the exact form Windows takes at every length |
| V Plug-in architecture | only the plug-in and one NULL check in the core |
| VI UI consistency | ordinary message boxes of the program, texts in 11 languages |

No violation. The same after the design.

## Project Structure

```text
specs/575-sftp-audit-defects/   spec, plan, research, quickstart, tasks, fix-log, probe/
src/common/dep/libssh/          patches/12-*.patch ..., the tree made from them, readme.txt
src/common/                     salremotename.h (shown names, safe local names), saltests
src/plugins/sftp/               sshlink, sshkey, session, operats, transfer, fs, listing, dialogs, sftputils, lang/
src/plugins/sftp/test/          rows of the hostile suite, harness
src/gui.cpp                     point 28
translations/<language>/sftp.slt
```

No `contracts/` and no `data-model.md`: nothing outside the plug-in relies on what changes, and no stored data changes.

## Risks

- The date behind the writes must not cost a round trip for each file (500 small files over 60 ms): it goes out in front of the CLOSE and is answered with it.
- The comparison before a resume reads from the server: it is stopped and timed like every other reading.
- A limit that is too low breaks somebody's work: limits are far above what real servers do, and measured with 1,000,000 files and a line of 4 kB/s.
- The set of written names must not cost a round trip for each file: a real path is asked once for a folder, and for a file only when it is a link.
