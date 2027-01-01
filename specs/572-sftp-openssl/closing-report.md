# Closing report - 572-sftp-openssl

Backlog item: sftp-with-openssl-ed25519-curve25519-and-aes-gcm - SFTP: Ed25519 keys and servers, Curve25519 and AES-GCM, by building with OpenSSL
Outcome: closed

## What changed

- libssh2 in the SFTP plug-in is built with OpenSSL 3.5.10 (LTS), linked into `sftp.spl`, instead of Windows CNG. The sources with everything Configure generates are in `src/common/dep/openssl`
  and are built by a project of the solution; `tools/openssl/import_openssl.py` brings and checks them. No new DLL, no configuration file, no environment variable, no console.
- New: Ed25519 host keys and user keys, Curve25519, AES-GCM, PKCS#8 keys (RSA, ECDSA, Ed25519) and classic PEM ECDSA keys, with and without a passphrase.
- An RSA key never signs with SHA-1; the program says when a server accepts nothing else. `ssh-ed25519` is offered last, so a server stored by 0.8.0 stays known.
- libssh2's `openssl.c` is rewritten for OpenSSL 3, with the faults of the release corrected and the sizes from servers and key files checked.
- Texts in all 11 languages; `doc/third_party.txt`, licence notices, `tools/sbom/components.json`, the CVE check, `architecture/`, README and CHANGELOG.

## Measurements

| | Before | After |
|---|---|---|
| `probe/matrix572.py` | 12 of 32 | 50 of 50 (18 rows added) |
| Download, 400 MB from OpenSSH in a local container | aes256-ctr 134 MB/s, chacha20-poly1305 215 | aes256-ctr 254 MB/s, chacha20-poly1305 221, aes256-gcm 171 |

## Checks

All in `fix-log.md`, *After*: the hostile suite 689 of 689 and 222 of 222 with each ETM MAC, `run_hostile_open` 8 of 8, `run_keyauth` 7 of 7, unit tests 317 of 317, a real OpenSSH 101 of 101,
the program (server stored by 0.8.0, unload, second load, messages, no leak) 8 of 8, hardening 0, a fresh clone without Perl and NASM, `saltests` 801,778 with 0 failed, encoding 0.

## Reviews

- Two consultants read the plan and the finished code: every finding with its result in `research.md`, sections 6 and 7.
- Round 1, two reviewers (one compared `openssl.c` with upstream function by function): one MUST, a false number in the log about two runs of the suite, which were then done; the others of severity 1-4 corrected
  or answered. Round 2: no MUST; its findings of severity 1-3 corrected or answered.

## Owed to a person

Nothing.

## Findings fixed on the way

A 4,096-bit RSA key with a passphrase was not recognized as encrypted; an answer to the last of five questions was not used; a file that is no key was told as rejected by the server; decoded key bytes stayed in
memory; a huge key file held the login; `check_cp_calls.py` took a table index for a warning number; the test server hid its own failures.

## New Inbox items

None.

## Left behind

Nothing: `%TEMP%\tc572` and the containers `tc572-*` were removed, Docker Desktop was stopped again.
