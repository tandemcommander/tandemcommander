# Quickstart - validating 457

## Prerequisites

- `build.cmd full` succeeded (Debug x64). The tree has
  `build\tandemcommander\Debug_x64\plugins\gitclient\tcgitaskpass.exe`.
- Python 3 and Git for Windows 2.41 or newer.
- The probes run on the hidden desktop through `tools\run_on_hidden_desktop.ps1`.
  - They back up and restore `HKCU\Software\Tandem Commander`.
  - They clear `SSH_ASKPASS` / `GIT_ASKPASS` and set `GIT_CONFIG_GLOBAL` to a fixture file, so the
    user's Git configuration is never read or written.
  - They set `GIT_CONFIG_NOSYSTEM=1`.
  - The store file of the run lives in the program's data folder. The probe uses a Debug tree; its
    `credentials.dat` is backed up and restored.

## Fixture

`probe/gitsrv.py <port> <root> probeuser <pwfile>` serves a bare repository with Basic
authentication. The password comes from a file, never from a command line.

## Scenarios

| # | Run | Expected |
|---|---|---|
| Q1 | `probe/signin.ps1 -Row flicker` (the failure view, markers) | markers kept 5 s; a running pull still updates its phase and time |
| Q2 | `-Row background` (background fetch, no helper) | no dialog; the note is the *missing, background* text; 0 lines with `tcgitaskpass` / `TandemGitClient-no-ssh-prompts` in note, output, Copy, command log |
| Q3 | `-Row prompt` (pull, no helper; the probe answers the dialog with window messages) | the dialog names the host and user; the pull succeeds; the server log shows one denied and then ok |
| Q4 | `-Row cancel` | the failure says `The sign-in was cancelled.` within 2 s |
| Q5 | `-Row remember` (tick *Remember*) | `credentials.dat` exists, holds no test secret in UTF-8 / UTF-16; the next pull does not ask |
| Q6 | `-Row refused` (the server's password changed) | the store entry is marked refused; the dialog shows the warning line; the new password replaces it |
| Q7 | `-Row helpers` (global `wincred`, local `store --file`, none, `manager`, the store mode) | the Sign-in details name kind, level and file (5 of 5) |
| Q8 | `-Row enter` (helper `store --file <fixture>`) | *Enter password* writes the fixture file; *Remove* empties it |
| Q9 | `-Row foreign` (a test client with a wrong token / outside the job connects to the pipe) | `ok=0`, 0 dialogs |
| Q10 | `-Row unreadable` (a damaged `credentials.dat`) | the page reports it; the file is unchanged; *Start a new store* renames it aside |
| Q11 | path entry (`credential.useHttpPath`) | the Passwords page shows the path and deletes that entry only (`signin.ps1`) |
| Q12 | a newer copy beside the store | the copy an interrupted write left becomes the store; the page shows its entry (`signin.ps1`) |
| Q13 | an unreadable store with a newer copy | the store is kept byte for byte while the page is open; *Start a New Store* changes nothing until OK; at OK the store is set aside and the copy's entries become the store (`signin.ps1`) |
| Q14 | `saltests` | the 457 checks pass (classifier, prompts, helpers, URL match, store format, helper value) |
| Q15 | SSH passphrase / host key | NOT DRIVEN (no SSH server); owed to a person |
| Q16 | a real keyboard in the dialog, the pointer over the failure view | NOT DRIVEN; owed to a person |
