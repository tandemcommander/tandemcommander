# Closing report - 573-sftp-libssh

Backlog item: sftp-replace-libssh2-with-libssh-and-post-quantum-exchange - SFTP: replace libssh2 with libssh, with the post-quantum key exchange
Outcome: closed

## What changed

- The SFTP plug-in is built on libssh 0.12.2, linked into `sftp.spl`; libssh2 is gone from the sources, notices, SBOM and version checks. `tools/libssh/import_libssh.py` writes the library from
  the release and eleven patches and proves that nothing else differs.
- `mlkem768x25519-sha256` is agreed on where the server has it; everything else is offered as before. It protects recorded connections, not the login, and the texts say so.
- The SFTP client is our own (`sshlink.cpp`): every wait ends with the user's time-out or *Cancel*.
- *Cancel* frees the program within 0.1-1.3 s; a silent server costs one time-out; the panel stays in its folder. A line that is only slow keeps its connection.
- `PRIVACY.md` names the new identification, `SSH-2.0-libssh_0.12.2`.

## Measurements

| | Before (572) | After |
|---|---|---|
| key exchange with OpenSSH 10 | no post-quantum method | `mlkem768x25519-sha256`, 1,504 connections, 0 failed |
| `matrix572.py` | 50 of 50 | 50 of 50 |
| 200 MB, fast line, down / up | 173.0 / 52.0 MB/s | 186.6 / 76.5 MB/s |
| 200 MB, 60 ms there and back, down / up | 16.0 / 3.8 MB/s | 15.8 / 22.6 MB/s |

The speed was measured after the first review; the corrections of the second do not touch the transfer itself.

## Checks

All in `fix-log.md`, *After*. Hostile suite 772 of 772 and 232 of 232 with each ETM MAC; every allocation refused once 4,348 of 4,348; unit harness 300; `openssh573.py` 18 of 18, `openssh564.py` 101 of 101;
`library573.py` all (no configuration, known_hosts, variable or registry key is read); `sftp573_probe.ps1` 40 of 40; `sftp572_probe.ps1` 8 of 8 (a server trusted by 0.8.0 is not asked about, unloading, no leak); full builds
Debug, Release and portable, the Release ones from a fresh checkout, with `translator.exe` from scratch; `saltests` 801,778 with 0 failed; encoding 0. Five rows of the probes of 133 and 258 fail the same way with the plug-in of 572.

## Reviews

- Two consultants read the plan, the finished diff and the corrections after the first review; every finding with its decision is in `fix-log.md`.
- Round 1: two MUST (a cancel on a slow line ended the connection; a smaller Diffie-Hellman group than before), corrected. Round 2: no MUST; seven findings of severity 2-3, corrected or recorded as limits.

## Owed to a person

Nothing.

## Findings fixed on the way

A file the server ends early replaced a whole local copy without a word; a cancelled upload opened the *Copy* dialog again; two run-time check failures of the Debug build; a row of the hostile suite with an unknown
expectation passed silently.

## Related items, left for the maintainer to close

- `sftp-session-leak-after-partial-send-or-disconnect`: both leaks were inside libssh2, which is gone. `CSshLink::Close` frees everything without the server; the suite ends each row with a check of the heap.
- `sftp-key-exchange-soak-1500-connections`: the 1,504 connections of `openssh573.py` are that run, with the link of the plug-in instead of the whole program.

## New Inbox items

None.

## Left behind

Nothing: the folder `%TEMP%\tc573`, its worktrees, the containers `tc573-*` and the image `tandem-sftp-test-10` were removed, Docker Desktop was stopped again.
