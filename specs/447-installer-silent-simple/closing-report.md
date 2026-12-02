# Closing report - 447-installer-silent-simple

Started by the maintainer directly (`/speckit-specify` ... `/speckit-implement`), no backlog item.
Outcome: closed

## What changed

- `setup/tandemcommander.iss`: no *License Agreement* page (`LicenseFile` removed), no AI
  *Disclaimer* page (its `[CustomMessages]` and `[Code]` removed), no *Ready to Install* page
  (`DisableReadyPage=yes`); `CurPageChanged` gives the last pre-installation page (*Select
  Additional Tasks*, fresh and update alike) the language's *Install* caption and touches no other
  page (Inno captions them itself). The install-mode logic is untouched (per-machine default,
  `PrivilegesRequiredOverridesAllowed=dialog`, previous-installation lookup); `[Files]` untouched,
  so the licence texts of 441 are still installed. The 072 rule (a page that disables *Next* needs a
  `WizardSilent` guard) is kept as a comment.
- `setup/license.txt` deleted (byte-identical to `LICENSE`, used only by the removed page).
- `README.md` *Installing* -> *Unattended installation*: the per-user, per-machine and update
  command lines; keep `/SUPPRESSMSGBOXES` (why); opposite switch = second copy; exit codes; the
  elevated per-user caveat. Contract: `contracts/installer-command-line.md`.
- `tools/winget/README.md`: the disclaimer page is history; `/SUPPRESSMSGBOXES` note.

**CHANGELOG entry** (the tree has no `## [Unreleased]` section - 0.4.0 is tagged; for the
maintainer to put into the next version's section):

```markdown
- **The installer asks you to accept nothing, and an unattended installation is one command** (feature 447).
  - **Before:** the installer showed the GPL licence with *I accept the agreement*, then a page saying that the program is developed with AI assistance whose *Next* button stayed disabled until you ticked *I understand and accept this disclaimer*, and a *Ready to Install* page before it started. How to install without any question was documented nowhere for users.
  - **Now:** the wizard goes from the folder and the desktop-icon choice straight to the installation - the last page's button reads *Install* in every language. The licence texts are still copied into the installation folder (`LICENSE.txt` and the `doc` folder), and the AI-assisted development is described in the README. `README.md` (*Unattended installation*) gives the command lines: `/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /CURRENTUSER` installs for the current user without administrator rights, the same with `/ALLUSERS` from an elevated prompt installs for all users, and without either switch it updates an existing installation in its own place.
  - **Limitation:** without `/CURRENTUSER` a new installation is still for all users and asks for administrator rights, as before; `/SUPPRESSMSGBOXES` is needed, otherwise the installer asks *for me only or for all users* even in a silent run on a computer without Tandem Commander.
  - **For maintainers:** `setup/license.txt` is gone (the installer installs the repository's `LICENSE`); the winget manifests and the in-app update are unchanged.
```

## Measurements (before / after, commands)

Probe `probe/installer_probe.ps1` on the hidden desktop (`tools/run_on_hidden_desktop.ps1`), a
probe installer generated from the real script with only identity and payload replaced, per user,
never elevated:

- before (`probe/result_before.txt`, 0 FAIL): fresh English License [Next disabled] -> Disclaimer
  [Next disabled] -> Select Dir -> Select Tasks [Next] -> Ready [Install] -> Finished; update Czech
  License -> Disclaimer -> Select Tasks -> Ready -> Finished.
- after (`probe/result.txt`, 0 FAIL): fresh English Select Dir [Next] -> Select Tasks [Install] ->
  Finished [Finish]; update Czech Select Tasks [Instalovat] -> Finished [Dokoncit]; S0 negative
  control: `/VERYSILENT` without `/SUPPRESSMSGBOXES` stops at *Select Setup Install Mode*; S1 / S2
  per-user install and update without a switch: exit 0, no window, no elevation; R: the real
  installer per user over this machine's per-machine 0.4.0 - exit 0, separate per-user copy (the
  switch wins), HKLM untouched, licence texts installed and `LICENSE.txt` = `LICENSE`, uninstalled.

## Checks

- `python tools/check_licence_files.py`: OK, 9 licence files.
- Real script compiled with Inno Setup 7 (`ISCC /O%TEMP%...`, never into `setup/output`): exit 0.
- `tools/winget/publish.ps1 -Version 0.4.0 -LocalFile <compiled> -SkipSignatureCheck` in a scratch
  copy: `Manifest validation succeeded`.
- `bin/backlog.sh check`: TOTAL: 0. No C++ change (no build, `saltests` or encoding-guard impact).
- `PRIVACY.md`: checked, unchanged (what the installer copies, writes and removes is the same).

## Reviews

- Review 1 (refute-first, independent agent): no blocker, 8 findings of severity 1-4, all fixed
  (`fix-log.md` *Review 1*): the Install caption is set on the tasks page only (the help's example
  would have turned a restart page's Finish into Next); README / contract: an all-users update needs
  an elevated prompt, both installations present, the `/SUPPRESSMSGBOXES` reason, the exit-code
  sentence, `/DIR` on an update (measured: it installs into the new folder and leaves the old one -
  feature 080's history note said the opposite and now points here); research R5 exit code; the
  probe's uninstall rows and its section-by-section read-back. Probe re-run: 0 FAIL.
- Review 2 (refute-first, independent agent, whole branch): no blocker; the Install caption holds in
  every page sequence (tasks page is never skipped - `desktopicon` has no filter; Back / Next and
  the later pages are captioned by Inno). 5 documentation findings of severity 1-3, all fixed: an
  update from an over-the-shoulder elevated prompt does not find the user's per-user installation
  and installs a second copy per machine (README, contract); a per-user installation made elevated
  marks its uninstaller as needing administrator rights (README, contract - spec edge case); the
  README's `/SUPPRESSMSGBOXES` reason also names "both installed"; stale sentences of this report and
  research R3; `/SP-` left out of the spec's documented forms (no effect).

## Owed to a person (the lines added to the release checklist)

Two lines of *Manual checks owed before the next release* (feature 447): the elevated unattended
install / update / UAC prompt (the winget pre-submission check), and an interactive install in a
third language on the real desktop.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The release-checklist line was first written through a Bash here-document, which turned `\t` of
  `%TEMP%\tc_silent.log` into a tab (the 123 trap); corrected in the same change.

## New Inbox items (slug - title)

None.
