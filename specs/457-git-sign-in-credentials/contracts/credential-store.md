# Contract - the Git Client's credential store (457)

## File

- `GetUserDataFolderW(SALUSERDATA_LOCAL)` + `\Git Client\credentials.dat`:
  - normal edition: `%LOCALAPPDATA%\Tandem Commander\Git Client\credentials.dat`;
  - portable edition: `<program folder>\settings\Git Client\credentials.dat`.
- The bytes: `TCGITCRED 1\r\n`, then the output of `CryptProtectData`:
  - flag `CRYPTPROTECT_UI_FORBIDDEN`;
  - entropy: the UTF-8 bytes of `Tandem Commander Git Client credentials 1`;
  - description: `Tandem Commander Git Client`.
- The plaintext inside: `version=1\n`, then per entry the lines `protocol=`, `host=`, `path=`
  (optional), `username=`, `secret=`, `created=`, `lastused=`, `refused=0|1`, and an empty line.
  Values are %-escaped (`%25`, `%0D`, `%0A`, `%00`).
- Nothing about an entry, not even the host, is readable without DPAPI.

## Rules

- **Readers and writers**: only the plug-in process. Each read or write takes the process SRW lock
  and the named mutex `Local\TandemGitClientCredStore<instance scope suffix>`. A write re-reads the
  file, applies the one change and writes the result.
- **Write**:
  1. A temporary file next to the target (`SalCreateTempNextToW`) gets the bytes and is flushed
     with `FlushFileBuffers`.
  2. `SalReplaceWithTempW` puts it in place.
  3. On a failure the target stays as it was, the temporary file is deleted, and the user is told.
- **A file that cannot be read** (`header`, `decrypt`, `parse`) is never written over.
  - The options page says why (a different user or computer: "can only be opened by the Windows
    user who stored them, on the same computer").
  - It offers *Start a new store*, which first renames the file to
    `credentials.dat.unreadable-<yyyymmdd-hhmmss>` and then starts a new store: empty, or the
    newest readable copy an interrupted write left (`credentials.dat.new-*`) - refute-first round 5, N3.
  - Git operations use no entries meanwhile and fall back to asking.
- **Secrets in memory** live in buffers wiped with `SecureZeroMemory` when they are dropped. Every
  plaintext buffer of DPAPI is wiped before `LocalFree`.
- **Uninstall**: the uninstaller does not remove `%LOCALAPPDATA%\Tandem Commander` (unchanged
  behaviour). The options page has *Delete all*, and `PRIVACY.md` says where the file is.
