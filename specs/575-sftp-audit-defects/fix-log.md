# Fix log - feature 575

## Before (main 5c03bf7eb, 2027-01-01)

- [11] `build_client.cmd hostile_packets`, then every one of 1040 allocations refused once during an exchange with `diffie-hellman-group14-sha256` and with the
  group exchange: **25 fail** - C0000005 (e.g. group14, OpenSSL allocations 455-469) and leaks (e.g. 339, 341, 361, 363).
- [16] row `password-change` of the hostile suite: `STAGE login fail -13`, "Packet filter: rejected packet (type 60)".
- The other points: read in the code to their end; the rows that show them are listed below with their results before and after.

## Work


### Library and link (T003-T005, T016, T018)

Rows of `hostile_packets_server.py` (new ones in `ROWS_575` and at the end of `MEMORY_ROWS`), client `hostile_packets.cpp`.

| Point | Before | After |
|---|---|---|
| 11, 27 | 25 of 1040 exchanges with one refused allocation crash or leak | 1,040 of 1,040; in the suite 1,050 rows `diffie-hellman-...` |
| 12 | `Pkcs8CostFits` began with "fits": a cost that could not be read was not checked | `key-costly-*` (4,000,000,000 rounds, every allocation refused once): always refused at once |
| 13 | private numbers in blocks given back by OpenSSL (`decode_der2key.c:339`, `decode_spki2typespki.c:92`, `asn1_lib.c:367`, `decode_pem2der.c:266`, and the parameters of libssh) | rows `key-secret-*`: none; the plug-in gives OpenSSL an allocator that wipes what is freed (`SshWipeOpenSSLMemory`) |
| 14 | an Ed25519 file with foreign halves was accepted and signed | rows `key-halves-*`: refused before anything is sent, with its own result |
| 15 | a listing without an end filled the memory; crumbs kept every wait alive | `endless-*`: an error at 5,000,000 entries (also empty names), 1,000,000 entries pass; `crumbs-*`: the time-out after four time-outs; `slow-line-4k` works |
| 16 | `password-change`: the connection ended (-13) | refused (-18), `PasswordExpired`, the questions of the server go on over the same connection |
| 2 | `../other` came out of `ReadDir` | `readdir-name-with-slash*`: left out and counted |
| 8 | no date was sent | `upload-date*`: the date goes out between the last write and the close, a refusal or no answer costs nothing |
| 22 | words of the first exchange in a renewal before the login; the beginning of a word matched; `notpassword` was "password"; an answer to a keep-alive that wants none | `renewal-*` (also started by our side), `kex-word-*`, `auth-list-other-words`, `keepalive-without-answer` |

Found on the way and repaired:

- `pki_sign_data` of libssh wiped as many bytes as OpenSSL had left in the length after an error: a crash at four refused allocations of an ECDSA signature (rows `key-ec-*-key-openssl-memory-*`). Patch `19-results`.

Found on the way, left: OpenSSL 3.5.10 keeps the lock of its store of decoders when an entry of 24 bytes cannot be allocated (`decoder_pkey.c`, after `lh_DECODER_CACHE_ENTRY_insert`); the next
reading of a PKCS#8 file then waits for ever. The tree of OpenSSL is the release without a change, so it stays; the suite knows the place by the refused block and nothing else.
A failed `EVP_EncryptUpdate` cannot be caused from outside; that its result now ends the connection was read (`packet_crypt.c`, `packet.c` *never send what was not encrypted*).
