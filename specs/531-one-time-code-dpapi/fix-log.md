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
After review 1: `IDS_SAVEPASSWORD_ACCOUNT` (ftp), written by the run and pinned in all eight languages (the
quota was still exhausted). Each fits the narrower of its two places (at most 119 of 125 dialog units).
Pinned besides: Czech `IDS_ERR_LOGINREFUSED` (the module's "Přihlášení selhalo"), Slovak `SFTP Client`.

## Decisions

- The portable edition without a Master Password keeps the scrambled form: DPAPI would lose the passwords
  on the next computer.
- A question whose whole text is a password prompt gets the known password once; any other is shown.
- A value that cannot be opened (another Windows account) is kept, never replaced or deleted.

## Regression probes (after)

- 487 (host key): 10 PASS / 0 FAIL. 467 (Master Password letters): 21 PASS / 0 FAIL.
- 245 S7 (import of passwords): one FAIL at first, "TC master password unchanged" of s7d: the fixture has the
  verifier of 0.6.1 and entering the password converts it with the save, which is what this feature does.
  The check now accepts exactly that (new record, old one gone, same password opens the value).

## Review

### Round 1 (independent agent): 2 MUST, 5 SHOULD, 6 NOTE

| Finding | Outcome |
|---|---|
| M1 (5) the settings import lost a password in the oldest FTP format (a text): it was turned into the DPAPI form, which the import did not take over | fixed: form 1 in memory; test s7f in probe 245 |
| M2 (6) Windows unable to protect data: a change or removal of the Master Password left the passwords under the old one, without a word | fixed: FTP re-encrypts directly, a removal is refused; row V-NODPAPI (Debug seam `TC_DEBUG_NO_DPAPI`), V-ALLMP |
| S1 (4) the mark of an empty proxy password was bound to the Windows account | fixed: form 1 |
| S2 (4) a check record left by another running copy could refuse the right Master Password | fixed: contract rule 6; row V-TWO |
| S3 (4) a damaged Master Password record in a configuration that has both forms: SFTP takes `PasswordS` and drops `PasswordE` | accepted, see below |
| S4 (3) a connection lost while the question was open was reported as a refused login | fixed; row LOST |
| S5 (3) no rows for FTP with a Master Password, for its change, and for DPAPI failing | rows V-ALLMP, V-NODPAPI, V-TWO, LOST added |
| N1 the FTP dialogs said "it is not secure" also with DPAPI | fixed: a new text |
| N2 the Security page kept its tick after a failed change | fixed |
| N3 one more `none` request after a refused password (counts at the server) | fixed |
| N4 "for <one word>" and "<x>'s password" accepted any word | fixed: only this login |
| N5 a comment was wrong | fixed |
| N6 `CHANGELOG.md` has no unreleased section | the entry is in `closing-report.md` |

S3: 0.6.1 leaves both forms behind whenever a Master Password was set, and again when it was removed. After a removal
`PasswordS` is the current one. With a damaged record it may be the older one. The core can tell the two apart
(`Use Master Password` is 1 with no valid record), the plug-in cannot. It needs a damaged registry value, so it is
accepted here and recorded in Inbox (corrected after round 2, which showed that the first reason was wrong).

A run of the probe from PowerShell 7 ended with an error after the registry was restored (`Get-FileHash` not
found: the module path of PowerShell 7 was inherited). The key was compared by hand: identical. The probe is
started through `powershell.exe` with `PSModulePath` cleared.

After the fixes of round 1: `build.cmd full` and `build.cmd portable` succeeded; `saltests` 769,445 checks, 0 failed;
encoding guard `TOTAL: 0`; `slt --verify` byte-exact; probe 531 all rows PASS (39 with the end-of-row checks,
`probe/result_after.txt`); regressions 245 (S1, S7, S13) 0 failed, 467 21 PASS, 487 10 PASS.

### Round 2 (independent agent): 0 MUST, 2 SHOULD, 6 NOTE, highest severity 3

It ran OTP, KEY, CANCEL, V-MP, V-ALLMP, V-NODPAPI and V-TWO (11 PASS) and a negative control: a build with four fixes switched off
failed OATH, LOST, V-NODPAPI and V-TWO, as it should. It read the portable edition and closing with the question open: no finding.

- S1 (3) the reason given for S3 was wrong: corrected above. S2 (3) the changelog text was missing: `closing-report.md`.
- N1 (3) FTP offers to clear a password stored under another Windows account and does not ask for it as SFTP does: nothing is lost
  without a Yes, contract rule 8 holds; the wording of user story 2 fits SFTP.
- N2 to N6 (1 to 2) and S3: Inbox item `sftp-and-master-password-leftovers-of-review-531`. No more fixing after a round with only
  findings of severity 1 to 3.
