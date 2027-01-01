# Project Reference — long form

The detailed paragraphs on product identity, build policies, key facts and
technologies. They were part of `CLAUDE.md` until 2026-10-09 and were moved
here unchanged so that they are not loaded into every session; `CLAUDE.md`
keeps a short form of each and points here.

Read the section you need when you work on: the copyright notices, the
release mechanics, the plugin or language build policy, the shipped Visual
C++ runtime, missing dependencies, the privacy statement's update rule, the
code-signing or translation tool chain, or WebView2 hosting (the binding
contract itself is `11-webview2-integration.md`).

When a fact here changes, change it here and — only if the short form is
affected — in `CLAUDE.md`.

## Product Identity (established in feature 032, renamed in feature 046)

- **Product name**: Tandem Commander, version **0.8.0** (internal build 202,
  release dated 2026-12-29 — it carries features 552–570,
  everything made since 0.7.0 / build 201 / tag `v0.7.0`);
  released versions and what changed in each are recorded in `CHANGELOG.md`
  (mandatory per the constitution: a release bumps
  `VERSINFO_SALAMANDER_*` + `VERSINFO_BUILDNUMBER` in
  `src/plugins/shared/spl_vers.h`, `MyAppVersion` in
  `setup/tandemcommander.iss`, and this line, in the same change as the
  changelog entry; the plugin interface version
  `LAST_VERSION_OF_SALAMANDER` is independent and changes only with the
  plugin API). Version 0.1.0 was the first public release;
  known as Newt Commander before feature 046 — the rename covered every
  user/OS-visible surface, kernel-object/IPC names, URLs, translations and the
  installer (new AppId), with **no** config import from the old registry root
- **Binary**: `tandemcommander.exe` (set via `<TargetName>` in `salamand.vcxproj`)
- **Registry root**: `HKCU\Software\Tandem Commander\Settings` — version-free
  since feature 343; 0.1.0–0.1.10 used `…\0.1`, which a newer version copies
  once at its first start (raw copy, compared, committed by one rename) and
  keeps unchanged as a backup, never written again. Never writes
  Open Salamander/Altap/Newt Commander registry keys; Altap Salamander 2.5–4.0
  and Open Salamander 5.0 keys are read only by the user-started settings
  import (feature 245: *Options → Import Settings from Salamander* and its
  one-time offer at the first start), read-only, into a snapshot
- **Portable edition** (feature 428): `tandemcommander-<ver>-x64-portable.zip`,
  attached to every release from the one after 0.3.0; never touches the
  registry (its settings: `settings\` next to the exe), title suffix
  `[portable]`, badge icon, link-only new-version check offered only for a
  release carrying the ZIP, no shell extension, no jump list
- **Version numbering**: Semantic Versioning `MAJOR.MINOR.PATCH` since feature
  343 — MINOR for a release with features, PATCH for fixes only; the one
  statement of the rule is `backlog/RELEASE.md` *Version numbering*
- **Websites**: https://tandemcommander.org · repo github.com/tandemcommander/tandemcommander
- **Copyright rule**: years up to 2026 → "Open Salamander Authors",
  2026 onward → **Pavel Stupka** (sftp+mdview plugins are solely his).
  The holder name is defined **once**, as `VERSINFO_HOLDER_TANDEM` in
  `src/plugins/shared/spl_vers.h`; every notice concatenates it
  (`"… , © 2026 " VERSINFO_HOLDER_TANDEM`) and never spells it out — that
  covers all 30 `versinfo.rh2` files, the standalone `.rc` files
  (shellext, zip sfx trio, fcremote, salpvenv) and the two
  hardcoded strings in `plugins2.cpp` / `zip/add_del.cpp`. The two
  notices shown in the About dialog and on the splash screen live in
  `src/versinfo.rh2` (`VERSINFO_COPYRIGHT_TANDEM` above
  `VERSINFO_COPYRIGHT_OPENSAL`) and are never translated — the About
  controls carry an empty caption in `lang.rc`. Do not look for this
  text in the language files (feature 040).
- **IMPORTANT**: source files, functions, classes, project/solution names
  (`salamand.sln`, `salamand.vcxproj`, `SALAMANDER_*` constants) deliberately
  keep their upstream names — rename only user/OS-visible identity
- **Brand assets**: `tools/brand/` — hand-swappable sources (feature 035):
  `icon-master.png` (+ optional `icon-<N>.png` overrides) → all shipped
  `.ico`; `about.png` → `src/res/logo.png` (About + splash artwork);
  `python tools/brand/gen_icons.py` regenerates everything, see
  `tools/brand/README.md`

## Technology

- **Language**: C++ (C++20, `/std:c++latest`)
- **Compiler**: MSVC v143 (Visual Studio 2022)
- **Platform**: Windows 11+, pure WinAPI
- **Build system**: MSBuild (`.sln` / `.vcxproj` / `.props`)
- **Plugin format**: `.spl` (plugin DLL) + `.slg` (language resource)

## Repository Structure

```
src/                   All source code (~2,224 files)
  common/              Shared libraries and headers
    dep/               Third-party libs (zlib, bzip2, sqlite, fmt, wil...)
  plugins/             32 plugins (archive, viewer, utility, network, Git)
    shared/            Shared plugin build infrastructure
  vcxproj/             VS solution (salamand.sln) and project files
  lang/                English resources for main app
  shellext/            Shell extension (x86 + x64)
  setup/               Installer/uninstaller
architecture/          Architecture documentation (see below)
backlog/               All planned work (feature 242): BACKLOG.md (ordered
                       overview), items/<slug>/desc.md, RUNS.md, RELEASE.md;
                       managed with /tandem-backlog and tools/backlog/backlog.py;
                       steered from a browser with the backlog app (feature 344,
                       tools/backlog-app/, bin/start-backlog-app.sh)
specs/                 One folder per feature being or having been implemented
convert/               Character conversion tables
doc/                   License files, third-party notices
help/                  User manual source (HTML Help)
tools/                 Build utilities (code signing, timing)
translations/          UI translations
```

## Build Quick Start

```batch
set OPENSAL_BUILD_DIR=D:\Build\OpenSal\
build.cmd                       :: Debug x64 incremental build (from repo root)
build.cmd rebuild               :: Full clean + rebuild Debug x64
build.cmd full                  :: Complete build: also copies runtime data
                                ::   (convert tables, toolbars, scripts) and
                                ::   generates plugins\plugins.ver so all
                                ::   enabled plugins auto-register in
                                ::   Plugin Manager
build.cmd full release          :: Complete Release x64 build
build.cmd portable              :: the portable edition (feature 428), Debug,
                                ::   into <Config>_x64_portable
build.cmd full release portable :: Release portable edition + the ZIP
                                ::   setup\output\tandemcommander-<ver>-x64-portable.zip
build.cmd dist                  :: the complete signed release in one command:
                                ::   installer + portable ZIP (see below)
```

**Portable edition (feature 428)**: one source tree, two editions fixed at
build time - MSBuild `TcEdition=portable` defines `TC_PORTABLE` for the core
(`salamand` only; plugins ask the core at run time, interface 109) and puts
every output root and `Intermediate` folder under the suffix `_portable`
(`$(TcOutSuffix)`, `src/Directory.Build.props`; guarded by
`tools/check_outdir_suffix.py`). The portable core keeps its configuration in
a private registry hive (`RegLoadAppKeyW`) of a session folder
`%TEMP%\TandemCommander-portable-<scope>` and persists it as text into
`<program>\settings\tandemcommander.reg` (`src/portstore.*`); configuration
code reaches the configuration only through `SalCfgBaseKey()` (HKCU in the
normal edition), registry sites are classified by
`tools/check_portable_regsites.py` (every direct `HKEY_CURRENT_USER[_LOCAL_SETTINGS]` /
`RegOpenCurrentUser` in code of `src/*.{c,cpp,h}`, `src/common/**` without
`dep/`, reglib (`.cpp`, `.h`) and - since feature 443 - `src/plugins/**` carries a
`// portable: <reason>` comment; the separate programs under `src/setup`,
`src/salopen`, `src/shellext`, `src/translator`, `src/tserver` are not scanned;
test `tools/test_check_portable_regsites.py`). Named kernel objects shared by one copy
carry `PortableScopedName()` / `GetInstanceScopeSuffix()`. The ZIP is made by
`tools/portable/make_portable_zip.py` (sorted, commit-time stamps, refuses a
normal-edition exe) and checked by `specs/428-portable-build/probe/zip_check.py`.
**Licence texts (feature 441)**: the installer and the ZIP carry the same set -
`LICENSE.txt` (the GPL version 3 since feature 571, from
`doc/license/license_gpl3.txt`; the repository's `LICENSE`, version 2, belongs to our
source files), `doc\third_party.txt`, `doc\license\*.txt`, the LGPL 2.1 text and
7-Zip's licence (`make_portable_zip.licence_files()` = the licence entries of the
installer's `[Files]`); `tools/check_licence_files.py`, run by `build.cmd`, fails
the build when they differ, a licence entry is conditional or `LICENSE.txt` is not the
version 3 text.
**`build.cmd dist`** refuses without the certificate of
`tools/codesign/codesign.cfg`, runs `full release rebuild sign setup`, then
`full release rebuild sign portable`, stops at the first failure
(`DIST FAILED at step <n>`, removing what that step wrote) and ends with
`DIST OK` and both files with size and SHA-256 (`tools/portable/dist_summary.py`);
`tools/release/release.py artifacts <ver>` checks both files before publishing.

**Plugin build policy**: `plugins.cfg` in the repository root decides
which plugins are compiled and shipped (`name=on|off`, one line per
plugin; currently 21 on / 11 off). Every `build.cmd` run validates the
file, builds only enabled plugins (via a generated solution filter
`src\vcxproj\salamand.gen.slnf`, gitignored), and removes outputs of
disabled plugins. See `specs/007-plugin-build-policy/`.

**Language build policy**: `translations/languages.cfg` decides which
languages are built and shipped — each `[folder]` section carries
`enabled = on|off`, the language counterpart of `plugins.cfg`. Every
`build.cmd` run validates the registry and reconciles the output tree
(any `.slg` not belonging to an enabled language is deleted from `lang\`
and `plugins\*\lang\`); language modules are *produced* only on a full
build. Currently all 11 are enabled (Simplified Chinese, Russian and
Ukrainian again since feature 549). A language switched off keeps its
translation source, so re-enabling is one line. Authoring tools skip
disabled languages by default (`translate.merge --language <folder>` is
the opt-in). See `specs/039-language-build-policy/`.

Alternative scripts in `src\vcxproj\`: `build.cmd` (simple), `rebuild.cmd` (interactive menu) — these build the full solution and ignore `plugins.cfg`.

**Prerequisites**:
- Windows 11 or newer
- Visual Studio 2022 (Community, Professional, or Enterprise)
- "Desktop development with C++" workload installed in VS2022
- Windows 10/11 SDK (any version; projects use `10.0` = latest installed)
- Environment variable `OPENSAL_BUILD_DIR` (optional — defaults to `.\build\`)

## Key Facts

- **84 projects** in salamand.sln (the main app, the unit tests, 32 plugins,
  33 lang modules, 7 helper libs, 5 utilities, 2 shell exts, 3 setup;
  the `salspawn` helper left in feature 084, `7zwrapper` in feature 087)
- **Plugin set is policy-driven**: 8 obsolete plugins were removed in
  feature 007 (pak, unarj, unlha, unfat, wmobile, ieviewer, splitcbn,
  winscp); `plugins.cfg` disables 10 more by default (demos and
  marginal plugins), so a default build ships 20 plugins
- **All dependencies are embedded** — zero NuGet packages
- **Visual C++ runtime ships with the product** (feature 077):
  `build.cmd release` copies `vcruntime140/vcruntime140_1/msvcp140/concrt140`
  from the located VS installation into the tree root and
  `tools/check_runtime_deps.py` proves every shipped module's runtime
  imports resolve there; the signing sweep leaves Microsoft's signature on
  them. Plugin authors: toolset no newer than the shipped runtime.
- **Missing deps**: unrar.dll (unrar - not needed: RAR is read by the
  7zip plug-in's own engine (feature 087), 7-Zip 26.06 since 553, whose RAR
  decoder carries the "unRAR restriction" the maintainer accepted in
  feature 084; unrar.dll *is* redistributable, the issue is GPL
  compatibility), OpenSSL 1.0 (ftp; the 3.5 of the SFTP plug-in does not serve it); pictview runs on
  the built-in Windows WIC engine since feature 006 (no pvw32cnv.dll
  needed)
- **Encoding**: UTF-8-BOM, formatted with clang-format
- **Comments**: Legacy Czech OK, new comments in English
- **Debug builds** use fixed base addresses (no ASLR) for leak detection
- **Release builds** use LTO/WPO and code signing
- **Privacy statement** (feature 083): `PRIVACY.md` is a **public claim**
  about the shipped product, referenced by the winget `PrivacyUrl`
  (`tools/winget/templates/locale.en-US.yaml.in`). It MUST be updated **in
  the same change** as any of: new or changed network communication
  (including a new URL the program opens); a plugin enabled in the default
  build (`plugins.cfg`) or a disabled one shipped; a change to what is
  stored, where, or how credentials are protected (fixing any of the
  privacy defects F1–F9 found by feature 083 counts); a change to crash reporting; a
  change to what the installer or uninstaller writes or removes. Update its
  validity line ("describes Tandem Commander <version>. Last updated …")
  with it, and on every release. Evidence for each claim:
  `specs/083-privacy-policy-winget/research.md` + `fix-log.md` claim map
- **Automatic update** (feature 420): after the new-version check (123) the program downloads
  the release's installer (`api.github.com/.../releases/assets/<id>`, redirects only to
  `release-assets.githubusercontent.com` / `objects.githubusercontent.com`) into
  `%LOCALAPPDATA%\Tandem Commander\Updates`, verifies it (record digest, Authenticode, signer
  thumbprints pinned in `src/common/salupdinstall.h`, version resource) and offers it, or installs
  it at exit / at the next start (level on Configuration > General). **A certificate renewal**:
  the pin is a list (`SalUpdSignerThumbprints`); `tools/check_update_pin.py` (run by `build.cmd`)
  requires the `codesign.cfg` thumbprint to be in it. Installers signed with a certificate the
  running version does not know are offered only as a browser download. So: (1) as soon as the new
  certificate exists, add its thumbprint to the list and ship a release still signed with the old
  certificate; (2) switch `codesign.cfg` to the new certificate for the next release - installed
  copies of (1) and later accept it; (3) the old thumbprint may leave the list once it expired. The
  dates and the procedure for a stolen key: `backlog/RELEASE.md` *Standing dates*. A
  release must keep the installer asset name and publish its `digest` (GitHub does for every upload).
  - **Test mode for the maintainer**: start an *installed* copy with `--updatetest` (new
    multi-word options take two dashes). The check runs at once, the published release counts as
    newer even when it is installed, nothing of the check's stored state is written; the download,
    verification, chosen level, install mode, close and restart run for real; the mode is not
    stored and not passed to the restart. Repeat as often as needed on the same version. A copy
    that is not installed (a build tree) only notifies. With *Allow only one instance* on, a second
    start activates the running instance and the switch has no effect.
  - Debug-only probe seams (absent from Release): `TC_UPDATECHECK_URL` (also the download, loopback),
    `TC_UPDATECHECK_PRETEND_VERSION`, `TC_UPDATE_PROBE_UNINSTALL`, `TC_UPDATE_PROBE_RUNLOG`,
    `TC_UPDATE_PROBE_NORESTART`, `TC_UPDATE_PROBE_METERED`,
    `TC_UPDATE_PROBE_HOST` (534); probes in
    `specs/420-auto-update-install/probe/`.

## Compiler Recommendation

- **Primary**: MSVC 2022 (full compatibility, zero effort)
- **Secondary CI**: Clang-cl (catches extra bugs, MSBuild-compatible)
- **Not viable**: MinGW-w64 (no x86 SEH, no MSBuild)

## Plugin Build Pattern

Each plugin: `plugins/<name>/vcxproj/<name>.vcxproj` → outputs `<name>.spl`
Each language: `plugins/<name>/vcxproj/lang_<name>.vcxproj` → outputs `english.slg`
Property sheets: `plugins/shared/vcxproj/plugin_base.props` + debug/release variants

## Branching Strategy

- **`main`** — upstream/stable branch
- **`ai-main`** — main branch for AI-assisted development
- Feature branches (e.g., `003-speckit-review`) are created from and merged into `ai-main`

## Active Technologies
- Windows Batch script (.cmd) + MSBuild (from VS2022), vswhere.exe (002-msvc-x64-build-script)
- C++ (C++20, `/std:c++latest`), MSVC v143 (VS2022) + Pure WinAPI (no frameworks); internal shared libs (`src/common/`); no new external dependencies (004-long-paths-unicode)
- Windows Registry for configuration (`REG_SZ` string values); NTFS/exFAT/FAT/network file systems as managed objects (004-long-paths-unicode)
- Translation data: `translations/<language>/<module>.slt` UTF-8-BOM text archives, committed; consumed at build time by `translator.exe` quiet modes to produce `<language>.slg` (038-translations-build-integration)
- Python 3.13 (`tools/`, `pyproject.toml`) + `anthropic` SDK for offline machine translation — developer-side only, never invoked by the build (038-translations-build-integration)
- Backlog web app `tools/backlog-app/` — developer-side only, never built, signed or shipped: Node.js 24 (native TypeScript), Hono on `node:http`, React 19 + Vite 8 + Tailwind 4 + Radix, npm workspaces with a committed lock file (`node_modules`, `dist` ignored by git and by `normalize.ps1`); files UTF-8 without BOM, LF; listens on 127.0.0.1 only with a per-start token; changes the backlog only through `tools/backlog/backlog.py` and drives the loop through `tools/backlog/loop.py` (344-backlog-web-app); since 371 it changes the backlog also while the loop lives (committed at once) and while a run is in progress (through its sparse detached side worktree of `main` in `.git/tandem-backlog-app/main-worktree/`, landed on `main` with a compare-and-swap; the running item stays frozen; the loop holds the app's edit lock while a run starts or returns), and it talks with Claude about an item through a read-only `claude -p` process (371-backlog-app-live-editing)
- Language build policy: `translations/languages.cfg` `enabled = on|off` per language; validated and reconciled by `src/vcxproj/lang_policy.ps1` on every `build.cmd` run (039-language-build-policy)
- Code signing: `tools/codesign/codesign.cfg` (committed profile: certificate SHA-1 thumbprint + Certum timestamp URL) consumed by `tools/codesign/sign_release.ps1` (Windows PowerShell 5.1 sweep, idempotent) and `setup/build_setup.cmd`; signtool.exe from the Windows SDK; Inno Setup 7 for the installer (050-code-signing)
- SFTP plugin: vendored libssh 0.12.2, the client only, with our patches (`src/common/dep/libssh`, static, written by `tools/libssh/import_libssh.py`, never edited by hand; feature 573, before it libssh2) behind `sshlink.h`, with the plugin's own SFTP protocol, and OpenSSL 3.5.10 (`src/common/dep/openssl`, static, written by `tools/openssl/import_openssl.py`, never edited by hand) — Ed25519, ECDSA and RSA keys in OpenSSH, PEM and PKCS#8 files, Curve25519, ML-KEM 768 with X25519 (protects a recorded connection, not the login), AES-GCM; `.ppk` and `sk-*` keys are refused, an RSA key never signs with SHA-1, `ssh-ed25519` stays the last host key type so that servers stored by 0.8.0 show the key they showed before; test harness `src/plugins/sftp/test/` runs against a local Docker reference server (container `tandem-sftp`, localhost:2222) (051-fix-sftp-keyauth-hang)
- **WebView2 shared-engine contract** — MANDATORY for any plugin embedding
  WebView2 (planned: formatted source viewer, WebGPU), see
  `architecture/11-webview2-integration.md`: one canonical user data folder
  `%LOCALAPPDATA%\Tandem Commander\WebView2` (a different UDF spawns a
  separate cold browser tree), one browser-arguments set — **exactly one
  definition in the tree**, `TcWebBrowserArguments()` in
  `src/common/webhost/webhost.cpp` (later environments' args are silently
  ignored — extensions are coordinated changes there, never per-plugin
  overrides), per-controller security stays per-plugin, and each plugin arms
  its own session-long keeper at its own first use (any one live controller
  keeps the warm tree for all). SDK vendored at `src/common/dep/webview2/`
  (v1.0.4078.44). **The lift is complete since feature 081**: both mdview and
  codeview run on `src/common/webhost/` (`CTcWebHost`, `CTcWebKeeper`) and
  keep only a COM-free `webglue.{h,cpp}`; a third consumer adds those two
  `.cpp` files to its project and fills a `TcWebHostConfig` — it never copies
  code
