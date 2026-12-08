# Contract - the Git Client's credential store (457)

## File

- `GetUserDataFolderW(SALUSERDATA_LOCAL)` + `\Git Client\credentials.dat`:
  - normal edition: `%LOCALAPPDATA%\Tandem Commander\Git Client\credentials.dat`;
  - portable edition: `<program folder>\settings\Git Client\credentials.dat`.

  > Corrected by feature 458 (R2-2, decisions Q3): the portable edition keeps one file for each
  > Windows account (review 457) and computer:
  > `<program folder>\settings\Git Client\credentials-<SID>-<16 hex>.dat`, the hex the first 8
  > bytes of SHA-256 of the computer's `MachineGuid` (read only, `KEY_WOW64_64KEY`) and the SID
  > (`SalGitPortableStoreName`); without a `MachineGuid` the 457 name `credentials-<SID>.dat`. An
  > old `credentials-<SID>.dat` is adopted once (moved without replace) only while the new file is
  > missing and the old one, after its own recovery and under its own lock, decrypts on this
  > computer; otherwise it is never moved, renamed or deleted.
- The bytes: `TCGITCRED 1\r\n`, then the output of `CryptProtectData`:
  - flag `CRYPTPROTECT_UI_FORBIDDEN`;
  - entropy: the UTF-8 bytes of `Tandem Commander Git Client credentials 1`;
  - description: `Tandem Commander Git Client`.

  > Corrected by feature 458 (R2-9): the code (`gccred.cpp`, unchanged - decisions Q8) passes the
  > entropy as the **UTF-16LE** bytes of `Tandem Commander Git Client credentials 1` (no
  > terminating zero), and the description is `Tandem Commander Git Client credentials`.
- The plaintext inside: `version=1\n`, then per entry the lines `protocol=`, `host=`, `path=`
  (optional), `username=`, `secret=`, `created=`, `lastused=`, `refused=0|1`, and an empty line.
  Values are %-escaped (`%25`, `%0D`, `%0A`, `%00`).
- Nothing about an entry, not even the host, is readable without DPAPI.

## Rules

- **Readers and writers**: only the plug-in process. Each read or write takes the process SRW lock
  and the named mutex `Local\TandemGitClientCredStore<instance scope suffix>`. A write re-reads the
  file, applies the one change and writes the result.

  > Corrected by feature 458 (R2-9; the design since security round 2, S2-7, and review 457 #14):
  > there is no SRW lock and no named mutex around the store. The lock is the file
  > `<store>.lock` next to it, opened without sharing, hidden, with `FILE_FLAG_DELETE_ON_CLOSE`
  > (a link there is never followed) - every session and every copy of the program using that store
  > shares it, and no other account can take it first. A holder is waited for up to 10 s; a folder
  > that refuses the lock (read-only media) lets a read go on without it; a lock file this account
  > cannot open (an access-denied other than `STATUS_DELETE_PENDING`) fails at once with the
  > system's reason naming the file (458 R2-4).
- **Write**:
  1. A temporary file next to the target (`SalCreateTempNextToW`) gets the bytes and is flushed
     with `FlushFileBuffers`.
  2. `SalReplaceWithTempW` puts it in place.
  3. On a failure the target stays as it was, the temporary file is deleted, and the user is told.

  > Corrected by feature 458 (R2-1, R2-3, R2-7, R2-8): the temporary file is `<store>.new-<16 hex>`
  > (owner-only from its creation); a write whose content would be above the read limit is refused
  > before anything is written; a replace refused for a moment is tried again; a write whose content
  > landed although the replace reported a failure counts as done; the newest left copy this
  > account decrypts that is not older than the store is taken at the next read - on a volume
  > without persistent ACLs (FAT, exFAT) too, where DPAPI decides; only a copy read successfully is
  > ever deleted; `<store>~RF*.TMP` files ReplaceFileW left, not newer than the store read, are
  > removed after a finished write.
- **A file that cannot be read** (`header`, `decrypt`, `parse`) is never written over.
  - The options page says why (a different user or computer: "can only be opened by the Windows
    user who stored them, on the same computer").
  - It offers *Start a new store*, which first renames the file to
    `credentials.dat.unreadable-<yyyymmdd-hhmmss>` and then starts a new store: empty, or the
    newest readable copy an interrupted write left (`credentials.dat.new-*`) - refute-first round 5, N3.
  - Git operations use no entries meanwhile and fall back to asking.
- **Secrets in memory** live in buffers wiped with `SecureZeroMemory` when they are dropped. Every
  plaintext buffer of DPAPI is wiped before `LocalFree`.

  > Corrected by feature 458 (R6-1 .. R6-5): this held only in part - the plug-in's UTF-16 / UTF-8
  > conversions (`GcU8`, `GcW`), every read of a dialog's other fields (which read the password
  > field too), a credential run's growing stdout and its 64 KiB read buffer, and the Passwords
  > page's and Sign In dialog's erases left copies in freed memory. They are wiped now; a dialog
  > reads a password field only when the password is asked for (`CGcForm::Secret`, the closing
  > button).
- **Uninstall**: the uninstaller does not remove `%LOCALAPPDATA%\Tandem Commander` (unchanged
  behaviour). The options page has *Delete all*, and `PRIVACY.md` says where the file is.
