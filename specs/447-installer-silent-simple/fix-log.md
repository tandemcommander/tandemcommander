# Fix log: 447 installer-silent-simple

## Baseline (2026-12-02)

- Tree `e51a781e` (main), branch `447-installer-silent-simple`.
- Probe machine: Tandem Commander 0.4.0 installed **per machine** (`HKLM\...\Uninstall\{35C0B0DC-DB73-429C-AAA8-FBC41C937F66}_is1`,
  `C:\Program Files\Tandem Commander\`); no per-user installation. This session runs at medium
  integrity (not elevated), UAC on (`ConsentPromptBehaviorAdmin=5`): nothing that needs elevation
  is driven - it would raise a prompt on the maintainer's desktop.
- Compiler: Inno Setup 7 (`C:\Program Files\Inno Setup 7\ISCC.exe`).
- 0.4.0 wizard by the script (`setup/tandemcommander.iss`): [install-mode dialog on a fresh
  machine] -> License Agreement (`LicenseFile=license.txt`, accept radio) -> Disclaimer (custom page
  after `wpLicense`, *Next* disabled until the checkbox is ticked, `WizardSilent` guard of 072) ->
  Select Destination Location -> Select Additional Tasks -> Ready to Install -> Installing ->
  Finished.

## Measurements before the change

- Inno Setup source (`Setup.MainFunc.pas`, `HandlePrivilegesRequiredOverrides`): a mode switch is
  applied before the previous-installation lookup; with neither or both installations present and
  without `/SUPPRESSMSGBOXES` the install-mode dialog is shown even in a `/VERYSILENT` run
  (research R4). The probe's case S0 measures the latter.

## Baseline probe (unchanged script) - `probe/result_before.txt`, 0 FAIL

- Fresh install, English: License Agreement [Next disabled until "I accept"] -> Disclaimer [Next
  disabled until the checkbox] -> Select Destination Location -> Select Additional Tasks [Next] ->
  Ready to Install [Install] -> Finished. Update, Czech: License -> Disclaimer -> Select Additional
  Tasks -> Ready [Instalovat] -> Finished.
- S0 (negative control of the documented rule): `/VERYSILENT /NORESTART` without
  `/SUPPRESSMSGBOXES` on a machine without the probe installation shows *Select Setup Install Mode*
  (closed by the probe -> exit 1, nothing installed). S1 / S2: `/CURRENTUSER` fresh and an update
  without a switch - exit 0, no window, `Administrative install mode: No`, `User privileges: None`.

## Changes

- `setup/tandemcommander.iss`: `LicenseFile` removed; `DisableReadyPage=yes` (comment: licence
  texts installed by 441, Inno does not relabel Next); `[CustomMessages]` (32 disclaimer strings,
  the only ones) removed; `[Code]`: disclaimer variables, `DisclaimerCheckClick`, `InitializeWizard`
  removed, `CurPageChanged` sets `msgButtonInstall` on `wpSelectTasks` / `wpReady`,
  `msgButtonFinish` on `wpFinished`, `msgButtonNext` elsewhere (the Inno help's example for
  DisableReadyPage); the 072 rule kept as a comment. 080 / 087 code untouched.
- `setup/license.txt` deleted (byte-identical to `LICENSE`; no other user).
- `README.md`: *Installing* -> *Unattended installation* (contract `contracts/installer-command-line.md`).
- `tools/winget/README.md`: no disclaimer page in the silent-install test; the 0.1.6 history says
  447 removed the page; `/SUPPRESSMSGBOXES` note.
- `CHANGELOG.md`: NOT edited - the tree has no `## [Unreleased]` and an agent does not create one
  (implement skill step 5; 441 did the same). The entry is in `closing-report.md` for the maintainer.
  (An edit made first was reverted.)

## Probe on the changed script - `probe/result.txt`, 0 FAIL

- I1 fresh, English: Select Destination Location [Next] -> Select Additional Tasks [Install] ->
  Finished [Finish]; I2 update, Czech: Select Additional Tasks [Instalovat] -> Finished [Dokoncit].
  No License / Ready / custom page.
- S0 / S1 / S2 / U1 / U2 as in the baseline (the mode logic did not change).
- R: the REAL script compiled into `%TEMP%` (never `setup/output`), installed `/VERYSILENT
  /SUPPRESSMSGBOXES /NORESTART /CURRENTUSER /DIR=<temp>` on this machine with 0.4.0 per machine:
  exit 0 in 2.3 s, no window, a separate per-user installation (HKCU) - **the switch wins over the
  existing per-machine installation** (clarification measured), HKLM entry untouched, all 9 licence
  texts + the program installed, `LICENSE.txt` equals `LICENSE`; uninstalled silently (key, folder
  and the per-user Start-menu shortcut gone).
- Probe fixes on the way (fixture, not product): the *Next* button is found among the bottom-row
  buttons by its language caption (the folder page's *Browse* is a `TNewButton` too; Back / Cancel
  are hidden on the finished page); the wizard draws `&Next` without the `.isl`'s ` >`; the
  *Installing* page of a one-file payload passes faster than the probe looks, so "the last page
  before the installation" is the one before the first Installing / Finished state; `$before` in
  the script collided with the `-Before` switch (PowerShell names are case-insensitive); setup
  `.tmp` children of a killed loader were left running - every run now reaps its own processes.

## Static checks

- `python tools/check_licence_files.py`: OK - 9 licence files, the same in the installer and the
  portable ZIP.
- `tools/winget/publish.ps1 -Version 0.4.0 -LocalFile <the compiled real installer>
  -SkipSignatureCheck` in a scratch copy of the needed files (the real run writes into
  `tools/winget/manifests/`): manifests written, `Manifest validation succeeded` (winget 1.29).
- `python tools/release/release.py status 0.5.0 --offline`: parses the tree (dirty tree refused as
  expected); unaffected by the script change (reads only `MyAppVersion`).
- `PRIVACY.md` *Installing and uninstalling*: checked - what the installer copies, writes and
  removes is unchanged (pages are UI only; `setup/license.txt` was never installed). No edit.

## Not driven (person's steps, elevation / UAC on the maintainer's desktop)

N1-N4 of `probe/result.txt`: elevated fresh install without a switch (winget pre-submission
check), elevated update over 0.4.0 per machine, the UAC prompt from a normal prompt, an interactive
run on a real desktop in a third language. Recorded as two lines of the backlog item *Manual checks
owed before the next release* (`bin/backlog.sh body --section Steps ... {"append": ...}`). The first
write went through a Bash here-document, which turned the `\t` of `%TEMP%\tc_silent.log` into a tab
(the 123 trap); the line was corrected in place, `bin/backlog.sh check` TOTAL: 0.

## Review 1 (refute-first, independent agent) - no blocker, 8 findings (severity 1-4), all fixed

- F1 (2): `CurPageChanged` set Next on every page but the tasks / ready / finished pages; Inno's
  `SetCurPage` (`Setup.WizardForm.pas` ~2286-2322) already sets every page's caption before it
  calls `CurPageChanged` - Finish also on a `wpPreparing` page that needs a restart, which the
  `else` branch turned into Next. Fixed: only `wpSelectTasks` gets `msgButtonInstall`; comment
  explains. Probe re-run: the finished page still reads Finish / Dokoncit (set by Inno itself).
- F2 (4): README's update line did not say that an all-users installation (the default, winget's)
  is updated from an elevated prompt. Fixed in README and contract.
- F3 (3): both installations present was not documented (spec edge case). Source: with both and
  `/SUPPRESSMSGBOXES` the compiled default (per machine) applies. Documented: a run without a switch
  updates the all-users copy, `/CURRENTUSER` the per-user one.
- F4 (2): "/SUPPRESSMSGBOXES is required" was over-stated for the switch forms (a switch skips the
  question). Reworded: keep it - without a switch the question comes, and any error box would wait.
- F5 (2): "any other exit code = rolled back" too strong (codes 1/2/7/8 changed nothing; 3 can
  follow a completed copy). Reworded after the help: did not complete; a copy failure is rolled back.
- F6 (1): research R5 said a cancelled install-mode question gives exit 2; S0 measured 1 (`Abort`
  during initialisation); 2 is a refused UAC prompt. research.md corrected.
- F7 (1): contract omitted the updater's Debug `/NORESTARTAPPLICATIONS` form, and `/DIR` on an
  update. **Measured** (probe installer, per user): install at the default folder, then
  `/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /DIR=<other>` -> exit 0, the uninstall entry points at
  the new folder, the payload is in BOTH folders - the update installs into the new folder and the
  old one keeps its files. (Feature 080's history note "Setup ignores /DIR while an installation with
  the same AppId exists" does not hold for Inno Setup 7; source: `InitDir` wins over `PrevAppDir`,
  `Setup.WizardForm.pas` ~1083.) README and contract warn against `/DIR` on an update.
- F8 (2, probe): the uninstall rows could not fail on exit code / windows (unins000 hands over to an
  `_iu*.tmp` copy and returns at once); the "verbatim (asserted)" header claim was unbacked. Fixed:
  the `_iu*` copy is watched for windows until the key and folder are gone; the generated probe
  script is read back and compared section by section with the real one (throws on a difference).
- Probe after the fixes (`probe/result.txt`): 0 FAIL, every row as before, uninstall rows now report
  "windows of unins000 and its _iu copy: none".

## Review 2 (refute-first, independent agent, whole branch) - no blocker, 5 findings (severity 1-3), all fixed

- Q1 no finding: the tasks page is the last pre-installation page in every sequence (fresh, update,
  `/CURRENTUSER`, any language); it is skipped only with no task, and `desktopicon` has no filter;
  Back to the folder page and later pages are captioned by Inno's `SetCurPage`.
- F1 (3): over-the-shoulder elevation: an update without a switch looks in the elevated account's
  HKCU, does not find the user's per-user installation and (suppressed boxes, no HKLM entry) installs
  a second copy per machine. README / contract: per-user runs from the user's own prompt; the case
  is described.
- F2 (2): spec edge case "a per-user install started elevated marks the uninstaller as requiring
  administrator rights - documented" was not documented; added to README and contract (source
  `Setup.Install.pas` `ufAdminInstalled`, help *Non Administrative Install Mode*).
- F3 (2): README's `/SUPPRESSMSGBOXES` reason named only "not installed"; now also "installed both
  ways" (as the contract).
- F4 (2): stale sentences after review 1 in `closing-report.md` (Finish / Next captions, "required")
  and research R3 (`wpReady` "through the same branch") corrected.
- F5 (1): the spec's documented forms carried `/SP-` (no effect, left out by README / contract):
  spec aligned.
- No product change in this round (documentation only); the probe result stands.
