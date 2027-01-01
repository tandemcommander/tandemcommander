# Tandem Commander

Tandem Commander is a fast, keyboard-friendly two-panel file manager for Windows. It is based on [Open Salamander](https://github.com/OpenSalamander/salamander), the open-source release of the long-lived Altap Salamander file manager. Everything about the original project — its history, features, documentation, and community — lives in the upstream repository; this README covers what makes Tandem Commander different and how to build it.

**Current version**: 0.8.0 (released 2026-12-29) — every release is described in [CHANGELOG.md](CHANGELOG.md).
<!-- README reviewed for release: 0.8.0 -->

**Website**: [tandemcommander.org](https://tandemcommander.org)

**Issues**: [github.com/tandemcommander/tandemcommander/issues](https://github.com/tandemcommander/tandemcommander/issues)

## What's Different from Open Salamander

- **Names in any language, long paths.** File and folder names are handled as Unicode throughout the program and its plugins — in panels, dialogs, archives, the command line, the clipboard and drag-and-drop — and long paths work in panels, file operations, archives and the viewers. Names that Windows itself would confuse, ending with a dot or a space, are handled exactly. A name or path that does not fit is refused rather than cut (a few older dialogs still shorten a long name at a whole letter; [CHANGELOG.md](CHANGELOG.md) lists the remaining limits).
- **Panel tabs.** Each panel can keep several directories open in tabs, each with its own view, sort order, filter, selection and history, restored at the next start. Tabs can be dragged, moved to the other panel and reopened after closing (*Reopen Closed Tab*); browser-like shortcuts are optional, and the tab style is square or rounded.
- **Tree view of a panel.** `Alt+1` shows the panel's folder as an expandable tree, like the project explorer of a development environment; every file command works on the items you see. Settings are on *Options → Configuration → Tree View*.
- **Quick search that filters.** Typing finds the text anywhere in a name, also without its accents (Latin, Greek and Cyrillic letters), and shows only the matching items.
- **Git Client.** `Ctrl+Shift+G` opens a window for your Git repositories: stage, commit, branch, merge, rebase, cherry-pick, stash, pull, push and clone, with a conflict view, Git LFS, an undo for commands that throw work away, and passwords or tokens kept protected by Windows. A repository from an untrusted place opens without running its own programs. It needs [Git for Windows](https://gitforwindows.org/) 2.41 or newer, installed separately.
- **New viewers and plugins.** A **Code Viewer** with syntax highlighting for over 200 languages and formats, a **Markdown Viewer** (with automatic refresh and a Copy button on code blocks), and an **SFTP** plugin for SSH servers with modern algorithms (Ed25519, Curve25519, AES-GCM, ChaCha20-Poly1305, and, where the server has it, the post-quantum key exchange ML-KEM, which protects what was transferred if the connection is recorded today and attacked later; it does not change the login), also those that ask for a one-time code; it takes the key files of OpenSSH and OpenSSL. The internal viewer shows UTF-8 and UTF-16 text. RAR archives open and unpack without installing anything (7-Zip engine 26.06); the external console programs of 7-Zip (`7z.exe`) and WinRAR (`Rar.exe`) are used when installed. Files on phones and other portable devices can be viewed (with next and previous picture), opened (as a read-only copy) and copied to and from; the *Thumbnails* view shows the previews the device has.
- **Updates itself.** About once a day, at start-up, the program asks GitHub for the latest version. By default it downloads the new installer, checks its checksum and the project's signature, and offers *Install Now*; you can also choose to install at once or only to be told (*Options → Configuration → General*). Nothing about you is sent, nothing is downloaded in the background on a metered connection, and one option turns the check off. The portable edition and copies not installed by the installer only tell you about a new version; so does an installation managed by an administrator (see [Managed computers](#managed-computers)).
- **A portable edition.** A ZIP to unpack anywhere — settings stay in its own folder, nothing in the registry (see [Portable edition](#portable-edition)).
- **Modern look.** One icon set in the Fluent style for toolbars, menus, the drive bar and plugins, with dark variants (*Options → Configuration → Appearance → Icon style*; *Classic* brings back the old icons), and a Dark theme across the program (*Options → Theme*). The program and its plugins use the font Segoe UI and follow the text size of Windows (*Settings → Accessibility → Text size*) up to 150 %. The window stays sharp when you move it to a monitor with another display scaling (windows some plugins open on their own may be blurry there). Linux distributions (WSL) appear in the Change Drive menu, `Shift+F6` renames in place, and *Browse* opens the modern Windows folder picker.
- **Command Shell of your choice.** `Num /` opens Command Prompt, Windows PowerShell, PowerShell 7, Windows Terminal, Git Bash or any program you name.
- **E-mail with your mail app.** *Files → Email* attaches the selected files to a new message in the default mail app of Windows, the new Outlook included.
- **Your Salamander settings come along.** *Options → Import Settings from Salamander* brings hot paths, FTP connections, the user menu and other settings over from Altap Salamander or Open Salamander after a preview; the old settings are only read.
- **Safer with your data.** A long series of fixes closes ways of losing files around archives, disc images, file operations, FTP, SFTP and the Registry Editor — for example, *Delete archive after unpacking* keeps an archive that was not extracted whole, and an item the Recycle Bin cannot take is never destroyed without a question. Files unpacked from a downloaded archive keep the Windows mark of a downloaded file, so Protected View and SmartScreen still apply. A server that stops answering can be cancelled in panels, copies and unpacking by external archivers. Crafted archives, disc images and deleted-file images can no longer write outside the folder you unpack or restore to, and crafted ZIP, bzip2, DMG, ISZ, Nero, RPM and dBase files no longer crash or hang the program; libraries are loaded only from the Windows folder and the program's own known places, not from whatever lies beside the program; an SFTP server cannot swap the host key you approved. Saved FTP and SFTP passwords are encrypted by Windows for your account or, with a Master Password, by AES-256 (the portable edition needs a Master Password for that).
- **Modern distribution.** A signed installer and uninstaller that ask nothing you have to accept, the Windows Package Manager (winget), unattended installation, a portable ZIP, and no separate Visual C++ runtime needed.
- **Translations.** English plus Chinese (Simplified), Czech, Dutch, French, German, Hungarian, Romanian, Russian, Slovak, Spanish and Ukrainian.

## Installing

Download the signed installer `tandemcommander-<version>-x64-setup.exe` from the [Releases page](https://github.com/tandemcommander/tandemcommander/releases/latest) and run it; the same page offers the [portable edition](#portable-edition). Windows 11 or newer, 64-bit (x64). A new installation asks whether to install for all users (into `Program Files`, with administrator rights) or for you only (into `%LOCALAPPDATA%\Programs`, without them). Once installed, the program checks for new versions and, by default, downloads and offers each one (see *Updates itself* above).

The application is also published in the Windows Package Manager catalogue as `PavelStupka.TandemCommander`, so it can be installed and kept up to date with:

```
winget install tandemcommander
winget upgrade tandemcommander
```

winget installs for all users, into `Program Files`, and asks for administrator rights the same way the installer does (`--scope user` is not offered).

Uninstalling keeps your settings and data; [PRIVACY.md](PRIVACY.md) says where they are and how to remove them.

### Unattended installation

The installer asks nothing you have to accept: the licence texts (`LICENSE.txt` and the `doc` folder) are copied into the installation folder. To install or update without any window or question, run it with these parameters:

```
:: for the current user only - into %LOCALAPPDATA%\Programs, no administrator rights;
:: run it from the user's own (not elevated) command prompt
tandemcommander-<version>-x64-setup.exe /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /CURRENTUSER

:: for all users - into Program Files; run it from an elevated ("Run as administrator") command prompt
tandemcommander-<version>-x64-setup.exe /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /ALLUSERS

:: update an existing installation, whichever kind it is - no /CURRENTUSER or /ALLUSERS;
:: an installation for all users (the default one, and winget's) is updated from an elevated command prompt
tandemcommander-<version>-x64-setup.exe /VERYSILENT /SUPPRESSMSGBOXES /NORESTART
```

- Keep `/SUPPRESSMSGBOXES`: a run without `/CURRENTUSER` or `/ALLUSERS` would otherwise ask *for me only or for all users* on a computer where Tandem Commander is not installed (or is installed both for all users and for you), and any error message would wait for an answer.
- An update needs no `/CURRENTUSER` or `/ALLUSERS`: the installer finds the existing installation and keeps its kind and folder. The opposite switch (for example `/CURRENTUSER` where Tandem Commander is installed for all users) installs a second, separate copy. When both kinds are installed, a run without a switch updates the one for all users; `/CURRENTUSER` updates the per-user one. Do not pass `/DIR` to an update: the program is then installed into that folder and the old folder keeps its files.
- Without either switch a new installation is for all users and needs administrator rights: from a normal command prompt Windows asks for them (the same holds for updating an installation for all users).
- A Tandem Commander running from the installation being updated is closed for the update and started again afterwards; one that is busy (a file operation running, work that would be lost) declines, and the installation then stops with exit code `5` and changes nothing. Exit code `0` means installed; an older installer refuses with `1` where a newer version is installed (see below); any other code means the installation did not complete (a failure while the files are being copied is rolled back). Add `/LOG="<file>"` for a log of the run, `/SILENT` instead of `/VERYSILENT` to see the progress window, `/TASKS=desktopicon` for a desktop icon, `/DIR="<folder>"` for another folder of a new installation.
- Run a per-user installation or update from the user's own command prompt. From an elevated prompt it belongs to the account that was elevated - with another administrator's credentials that is not the user who is logged on, and an update without a switch from such a prompt does not find that user's installation and installs a second copy for all users; an installation made from an elevated prompt also asks for administrator rights when it is uninstalled.

### Managed computers

What an administrator can rely on, without setting anything (since 0.7.0):

| Installation | A new version is found |
|---|---|
| For all users, the user is a member of Administrators | downloaded and offered (the user's setting decides) |
| For all users, the user is not an administrator | only announced; the program downloads and offers nothing |
| For the current user only | downloaded and offered (the user's setting decides) |
| Any installation made by the installer, on a Remote Desktop Session Host or Windows Enterprise multi-session | only announced, for administrators too |

- Where a new version is only announced, the window says that the computer's administrator installs it and links the release notes. The user cannot change that; *When a new version is found* is disabled. Update such computers with the unattended installation above or with winget.
- To switch the announcement off as well, clear *Check for a new version of Tandem Commander at start-up* (*Options → Configuration → General*). It is a setting of each user; there is no Group Policy setting for it yet.
- **No downgrade over a newer version**: the installer compares itself with the installed version of the same kind (for all users / for the current user). If that one is newer, it changes nothing and ends with exit code `1`; a silent run shows no window, and a `/LOG` names both versions. To go back, uninstall first and then install the older version. The settings are kept, but an older version may not know all of them, so export them before (*Options → Export Configuration*). Installers up to 0.6.1 do not check this.
- Which versions get security fixes is in [SECURITY.md](SECURITY.md#supported-versions).

### Portable edition

Every release since 0.4.0 also offers `tandemcommander-<version>-x64-portable.zip`: unpack it anywhere you can write (a USB stick, a folder, a network share) and run `tandemcommander.exe` in the folder it creates. It needs no installation and keeps nothing of its own in the registry: settings, plugin settings, histories and saved passwords are kept in the `settings` folder next to the program, so copying the folder takes the program and its settings to another PC (the Git Client's saved passwords must be entered again there). Copies in different folders, and an installed copy, run side by side without seeing each other. The title bar says `[portable]`; it creates no jump list and never downloads or installs an update: the new-version check tells you about a new release and *Download* opens its page — unpack the new ZIP next to the old folder and copy the `settings` folder into it. `README-portable.txt` in the ZIP has the details; what it stores is in [`PRIVACY.md`](PRIVACY.md) (*Portable edition*).

Upgrading from 0.1.x: at the first start of 0.2.0 or any later version the settings are copied once from `…\Tandem Commander\0.1` to `…\Tandem Commander\Settings`, a key that no longer changes with the version; the old key stays as a backup (see the note on naming below). Going back to 0.1.x afterwards is not supported.

## Why This Project Exists — A Personal Note

Whenever I have worked on Windows, there has always been a Salamander close at hand. First Servant Salamander, later Altap Salamander — in my view one of the finest pieces of software I have ever worked with. But the last released version of Altap Salamander dates back to 2019, and it still carries a few aches inherited from the original versions: incomplete encoding support, missing long directory and file path support, and quite a few others. At the same time, many of my friends and family members use Altap Salamander every day, both at work and at home.

The moment Salamander was released as Open Salamander, I had a clear vision: I would adapt it for myself so I could simply keep using it. That vision quickly ran into hard reality — even though I am a very experienced software engineer, developer, and architect, I was missing the one factor a project of this scale demands above all else: time.

That has changed, essentially within the last few months, with the overall shift in how software can now be — not programmed, but *created* — with agentic systems. To be clear, I am emphatically not talking about "vibe coding"; I consider that a bit of a buzzword and I do not like it. The term I would choose is **Full Agentic Spec-Driven Development**: clearly defined procedures not just for producing code, but for producing the entire project — documentation and artifacts included. This project is deliberately built with the spec-driven approach on top of GitHub SpecKit, using the best agentic models available at the time, with reviews also carried out independently by models of other vendors.

Tandem Commander is, of course, not perfect. But thanks to this approach I ended up with a genuinely usable tool — one that I hope can serve others as well.

## A New Era of Development

Tandem Commander explores what happens when a mature, quarter-century-old C++ codebase meets the new era of agentic programming. Development follows Spec-Driven Development principles built on [GitHub SpecKit](https://github.com/github/spec-kit): every feature starts by reproducing the problem on a real build, and is then written down as a specification that is clarified, planned, decomposed into tasks and cross-checked before any code is touched. The implementation itself is carried out by agentic coding tools using the best models available at the time. Planned work is kept in an ordered backlog, every feature is reviewed before it lands by an independent agent that tries to refute it, and the whole code is also analysed for security by other vendors' tools (their reports are kept in [`analysis/`](analysis/)).

> **A note on naming**: since version 0.1.0 the application itself carries the Tandem Commander identity — the binary is `tandemcommander.exe`, the window titles, About dialog, and icons use the new name and visual style, and configuration lives under its own registry root (`HKCU\Software\Tandem Commander\Settings` since 0.2.0; versions 0.1.x used `…\Tandem Commander\0.1`, which 0.2.0 and later copy once and leave untouched as a backup; the portable edition keeps it in its `settings` folder instead), fully separate from any Open Salamander installation. If you used Altap Salamander or Open Salamander before, the first start offers to import your settings when it finds them, and *Options → Import Settings from Salamander* does it at any time — the old program's settings are only read, never changed, and nothing in Tandem Commander changes until you confirm the preview. Source files, internal identifiers, and the solution name (`salamand.sln`) intentionally keep their upstream names. **The user manual is not shipped yet**, so the program has no Help buttons and `F1` opens nothing; the HTML help sources in `help/` still speak of Open Salamander, apart from the pages describing new features.

## About the Name: Tandem Commander

The original name *Servant* Salamander carried a philosophy I fully identify with: the program is there to **serve** the user, never the other way around. Still, a new name was needed — I did not want to trade on the original one, and I also wanted the project to sit more recognizably among the other two-panel file managers, the "commanders".

I read *Commander* accordingly: it is a tool through which the **user commands the files** — not a program that commands the user. And *Tandem* simply felt fitting and unique — two panels working side by side, in tandem.

## Thank You, Open Salamander Authors

None of this would exist without the people who built Servant Salamander, Altap Salamander, and finally Open Salamander. Over a quarter of a century they created and refined a program that countless people — me, my friends, my family — have trusted with their daily work, and it shows in every detail: the speed, the keyboard-first design, the plugin architecture, the sheer care in the code this repository inherited. Their decision to release it under an open-source license was an act of real generosity that gave this remarkable software a second life. Tandem Commander stands entirely on their shoulders, and I hope it honors what they built. To all the original authors and contributors, listed in [AUTHORS](AUTHORS): thank you.

## Building

### Prerequisites

- Windows 11 or newer
- [Visual Studio 2022](https://visualstudio.microsoft.com/downloads/) (17.x) Community, Professional or Enterprise with the **Desktop development with C++** workload (MSVC v143); the build finds it through `vswhere`
- Windows 10/11 SDK (the projects use the latest SDK installed with the workload)
- [Python 3](https://www.python.org/downloads/) on `PATH` — required: every build runs the source guards in `tools/` (`check_encoding.py --strict`, `check_cp_calls.py`, `check_cp_texts.py`, `check_plugin_services.py`, `check_plain_paths.py`, `check_path_buffers.py`, `check_help_ways.py`, `check_probe_captures.py`, `check_update_pin.py`, `check_outdir_suffix.py`, `check_portable_regsites.py`, `check_licence_files.py`, `check_third_party_notices.py`, `check_vendored_versions.py`, `check_webview_settings.py`, `check_workflow_pins.py`, `check_dll_loads.py`, `check_dark_titles.py`, `check_ui_fonts.py`, `sbom/sbom.py check`), a Release build also `check_runtime_deps.py` and `check_binary_hardening.py`, and the portable ZIP and `dist` use `tools/portable/*.py`; any failure stops the build. Machine translation (`tools/translate/`) and release preparation (`tools/release/`) are developer-side only.
- Optional: the `OPENSAL_BUILD_DIR` environment variable to choose the build output directory — the value must end with a backslash (e.g. `D:\Build\TandemCommander\`). When unset, the build defaults to `.\build\` under the repository root. The installer and `build.cmd dist` work only with the default.
- [Git](https://git-scm.com/downloads) — optional for building; `build.cmd dist` refuses without it, and without it the portable ZIP is written into the build folder instead of `setup\output\` (both read the release tags)
- Optional: [PowerShell 7.4+](https://learn.microsoft.com/en-us/powershell/scripting/install/installing-powershell-on-windows) and `clang-format` to run the `normalize.ps1` source formatter

### Build commands

Run `build.cmd` from the repository root:

```batch
build.cmd                :: incremental Debug x64 build
build.cmd rebuild        :: full clean + rebuild (Debug)
build.cmd release        :: Release x64 build
build.cmd full           :: complete build: also the translated language modules,
                         ::   runtime data (conversion tables, toolbars, icon set,
                         ::   samples) and plugins\plugins.ver for plugin registration
build.cmd full release   :: complete Release x64 build (LTO, VC++ runtime copied in)
build.cmd portable       :: the portable edition (Debug) into <Config>_x64_portable
build.cmd full release portable :: Release portable edition + its ZIP
build.cmd dist           :: the whole signed release (see below)
```

Arguments can be combined in any order, with these exceptions, each refused before any work: `dist` takes no other argument, `sign` and `setup` need `release`, `portable` cannot be combined with `setup`, and a Release `portable` build needs `full`. Unknown words are ignored, so a misspelt argument silently builds the default; `help` works only as the first argument. All third-party code is vendored in the repository — shared libraries under `src/common/dep/`, plugin-specific ones in their plugin (for example the 7-Zip engine in `src/plugins/7zip/7za/`); the build restores no NuGet packages.

What is built and shipped is decided by two committed policy files, both validated on every run:

- [`plugins.cfg`](plugins.cfg) in the repository root — one `name=on|off` line per plugin (currently 21 of 32 on).
- [`translations/languages.cfg`](translations/languages.cfg) — an `enabled = on|off` field per language (currently 11 of 11 on; English is built in).

Unit tests of the shared rules live in the `saltests` project, which a Debug build compiles to `<build dir>\tandemcommander\Debug_x64\saltests\saltests.exe`; run it after a change in `src/common/`. Feature-level GUI checks are kept as probes in a feature's `specs/NNN-*/probe/` directory, where it has one.

## Release, Code Signing & Installer

Release builds are code-signed and packaged **strictly on demand** — a plain
`build.cmd full release` never signs anything, never contacts a timestamp
server, and needs no certificate or network. Signing and packaging are extra
arguments:

```batch
build.cmd dist                       :: the complete signed release in one
                                     ::   command: a clean signed build, the
                                     ::   signed installer and the portable ZIP
                                     ::   of signed binaries
build.cmd full release sign          :: complete Release build, then sign every
                                     ::   shipped binary (exe, dll, spl, slg)
build.cmd full release sign setup    :: signed Release build + signed Inno Setup
                                     ::   installer (the normal edition only)
build.cmd full release sign portable :: signed portable edition + its ZIP
setup\build_setup.cmd                :: unsigned installer from an existing
                                     ::   Release tree (development test)
setup\build_setup.cmd sign           :: sign the Release tree if needed, then
                                     ::   build a signed installer + uninstaller
```

`build.cmd dist` refuses before any work when the version is already tagged,
the certificate is not available or `OPENSAL_BUILD_DIR` is not the default; it
sets an earlier build of the same version aside, ends with `DIST OK` and lists
the files in `setup\output\` with size and SHA-256: the installer, the ZIP and
the SBOM (`tandemcommander-<x.y.z>-sbom.cdx.json`, CycloneDX: the third-party
parts with their versions, made from
[`tools/sbom/components.json`](tools/sbom/README.md)).
`python tools/release/release.py artifacts <x.y.z>` then checks that all
files are there, that the SBOM belongs to the version, that the ZIP holds the portable program, and that the
installer and every executable file in the ZIP are validly signed, and
`release.py body <x.y.z>` writes the text of the GitHub release: the release
notes with the SHA-256 of the files.

### Release procedure

Versions follow Semantic Versioning: a release with new features raises
MINOR (`0.5.0`, `0.6.0`), a fixes-only release raises PATCH (`0.6.1`), and
every release raises the internal build number shared by the application and
all plugins. The procedure and the one list of records a release changes are
in [`backlog/RELEASE.md`](backlog/RELEASE.md). On the release day the tree is
prepared in one commit by the `/tandem-release <x.y.z>` agent skill, built on
[`tools/release/release.py`](tools/release/release.py): version and build
number, installer version, the dated `CHANGELOG.md` section, the privacy
statement's validity lines, this README (its version line and a review of the
whole text against the release), the project notes and the GitHub release
notes in [`release_notes/`](release_notes/); `release.py check` verifies them.
Building the signed release (`build.cmd dist`), tagging and publishing the
GitHub release with the installer, the portable ZIP and the SBOM attached are
the maintainer's steps; publishing the release starts the winget submission.

### Additional prerequisites for releases

- The maintainer's code-signing certificate installed in the Windows
  certificate store (current user, `My`), its token connected; its SHA-1
  thumbprint and the timestamp authority are committed in
  [`tools/codesign/codesign.cfg`](tools/codesign/codesign.cfg) — the private
  key never enters the repository
- `signtool.exe` from the Windows SDK
- [Inno Setup 7](https://jrsoftware.org/isinfo.php) for the installer
  (`ISCC.exe` is located automatically; it does not need to be on `PATH`)

### How signing works

The signing core is `tools\codesign\sign_release.ps1` (Windows PowerShell
5.1). It sweeps the Release output tree, signs every PE artifact
(`*.exe`, `*.dll`, `*.spl`, `*.slg`) with the configured certificate —
SHA-256 digests, RFC 3161 timestamp — and ends with a verification pass. The
Microsoft-signed Visual C++ runtime DLLs keep their own signature and are
never re-signed. The sweep is **idempotent**: files already signed by the
configured certificate are skipped, so re-running after a network hiccup only
finishes what is missing, and a re-run over a fully signed tree completes in
seconds. Files signed by an *older* certificate are re-signed automatically.

```batch
:: sign an existing build without rebuilding:
powershell -NoProfile -ExecutionPolicy Bypass -File tools\codesign\sign_release.ps1 ^
    -Root "build\tandemcommander\Release_x64"

:: audit signing state without modifying anything:
powershell -NoProfile -ExecutionPolicy Bypass -File tools\codesign\sign_release.ps1 ^
    -Root "build\tandemcommander\Release_x64" -VerifyOnly
```

The signed installer is produced by `setup\build_setup.cmd sign`, which first
runs the same sweep over the Release tree and then compiles
`setup\tandemcommander.iss` with `/DSIGN=1`, so Inno Setup signs both the
installer and the uninstaller it deploys. The installer packs the default
`build\tandemcommander\Release_x64` tree; the result lands in
`setup\output\`.

Release output trees contain only distribution files: linker byproducts
(`.pdb`, `.lib`, `.exp`) are redirected outside the tree at build time (PDBs
are preserved under the `obj\` intermediate root for crash-dump
symbolication), and the installer excludes those file types independently as
a safety net.

### Certificate rotation

The installed program checks the signature of a downloaded update against the
certificates it knows, so a new certificate must be known to installed copies
before it signs a release:

1. Install the new certificate into the Windows certificate store.
2. Add its thumbprint to `SalUpdSignerThumbprints` in
   `src/common/salupdinstall.h` (`tools/check_update_pin.py` checks the pin on
   every build) and ship a release still signed with the old certificate.
3. Then update `thumbprint` in `tools\codesign\codesign.cfg` — every artifact
   still carrying the old certificate is re-signed at the next signing run;
   timestamps keep previously released binaries valid after the old
   certificate expires.

The dates of the next renewal and the steps after a stolen key are in
[`backlog/RELEASE.md`](backlog/RELEASE.md), *Standing dates*.

### Publishing to winget

Released versions are also published to the **Windows Package Manager**
catalogue as `PavelStupka.TandemCommander`, so users can install and update
with `winget install tandemcommander` / `winget upgrade tandemcommander`.

The catalogue stores a manifest that points at the installer already published
on GitHub Releases, so publishing a version means opening a pull request
against [microsoft/winget-pkgs](https://github.com/microsoft/winget-pkgs) —
which is one command once the release asset is uploaded:

```batch
powershell -NoProfile -ExecutionPolicy Bypass -File tools\winget\publish.ps1 ^
    -Version <x.y.z> -Submit
```

Without `-Submit` the manifests are only generated into
`tools\winget\manifests\<version>\` and validated (with `winget validate`, when
winget is installed), which is the safe way to review them first. The script
downloads the published installer, **verifies its Authenticode signature**
against `tools\codesign\codesign.cfg`, and takes the release date from the
version's `CHANGELOG.md` heading and the release notes from its lead
paragraph. The `Publish to winget` GitHub workflow runs the same script
automatically when a release (not a pre-release) is published, and can be run
by hand.

Catalogue metadata (description, tags, URLs) lives in
`tools\winget\templates\` — see
[`tools/winget/README.md`](tools/winget/README.md) for the one-time token
setup, local install testing, and troubleshooting.

## Development Process

Planned work — bugs, features and improvements, technical debt, review findings, imported GitHub issues, findings of security analyses, decisions waiting for the maintainer and steps that need a person — is kept in an ordered backlog: [`backlog/BACKLOG.md`](backlog/BACKLOG.md) (sections *In progress*, *Next*, *Decisions for the maintainer*, *Person steps*, *Inbox*, *Parked*, *Rejected*), with one folder per item in `backlog/items/` and a run journal in `backlog/RUNS.md`. On their own, agents only add new findings to its *Inbox*; the maintainer triages and orders them. The backlog is managed with the `/tandem-backlog` agent skill and the [`bin/backlog.sh`](bin/backlog.sh) tool, and can be steered from a browser with the local backlog app ([`bin/start-backlog-app.sh`](bin/start-backlog-app.sh), `tools/backlog-app/`); `/tandem-backlog-implement` takes the first eligible item (or a named one) and carries it through autonomously, and [`bin/backlog-loop.sh`](bin/backlog-loop.sh) runs item after item. A release is prepared with `/tandem-release <x.y.z>` (see above).

Each item is developed one at a time: **measure → specify → clarify → plan → tasks → analyze → implement → verify → independent review → close**, the middle part being the SpecKit workflow. Each feature has its own folder in the [`specs/`](specs/) directory — specification, plan, tasks, checklists, research notes, a running fix log and, where relevant, contracts, GUI probes and a closing report — committed alongside the code, so the repository records not only what changed but why. The work starts by reproducing the problem on a real build, and every finished fix is reviewed by an independent agent that tries to refute it before it is accepted. [`specs/FEATURE-HISTORY.md`](specs/FEATURE-HISTORY.md) condenses the features into short entries with their traps and evidence, indexed by area.

Project-wide principles (build reproducibility, backward compatibility, incremental modernization, Windows platform commitment, plugin architecture preservation, UI consistency) are codified in the project constitution at [`.specify/memory/constitution.md`](.specify/memory/constitution.md); the working rules agents follow are in [`CLAUDE.md`](CLAUDE.md).

## Repository Structure

| Directory | Purpose |
|-----------|---------|
| `src/` | C++ source code: the core application; shared code and vendored dependencies (`src/common/`, `src/common/dep/`); 32 plugins in `src/plugins/` (21 built and shipped, see `plugins.cfg`) with the plugin SDK in `src/plugins/shared/`; the English language module (`src/lang/`); resources (`src/res/`); unit tests (`src/saltests/`); helper programs inherited from Open Salamander that are not shipped (the Explorer shell extension `src/shellext/`, `salopen`, `sfx7zip`, `tserver`, `translator`, the old `setup`) |
| `src/vcxproj/` | Visual Studio solution (`salamand.sln`), the core's project files, property sheets and build scripts; each plugin's projects are in `src/plugins/<name>/vcxproj/` |
| `setup/` | Inno Setup installer script (`tandemcommander.iss`) and its build command |
| `specs/` | Spec-Driven Development records: one directory per feature, plus `FEATURE-HISTORY.md` |
| `backlog/` | The ordered backlog (`BACKLOG.md`, one folder per item in `items/`), the run journal (`RUNS.md`) and the release procedure (`RELEASE.md`) |
| `bin/` | The backlog tool, the autonomous backlog loop and the backlog app starter |
| `analysis/` | Security analyses of the code by outside AI tools, stored as written; their findings become backlog items |
| `architecture/` | Architecture documentation: project overview, solution structure, build pipeline, dependencies, plugin API and catalog, WebView2 integration, code standards, project reference, enterprise readiness |
| `convert/` | Character-set conversion tables |
| `doc/` | Licenses, third-party notices and the plugin migration guide |
| `help/` | User manual sources (HTML Help project) — not yet built, shipped or rebranded |
| `release_notes/` | GitHub release notes, one file per version from 0.1.1 |
| `tests/` | A standalone test harness of the Markdown Viewer's HTML generator |
| `tools/` | Build checks, signing, branding and icon sets, translation, the portable ZIP, release, winget, the list of third-party parts (`tools/sbom/`), the GUI-probe runner, the backlog tool and loop (`tools/backlog/`) and the backlog app (`tools/backlog-app/`) |
| `translations/` | UI translations, the shipped-language policy and translation pins |
| `.claude/skills/` | Agent skills: SpecKit, `/tandem-backlog`, `/tandem-backlog-implement`, `/tandem-release` |
| `.specify/` | SpecKit configuration, templates and the project constitution |
| `.github/workflows/` | The build of every push to `main` and every pull request (`build.cmd` Debug with the unit tests, and the complete Release), the comment-translation checks of pull requests inherited from upstream, and the winget publishing workflow |

Root files: `build.cmd` (the build), `plugins.cfg` (which plugins ship), [`CHANGELOG.md`](CHANGELOG.md), [`PRIVACY.md`](PRIVACY.md), [`SECURITY.md`](SECURITY.md) (supported versions, reporting a vulnerability), `CLAUDE.md` (agent instructions), [`AUTHORS`](AUTHORS), `LICENSE`. See the [`architecture/`](architecture/) documents for a much deeper analysis.

## Security

Please report a vulnerability privately, not in a public issue. [SECURITY.md](SECURITY.md) says how, which versions get security fixes and where advisories are published.

## Privacy

Tandem Commander has no accounts, telemetry, analytics or advertising and sends nothing to the project. Apart from the daily check for a new version at start-up (and, by default, downloading that version's installer from GitHub, except on [managed computers](#managed-computers) — one option turns both off) and, only if you turn it on, the Git Client's background fetch from your repositories' remotes, it uses the network only when you ask it to. What it stores, what it sends and how to remove it is described in [PRIVACY.md](PRIVACY.md).

## License

Tandem Commander is open-source software. The installer and the portable edition are licensed under the [GNU GPL version 3](doc/license/license_gpl3.txt) or (at your option) any later version. The project's own source files, like those of Open Salamander they derive from, stay under the [GNU GPL version 2](LICENSE) or (at your option) any later version. Individual files and libraries carry other licenses, listed in [doc/third_party.txt](doc/third_party.txt). Contributors are listed in [AUTHORS](AUTHORS).
