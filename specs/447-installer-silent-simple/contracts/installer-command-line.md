# Contract: the installer's unattended command line (feature 447)

The installer `tandemcommander-<version>-x64-setup.exe` is an Inno Setup installer. This is the
command line the project documents and supports for an installation without any interaction.

## Supported forms

| Purpose | Command line | Session |
|---|---|---|
| Install or update **for the current user** (no administrator rights) | `tandemcommander-<v>-x64-setup.exe /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /CURRENTUSER` | any |
| Install or update **for all users** | `tandemcommander-<v>-x64-setup.exe /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /ALLUSERS` | elevated ("Run as administrator"); from a normal session Windows asks for consent (UAC) |
| **Update** an existing installation in its own mode | `tandemcommander-<v>-x64-setup.exe /VERYSILENT /SUPPRESSMSGBOXES /NORESTART` | as the installation needs: per user from the user's own session, per machine elevated |

Optional, any form: `/LOG="<file>"` (a log of the run), `/SILENT` instead of `/VERYSILENT` (shows
the progress window), `/DIR="<folder>"` (another installation folder; fresh installs only - on an
update it installs into that folder and leaves the old folder's files behind, measured),
`/TASKS=desktopicon` (also create the desktop icon), `/SP-` (accepted, no effect - the installer
has no start-up prompt).

## Guarantees

- No page, message box or question is shown in these forms; the program is not started afterwards.
- No licence or disclaimer has to be accepted, interactively or silently.
- The installation folder receives `LICENSE.txt`, `doc\third_party.txt` and `doc\license\*.txt`
  (feature 441).
- Exit code `0` = installed; any other code = Setup did not run to completion (Inno Setup *Setup
  Exit Codes*: 1 failed to initialize - also a cancelled install-mode question, 2 cancelled before
  installing - also a refused UAC prompt, 3 error between phases, 4 fatal error, 5 aborted during
  installation - what `/SUPPRESSMSGBOXES` answers to a file in use, 7 / 8 *Preparing to Install*
  refused); a failure while the files are being copied is rolled back. A running Tandem Commander
  is closed through the Restart Manager and restarted, as in 0.4.0; a busy one declines (exit 5).

## Rules the user must know

- **Keep `/SUPPRESSMSGBOXES`.** Without a mode switch and without it, on a machine where the
  program is not installed (or is installed both per user and per machine) the installer asks
  *Select Setup Install Mode* even in a `/VERYSILENT` run (measured, probe S0); with a switch the
  question never comes, but any error box would still wait for an answer.
- **An update needs no mode switch**: the installer finds the existing installation and keeps its
  mode and folder; a per-machine installation is updated from an elevated session (otherwise UAC
  asks). A switch opposite to the existing installation (e.g. `/CURRENTUSER` where the program is
  installed for all users) installs a **second, separate** copy (measured, probe R). With both
  installations present, a run without a switch updates the per-machine one (the suppressed
  question keeps the per-machine default); `/CURRENTUSER` updates the per-user one.
- Without a switch, a fresh unattended install is **per machine** (the default) and therefore needs
  an elevated session.
- A per-user install from an elevated session goes into the profile of the account that is
  elevated; with *over-the-shoulder* UAC (another administrator's credentials) that is not the
  logged-on user - and an update without a switch from such a session looks in that account's HKCU,
  does not find the user's installation and (boxes suppressed, no per-machine entry) installs a
  second copy per machine. A per-user installation made from an elevated session marks its
  uninstaller as requiring administrator rights (Inno help *Non Administrative Install Mode*;
  `Setup.Install.pas` `ufAdminInstalled`).

## Unchanged consumers

- The in-app update (features 420-422) passes `/SP- /SILENT /SUPPRESSMSGBOXES /NORESTART
  /CLOSEAPPLICATIONS /RESTARTAPPLICATIONS` (`/NORESTARTAPPLICATIONS` in its Debug probe seam) and
  the installation's own `/ALLUSERS` / `/CURRENTUSER`.
- winget passes its Inno defaults (`/SP- /VERYSILENT /SUPPRESSMSGBOXES /NORESTART`), runs elevated,
  and declares one `Scope: machine` installer.
