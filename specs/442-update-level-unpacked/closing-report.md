# Closing report - 442-update-level-unpacked
Backlog item: update-level-offered-in-unpacked-copy - Configuration offers the update level in an unpacked copy that can only notify
Outcome: closed

## What changed

- `src/common/salupdinstall.h`: new pure rule `SalUpdLevelChoiceEnabled(checkOn, eligible)` - the
  level list is enabled only with the start-up check on in a copy installed by the installer.
- `src/dialogs4.cpp` `CCfgPageGeneral::EnableControls`: Configuration > General enables
  *When a new version is found* and its label by that rule with `UpdInstall_IsEligible(NULL)`;
  before, by the check box alone. The disabled list still shows the stored level; the page writes
  a level only when the user changed it, so nothing is written in such a copy.
- `src/upddlg.cpp` `CUpdateNoticeDialog::RefreshLevel`: the same rule (identical result to the
  old `Eligible && check`).
- `src/saltests/saltests.cpp`: 4 checks.
- No UI text, dialog or resource change; no `.slt` refresh; the portable edition unchanged
  (list hidden, 428).

## Measurements (before / after, commands)

Probe `specs/442-update-level-unpacked/probe/level442_probe.ps1` on the hidden desktop
(`tools\run_on_hidden_desktop.ps1`, Debug build, registry backed up and restored identically):

- before (HEAD 3ec788c7): `5 PASS, 2 FAIL` - U1 (check on: list and label enabled in the build
  tree), U2 (they follow the check box) FAIL.
- after: `7 PASS, 0 FAIL, 0 NOT DRIVEN` (`probe/level442_result_after.txt`).

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` → `TOTAL: 0 finding(s)`.
- `.\build.cmd` → `BUILD SUCCEEDED`; `.\build.cmd portable` → `BUILD SUCCEEDED`.
- `saltests.exe` → `saltests: 287804 checks, 0 failed`; negative control (rule ignoring
  `eligible`) → 1 failed.
- Probe 7 / 0 / 0.

## Reviews (findings and what was done)

One independent refute-first review: MUST 0, SHOULD 0. It re-ran the probe (7 PASS) and a
negative control on `main` built in its own worktree (2 FAIL: U1, U2). Four NOTEs, recorded in
`fix-log.md` *Review*: U3 is not a negative control (a probe cannot change a disabled list as a
user would - accepted); the notification's unchanged expression is covered by reading; the level
can now be changed only from an installed copy (named in the changelog text below); the
changelog entry was owed (below).

## CHANGELOG entry (no `## [Unreleased]` section in CHANGELOG.md - for the maintainer)

```text
- **Configuration offered update levels that a copy not installed by the installer cannot use** (feature 442).
  - **Before:** in a copy of Tandem Commander that was not installed by the installer (an unpacked or copied folder), Configuration > General let you choose *Download it and offer installation* or *Install it automatically*, although such a copy can only tell you about a new version.
  - **Now:** there the list *When a new version is found* is greyed out, as it already is in the new-version window, which also says why the copy cannot update itself.
  - **Limitation:** the installed and the unpacked copy share one configuration; the level is changed from the installed copy.
```

## Owed to a person (the lines added to the release checklist)

None: every row of the probe was driven. The maintainer adds the CHANGELOG entry above (no
`[Unreleased]` section exists; versions and sections are the maintainer's).

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

None.

## New Inbox items (slug - title)

None.
