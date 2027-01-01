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

- Entries: `IDS_ERR_KEYSHA1` (number 57, until now `IDS_ERR_KEYPKCS8`) and `IDS_ERR_KEYSHA1MAYBE` (71) new, after the review also `IDS_ERR_KEYUNUSABLE` (72), `IDS_ERR_KEYTYPEUNSUP` (58) changed. 57 and 58 were set to
  `english_fallback` in all 11 `.origin` files before the merge.
- All 44 texts are written by hand and pinned (`_feature_572`): they say what is safe. The first sentence of 71 is the module's own text of `IDS_ERR_AUTHKEY` in each language.
- `translate.merge` needs the template of `salamand` too; with that of `sftp` alone it ended with an error after Czech. All 22 were exported, then it ran for the
  others (3 gaps a language, 5,710 characters to DeepL, answers replaced by the pins; the budget stopped the first run before the last three languages, the
  second did them). 0 validation failures, 0 texts that do not fit, 0 changed rows beside these and the version line.
- `translate.slt --verify`: byte-exact, 312 files. `test_translate_fit.py`: 48 OK. `test_translate_match.py`: OK.

## After

| Check | Result |
|---|---|
| `probe/matrix572.py` (the measurement of *Before*, with 18 more rows) | **50 of 50** (before: 12 of 32) |
| `run_hostile_packets.cmd`: without arguments, with `hmac-sha2-256-etm@openssh.com`, with `hmac-sha2-512-etm@openssh.com` (the rows with MACs of their own are left out then) | **689 of 689, 222 of 222, 222 of 222** |
| `run_hostile_open.cmd`, `run_keyauth.cmd`, `build_and_run.cmd` | 8 of 8, 7 of 7, 317 of 317 |
| `specs/564-sftp-etm-macs/probe/openssh564.py --mb 20` (a real OpenSSH) | 101 of 101 |
| `probe/sftp572_probe.ps1` (the program, Debug, hidden desktop; 0.8.0 stores the server) | 8 of 8: the server with an RSA, an ECDSA and an Ed25519 key stored by 0.8.0 is known, no question; unload, second load; no report of a leak |
| `probe/library572.py` (Release) | 7 of 7: no environment, registry or library load in OpenSSL; `BCryptGenRandom`; `OPENSSL_CONF` ignored (the control obeys it); no folder of the machine |
| `tools/check_binary_hardening.py` (Release) | TOTAL: 0, 295 binaries |
| A fresh clone, `build.cmd full release`, no Perl, NASM, `ml64` or CMake on the path | BUILD SUCCEEDED, the working tree of the clone clean |
| `tools/openssl/import_openssl.py <archive> --check` | 1,262 files compared, 0 differences |
| `tools/sbom/sbom.py cve` | 24 parts, 0 critical without an assessment, 0 not answered |
| `build.cmd full portable`, `build.cmd full` (Debug), `build.cmd full release`; `translator.vcxproj` from scratch (Release, Win32) | BUILD SUCCEEDED, exit 0 |
| `saltests`; `check_encoding.py --strict`; `translate.slt --verify`; `test_translate_fit.py` | 801,778 checks, 0 failed; TOTAL: 0; byte-exact; OK |

`openssh564.py` once gave 100 of 101 while seven other suites ran: the list of messages of the container came late, so no renewal of the keys was counted; the file was whole
and right. Alone: 101 of 101.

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

Two independent reviewers at the same time: one for everything but the insides of `openssl.c`, one for `openssl.c` function by function against upstream's present file
(2f9e833). Neither found a crash, a wrong acceptance of a signature, tag or key, or a key or server of *Expected* that does not work.

| Finding | Severity | Done |
|---|---|---|
| MUST: this log said 689 rows three times; the helper script gave the MAC of the server in a place where the test server did not read it, so the first run was done three times | 4 | the runs repeated with the MACs (689, 222, 222), the table corrected; the test server refuses an argument it does not know |
| The limit of the cost of a PKCS#8 file could be passed by: behind a damaged block, or under the name of a plain key | 4 | one block is read and treated by its name (`key_from_der`); rows `pbkdf2-endless-second`, `-as-plain`, `-as-rsa`, `plain-key-first` |
| An OpenSSH key file could ask for hours of bcrypt | 3 | at most 2^14 rounds; row `bcrypt-endless` |
| A row that expects a failure passed when the test server itself failed | 3 | such a failure fails the row; two rows, where the client stops in the middle, say so (`server_breaks`) |
| A key of a type or an encryption that is not supported was called damaged or its passphrase wrong; a DSA key in PKCS#8 was refused only at the login | 3 | a text of its own, `IDS_ERR_KEYUNUSABLE` (72), in all 11 languages; DSA in PKCS#8 is refused before connecting |
| The library joins the lines of a key file one by one: megabytes take minutes | 3 | a key file of more than 256 kB is refused (`ReadKeyFileU8`); older than this feature |
| Notices of the generators of the assembler files missing; `quickstart.md`, `architecture/02`, a comment, `research.md` 3 | 1-2 | corrected |
| `string_buf_free` does not wipe (the plug-in's own release does); OpenSSL releases PEM data without wiping it; no memory told as a wrong passphrase; 0 rounds told as a wrong passphrase; an OpenSSH file with a byte order mark | 1-2 | left: no effect, or as in 0.8.0 |

Controls of the reviewers: `ssh-ed25519` first fails `hostkey-order-all`; without the patch of `mac.c` the leak counter reports every AES-GCM row; without the length check eight rows
wait until the time-out; with the same algorithm in the second try two `sign-*` rows fail. 20,000 damaged key files under AddressSanitizer: no memory error. The OpenSSL library
loaded and unloaded 1,500 times with a worker thread: no handle and no slot is lost.

Second round, one fresh reviewer, on the fixes above (1,655 key files before and after, 27 files made to get around the limit, 10,300 wrong passphrases, wrong releases and leaks): no MUST.

| Finding | Severity | Done |
|---|---|---|
| Stale numbers in this file; `server_breaks` given to four rows, two need it | 1 | corrected |
| A file that is no private key (a `.pub`, a file that cannot be read) was still told as rejected by the server | 3 | `IDS_ERR_KEYUNUSABLE` there too; a rule in `harness.cpp` |
| A number of rounds with a wrong encoding is told as a wrong passphrase, at once; OpenSSH files with spaces at the ends of lines or as one long line, files with CR only, are refused as before | 1-2 | left |

The program probe, `library572.py`, the hardening check and the full builds were repeated after the fixes of the first round; after those of the second one the plug-in, its unit tests and the suites.
