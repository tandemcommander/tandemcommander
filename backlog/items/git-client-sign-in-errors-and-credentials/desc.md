---
title: Git Client: clear sign-in errors, credential storage and a password prompt
type: feature
status: in-progress
severity: 6
area: git-client
source: manual
who: both
created: 2026-12-07
updated: 2026-12-07
verified: 2026-12-07 a914b791
effort: L
feature: 457
related: [git-client-own-themed-dialog-for-passwords-and-ssh, git-client-review-round-4-leftovers-cut-output-temp-copies]
depends-on: []
reason: -
---

# Git Client: clear sign-in errors, credential storage and a password prompt

## Problem

A Git Client user whose HTTPS remote needs a password the credential helper does not hold (or who
has no helper, or a helper that cannot ask, such as `wincred` or `store`) cannot Fetch, Pull or
Push, and the plug-in neither explains why nor offers a way out. Found by the maintainer on
2026-12-07 with a Bitbucket remote, four findings of one origin:

1. **Meaningless error text.** The failure view of the progress window shows Git's raw output,
   with the line `error: cannot spawn C:\WINDOWS\system32\TandemGitClient-no-ssh-prompts.exe: No
   such file or directory` - a program that does not exist on purpose (the plug-in's own SSH
   prompt blocker) - and `fatal: could not read Password for 'https://***@bitbucket.org': terminal
   prompts disabled`. The message `IDS_E_AUTH` says "The server refused the credentials", which is
   wrong: the server refused nothing, Git had no password and no way to ask.
2. **The failure window flickers.** While the progress window shows a failure, the whole window
   (heading, note, buttons, the output edit with all its text) repaints every second, and every
   100 ms while the pointer is over it, although nothing changed.
3. **No view of the credential storage.** Nothing in the plug-in shows which credential helper
   Git uses (`credential.helper`, its scope and file), whether it can ask the user, or where the
   passwords are stored. The only trace is the helper's name inside the failure message.
4. **No way to enter, replace or update a password.** The plug-in never asks (Git runs without a
   console, `GIT_TERMINAL_PROMPT=0`, `SSH_ASKPASS` points to the missing program); with no helper
   or a helper that cannot ask, every network operation that needs a password fails the same way.
   The user has to leave the program, find out Git's configuration and type `git fetch` in a
   terminal.

## Evidence

All at `8543143f`, measured on the Release x64 build 0.5.0 of that commit and on the maintainer's
machine (Git 2.51.1.windows.1).

- **The prompt blocker.** `src/plugins/gitclient/gcprocess.cpp` ~283-291, `GcEnvironment`: for
  every run without the user's own `SSH_ASKPASS` it sets `SSH_ASKPASS_REQUIRE=force` and
  `SSH_ASKPASS=<System32>\TandemGitClient-no-ssh-prompts.exe` (feature 455, review round 4 F-F2:
  ssh must never wait on a hidden console). Git also falls back to `SSH_ASKPASS` for an HTTPS
  password (after `GIT_ASKPASS` and `core.askPass`), hence the "cannot spawn" line.
  `GIT_TERMINAL_PROMPT=0` ~302.
- **Filtered only from the message.** `CGcResult::Message` (`gcprocess.cpp` ~340-355) drops the
  lines naming `TandemGitClient-no-ssh-prompts` (455 V-F3, `specs/455-git-client-audit/fix-log.md`
  *Verification 1*, row V-F3). The progress window's output pane is filled from the raw stream
  (`CGcOpRun::Output`, `src/plugins/gitclient/gcprogress.cpp` ~70) and opens by itself at a
  failure (`CGcProgressWnd::Update` ~1130, `ExpandOutputAtMessage`), so the line is on screen.
- **The wrong message.** `src/plugins/gitclient/gcops.cpp` ~460 `GcIsAuthError` treats
  "terminal prompts disabled" and "could not read password" as an authentication failure; ~821
  then shows `IDS_E_AUTH` ("The server refused the credentials. Git asks for them through its
  credential helper (%s)...", `src/plugins/gitclient/lang/lang.rc2` ~349) with `?` when no helper
  is set.
- **The maintainer's case.** `credential.helper=wincred` (global, `C:/Users/<user>/.gitconfig`),
  no system helper; the remote `https://<first>_<last>@bitbucket.org/...`; Windows Credential
  Manager holds `git:https://<first>-<last>@bitbucket.org` (a hyphen instead of the underscore)
  but nothing for the remote's user, so `wincred` finds nothing and cannot ask. Bitbucket no longer accepts app
  passwords (an API token or OAuth through Git Credential Manager is needed). Git Credential
  Manager is installed with Git for Windows (`C:/Program Files/Git/mingw64/bin/git-credential-manager.exe`)
  but was not configured.
- **Reproduced** on the hidden desktop with an ad-hoc probe (a local HTTP remote that answers
  401 after 3 s, no credential helper): heading "Pull failed.", note
  `could not read Password for 'http://***@127.0.0.1:18451': terminal prompts disabled`, the
  output pane open with the command line and the `fatal:` line. (The probe's environment did not
  produce the "cannot spawn" line; the maintainer's did - the difference is not explained yet.)
- **The flicker, measured.** `CGcProgressWnd::Update` ends with
  `InvalidateRect(Hwnd, NULL, FALSE); // the heading's icon` (`gcprogress.cpp` ~1306) on every
  call. `CGcFrame::TickRuns` (~2070-2224) calls `Update` from the 100 ms / 1 s timer for as long
  as an unacknowledged failure is shown (`need` ~2085; `fast` while `r.Hover` ~2087). The window
  (style measured `0x94CC0044`) has no `WS_CLIPCHILDREN`, so every control repaints with it.
  Pixel markers painted into the controls from outside were repainted after 789 ms (output edit),
  996 ms (note), 1002 ms (heading), 980 ms (Close); a control child of the Git window kept its
  marker for 3.5 s (negative control). The output edit repainted 10 times in 10 s, once a second.
  WinEvents in the same time: 0 (nothing changed - it only repaints). The hover case (100 ms) was
  not driven: the hidden desktop has no pointer.
- **No helper view.** `credential.helper` is read only after a failed operation
  (`gcops.cpp` ~759) and for the trust question of a repository-local helper (`IDS_TR_CREDENTIAL`,
  `lang.rc2` ~463); Repository Settings (`src/plugins/gitclient/gcdialogs.cpp` ~1380-1440) and
  Options show nothing about it.
- **Earlier decision.** The item `git-client-own-themed-dialog-for-passwords-and-ssh` (a themed
  askpass dialog) was rejected on 2026-12-04 ("neni treba"); the maintainer asked for this
  capability on 2026-12-07 (this item's *Decisions*). Feature 449 Q048 decided that the plug-in
  stores no password (`specs/449-git-client-plugin/spec.md`); this item's *Decisions* replace that
  for the plug-in's own, opt-in storage.
- Release checklist lines that touch it: `manual-checks-owed-before-the-next-release` *Steps*
  (Git Client 449 HTTPS sign-in; SSH key with a passphrase; 451 sign-in prompt).

## Expected

1. **Errors a user understands.** No line about `TandemGitClient-no-ssh-prompts` (or any other
   internal mechanism) appears anywhere the user reads: the note, the message, the strip, the
   output pane, Copy, the command log. A failure for want of a password says so ("Git has no
   password for <host> and no credential manager that can ask"), names the credential storage in
   use and offers the way out (enter the password, configure a manager); a refusal by the server
   (HTTP 401/403 after credentials were sent, "Authentication failed") says that the stored
   credentials were refused and offers to replace them. SSH failures (unknown host key, key
   passphrase without an agent) get their own clear texts.
2. **No flicker.** A shown progress window repaints only what changed; a failure view left open
   for a minute repaints nothing while nothing changes, with or without the pointer over it
   (measured by the pixel-marker method above: no repaint in several seconds; the running view
   still updates its phase, bar and time).
3. **Credential storage shown.** The plug-in shows, per repository (and per remote host), which
   credential helper Git uses, from which configuration scope and file, whether it can ask the
   user (Git Credential Manager can, `wincred` / `store` / `cache` cannot), where it keeps the
   secrets (Windows Credential Manager, a file, the plug-in's own store), and whether a credential
   is stored for the remote's host and user - without ever showing a secret.
4. **Enter, replace, update, remove.** From that view and from a failure, the user can enter a
   new password or token, replace or update a stored one, and remove it, in the storage Git uses
   (through `git credential approve` / `reject` / `fill`, so every helper is served the same way),
   and can switch the repository or the user's configuration to Git Credential Manager.
5. **Asked on the fly.** When Git needs a credential and no helper provides one, the plug-in asks
   in its own dialog (user name, password or token; host and user shown; *Remember* choices) and
   Git continues with it; a background fetch never asks.
6. **The plug-in's own credential store**, chosen by the user: credentials kept by the plug-in,
   encrypted for the Windows user (DPAPI or the Windows Credential Manager under the plug-in's own
   target names), offered to Git as a credential helper of the plug-in; a settings page in Options
   lists the stored entries (host, user, last used) and lets the user add, edit, replace and
   delete them, and says plainly where they are stored. The portable edition keeps its entries in
   its own data folder (never the installed program's registry or the user's Windows Credential
   Manager unless the user chooses it), and the user is told what moving the portable folder to
   another computer or user means for them.
7. **Stable and safe.** No secret ever reaches a log, the command log, the output pane, a bug
   report, a history, the clipboard or the command line of a process; secrets in memory are wiped
   after use; the store survives a crash without corruption; `PRIVACY.md` says what is stored,
   where and how it is protected (CLAUDE.md rule, 083). Independent security reviews find no
   open issue of severity 4 or more.

## Decisions

- One item for all four findings (error texts and the missing askpass line, the flicker of the
  progress window, the credential storage view, entering and storing credentials) - the
  maintainer wants them solved together (2026-12-07)
- The error messages shown to the user must be meaningful for an end user; the internal askpass
  program must never show (2026-12-07)
- The Git Client must clearly show how Git stores passwords (wincred, Git Credential Manager,
  others) and which credential manager is used (2026-12-07)
- The Git Client must let the user enter, replace and update missing or invalid credentials and
  save them in the credential manager in use (2026-12-07)
- When Git uses no credential manager, the Git Client asks for the credentials itself in a pop-up
  window, on the fly, and they are used for the operation (2026-12-07)
- Implement a credential storage subsystem of the plug-in itself, which the user can choose to
  store credentials in; it must be safe within what is possible, and protected (2026-12-07)
- The plug-in has a complete settings page where the credentials stored by the plug-in can be
  entered and changed; the user must always see clearly where credentials are stored and how to
  update or change them (2026-12-07)
- The portable edition must be handled (2026-12-07)
- Dedicated security agents analyse the design and the implementation and run several rounds of
  checks; several independent reviews by independent agents, each with its own brief and point of
  view, verify everything in detail (2026-12-07)
- The goal is stability, function and security (2026-12-07)
- The plug-in's own credential store is a file in the plug-in's data folder, encrypted with DPAPI for the current Windows user (CryptProtectData); the portable edition keeps it in its own data folder and writes nothing into the system; entries moved to another computer or user cannot be read and must be entered again, and the user is told so - the maintainer chose it over the Windows Credential Manager and over a master password (2026-12-07)
- The run updates PRIVACY.md in the same change: what the plug-in stores, where, and how it is protected, citing reachable code; the maintainer reviews it before the release (2026-12-07)
- Git reaches the plug-in's password dialog through a small new askpass program of the Git Client plug-in (in the plug-in's folder, e.g. tcgitaskpass.exe), built, signed and packaged with the plug-in's other files (installer and portable ZIP), which only passes the question to the running Git window over a private local channel (2026-12-07)

## Approach

- Measure first: the "cannot spawn" line in the maintainer's environment versus the probe's
  (which variable or helper makes Git reach `SSH_ASKPASS`); `git credential fill` behaviour of
  `wincred`, `manager`, `store`, none.
- Askpass: the plug-in's own small askpass program (or a mode of an existing binary) that Git
  starts through `GIT_ASKPASS` / `SSH_ASKPASS`, which talks to the running Git window over a
  private, per-instance channel (portable: `PortableScopedName()`), so the dialog opens in the Git
  window's thread; a background run answers "no" at once. Mind 451's "Git is waiting in another
  window" and Cancel.
- The plug-in's store as a Git credential helper (`credential.helper` given per command with
  `-c`, never written into the user's configuration without asking), entries encrypted with
  DPAPI (`CryptProtectData`, CurrentUser) in the plug-in's data folder (`GetUserDataFolderW`),
  written with `SalReplaceWithTempW`.
- Flicker: invalidate only the icon's rectangle and only when the icon changes; consider
  `WS_CLIPCHILDREN` and a double-buffered output pane.
- Pure decisions (classifying Git's failure text, helper capabilities, the store's format) in a
  header under `src/common/` with `saltests` checks.

## Notes

- Not verified: Bitbucket's exact user name for an API token over HTTPS (Atlassian documents
  `x-bitbucket-api-token-auth` for some cases).
- The plug-in's own store changes what the program stores: `PRIVACY.md` in the same change.
- Person checks: a real HTTPS host with Git Credential Manager, `wincred`, no helper; the askpass
  dialog with the real keyboard; the hover flicker with a real pointer; the portable edition on a
  USB stick.

## Log

- 2026-12-07 — created (source manual)
- 2026-12-07 — body written: four findings of 2026-12-07, the maintainer's decisions
- 2026-12-07 — moved to Next position 1
- 2026-12-07 — added to Decisions
- 2026-12-07 — verified at a914b791: still present at a914b791: probe on the hidden desktop (401 remote, no helper) - raw output with fatal line in the failure view; output edit repainted 10x in 10 s; no helper view in code
- 2026-12-07 — run started, feature 457
