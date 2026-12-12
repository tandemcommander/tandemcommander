# Closing report - 467-master-password-letters
Backlog item: a-master-password-with-letters-outside-the-system-code-page - A Master Password with letters outside the system code page is stored as question marks
Outcome: closed

## What changed

- A new Master Password (Configuration > Security, Change Master Password) is accepted only when every
  letter is kept in the system code page: `src/common/salmasterpwd.h` (`SalWTextKeptInCp`,
  `SalNewMasterPasswordCp`) checks the typed text by a round trip; otherwise the dialog says so
  (`IDS_MASTERPASSWORD_NOTKEPT` 13912) and nothing is set. More than 127 bytes is refused as before.
- The confirmation field is compared as typed text, not as code-page bytes.
- A Master Password set by an earlier version is read as before (its verifier keeps matching, the
  stored data is unchanged). When its typed text has a letter that is not kept, the Enter Master
  Password dialog warns once per run (`IDS_MASTERPASSWORD_WEAKOLD` 13913) - added after review 1.
- Translations of both strings in the 8 enabled languages (hu / ro pinned), the manual page of the
  Change Master Password dialog, the `CHANGELOG.md` entry under `## [Unreleased]`.
- No new scheme (UTF-8 key with a verifier version and migration): it would change stored data, which
  is the maintainer's decision (stop-rules §1); the item's *Expected* names the refusal as an
  alternative.

## Measurements (before / after, commands)

- Before, at 5703dc8d: `.\build.cmd`, then `specs\465-window-text-reads\probe\wt_probe.ps1 -Only
  limit-mp-cyr` on the hidden desktop (ACP 1250): `Пароль1` set, removed by typing `??????1`.
- After: `specs\467-master-password-letters\probe\mp467_probe.ps1` - setting `Пароль1` (and `ā`) is
  refused, nothing set; a different retype keeps OK disabled; an old `??????1` password still opens
  with the Cyrillic text and warns once; details in `fix-log.md`.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: TOTAL: 0 finding(s).
- `.\build.cmd full`: BUILD SUCCEEDED; `saltests: 657848 checks, 0 failed` (new `mp467_tests.inc`).
- `python -m translate.slt --verify`: round-trip byte-exact (306 files).
- Probe, plain program: PASS 21, FAIL 0; UTF-8 manifest copy: PASS 10, FAIL 0; negative control
  (main's `src/pwdmngr.cpp`): PASS 15, FAIL 6 - exactly the rows the fix targets. Registry restored
  identical in every run.

## Reviews (findings and what was done)

- Review 1: no MUST; SHOULD 1 (an existing weak password's owner never told) fixed by the warning;
  NOTE 2 probe rows added (change path, Enter dialog); NOTE 3 help and NOTE 4 CHANGELOG wording fixed;
  NOTE 5 (out-of-memory message) and NOTE 6 (negative control built in the run's tree) accepted.
- Review 2: no MUST, no SHOULD; five severity 1-2 notes recorded in one Inbox item (maintainer's rule
  for a round with only severity 1-3 findings).

## Owed to a person (the lines added to the release checklist)

None. Every probe row was driven on the hidden desktop (the password fields take text by
`WM_SETTEXT`; no real keyboard needed).

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- Review 1 SHOULD 1 (severity 5): the warning for an existing Master Password with lost letters.

## New Inbox items (slug - title)

- the-enter-master-password-help-page-does-not-mention-the - The Enter Master Password help page does not mention the weak-password warning
