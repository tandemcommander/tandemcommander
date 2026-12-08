# Research - 457 Git Client sign-in errors, credentials and a password prompt

Measured on this machine at `887d93eb` (Git 2.51.1.windows.1, OpenSSH_10.2p1 of Git for Windows)
with `probe/gitsrv.py` (a smart-HTTP server in front of `git http-backend`, Basic authentication)
and recorder scripts in the session scratchpad (`m457/measure.sh`, `measure2.sh`).

## R1 - How Git calls an askpass program

- **Decision**: the Git Client sets `GIT_ASKPASS` and `SSH_ASKPASS` to the absolute path of its own
  `tcgitaskpass.exe` (in the plug-in's folder) for every command it starts, unless the user has an
  askpass of their own (R4).
- **Measured**: Git runs the program **without a shell** with exactly one argument, the prompt:
  `Username for 'http://127.0.0.1:18457': ` / `Password for 'http://probeuser@127.0.0.1:18457': `
  (argc 1). It reads the first line of stdout. An exit code other than 0 with no output gives
  `fatal: could not read Username for '<url>': terminal prompts disabled` (case 4).
- A path that does not exist gives `error: cannot spawn <path>: No such file or directory` before
  the `fatal:` line (case 5) - the maintainer's `TandemGitClient-no-ssh-prompts.exe` line.
- **Consequence**: a path with spaces needs no quoting for the askpass. The program learns which run
  it belongs to only through the environment (R3).
- **Alternatives**: `core.askPass` given per command (`-c core.askPass=`). Rejected because it would
  override the user's own `core.askPass` silently. The environment variable is checked first by Git
  anyway (R4).

## R2 - How Git calls an absolute-path credential helper

- **Measured**:
  - `credential.helper='C:/.../helper.sh' extra` (quoted) is **not** taken as a path: Git tried
    `git credential-'C:/...` (case 2).
  - An unquoted absolute path is run through the shell with the operation appended, so a path with a
    space breaks.
  - The `!` form works: `credential.helper=!'C:/Users/.../with space/h.sh' credential` ran the
    program with the arguments `credential get`, `credential store` and `credential erase` (case 2b,
    3b, 6).
- **Measured protocol**:
  - `get` receives `capability[]=state`, `protocol`, `host` (`127.0.0.1:18457`, with the port), and
    `username` when the URL has one. It also receives `wwwauth[]=Basic realm="probe"`.
  - `store` after a success receives `protocol`, `host`, `username` and `password`.
  - `erase` after a refusal receives the same, **including the refused password**, plus `wwwauth[]`.
  - `git credential approve` with key=value lines on stdin sends `store` to every helper in effect
    (case 6).
- **Decision**: the Git Client's helper value is
  `!'<path with forward slashes, a ' written as '\''>' credential`. It is built by a pure rule
  (`SalGitCredHelperValue`) with saltests checks: spaces, a quote, non-ASCII letters.
- **Alternative**: install a `git-credential-<name>.exe` into a folder on `PATH`. Rejected because it
  writes into the system and the portable edition must not.

## R3 - The private local channel

- **Decision**: one named pipe per plug-in instance:
  - **Name**: `\\.\pipe\TandemGitClient-<pid>-<32 hex random>`, with the instance scope suffix in
    the portable edition.
  - **Creation**: `FILE_FLAG_FIRST_PIPE_INSTANCE`, `PIPE_REJECT_REMOTE_CLIENTS`, and a DACL that
    grants access to the current user's SID only (no Everyone, no Administrators, no SYSTEM).
  - **Run binding**: every Git run that may ask gets a fresh 256-bit token (`SalGenRandom`), passed
    in `TC_GITCLIENT_ASKPASS` (the pipe name and the token). The plug-in keeps the token together
    with the run's job object.
- **Admission**: a request is answered only when all of these hold:
  1. the token is registered and the run is still running;
  2. `GetNamedPipeClientProcessId` gives a process that `IsProcessInJob` places in that run's job
     object (Git starts helpers and askpass inside its job: the job has no breakaway flag);
  3. the request kind is allowed for the run (R8).
  Anything else gets an empty refusal, and the askpass exits 1 with no output.
- **Framing**: a 4-byte little-endian length followed by UTF-8 `key=value` lines. A request is at
  most 64 KiB (a larger one closes the connection). The server reads with a 10 s timeout, so a
  client that sends nothing cannot keep a thread.
- **Why the job check**: a token in an environment block can be read by any process of the same
  user. The job membership ties a request to the run's own process tree, so a token copied out
  cannot be used from outside it. Processes of the same user can read the plug-in's memory anyway;
  the boundary is "not another user, not another machine, not a stale process".
- **Alternatives**:
  - An anonymous pipe inherited through `PROC_THREAD_ATTRIBUTE_HANDLE_LIST`. Rejected: Git's
    `run_command` passes only the standard handles to the programs it starts (by reading, not
    measured), and an inherited handle would leak into every grandchild. To verify in the
    implementation: the askpass and the helper (through `sh`) run inside the run's job object (the
    probe logs the admission of each request).
  - A loopback TCP port. Rejected: it is network, and any local user could connect.

## R4 - The user's own askpass keeps priority

- Git's order is `GIT_ASKPASS` (environment), then `core.askPass` (configuration), then
  `SSH_ASKPASS` (environment). Measured value in Git Bash: `SSH_ASKPASS=C:/Program
  Files/Git/mingw64/bin/git-askpass.exe`. A Tandem Commander started from the Start menu has
  neither variable.
- **Decision**:
  - `GIT_ASKPASS` from the user's environment is passed through for foreground runs, as 449/455
    already do; the Git Client's own is then not set.
  - A `core.askPass` in effect (queried with the `core.sshCommand` query that runs before network
    commands, R9) also leaves `GIT_ASKPASS` unset.
  - `SSH_ASKPASS`: the user's own value is kept in the foreground (455), else the Git Client's.
  - Background runs always get the Git Client's own: it answers no prompt, so a background run
    never shows a dialog and never prints `cannot spawn`.
- The deliberately missing `TandemGitClient-no-ssh-prompts.exe` is removed. When `tcgitaskpass.exe`
  is missing from the plug-in's folder (a damaged installation), the plug-in falls back to setting
  no askpass. Git then fails with `terminal prompts disabled` and ssh with its batch-mode error;
  nothing names a missing program.

## R5 - Which helpers are in effect, and from where

- **Measured**: `git config --show-scope --show-origin -z --get-regexp ^credential\.` gives records
  `scope NUL origin NUL key LF value NUL`, for example
  `global|file:C:/Users/<user>/.gitconfig|credential.helper\nwincred|` and
  `command|command line:|credential.https://example.com.helper\nx|`.
- **Decision**: a pure rule (`SalGitCredHelpersFor`) builds the list Git uses for a remote URL from
  these records:
  - It takes `credential.helper` and every `credential.<url>.helper` whose URL matches the remote
    by Git's `urlmatch` rules: the same scheme; the host, with `*.` wildcards per label; the port;
    the path as a prefix at `/` boundaries; a user in the pattern must equal the URL's user.
  - The records are taken in Git's reading order. An empty value resets the list.
  - Each helper is classified as:

    | Value | Kind |
    |---|---|
    | `manager`, `manager-core`, a path ending in `git-credential-manager(.exe)` | Git Credential Manager |
    | `wincred` | Windows Credential Manager |
    | `store [--file f]` | plain-text file `~/.git-credentials` or `f` |
    | `cache` | memory |
    | the Git Client's own value | the Git Client's store |
    | anything else | another program |
- The view runs the query in the repository (`-C <top>`). For an untrusted repository it shows the
  local level as "not used" (449 neutralizes it).

## R6 - "Is a credential stored?" without network and without showing it

- **Decision**: only for local helpers (wincred, store, cache, the Git Client's store). The plug-in
  runs
  `git -c credential.helper= -c credential.helper=<that helper> -c credential.interactive=never credential fill`
  with stdin `protocol/host/username`, where `credential.interactive` is Git Credential Manager's
  switch and harmless for the others. The environment has `GIT_TERMINAL_PROMPT=0` and the Git
  Client's askpass with a token that is not registered, so it answers nothing.
- Exit 0 with a `password=` line means stored. The output is read into a buffer that is wiped at
  once and is never logged (R10).
- Git Credential Manager and other programs are never asked (clarification Q2).
- The Git Client's store is answered from memory directly.

## R7 - Entering, replacing, removing

- **Enter / Replace**: `git credential approve` in the repository with stdin
  `protocol, host, [path], username, password`. Git stores it in every helper in effect, as it does
  after a successful sign-in. A refused or expired credential is replaced by the same call (helpers
  overwrite by protocol/host/user).
- **Remove**: `git credential reject` with `protocol, host, username` (no password: every helper
  erases its entry for that user).
- **No helper**: Enter offers "remember in the Git Client's store" only (there is no other storage).
  Without that, the dialog explains that Git will ask next time.
- **Use Git Credential Manager** (clarification Q4):
  - The detection check is `git credential-manager --version` (local, no network).
  - The write is `git config --global --replace-all credential.helper manager` or
    `git config --file <git-dir>/config --replace-all credential.helper manager`. Git's own lock file
    keeps the write atomic.

## R8 - The store helper and pending "remember" entries

- `tcgitaskpass.exe credential <op>` reads the request from stdin (at most 64 KiB) and forwards it
  over the pipe. For `get` it prints the answer. The executable never opens the store file.
- **The plug-in decides**:
  - Store mode: `get` answers entries that are not refused. `store` adds the entry or updates it
    (the user chose the store). `erase` marks it refused (clarification Q2).
  - Git's own setup:
    - `get` answers only the Git Client's own entries.
    - `store` adds an entry only for a pending remember of the same run, protocol, host and user,
      with the same secret.
    - A `store` of an existing entry with the same secret only updates its last use.
    - Any other `store` is ignored.
    - `erase` marks the entry refused when protocol, host and user match and the password equals the
      stored one.
- Background runs (the run's flag, never the request's): `get` only.

## R9 - SSH

- ssh asks through `SSH_ASKPASS` when `SSH_ASKPASS_REQUIRE=force` (455 measured it fails at once
  with a missing program). The prompts have these forms:
  - `Enter passphrase for key '<file>': `
  - `<user>@<host>'s password: `
  - `The authenticity of host '<host> (<ip>)' can't be established. ... Are you sure you want to continue connecting (yes/no/[fingerprint])? `
- **Decision**:
  - Foreground: ssh runs without `BatchMode=yes` when the Git Client's askpass is reachable, and the
    dialog asks. A host-key question shows the fingerprint lines with Yes / No; `yes` makes ssh add
    the key to `known_hosts`, which is ssh's own behaviour.
  - Background: `BatchMode=yes` as in 455.
- **Not driven**: no SSH server on this machine. The rows are recorded as NOT DRIVEN and owed to a
  person; the prompt parsing has saltests checks.

## R10 - Secrets never in logs

- The command log stores the command line and the start of stdout/stderr (`GcRunRaw`), and
  `git credential fill` prints the password on stdout.
- **Decision**:
  - A run flag `Secret` keeps stdout, stderr and stdin out of the log and out of `OnOutput`, and
    the log line says `(output hidden: credentials)`.
  - `Stdin` and `Out` of such runs are wiped (`SecureZeroMemory`) after use.
  - Dialog fields marked secret are read into a wiped buffer and never stored in `CGcField::Value`.
  - The pipe buffers are wiped.
  - `CryptProtectData` input and `CryptUnprotectData` output are wiped, and the latter is released
    with `LocalFree` after `SecureZeroMemory`.

## R11 - The store file

- **Path**: `GetUserDataFolderW(SALUSERDATA_LOCAL)` + `\Git Client\credentials.dat`. In the normal
  edition that is `%LOCALAPPDATA%\Tandem Commander\Git Client\credentials.dat`; in the portable
  edition it is `<program>\settings\Git Client\credentials.dat`.
- **Content**:
  - an ASCII header `TCGITCRED 1\r\n`;
  - one DPAPI blob of `CryptProtectData(CRYPTPROTECT_UI_FORBIDDEN)` with fixed optional entropy
    (`Tandem Commander Git Client credentials 1`) and the description `Tandem Commander Git Client`;
  - inside the blob, UTF-8 lines `key=value` per entry with `%`-escaping of `%`, CR, LF and NUL.
  The format is a pure rule with saltests checks.
- **Write**: a temporary file next to it, flushed, then `SalReplaceWithTempW` (feature 105). A file
  whose header or blob cannot be read is never overwritten. The page reports it and offers
  "Start a new store", which renames the old file to `credentials.dat.unreadable-<yyyymmdd-hhmmss>`
  first.
- **Concurrency**: all reads and writes happen in the plug-in process under one SRW lock.
  - Two copies of the program (the normal edition, two instances) share the file. A write re-reads
    the file under a named mutex `TandemGitClientCredStore<scope suffix>` and merges the change,
    so the last writer never drops the other's entry.
  - Last-use times are written at most once a day per entry, or with the next real change.
- **What DPAPI means**: only the same Windows user on the same computer can decrypt it. A copy on
  another computer or user, or after a password reset by an administrator, is unreadable, and the
  page says so.

  > Annotated by feature 458 (R2-2, R2-9, R2-1): the code differs from this record - the entropy
  > is the UTF-16LE bytes of the text, the description `Tandem Commander Git Client credentials`,
  > the lock the file `<store>.lock` (not an SRW lock and a named mutex), the portable file one per
  > account and computer (`credentials-<SID>-<16 hex>.dat`), and left copies are recovered on FAT
  > too - see the corrected `contracts/credential-store.md` and `specs/458-git-credential-security-audit/contracts/refusal-and-channel.md`
  > C3.

## R12 - The flicker

- **Measured** (fix-log): every control of the failure view repaints about once a second.
  `CGcProgressWnd::Update` ends with `InvalidateRect(Hwnd, NULL, FALSE)`. The window has no
  `WS_CLIPCHILDREN`, so the parent's paint covers the children, which then repaint.
- **Decision**:
  - The progress window gets `WS_CLIPCHILDREN`.
  - `Update` invalidates only the heading icon's rectangle, and only when the icon or the state
    changed.
  - `Layout` invalidates only when a control moved.
  The pixel-marker probe proves it: markers must survive 5 s, and a running operation still
  updates its phase and time.

## R13 - Building and shipping the askpass program

- **Project**: `src/plugins/gitclient/vcxproj/tcgitaskpass.vcxproj`. It is a console-less Windows
  application (`/SUBSYSTEM:WINDOWS`, `wWinMain`, no window), statically linked against the CRT
  (`/MT`) so it needs nothing else. It is built for x64 and Win32 like the plug-in. Its output goes
  to the plug-in's output folder (`plugins\gitclient\tcgitaskpass.exe`, with `$(TcOutSuffix)`
  honoured; `check_outdir_suffix.py`) and its intermediates to `Intermediate\tcgitaskpass\`.
- **Signing**: in Release by the same post-build step as the plug-ins (`sign_with_retry.cmd`) and by
  `sign_release.ps1`, which signs every `*.exe` of the tree.
- **Solution**: it is added to `salamand.sln`. `gen_plugins_filter.ps1` keeps it exactly when
  `gitclient=on` (the path is under `\plugins\gitclient\`).
- **Packaging**: the installer copies `Release_x64\*` recursively, and the portable ZIP is built
  from the same tree, so nothing in `setup/` changes. A check in the build (`build.cmd` step after
  MSBuild, next to the `*.spl` count) fails when `gitclient=on` and
  `plugins\gitclient\tcgitaskpass.exe` is missing.
- **Why a program and not a script**: Git runs the askpass without a shell (R1), and a `.cmd` file
  cannot be given as `GIT_ASKPASS` (measured: `cannot spawn ...cmd.exe /c exit 1`).

## R14 - Error texts

- **Decision**: a pure classifier `SalGitAuthFailure(stderr)` returns one of:
  - none;
  - missing credential (`could not read Username|Password ... terminal prompts disabled`, or
    `... No such device or address`);
  - cancelled (the run's channel recorded a Cancel);
  - refused (`Authentication failed for`, `HTTP Basic: Access denied`,
    `The requested URL returned error: 401|403`, `Invalid username or password`,
    `Support for password authentication was removed`, GCM's `fatal: ... Unauthorized`);
  - SSH host key unknown or changed (`Host key verification failed`,
    `REMOTE HOST IDENTIFICATION HAS CHANGED`);
  - SSH key refused (`Permission denied (publickey`);
  - SSH passphrase not asked (`Load key ... incorrect passphrase`, `read_passphrase: can't open`).
- It also returns the host from `for '<url>'`, without user and password.
- The message has three parts: a sentence per kind with the host; the storage in use
  ("Windows Credential Manager (wincred)", "Git Credential Manager", "a plain-text file",
  "the Git Client's store", "no storage - Git keeps no passwords"); and the next step.
- The failure view gets a **Sign in...** button that opens the Sign-in dialog for that remote with
  Enter / Replace preselected.
- `SalGitIsInternalLine` drops lines that name `tcgitaskpass` or the former
  `TandemGitClient-no-ssh-prompts` from every text the user can read: the note, the output pane,
  Copy, and the command log.

## R15 - Security round 1 (design review by a dedicated agent) and the changes

All findings are fixed in this feature, per the maintainer's instruction of 2026-12-07 (fix-log):

- **F1 (7)**: an untrusted repository could redirect HTTPS (proxy, TLS off, its own CA, a
  resolve override, a URL rewrite) and collect stored credentials.
  - Every `http.*` key, `remote.<name>.proxy` / `.proxyAuthMethod` and
    `url.<x>.insteadOf` / `.pushInsteadOf` of a repository's own configuration becomes a trust
    finding ("changes how Git connects").
  - Its neutralization is `credential.helper=` (no helper of any level answers); the key itself
    stays, so a public fetch still works.
  - An untrusted run never gets the Git Client's helper, and its askpass never shows a dialog: the
    failure says to trust the repository to sign in.
- **F2 (6)**: the askpass checks the server: `GetNamedPipeServerProcessId` equals the process id
  in the pipe name, and the server process's user SID equals its own. The pipe name must have the
  exact syntax `\\.\pipe\TandemGitClient-<digits>-<32 hex>[_P<16 hex>]`.

  > Annotated by feature 458 (R1-2): `GetNamedPipeServerProcessId` identifies the pipe name's
  > creator, not the instance a client reached; the protection against a squatting instance is the
  > pipe's mandatory label (lower integrity levels cannot create one) - see
  > `specs/458-git-credential-security-audit/contracts/refusal-and-channel.md` C2 and the corrected `contracts/askpass-channel.md`.
  - The server keeps a listening instance at all times (the next instance is created before a
    connection is served), with the same explicit protected security descriptor.
  - `store` is two-phase: the first message has no password. The password is sent only when the
    server answers `want=1`.
- **F3 (6)**: a strict credential parser.
  - Lines are split on LF only.
  - A value with CR, NUL or another C0 character refuses the request, as does a second
    `protocol` / `host` / `path` / `username`, an empty host, a protocol other than http / https,
    and a `url=` line.
  - The same check applies to every field the plug-in sends to `git credential approve/reject`.
- **F4 (5)**: the store answers only for the run's hosts.
  - The run's allowed set is computed from the remote URLs Git uses (`git ls-remote --get-url
    <remote>`, which applies `insteadOf`), or from the clone URL.
  - `get` for any other host gets no answer. `store` / `erase` act only inside the set. `erase`
    needs the matching password in both modes.
- **F5 (5)**: when the user chose no ssh command, ssh runs with
  `-o KbdInteractiveAuthentication=no`, so only ssh's own local prompts reach the dialog. The dialog
  takes the host from the run, never from the prompt. Any other prompt is shown as "The server
  <run host> asks:" with the sanitized text.
  - **Limit**: a server that needs keyboard-interactive 2FA works only through the user's own
    `core.sshCommand`.
- **F6 (5)**: the dialog's facts come from the structured request, not from the prompt text.
  - Foreground runs always get the Git Client's helper (it answers only its own entries), so its
    `get` (protocol / host / user) arrives before the askpass. The dialog uses those fields.
  - The host is shown on its own line in ASCII (punycode).
  - C0, C1 and bidi controls are removed and the length is capped.
  - A warning line appears when the host is not one of the repository's remotes' hosts.
  - The `wwwauth[]` realm is never shown.
- **F7 (4)**: the claims match what the design delivers.
  - The store is "protected from other Windows users, other computers and copies of the file;
    not from programs that run under your own account (as with Windows Credential Manager)".
  - The channel admits only processes of the run's own Git job and of the same user. A program of
    the same user that deliberately enters the job is not kept out.
  - The parent-PID fallback is dropped.
- **F8 (4)**: a `Secret` run never builds a message from stdout. `SalGitRedact` also hides the
  values of `password=`, `oauth_refresh_token=` and `credential=` lines.
- **F9 (4)**: plain `http://` (not loopback):
  - the dialog warns;
  - "remember" is refused;
  - the store mode stores nothing for it;
  - the background never answers it.
- **F10 (3)**:
  - The Sign-in dialog's Git commands run with the repository's untrusted context (Untrusted,
    Neutralize, SafeDirectory).
  - A local helper of an untrusted repository is never run by the "is stored" check.
  - `git credential-manager --version` runs without `-C` in the system folder.
- **F11 (3)**: `credentials.dat` and its temporary file get a protected DACL: the current user
  only (SYSTEM and Administrators are not listed). The portable notes in `PRIVACY.md` name the
  folder-permission risk.
- **F12 (3)**: the store keeps only the encrypted blob in memory and decrypts per request.
  - A pending "remember" keeps an HMAC-SHA256 of the secret under a per-run random key.
  - A secret field gets `ES_PASSWORD` at creation and is cleared after reading.
- **F13 (2)**:
  - `TC_GITCLIENT_ASKPASS` goes only into the child's environment block.
  - The askpass calls `SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32)` and is linked with
    `/DEPENDENTLOADFLAG:0x800`.
  - Background runs replace a user's `GIT_ASKPASS` with the Git Client's.
- **F14 (2)**: the "Use Git Credential Manager" confirmation names the real file
  (`--show-origin`). It says so when a replaced `store` helper leaves `~/.git-credentials` on disk,
  and in the portable edition that it writes into the system's Git configuration.
