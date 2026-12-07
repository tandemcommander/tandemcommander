# Implementation Plan: Git Client - clear sign-in errors, credential storage and a password prompt

**Branch**: `457-git-sign-in-credentials` | **Date**: 2026-12-07 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/457-git-sign-in-credentials/spec.md`

## Summary

A sign-in failure in the Git Client is worded for the user: it names the host and the storage in
use, offers a way out, and never shows the internal askpass blocker. The failure window no longer
repaints itself every second. The Git Client also:

- shows which credential helpers Git uses for each remote;
- lets the user enter, replace and remove a credential in that storage, or switch to Git
  Credential Manager;
- asks for a password, user name, SSH passphrase or host-key answer in its own dialog when no
  helper can, through a new small program `tcgitaskpass.exe` and a private named pipe;
- offers its own DPAPI-encrypted store with an options page;
- handles the portable edition.

**Maintainer decisions followed** (spec *Maintainer decisions*, all binding):

- one item for the four findings;
- meaningful error messages, with the internal askpass never shown;
- the storage in use is shown;
- enter, replace and update credentials in the manager in use;
- the plug-in asks on the fly when Git has no manager;
- the plug-in's own store, safe and protected;
- a complete settings page;
- the portable edition is handled;
- security agents and several independent reviews (followed as the run's review procedure, in
  addition to its own refute-first review);
- the goal is stability, function and security;
- the store is a DPAPI file in the plug-in's data folder (portable: its own folder);
- `PRIVACY.md` is updated in this change;
- the askpass is a small program of the plug-in, built, signed and packaged with it.

Technical approach (research R1-R14):

- the pure rules go into a new header `src/common/salgitcred.h` with saltests (`git457_tests.inc`);
- the channel, the store and the dialogs go into new plug-in files (`gccred.cpp/.h`,
  `gcsignin.cpp`);
- `GcEnvironment`, `GcRun` and the failure path of `gcops.cpp` are changed;
- the progress window's repaint is fixed;
- the askpass program is a new project `tcgitaskpass.vcxproj` in the solution.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143.
**Primary Dependencies**: Win32 API only:

- `crypt32` (`CryptProtectData`);
- `advapi32` (security descriptors, `ConvertStringSecurityDescriptorToSecurityDescriptorW`);
- named pipes and job objects (`kernel32`);
- the vendored nothing else.

**Storage**: one file `credentials.dat` in `SALUSERDATA_LOCAL\Git Client\`, and one DWORD option
`CredentialMode` in the Git Client's registry key.
**Testing**: `saltests` (the pure rules), and hidden-desktop probes `probe/signin.ps1` with the
fixture server `probe/gitsrv.py`.
**Target Platform**: Windows 11 x64 (Win32 builds compile).
**Project Type**: a desktop application plug-in plus a helper executable.
**Performance Goals**:

- the pipe answers in under 50 ms;
- the dialog appears in under 500 ms after Git asks;
- a failure view repaints nothing while idle.

**Constraints**:

- no network communication added (no probing of Git Credential Manager);
- no secret on a command line, in an environment block, a log or a file in readable form;
- nothing written into the system in the portable edition.

**Scale/Scope**:

- about 2,500 new lines in the plug-in, 400 in the askpass, 600 in the pure header plus about 300
  checks;
- about 90 new strings.

## Constitution Check

| Principle | Check | Result |
|---|---|---|
| I Build reproducibility | the askpass is a normal project of `salamand.sln`, built by `build.cmd`, follows `plugins.cfg` through the solution filter; no manual step | pass |
| II Backward compatibility | nothing changes for a user whose helper works; the store is opt-in; the user's Git configuration changes only after a confirmation; a user's own askpass keeps priority. The new dialog replaces a failure ("terminal prompts disabled") with a question - the maintainer's decision | pass |
| III Incremental modernization | new code in new files; the touched functions change only where the feature needs it | pass |
| IV Windows commitment | Win32 API only (DPAPI, named pipes, job objects) | pass |
| V Plug-in architecture | no change of `spl_*.h` or the plug-in ABI; uses interface 109 (`GetUserDataFolderW`, `GetInstanceScopeSuffix`), which the Git Client already requires | pass |
| VI UI consistency | the dialogs are `CGcForm` forms (the Git Client's house style, themed by the core), the masked field through `EM_SETPASSWORDCHAR` on the standard edit, no owner-draw, no own manifest | pass |

Post-design check (after Phase 1): unchanged - pass.

## Project Structure

### Documentation (this feature)

```text
specs/457-git-sign-in-credentials/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md
├── contracts/askpass-channel.md, credential-store.md, ui.md
├── fix-log.md, probe/ (gitsrv.py, flicker.ps1, signin.ps1, wev.ps1, results)
└── tasks.md (speckit-tasks)
```

### Source code

```text
src/common/salgitcred.h                 pure rules (prompt parse, failure classify, helper list +
                                        urlmatch, kinds, store plaintext format, helper value,
                                        internal-line filter, message framing)
src/saltests/git457_tests.inc           checks of salgitcred.h; included by saltests.cpp
src/plugins/gitclient/gccred.h/.cpp     the pipe server, sessions, admission, the store (DPAPI,
                                        safe replace, mutex, refused / pending rules)
src/plugins/gitclient/gcsignin.cpp      password / SSH dialogs, the Sign-in dialog, the
                                        Passwords page, the GCM switch, enter / remove
src/plugins/gitclient/gcprocess.*       run flags (Secret, SignIn session), environment
                                        (askpass, helper value, background), log hiding
src/plugins/gitclient/gcops.cpp         failure classification and message, Sign in action
src/plugins/gitclient/gcprogress.*      repaint fix, Sign in button, internal-line filter
src/plugins/gitclient/gcform.*          secret fields, page-scoped buttons
src/plugins/gitclient/gcdialogs.cpp     Repository Settings button, Options page
src/plugins/gitclient/gccommands.cpp,   the repository menu item, ids
  gccmds.h, gcconfig.*                  CredentialMode
src/plugins/gitclient/lang/lang.rc2     strings (and lang.rh ids)
src/plugins/gitclient/askpass/tcgitaskpass.cpp   the askpass / helper program
src/plugins/gitclient/vcxproj/tcgitaskpass.vcxproj (+ .filters)
src/vcxproj/salamand.sln                the new project
build.cmd                               fails when gitclient=on and tcgitaskpass.exe is missing
PRIVACY.md                              the store, the channel, the dialog
help/ (Git Client page)                 the Sign-in dialog and the Passwords page, if the manual
                                        has a Git Client page
translations/*/gitclient.slt/.origin    the refresh (stop-rules 2.13)
```

**Structure Decision**: the Git Client plug-in's own folder for everything product-side. The pure
rules go under `src/common/` (rule 2.5). The askpass is a sibling project in the plug-in's
`vcxproj/` folder, so `plugins.cfg` switches it with the plug-in.

## Design notes

1. **Environment** (`GcEnvironment`, R1/R4):
   - The Git Client's askpass is reachable when `tcgitaskpass.exe` exists next to `gitclient.spl`.
     Then every run gets:
     - `SSH_ASKPASS` and `SSH_ASKPASS_REQUIRE=force` (the user's own `SSH_ASKPASS` in the
       foreground);
     - `GIT_ASKPASS`, unless the user's `GIT_ASKPASS` is set in the foreground or `core.askPass`
       is in effect;
     - `TC_GITCLIENT_ASKPASS=<pipe>|<token>`.
     The token is registered only for runs that have a session (network commands of a tab and the
     credential commands of the dialogs). Other runs get an unregistered token, so any question
     gets no answer.
   - Unreachable (a damaged installation): no askpass variable at all, and ssh runs in batch mode
     in both foreground and background. `TandemGitClient-no-ssh-prompts.exe` is gone.
2. **Helper per command** (R2/R8):
   - Store mode: `-c credential.helper= -c credential.helper=<ours>`.
   - Git's own setup with entries or a pending remember: `-c credential.helper=<ours>` appended
     last.
   - These are the last `-c` options, after `Neutralize`.
3. **Session**:
   - `GcRunRaw` creates the job, assigns the process, registers `{token, job duplicate, background,
     owner}`, then resumes the thread, and unregisters at the end.
   - The pipe server thread admits a request (contract), then:
     - a helper op: answered on the server thread from the store;
     - askpass: posted to the owner window (a `WM_APP` message with a request object), whose thread
       shows the dialog. The server thread waits on the request's event, the run's cancel event
       and the server's stop event.
4. **Dialog thread**: the Git window's thread runs the modal `CGcForm`, owned by the progress
   window if it is visible, else by the frame. Requests queue per frame.
5. **Failure** (`gcops.cpp`):
   - `GcIsAuthError` becomes `SalGitAuthFailure`.
   - The helpers are read on failure with the R5 query (one `git config` run, local).
   - The message is built from `contracts/ui.md`, plus Git's lines filtered by
     `SalGitIsInternalLine`.
   - `FinishRun` gets the remote URL, so the failure view shows **Sign in...**.
6. **Logs**:
   - `CGcRun::Secret` keeps stdin, stdout and stderr out of `CGcCommandLog`, `OnOutput` and
     `OnProgress`.
   - `CGcOpRun::Output` and `CGcLogEntry` pass every line through `SalGitIsInternalLine`.
7. **Store**: `CGcCredStore`, a process singleton.
   - Read: lazily on first use, re-read when the file's last-write time changes.
   - Write: through the temporary file and the safe replace, under the SRW lock and the named
     mutex.
   - Read state: one of the results of `data-model.md`.
   - Secrets are kept in wiped buffers (`CGcSecret`: `std::string` with a destructor that wipes).
8. **Flicker** (R12):
   - The progress window gets `WS_CLIPCHILDREN`.
   - The icon's rectangle is invalidated only when the icon or the state changes.
   - `Layout()` invalidates only when a control moved.
   - The output edit's text is set only when the output generation changed (already so).
9. **Build**:
   - `tcgitaskpass.vcxproj` imports `x64.props`/`x86.props`, sets the output folder to the
     plug-in's, the intermediates to `Intermediate\tcgitaskpass\`, `/MT`, and Release signing as
     `plugin_release.props`.
   - `build.cmd` checks that the program exists after MSBuild when `gitclient=on`.

## Risks

- **Git Credential Manager** with an absolute-path value in the system configuration (Git for
  Windows' installer writes `helper = manager`): the classification handles both.
- **The `!` helper runs through `sh`**: `sh` exists in every Git for Windows. A path with `'` is
  escaped (saltests).
- **Job membership**: Git for Windows starts children without breaking away. If a helper or
  askpass is not in the job (measured in the probe), admission falls back to the client process
  being a descendant of the run's Git process (a parent-PID walk with creation times). That is
  weaker, recorded in research, and needs a review decision.
- **Two copies of the program writing the store**: the named mutex plus re-read before write.

## Complexity Tracking

None: the Constitution Check passes.
