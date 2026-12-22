# Fix log - 531 one-time code, DPAPI

## Measured before (HEAD 693b6baed, Debug x64, `probe/result_before.txt`)

| Row | Result |
|---|---|
| PLAIN, PW | PASS |
| OTP, CODEFIRST | FAIL - the server received the saved password as the answer to "Verification code:" |
| KEY | FAIL - the key was accepted, the program said it was rejected |
| PWOTP | FAIL - the password was accepted, the login refused |

Stored passwords: read back with `vault531.py` from the published table, without any key.
The remaining rows were added for the new behaviour and were not run before the change.

## Findings fixed on the way (severity 5 or less)

- `FillBufferWithRandomData` fell back to `rand()` when the system generator failed.
- `CPasswordManager::Load` could leave a check record that was not read whole.
- SFTP `ReEncryptBlob` released the stored password before the new one was allocated.
- The scrambled form of a password, which anybody can read, was written into the trace (core and FTP).
- libssh2 `userauth_list()` leaked the list (and the banner) of the previous call. The program asks
  again after every step now, so the Debug build reported leaks at exit (rows KEY, KEYPW, PWOTP).
  Local patch, recorded in `src/common/dep/libssh2/readme.txt`.
- SFTP `SaveConfiguration` called `DeleteKey` for the bookmarks and the host keys. That fails for a key
  with subkeys, so nothing of an earlier save ever went away: a password in its older form beside the
  new one, a password after *Save password* was turned off, a deleted bookmark. The keys are cleared
  now, as in FTP; a configuration with both forms loads the one of the present setting (row V-STALE).
- `/RTCc` of the Debug core: `SalPwdPutU32` cast without a mask and raised an exception with a Master
  Password (row V-MP, attempt 1). `saltests` does not build with that check. Masked.

## Translations

Changed: `IDS_MASTERPASSWORD_REMOVED` (salamand), `IDS_PASSWORD_UNSECURED`,
`IDS_CANNOT_DECRYPT_PASSWORD_DELETE` (ftp). New: `IDS_PASSWORD_NOTPROTECTED` (ftp);
`IDS_KBD_SERVERASKS`, `IDS_ERR_LOGINREFUSED`, `IDS_PASSWORD_NOTPROTECTED`, dialog 512 (sftp).
Gaps per language 1 / 3 / 5; DeepL characters 872 / 5,000 / Czech only.

DeepL then answered HTTP 456 (quota exhausted) for the other seven languages of `sftp`. Nothing works
around the quota: the three texts of these languages were written by the run after the wording of the
module's existing texts and pinned in `ui-overrides.json` (note `_feature_531`); *Cancel* and *SFTP
Client* have the module's existing translation. The merge ran with `probe/merge_without_deepl.py` (the
project's merge, its client answers from the committed file and uses no network). These texts were not
read by a native speaker. `slt --verify`: byte-exact.
Pinned besides: Czech `IDS_ERR_LOGINREFUSED` (the module's "Přihlášení selhalo"), Slovak `SFTP Client`.

## Decisions

- The portable edition without a Master Password keeps the scrambled form: DPAPI would lose the passwords
  on the next computer.
- A question whose whole text is a password prompt gets the known password once; any other is shown.
- A value that cannot be opened (another Windows account) is kept, never replaced or deleted.
