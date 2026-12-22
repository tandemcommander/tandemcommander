# Contract: stored password forms

```text
form 3: 03 | CryptProtectData(padded, entropy = UTF-16LE "Tandem Commander saved password" without terminator)
form 4: 04 | rounds u32 LE | salt 16 | nonce 12 | ciphertext | tag 16
        key = PBKDF2-HMAC-SHA256(master password bytes, salt, rounds, 32)
        AES-256-GCM, authenticated data = the first 33 bytes
padded: length u32 LE | bytes | zeros up to a multiple of 32
```

1. Rounds are written as 600,000 and accepted from 100,000 to 10,000,000.
2. A nonce is random for every value. No random bytes, or no DPAPI: the call fails and nothing is stored.
3. A changed byte anywhere makes the value unreadable; a reader never returns part of a password.
4. `IsPasswordEncrypted` (a Master Password is needed) is TRUE for forms 2 and 4 only.
5. The mark of an FTP proxy server's empty password is form 1 in every edition: it holds no secret, and it must be
   readable under another account. An FTP value converted from the oldest text format is form 1 in memory only.
6. Check record of the Master Password: `Master Password Check`, a form 4 value; `Master Password Verifier` of 0.6.1
   is deleted once the new one is stored. When both are there (an older version still ran), either is accepted; the
   one that opened decides at the next save, and until then both stay.
7. A change of the Master Password re-encrypts directly from the old form. A removal is refused when Windows cannot
   make form 3; nothing changes then.
8. A value that cannot be opened is kept by its owner as it is, until the user replaces or clears it.
