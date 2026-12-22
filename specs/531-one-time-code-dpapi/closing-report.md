# Closing report - 531-one-time-code-dpapi

Backlog item: sftp-login-with-a-one-time-code - FTP and SFTP credentials: one-time codes, DPAPI and a stronger key derivation
Outcome: closed

## What changed

- **SFTP login**: a question of the server is answered with the known password only when its whole text asks for the password; every
  other one (one-time code, second factor) is shown in a window that names the server. Nothing typed there is saved. A login of
  several steps works (key, then code; password, then code). The timeout does not run out while the user types.
- **Saved FTP, proxy and SFTP passwords** without a Master Password: Windows data protection (DPAPI) of the current user. The portable
  edition keeps the scrambled form, so the passwords travel with the folder.
- **Master Password**: PBKDF2-HMAC-SHA256 with 600,000 rounds and AES-256-GCM instead of PBKDF2-HMAC-SHA1 with 1,000 rounds.
- Older values stay readable and are converted at the next save. The plug-in interface did not change.
- `PRIVACY.md`, two pages of the manual, `architecture/13-enterprise-readiness.md`, texts in eight languages.

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **SFTP servers that ask for a one-time code refused the login, and saved passwords were weakly protected** (feature 531): the SFTP
  plug-in answered every question of the server with the saved password. It now shows you each question that is not the password
  prompt, such as a one-time code, and saves nothing you type there; a key or a password followed by a second step works too. Saved
  FTP, FTP proxy and SFTP passwords are now encrypted by Windows for your account, and with a Master Password by AES-256 with a much
  stronger key derivation. Passwords saved before still work and are converted when the configuration is next saved. Limits: once
  converted, saved passwords cannot be read by 0.6.1 or older; without a Master Password they cannot be read under another Windows
  account or on another computer; the portable edition without a Master Password still only scrambles them.

## Measurements (before / after)

- Before (`probe/result_before.txt`): the server received the saved password as the answer to "Verification code:"; a key or password
  followed by a code was refused. Stored passwords were read back from the published table without any key.
- After (`probe/result_after.txt`): all rows PASS.

## Checks

Encoding guard `TOTAL: 0`; `build.cmd full` and `build.cmd portable` succeeded; `saltests` 769,445 checks, 0 failed; `slt --verify`
byte-exact; probe `otp531` all rows PASS; regressions 245 (S1, S7, S13) 0 failed, 467 21 / 0, 487 10 / 0. The outside helpers gave no
review (`agy` over its quota, `codex` no usable answer).

## Reviews

1. 2 MUST, 5 SHOULD, 6 NOTE: all fixed but one, which is accepted (details in `fix-log.md`).
2. 0 MUST; highest severity 3; the rest is in Inbox. Its negative control failed the rows it should.

## Owed to a person

One line added to `manual-checks-owed-before-the-next-release`: a real server with a second factor, closing the program with the
question open, the portable edition on another computer, reading the new texts of seven languages (the DeepL quota was exhausted
during the run, so these texts were written by the run).

## Findings fixed on the way

See `fix-log.md`: passwords in the trace, `rand()` as a fallback, deleted SFTP bookmarks and old password forms that stayed in the
registry, a leak in libssh2.

## New Inbox items

- sftp-and-master-password-leftovers-of-review-531 - SFTP and Master Password: small leftovers of the second review of 531
