# Fix log - 572-sftp-openssl

Backlog item `sftp-with-openssl-ed25519-curve25519-and-aes-gcm`. Base: `main` at 8bb3221e7 (0.8.0 and features 571).

## Before

`probe/matrix572.py` (a paramiko 5.0 server that offers one thing at a time) with the test client built from HEAD with Windows CNG: **12 of 32 rows**. Refused: the
Ed25519 host key, Curve25519, both AES-GCM ciphers, every Ed25519 key, every PKCS#8 key, every classic PEM ECDSA key, an RSA key at a server that announces nothing.
The defect is reachable: these are ordinary servers and files of `ssh-keygen` and OpenSSL.

## Attempts that failed, and what they showed

1. **First run of the hostile suite on the new backend: 447 of 454.** The seven rows (`none-kex`, `none-host-key`, `none-cipher`, `none-kex-and-host-key`,
   `none-kex-but-our-marker`, `renewal-no-host-key`, `renewal-no-kex`) offer a name "the program does not support" and expect that refusal; the names they used
   were `curve25519-sha256`, `ssh-ed25519`, `aes256-gcm@openssh.com`, supported now. The data of the rows changed to names still unsupported; what they expect did not.
2. **With the new rows: 667 of 687.** Twenty rows failed:
   - `sign-not-announced-256`, `sign-not-announced-sha1-only`: **a fault of the code.** The second try with `rsa-sha2-256` ran inside `_libssh2_userauth_publickey`, where
     the key blob is already released after a wait for the network. The repetition moved to `userauth_publickey_frommemory`, which reads the key again.
   - `length-gcm{128,256}-{c,d,e,f,11,18,1f,23}` (16 rows): **a fault of the code** (upstream's too). A length that is not a multiple of the block was accepted and the
     client waited for more. `transport.c` refuses it now before anything is decrypted by it.
   - `length-gcm128-10`, `length-gcm256-10`: **a wrong expectation.** 0x10 = 16 is a whole block, and the packet sent was right: a good tag, 4 bytes of padding, message
     IGNORE. The protocol says that it is ignored (RFC 4253, 11.2), and the client did that; then it waited for an answer that the row never sends, until the time-out. The
     same list for the ETM MACs (564) leaves 16 out for this reason. The two rows were taken out, hence **685**. They are back as `length-gcm128-10-is-right` and
     `length-gcm256-10-is-right`: the same packet, then the real answer, and the login **must succeed** - a control that the new length check does not refuse too much.
3. **The leak report of `run_keyauth` and `run_hostile_open` named blocks of OpenSSL.** The clients did not call `OPENSSL_cleanup()`; the plug-in does. Added.
4. **Two scripts at once** built `openssl.lib` and one failed with LNK1104: `openssl_lib.cmd` tries again.
5. **The Release plug-in contained paths of the build machine** some hundred times (the file names in OpenSSL's error records): `OPENSSL_NO_FILENAMES`.

## Findings fixed on the way

- `mac.c`: with every AES-GCM exchange the MAC key was lost (never released). One line; the leak counter of the suite shows it.
- An encrypted key of a kind that cannot be used made the plug-in ask for the passphrase up to five times: it asks only when the passphrase is the trouble.
- The findings of the two consultants: [research.md](research.md), section 6 (the plan) and 7 (the finished code), each with its result.

- `tools/check_cp_calls.py` took the subscript in `&so[4995]`, a table of OpenSSL, for a switch of the warning C4995 and stopped the build. A number in square
  brackets is left out in vendored code; self-test: 80 checks, 0 failed, one of them that a pragma is still found.
- The pins of `IDS_ERR_KEYPKCS8` in `translations/ui-overrides.json` were without a text after the change: removed.

## Translations

- Entries: `IDS_ERR_KEYSHA1` (number 57, until now `IDS_ERR_KEYPKCS8`) and `IDS_ERR_KEYSHA1MAYBE` (71) new, `IDS_ERR_KEYTYPEUNSUP` (58) changed. 57 and 58 were set to
  `english_fallback` in all 11 `.origin` files before the merge.
- All 33 texts are written by hand and pinned (`_feature_572`): they say what is safe. The first sentence of 71 is the module's own text of `IDS_ERR_AUTHKEY` in each language.
- `translate.merge` needs the template of `salamand` too; with that of `sftp` alone it ended with an error after Czech. All 22 were exported, then it ran for the
  others (3 gaps a language, 5,710 characters to DeepL, answers replaced by the pins; the budget stopped the first run before the last three languages, the
  second did them). 0 validation failures, 0 texts that do not fit, 0 changed rows beside these three and the version line.
- `translate.slt --verify`: byte-exact, 312 files. `test_translate_fit.py`: 48 OK. `test_translate_match.py`: OK.

## After

| Check | Result |
|---|---|
| `probe/matrix572.py` (the measurement of *Before*, with 13 more rows) | **45 of 45** (before: 12 of 32) |
| `run_hostile_packets.cmd`: without arguments, with `hmac-sha2-256-etm@openssh.com`, with `hmac-sha2-512-etm@openssh.com` | **689 of 689**, three times |
| `run_hostile_open.cmd`, `run_keyauth.cmd`, `build_and_run.cmd` | 8 of 8, 7 of 7, 314 of 314 |
| `specs/564-sftp-etm-macs/probe/openssh564.py --mb 20` (a real OpenSSH) | 101 of 101 |
| `probe/sftp572_probe.ps1` (the program, Debug, hidden desktop; 0.8.0 stores the server) | 8 of 8: the server with an RSA, an ECDSA and an Ed25519 key stored by 0.8.0 is known, no question; unload, second load; no report of a leak |
| `probe/library572.py` (Release) | 7 of 7: no environment, registry or library load in OpenSSL; `BCryptGenRandom`; `OPENSSL_CONF` ignored (the control obeys it); no folder of the machine |
| `tools/check_binary_hardening.py` (Release) | TOTAL: 0, 295 binaries |

Two rows of the suite were wrong at first: `kex-ecdh-compressed` and `kex-ecdh-infinity` passed only because the test server itself failed (`point` got the
server as its argument), seen in the detail line. Now the server sends its own right key in the wrong form, which would work without the check.

Speed (SC-005): reading 400 MB from OpenSSH in a local container, both builds of libssh2 `/O2`, three runs each, MB/s:

| Cipher | 0.8.0 (Windows CNG) | now |
|---|---|---|
| chacha20-poly1305 (the first choice of both; libssh2's own code) | 203, 227, 214 | 225, 214, 224 |
| aes256-ctr | 132, 134, 137 | 254, 260, 248 |
| aes256-gcm | not there | 169, 176, 168 |

A server without chacha20-poly1305 agreed on AES-CTR before and agrees on AES-GCM now: 134 then, 171 now.

## Review

(filled in by step 7)
