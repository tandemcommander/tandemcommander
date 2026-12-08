# Closing report - 457-git-sign-in-credentials

Backlog item: git-client-sign-in-errors-and-credentials - Git Client: clear sign-in errors, credential storage and a password prompt
Outcome: closed

## What changed

- **Sign-in questions.** Every Git run of the Git Client carries a private channel to the plug-in's own
  askpass and credential helper `tcgitaskpass.exe`. The channel is a named pipe with a random token, bound
  to the run's job. When Git or ssh needs a user name, a password, an SSH passphrase, a host-key answer or
  a keyboard-interactive password, the question opens in the Git window. Cancel ends the run: no empty
  password goes to the server, so a cancelled question cannot lock the account out. A background fetch
  never asks.
- **Messages that say what happened.** A refused sign-in says what was refused, by which server and from
  which storage. *Sign In...* is offered in the failure view and in the window's band.
  `SalGitAuthFailure` classifies HTTPS and SSH failures. The internal-program lines are gone from the
  output.
- **No flicker.** The progress window has `WS_CLIPCHILDREN` and repaints only what changed.
- **Repository / Sign In...** shows Git's credential helpers per remote, with their level and file. It
  enters, replaces and removes a password through Git (`credential approve` / `reject`), and gives the
  path under `credential.useHttpPath`. It can set Git Credential Manager after a confirmation that names
  the file, the replaced lines and the helpers set at earlier levels.
- **The Git Client's own store.** When Git has no helper, passwords go to a DPAPI file:
  `%LOCALAPPDATA%\Tandem Commander\Git Client\credentials.dat`. The portable edition keeps it in the
  edition's folder, as one file per account. The store has a lock file, write-to-copy, and recovery of a
  copy an interrupted write left. An unreadable store is never replaced or deleted. The Options page
  *Passwords* has Add, Edit, Delete, Delete All and Start a New Store.
- **Records.** `PRIVACY.md` is updated in the same change. Translations are refreshed for 8 languages,
  with pins in `translations/ui-overrides.json`. The installer and the portable ZIP carry
  `tcgitaskpass.exe`, which is signed with the release and closed by Restart Manager.

## Measurements (before / after, commands)

Probe `probe/flicker.ps1` on the hidden desktop:

| Measurement | Before (a914b791, Release 0.5.0) | After |
|---|---|---|
| Output-edit repaints in 10 s | 10 | 0 |
| Markers in four controls | repainted after 789 - 1002 ms | kept for 3.5 s |
| Window style | `0x94CC0044` | `0x96CC0044` |
| Elapsed time | counts | still counts |

Before the change, a pull that needed a password failed with
`could not read Password ... terminal prompts disabled`. Without a user `SSH_ASKPASS` it also printed
`cannot spawn ...TandemGitClient-no-ssh-prompts.exe`.

After the change, `probe/signin.ps1` passes 21 of 21 rows (Q2 - Q13, LAYOUT, LOG), with the registry
restored byte-identical:
- Q2: a background fetch asks nothing.
- Q3: the question names the user and the server, and the pull succeeds.
- Q4: Cancel ends the run.
- Q5: *Remember* stores the password, and it is not readable in the file.
- Q6: a changed password gets the refused text and is replaced.
- Q7: five helper configurations are described.
- Q8: Enter and Remove Password through Git.
- Q9: a foreign client gets nothing.
- Q10: a damaged store is kept and set aside.
- Q11: a `useHttpPath` entry.
- Q12: a newer copy left by a write is recovered.
- Q13: an unreadable store with a newer copy. It is a negative control: it fails on the round-3 code.

`probe/rm_askpass.ps1` PASS.

Lock stress, with harnesses in the session scratchpad:

| Lock code | Locks | Failures |
|---|---|---|
| Final code, 8 threads | 320,000 | 0 |
| Final code, 3 processes with attribute scanners | 36,000 | 0 |
| Round-4 code, 8 threads | 160,000 | 7 |
| Round-4 code, 3 processes with attribute scanners | 36,000 | 15 |

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: TOTAL 0.
- `build.cmd full` (Debug x64): BUILD SUCCEEDED. The `.slt` refresh had 0 gaps and 0 validation failures,
  and `slt --verify` was byte-exact. Access-key duplicates in the feature's forms: 0 in all 9 languages
  (22 before).
- `saltests`: 647,760 checks, 0 failed.
- Probes: `flicker.ps1` PASS (hover NOT DRIVEN), `signin.ps1` 21 / 21 PASS, `rm_askpass.ps1` PASS.

## Reviews (findings and what was done)

Every finding was fixed in the run, whatever its severity: the maintainer's instruction of 2026-12-07.
Details are in `fix-log.md`.

| Round | What it covered | Findings | Result |
|---|---|---|---|
| Security round 1 | Design, before code | 14 | All taken into the design and implemented |
| Round 1 | Correctness and data safety; packaging and portable; security round 2 | 3 MUST in correctness and data safety; the other two reviews in `fix-log.md` | All fixed |
| Round 2 | Refute-first, security round 3, UX | M1 (a write removed a newer copy) and others | All fixed |
| Round 3 | Refute-first | No MUST; S1 (newer copy recovery), N1 - N3 | Fixed |
| Round 4 | Refute-first | No MUST; S1 (lock race while its file is deleted), N1 (an unreadable store replaced by a copy), N2 (FAT times), N3 | Fixed |
| Round 5 | Refute-first | No MUST; S1 (the round-4 lock fix was ineffective), N1 (300 ms wait on read-only folders), N2 (no test - row Q13), N3 / N4 (texts and `PRIVACY.md`) | Fixed |
| Round 6 | Refute-first | No MUST or SHOULD; one cosmetic NOTE | Fixed. Two NOTEs recorded only: a long-lived attribute handle makes a waiter wait 10 s and say "busy", and the undocumented `RtlGetLastNtStatus` falls back to the round-3 behaviour. Neither can lose data |

## Owed to a person (the lines added to the release checklist)

Seven lines are added to `manual-checks-owed-before-the-next-release`:
- SSH with a real server: a passphrase, an unknown host key, a password, Cancel.
- The sign-in question and the Passwords page with a real keyboard.
- Flicker with a real pointer.
- Real HTTPS hosts with Git Credential Manager, with wincred and with no helper.
- Azure DevOps or another `credential.useHttpPath` host.
- The signed installer over 0.4.0 while a question is open (Restart Manager), and uninstall.
- The portable edition on a USB stick: per account, and a write-protected stick.

The CHANGELOG entry is owed too. There is no `## [Unreleased]` section (the tree is prepared for 0.5.0),
so the entry below is for the maintainer to add.

```text
- **The Git Client asks for your password or token, says why a sign-in failed and lets you manage passwords** (feature 457).
  - **Before:** a pull, push or fetch that needed a password failed with "terminal prompts disabled" (sometimes "cannot spawn ...no-ssh-prompts.exe"), the progress window flickered, and there was no way to see which credential helper Git used or to enter, replace or remove a password.
  - **Now:** Git's questions (user name, password or token, SSH passphrase, an unknown host key) open in the Git window; a failed sign-in says what the server refused and offers *Sign In...*; *Repository > Sign In...* shows Git's credential helpers and enters, replaces or removes a password; without a helper the Git Client keeps passwords in its own store protected by Windows (DPAPI) for your account, with a *Passwords* page in its Options; the progress window no longer flickers.
  - **Limitation:** a background fetch never asks - it fails and offers *Sign In...*; the portable edition keeps one store per Windows account and cannot read it on another account.
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- M1 (4): the failure headline was Git's `fatal:` line. It is now the plug-in's sentence.
- M2 (5): the Sign-In dialog treated loopback http as unencrypted and dropped a typed password. It now
  uses `SalGitCredPlainHttp`, and the button is disabled where nothing is kept.
- M3 (3): SSH failures named no host. `SalGitAuthFailure` now takes it from three message forms.

Under the maintainer's instruction, the review findings of severity 6 or more were also fixed in the
run (for example round 2's M1). None were left for the backlog.

## New Inbox items (slug - title)

None. Every finding was fixed in the run, by the maintainer's instruction.
