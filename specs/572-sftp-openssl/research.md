# Research: decisions of feature 572

## 1. OpenSSL 3.5.10, cut down, its generated files stored

- **Decision**: release 3.5.10 (SHA-256 `809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03`), target `VC-WIN64A-masm`, built by our own static library project.
  `tools/openssl/import_openssl.py` makes the tree from the archive: Configure, the generated headers, tables and assembler files, and the closure of sources and headers
  that libcrypto and its default provider need.
- **Why**: the maintainer decided OpenSSL 3.5 LTS, statically, with the generated sources in the repository. The script makes the next security update a matter of one
  command, and `--check` shows that nobody edited the tree by hand.
- **Size**: 753 compiled files (32 of them assembler), 19 MB of sources; `sftp.spl` grows from 0.6 MB to 3.0 MB (Release). Build: about 50 s once, then nothing.
- **Alternatives**: the prebuilt libraries of others (not reproducible), the whole source tree (ten times the size), Perl in the build (forbidden by the item).

## 2. What the library is not allowed to do

| Danger | How it is excluded | How it is checked |
|---|---|---|
| reads `openssl.cnf` or modules | `no-autoload-config`, `no-module`, `no-dso`, `no-engine`; the folders are named `*none` | a run with `OPENSSL_CONF` set to a file that would switch every algorithm off |
| reads the environment (`OPENSSL_CONF`, `OPENSSL_ia32cap`, ...) | `vcxproj/tc_openssl_env.h` in front of each source that would; the list is made by the import script | no undefined `getenv` / `GetEnvironmentVariable` in `openssl.lib` |
| asks on a console | `no-ui-console`; a passphrase comes only from our callback, which never asks | no `ReadConsole` / `SetConsoleMode` among the imports; rows `no-pass-*` |
| stays in memory | `no-pinshared`, `no-atexit`; the plug-in calls `OPENSSL_cleanup()` in `ReleaseSSH()` | the module is gone after the unload, and loads again |
| runs code of its own in `DllMain` | none is linked; the connect thread calls `OPENSSL_thread_stop()` itself | leak check of the Debug build |
| names the folders of the build machine | `OPENSSL_NO_FILENAMES` in Release | no source path in `sftp.spl` |

Registry: 3.5 reads Windows registry keys only for its folders and only when it is built so (`OPENSSL_WINCTX`); nothing of the registry is among the imports of the library.

## 3. `openssl.c` of libssh2 is rewritten, not patched

- **Decision**: one file, about 1,720 lines, for OpenSSL 3 only. Every function that libssh2 calls keeps its name and its contract in `openssl.h`; the insides are new.
- **Why not the release's file with fixes ported**: upstream made about 150 commits to the file since 1.11.1. The dozen security fixes among them do not apply: upstream first
  renamed every function and type (`_libssh2_*` to `ssh2_*`), merged the separate loaders for files, memory and security keys and changed their parameters. In 1.11.1 the same
  faults (wrong allocator, missing check, success after a failure) stand three to six times, once in each copy, and in branches for OpenSSL 1.x, wolfSSL and DSA that we never
  compile. Porting would have meant reading all 5,225 lines and changing most functions anyway, with the dead branches left to read at the next review.
- **Why not upstream's current file**: it belongs to the unreleased development version and needs its other 40 files. The maintainer's tree is a release plus named patches.
- **What it costs**: at the next update of libssh2 this file cannot be taken over by a diff. Either the new release's own `openssl.c` is taken (then the rows of this feature
  have to pass against it, and the differences below have to be put in again or found unnecessary), or this one is kept and compared function by function.
  `src/common/dep/libssh2/readme.txt` says how a fix of upstream is carried over until then.
- **What is left out on purpose**: loading a key from a file (the plug-in gives the bytes), security keys (`sk-*`), DSA, RSA signatures with SHA-1, every branch for another
  library or an older OpenSSL. The functions exist where libssh2 refers to them and answer with an error.
- **What is stricter than upstream**: each step of AES-GCM is checked on its own; the DH value must lie between 1 and p-1; a curve is told by its name, not its length; the
  public part stored in an ECDSA or Ed25519 key file must belong to the private one (the OpenSSH form only; a PEM or PKCS#8 file is taken as OpenSSL reads it); the type of a decrypted key is checked, not assumed.

## 4. An RSA key never signs with SHA-1 (RFC 8332, RFC 8308)

- The list of the signatures the library can do no longer has `ssh-rsa`, and the function that would make one refuses. The fallbacks of upstream (a second try with `ssh-rsa`,
  the exception for certificates and old OpenSSH) are gone. The name `ssh-rsa` stays as the type of the key inside a host key blob, so `LIBSSH2_NO_RSA_SHA1` is not used.
- A server that announces `server-sig-algs`: the first common SHA-2 name. None: error -51 without a question to the server, and the text names SHA-1.
- A server that announces nothing: `rsa-sha2-512`, and when the **question** about the key is refused, `rsa-sha2-256`. A refused **signature** is not tried again, because a server
  with two steps of login answers an accepted key the same way. Both refused: the key may simply be unknown there, so the text says "may".
- The second try costs one more failed attempt at servers that announce nothing (OpenSSH before 7.2 and similar); their usual limit is six.

## 5. Order of the algorithms

Host keys: `ssh-ed25519` last, so every server whose ECDSA or RSA key version 0.8.0 stored shows the same key again. Key exchange: Curve25519 first. Ciphers: AES-GCM between
chacha20-poly1305 and AES-CTR. Nothing that was offered is removed or moved.

## 6. What the two consultants found in the plan (agy: 12 points, codex: 28), and what became of it

"Rewrite" = the function is new and does not have the fault.

| # | Finding | Result |
|---|---|---|
| codex 1, 19, agy 1 | AES-GCM: sizes chosen by the server lead to reads and writes outside the buffer (CVE-2026-66033); odd lengths skip the block check; padding read before the tag | **fixed**: bounds in `aesgcm_crypt`, a length that is not a multiple of 16 is refused in `transport.c` before anything is decrypted; rows `length-gcm*`, `cut-gcm*`, `dribble-gcm*`. The early use of the padding byte only refuses a packet earlier: rejected as harmless |
| codex 20, agy 1 | AES-GCM: a failed step is covered by the next one | **fixed** (rewrite); rows `bad-tag-*`, `zero-tag-*` |
| codex 2, agy 2 | exponent of length 0 in a key file writes outside the buffer | **fixed** (rewrite: `native_bn`) |
| codex 3, 4, agy 5 | life cycle: threads, unload, a second start in the same module | **fixed**: explicit `OPENSSL_thread_stop()` at the end of the only thread, nothing in `DllMain`, `OPENSSL_cleanup()` after the sessions; a second start in the same module fails with an error |
| codex 5, agy 6, 8 | ECDH: size of the secret, success after a failure, three leaks | **fixed** (rewrite: `derive_secret`) |
| codex 6, agy 4 | DH: the server's value not checked, results ignored | **fixed** (rewrite: `dh_validate`); rows `dh-f-*`, `gex-f-1` |
| codex 7, 8, agy 7 | memory of one allocator released by another | **fixed** (rewrite: nothing crosses) |
| codex 9, agy 6 | RSA: a failed signature reported as made | **fixed** (rewrite) |
| codex 10, 11, 12, 13, 14, 15, agy 6 | results and allocations not checked | **fixed** (rewrite) |
| codex 12, agy 8 | `crypt.c` loses the context when the start fails | **fixed** in `_libssh2_cipher_init`, which frees it itself |
| codex 16, agy 8 | decrypted key data lost on a broken file | **fixed** (rewrite: one way out) |
| codex 17, agy 6 | the number 0 written as `mpint` reads past the block | **fixed** (rewrite: `write_bn`) |
| codex 18, agy 7 | faults of the security key functions | **not reachable**: they are not in the file any more; an inner key type `sk-*` is refused |
| codex 21, agy 3 | the preference alone does not stop `ssh-rsa` | **fixed**: decision 4; rows `sign-*`, and every row of the suite fails on a SHA-1 request |
| codex 22, agy 10 | the second try must not break two-step logins, and two refusals do not prove SHA-1 | **fixed**: decision 4; rows `sign-first-step`, `sign-announced-refused` |
| codex 23-25, agy 9 | a wrong or missing passphrase not told from a broken file | **fixed** (rewrite): -48 in all three formats; rows `wrong-pass-*`, `no-pass-*` |
| agy 9 | an encrypted key of a kind we do not have is asked about five times | **fixed**: the question comes only for error -48 |
| codex 26 | a key that cannot be loaded again for the signature is reported as refused by the server | **rejected**: the same bytes were loaded a moment before, so only a lack of memory leads there; the text is then imprecise, nothing is lost |
| codex 27 | the check of the file's header is not enough, and the file is read twice | **fixed** for the type (the decrypted key decides); the second reading is **rejected**: the first one only chooses a text |
| agy 8 | the key of the MAC is lost with every AES-GCM exchange | **fixed** in `mac.c` |
| agy 10 | the error for "no common signature" is shared with another one | **fixed**: a code of its own, and the shared one counts as a fault of the key |
| agy 11 | unknown curves taken for P-256, the kind of a key not checked | **fixed** (rewrite: `ec_curve_of`, `private_key_of_kind`) |
| codex 28, agy 12 | keep MD5 and 3DES for classic PEM | **done** |
| agy 12 | the forced header against the environment is brittle | **accepted with a check**: the import script finds the files anew at each update, and the finished library is searched for the two functions |
| agy 12 | a fetch of the MAC for every packet | **fixed**: fetched once |

## 7. What the two consultants found in the finished code (codex: 20 points, agy: 14), and what became of it

Measured against what a server or a key file can really do. Two readings of the sources, nothing was run by them.

| # | Finding | Result |
|---|---|---|
| codex 1 | RSA host key with the exponent 1: anybody can make a signature for it | **fixed** (`_libssh2_rsa_new`: odd, 3 at least). No gain for an attacker: the key is shown and compared as a whole, a server that forges for its own new key has what it has with a good one |
| codex 2 | EC point at infinity, compressed points | **fixed** (`is_uncompressed_point`, host keys and ECDH); rows `kex-ecdh-compressed`, `kex-ecdh-infinity`. The same consequence as codex 1 |
| codex 3 | key file encrypted with chacha20-poly1305: read behind the end | **fixed** in `pem.c`: no such cipher for key files; row `key-openssh-chacha20`. AES-GCM files work, row `key-openssh-aes256-gcm` |
| codex 4, agy 2b, 8 | rounds of the passphrase without a limit, too much memory for scrypt told as a wrong passphrase | **fixed** (`pkcs8_cost_ok`, before anybody is asked for a passphrase); rows `*-endless`, `scrypt-memory*`. The review found two ways around it and the limit for OpenSSH files far too high: see *Review* in `fix-log.md` |
| codex 5 | a list of algorithms not taken (no memory): the library's own list would be offered | **fixed** (`sshalgs.h` answers, the connection ends) |
| codex 6 | a composite group of DH group exchange | **rejected**: the server knows the secret anyway, and the exchange is signed by its key; nobody else can choose the group |
| codex 7 | RSA key of 4096 bits with a passphrase not recognized as encrypted, so nobody asks | **fixed** (`keyload.cpp`); a rule in `harness.cpp`. The fault is older than this feature |
| codex 8 | no second try after a refused *signature* | **rejected**: a server that does not know the algorithm refuses the question before (RFC 8332, 3.3); a try after the signature counts as another failed login |
| codex 9 | "both refused" counted the tries, not the refusals | **fixed**; checked by `sha1=` in the rows `sign-*` |
| codex 10 | a digest context lost when an update fails | **rejected**: an update of a digest that started does not fail; upstream has the same |
| codex 11 | decrypted bytes left on the stack | **fixed** in `openssl.c`; `bcrypt_pbkdf.c` and the lines of `pem.c` are upstream's, severity 2 |
| codex 12, agy 3 | an OpenSSH RSA key with damaged parts is loaded | **rejected**: p, q and the coefficient are not used, and with a wrong d the server refuses the signature; severity 1 |
| codex 13, agy 2b | encryption OpenSSL does not have told as a wrong passphrase | **fixed** (`unknown_encryption`); rows `pkcs12-rc2`, `pbes1-md5-des` |
| codex 14 | failed start of the library not reported, half a start not cleaned | the second part **fixed** (`InitSSH`); without HMAC every exchange fails, which is closed |
| codex 15 | random numbers by the old CryptoAPI, which loads a provider by name | **fixed**: `_WIN32_WINNT=0x0A00`, so `BCryptGenRandom`; row in `library572.py` |
| codex 16 | the names inside the signature of the host key are not checked | **rejected**: the digest is the agreed one, the key is compared as a whole; a server gains nothing. Upstream's |
| codex 17, agy 5 | the text about the length check of AES-GCM said too much | **fixed** (the text). Twelve bytes are decrypted before; the session ends |
| codex 18 | `_libssh2_rsa_sha2_sign` takes a SHA-1 digest | **fixed** |
| codex 19, 20, agy 11, 14 | environment, files, modules, console, threads, order of host keys | no fault found |
| agy 1 | decoded key bytes left on the stack on early ways out | **fixed** (`keyload.cpp`) |
| agy 2a, 2c | classic PEM of a curve we do not have, damaged OpenSSH file: "wrong passphrase" | **rejected**: in these formats the two cannot be told apart for certain, and to call a good key unusable is worse; severity 2 |
| agy 4 | after the fifth round the program asks and does not use the answer | **fixed** (`ConnectRounds`) |
| agy 6 | a server whose list has no RSA signature at all is said to know only SHA-1 | **fixed**: the text with "may"; row `sign-announced-ed25519-only`. Preferences of signatures are not set by the plug-in; the key read three times costs under a second |
| agy 7, 10 | limits of functions that no caller can exceed | **rejected**: not reachable |
| agy 9 | PKCS#8 files with attributes in front (`openssl pkcs12`) not recognized | **fixed**; a rule in `harness.cpp` |
| agy 12 | a passphrase over 1,024 bytes for a classic PEM | **rejected**: OpenSSL's own limit, the file could not be made with it |
| agy 13 | the text about SHA-1 shown twice when the question for a password is cancelled | **fixed** |
