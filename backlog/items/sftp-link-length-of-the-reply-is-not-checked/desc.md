---
title: SFTP: a hostile server makes the program read past a reply when it resolves a link
type: bug
status: rejected
severity: 6
area: sftp
source: measure:528
who: agent
created: 2026-12-22
updated: 2027-01-02
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: merged into sftp-libssh2-security-fixes-made-after-1-11-1 to save runs - one run does the work of both; maintainer 2026-12-23
---

# SFTP: a hostile server makes the program read past a reply when it resolves a link

## Problem

When the SFTP plug-in resolves a symbolic link (or a real path), the server answers with the length of the text and the text. The library believes the length: a server that sends a short reply with a larger length makes the program read memory behind the reply. The bytes read become the link's target shown to the user, or the program crashes. Only a hostile or broken server does it.

## Evidence

By reading at 77d2e9d33 (not reproduced with a server):
- `src/common/dep/libssh2/src/sftp.c` `sftp_symlink`: `link_len = _libssh2_ntohu32(data + 9)` is compared only with the caller's `target_len`, then `memcpy(target, data + 13, link_len)`; `data_len` is checked only to be at least 13.
- `src/plugins/sftp/session.cpp` `CSFTPSession::ReadLink` calls it with the size of its buffer (kept small in 528, which bounds the read, not the defect).
- Found by the work on SFTP paths in 528 (`specs/528-plugin-long-paths/fix-log.md`).

## Expected

A reply whose length does not fit the received packet is refused as a protocol error and nothing behind the packet is read; a correct reply works as before. The local change is listed in `src/common/dep/libssh2/readme.txt`, and a check of the SFTP harness with a hostile reply fails without it.

## Approach

`if(link_len > data_len - 13)` before the copy (both unsigned), freeing `data`. Check whether a newer libssh2 has the same fix (item update-vendored-zlib-sqlite-libssh2) and the other length fields of `sftp.c` the same way.

## Log

- 2026-12-22 — created (source measure:528)
- 2026-12-22 — related item update-vendored-zlib-sqlite-libssh2 done in feature 532
- 2026-12-23 — moved to Rejected: merged into sftp-libssh2-security-fixes-made-after-1-11-1 to save runs - one run does the work of both; maintainer 2026-12-23
- 2027-01-02 — related item sftp-open-handles-of-lost-connection-leak closed: fixed by feature 573: libssh2 replaced by libssh, the handles of a lost connection are freed; maintainer 2027-01-02
