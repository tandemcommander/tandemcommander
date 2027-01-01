# 13 — Enterprise Readiness: MSI, Group Policy, Managed Updates

The consolidated analysis of what Tandem Commander needs before corporate,
strictly IT-controlled organisations can deploy and govern it: a third
distribution channel (an MSI for silent remote installation, beside the Inno
Setup installer and the portable ZIP) and control of the program and its
features through standard Microsoft administration tools (on-premises Group
Policy, Intune, Configuration Manager).

- **Date and tree**: 2026-12-13, at commit `f182e26b` (0.6.0 prepared, build
  199). Line numbers below are at that commit; search by the function name
  when they have moved.
- **Method**: eleven independent read-only analyses (current installer, MSI
  technology, configuration storage and the policy layer, feature inventory,
  plug-in governance, updates and lifecycle, security hardening, multi-user
  and VDI, a benchmark of comparable products, ADMX authoring and delivery,
  fit with the project's process). Nothing was built or measured; every
  statement marked *not measured* needs a probe or a person before it is
  relied on.
- **Planned work**: the backlog area **`enterprise`** (`backlog/BACKLOG.md`,
  `bin/backlog.sh list --area enterprise`). The items cite the sections of
  this document. This document is the analysis, not a plan: the order and
  the decisions are the maintainer's.

## 1. Conclusion

1. **Policies and update control come first, the MSI second.** The Inno
   installer already installs silently (feature 447) and can be deployed
   today as an Intune Win32 app or a Configuration Manager application. What
   stops a corporate approval is the program's behaviour: a self-update that
   downloads and offers installation by default and cannot be switched off
   centrally, no product policies, files extracted from archives losing the
   Mark of the Web, a vendored bzip2 with a known heap overflow, and no
   `SECURITY.md` or SBOM.
2. **No file manager has a policy-based enterprise story.** Total Commander
   has `RestrictInterface` in `wincmd.ini`, Directory Opus an Inno
   installer. Tandem Commander can be the first with an MSI, ADMX templates
   and documented restrictions; the patterns to copy come from PowerToys,
   VS Code, Edge/Chrome, Firefox, WinSCP and KeePass (§10).
3. **Size**: about 40 backlog items, several of size L; three permanent
   identities are created on the way (policy root, ADMX namespace, MSI
   UpgradeCode) and must be decided before any of them ships.

## 2. What is already in place

| Area | State | Evidence |
|---|---|---|
| Silent install | `/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /ALLUSERS` or `/CURRENTUSER`, `/LOG`, `/DIR` (fresh installs), `/TASKS=desktopicon`; no blocking page | `specs/447-installer-silent-simple/contracts/installer-command-line.md`, `README.md` *Unattended installation* |
| Signing | every exe/spl/slg (225 files) and the installer signed; Microsoft runtime DLLs keep Microsoft's signature; SHA-256 + RFC 3161 timestamp | `tools/codesign/sign_release.ps1:53,122`, `setup/tandemcommander.iss:55-58` |
| Mitigations | ASLR, high-entropy ASLR, DEP, CFG, shadow stacks (CET), `/GS`, imports from System32 on every code binary (since feature 560; before it no CET and `fcremote.exe` without CFG and `/GS`) | `src/Directory.Build.targets`, checked by `tools/check_binary_hardening.py` |
| Privileges | `asInvoker`; no runtime writes into Program Files found | `src/manifest.xml:25` |
| Telemetry | none; no AI/LLM integration; crash reports stay local | `PRIVACY.md` |
| Explorer policies | partly honoured (`CSystemPolicies`) | `src/salamand.h:654-793`, `src/salamdr5.cpp:1354-1542` |
| Update verification | WinVerifyTrust + pinned signer thumbprints + published SHA-256 | `src/updinstall.cpp:512-546`, `src/common/salupdinstall.h:200-202` |
| Shell extension | not shipped (`salextx64` builds only in "Utils (Release)") | `src/vcxproj/salamand.sln:871-878`, FEATURE-HISTORY 160 |

## 3. Today's installer (evidence for the MSI)

`setup/tandemcommander.iss` (Inno Setup 7, found by `setup/build_setup.cmd:38-51`;
installed prerequisite, not vendored).

- **Identity**: `AppId={35C0B0DC-DB73-429C-AAA8-FBC41C937F66}` (:10); uninstall
  key `{AppId}_is1`, also used by winget (`ProductCode`) and by the in-app
  updater (`src/updinstall.cpp:35-36`, read at :318/:323).
- **Folder and mode**: `{autopf}\Tandem Commander` (:18), x64 only; per
  machine by default; `PrivilegesRequiredOverridesAllowed=dialog` (:46)
  enables `/ALLUSERS` / `/CURRENTUSER` (per user:
  `%LOCALAPPDATA%\Programs\Tandem Commander`, HKCU uninstall entry). No
  `MinVersion` (winget declares 10.0.19041).
- **Payload**: the whole `Release_x64` tree minus pdb/lib/exp (:74-78; about
  629 files, 58 folders, 34 MB) plus the licence texts (:84-88, feature 441).
- **Writes nothing else**: no `[Registry]`, `[Components]`, associations,
  COM, services or environment. A Start-menu shortcut at the Programs root,
  an optional desktop icon (unchecked), a post-install launch (`skipifsilent`).
  `[Code]` deletes two leftover files (`utils\salmon.exe`,
  `plugins\7zip\7zwrapper.dll`, :142-188) — deliberately not `[InstallDelete]`
  (feature 080).
- **Uninstall** keeps all per-user data (`PRIVACY.md:643-665`). The display
  name is "Tandem Commander <version>" (`AppVerName` commented out, :13);
  winget says "Tandem Commander".
- **Closing a running program**: `CloseApplications` / `RestartApplications`
  default `yes`; the program accepts only when idle (`DecideCloseApp`,
  `UnattendedClose`, 080/088/118); a busy program declines → exit code 5.
- **Traps measured by 447**: without `/SUPPRESSMSGBOXES` and a mode switch
  the mode question still appears under `/VERYSILENT`; the opposite mode
  switch installs a second copy; `/DIR` on an update leaves the old folder.
- **Deployable today**: install
  `setup.exe /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /ALLUSERS /LOG="%TEMP%\tc-setup.log"`
  in system context; uninstall `"%ProgramFiles%\Tandem Commander\unins000.exe" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART`;
  detection `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\{35C0B0DC-…}_is1`
  value `DisplayVersion`, or the file version of `tandemcommander.exe`;
  exit 5 = retry. *Not measured*: a SYSTEM-context install while the program
  runs in a user session (close, and restart into which session?);
  `/NORESTARTAPPLICATIONS` is the likely recommendation.
- **Portable edition (428)**: private hive (`RegLoadAppKeyW`), no registry
  writes, notify-only update. To App Control it is the same signed exe with
  the same `ProductName` and `OriginalFilename`; only `FileDescription`
  differs (`src/versinfo.rh2:34-38`), so AppLocker/WDAC can tell it apart
  only by path.
- **Dormant shell-extension registration**: the program registers
  `utils\salext*.dll` itself at every start when the file exists
  (`src/salamdr1.cpp:4668-4699`, `src/shexreg.c:451-588`): HKCR or
  `HKCU\Software\Classes`, CopyHookHandlers, HKLM `Shell Extensions\Approved`;
  never unregistered by the uninstaller. Harmless while the DLL is not
  shipped; not acceptable in a managed environment if it ever is.

## 4. The MSI

### 4.1 Technology

| Option | Verdict |
|---|---|
| **WiX Toolset v7** (7.0.1, Oct 2026) | **Recommended.** Maintained; `Files` harvesting; the MSBuild SDK runs on VS2022's .NET Framework MSBuild (no .NET SDK). Source MS-RL; binaries under the Open Source Maintenance Fee EULA v1.1 — the fee applies to revenue-generating organisations above US$10,000/year; the FAQ does not address non-revenue open-source projects directly. Needs an explicit `-acceptEula wix7` / `AcceptEula`, inherited by anyone who rebuilds. |
| WiX v5 / v4 | MS-RL only, no OSMF, unmaintained since 2024 — fallback if the EULA is refused. |
| WiX v3, msitools `wixl`, Python `msilib` (removed in 3.13), Advanced Installer | No (deprecated, subset without ICE, gone, commercial GUI tool against constitution I). |
| MSIX | No: plug-ins are arbitrary DLLs that third parties add to the program folder (`WindowsApps` is read-only), writes are virtualised, a copy hook cannot be packaged. |
| An MSI wrapper around the Inno EXE | No: two ARP identities, repair/transforms/properties do nothing, Inno's Restart Manager runs inside the MSI session. Admins call it "a repackaging job left to us". |

**Vendoring**: commit the pinned `WixToolset.Sdk` nupkg (and an extension
only if needed) under `tools/wix/` with a `nuget.config` holding `<clear/>`
and only that folder, plus SHA-256 of each package — or commit the extracted
`wix.exe` and call it from `setup/build_msi.cmd`. Nothing is fetched at build
time. Constitution I needs a clarification that installer toolchains (Inno,
WiX) are pinned installed or vendored prerequisites outside the C++
dependency rule (§11).

**Licence**: generated packages fall outside MS-RL (WiX FAQ); an MSI holding
only GPL files is aggregation. Avoid WiX-extension custom-action DLLs in v1.

### 4.2 Design

- **Scope**: per machine only (`ALLUSERS=1`, `Scope="perMachine"`), x64,
  `ProgramFiles64Folder\Tandem Commander`. Per-user installs stay an Inno
  feature. Dual-purpose packages make silent behaviour depend on the
  account and break HKLM detection.
- **Identity**: a new, permanent UpgradeCode (not the Inno AppId);
  ProductCode `*`; `MajorUpgrade Schedule="afterInstallInitialize"`;
  `AllowSameVersionUpgrades="yes"` (`/tandem-release` may re-cut the same
  version; MSI compares only three fields); downgrades refused by default.
- **Components**: one file per component, GUIDs from the path; **no HKCU
  writes and no advertised shortcuts** (otherwise every user's first start
  triggers a self-repair).
- **Features**: v1 one required feature. Plug-in features later; trap:
  `plugins.ver` is one static file with a build stamp (`build.cmd:663-690`),
  so adding or removing a feature later is not seen by existing users
  (`src/plugins2.cpp:2997,3056,3478`) — needs the reconciliation at start of
  §7. Languages cut across folders: not features.
- **Public properties** (all `Secure="yes"`, remembered through
  `RegistrySearch` or a major upgrade resets them): `INSTALLDIR`,
  `DESKTOP_SHORTCUT` (default 0), and — once the core reads machine
  defaults — `DISABLE_UPDATE_CHECK`, `LANGUAGE`. Properties write
  *preferences* under `HKLM\Software\Tandem Commander`; enforced values come
  only from `Software\Policies` (§5).
- **Restart Manager**: `/qn` always shuts applications down
  (`MSIRESTARTMANAGERCONTROL`, `MSIRMSHUTDOWN`); 080's protocol is the one
  Windows Installer uses; an open plug-in window can still decline → 3010.
  Restart Manager cannot close applications in another session
  (`RmShutdown` docs). *Not measured* under SYSTEM context.
- **UI**: English, minimal or none. **Logging/exit codes** to document:
  `/l*v`, 0, 3010, 1641, 1603, 1618, 1638.
- **Signing**: the tree signed first (`sign_release.ps1`), CAB embedded,
  the MSI signed with the same certificate; Microsoft runtime DLLs never
  re-signed (077). **ICE validation on.**
- **Release asset**: `tandemcommander-<ver>-x64.msi` as an **additional**
  file; the name `tandemcommander-<ver>-x64-setup.exe` must stay (the update
  check builds it, 123). `release.py artifacts` and `backlog/RELEASE.md`
  steps 2 and 5 gain the MSI and the policy-templates ZIP.
- **Reproducibility**: an MSI is not byte-reproducible (summary-stream
  times, PackageCode, signing timestamps). Check instead: identical payload
  hashes plus identical tables (`MsiDb.exe` export, Windows SDK) excluding
  `_SummaryInformation`.

### 4.3 Coexistence with Inno

- The configuration root is version-free (343) and shared: no data
  migration.
- An Inno per-machine install in the same folder: the MSI either refuses
  (LaunchCondition; simple) or uninstalls it silently before `InstallFiles`
  (custom action; the Inno uninstaller relaunches from `%TEMP%`, so wait for
  the `_is1` key, not the process).
- The reverse guard: the Inno installer refuses when the MSI UpgradeCode is
  installed (`MsiEnumRelatedProducts` in `[Code]`), also under `/VERYSILENT`.
- **The in-app updater must treat an MSI install as managed and never run
  the Inno installer over it** (it identifies the installation only by
  `_is1`; an MSI install over an old Inno entry would be overwritten and the
  MSI database would no longer describe the files). Rule of 2026-12-21, for
  everybody including administrators, and no policy may lift it: recognise the
  MSI install in `UpdiReadInstallation` / `UpdiDecideNotifyOnly`
  (`src/updinstall.cpp`) *before* the `_is1` entry counts and return notify
  only. Without that the notification calls the copy "not installed by the
  installer" and offers the EXE in the browser.
- Per-user Inno copies are invisible to a SYSTEM-context MSI: duplicate
  Start-menu entries are expected.

### 4.4 Deployment channels

- Intune: Win32 app (.intunewin) wrapping the MSI (preferred: product-code
  detection, supersedence) or LOB MSI (single file). Do not mix in Autopilot.
- Configuration Manager: MSI deployment type, product-code detection.
- GPO Software Installation: per-machine MSI only, installs at boot as SYSTEM.
- winget: keep the Inno entry as the default; an additional `wix` entry
  changes upgrade matching — a separate decision.
- Catalogues: the Intune Enterprise App Catalog (requests through the
  Microsoft Feedback Portal; already lists Directory Opus, Notepad++, 7-Zip,
  WinSCP, PuTTY, KeePass, PowerToys, VS Code), Patch My PC (Ideas Portal;
  needs a public installer URL, previous-version URL, release notes, silent
  switches — all available), Scoop Extras (portable ZIP), Chocolatey.

## 5. The policy layer

### 5.1 Where policies live

- Mandatory: `HKLM\SOFTWARE\Policies\Tandem Commander` and
  `HKCU\SOFTWARE\Policies\Tandem Commander`; HKLM wins. Recommended (a
  default the user may change): the `\Recommended` subkey (Edge/Chrome).
  Plug-in policies: `…\Plugins\<name>`.
- Only administrators can write `Software\Policies` (also in HKCU). Never
  take a policy from the configuration root, a file next to the exe, the
  environment or the portable hive (one exception: a Debug-only seam for
  probes, the pattern of `TC_PROBE_POLICIES_KEY`, `src/salamdr5.cpp:1492-1500`,
  feature 445).
- **Never under `Software\Policies\Microsoft`**: Intune's custom ADMX
  ingestion refuses it (0x80070005). Never under the configuration root.
- The name is a **permanent identity** (customers' GPOs reference it).

### 5.2 How the configuration works today

- Root `Software\Tandem Commander\Settings` (`src/mainwnd2.cpp:164-177`);
  base key `SalCfgBaseKey()` (`src/consts.h:2047-2052`) = HKCU or the
  portable hive; **reglib maps a literal `HKEY_CURRENT_USER` to the same
  base key** (`src/reglib/src/registry.cpp:97-100`), so a policy reader must
  use raw `RegOpenKeyExW` with the `// portable: system read` marker
  (`tools/check_portable_regsites.py`).
- Start order (`WinMainBody`): migration (`salamdr1.cpp:4242`), an early raw
  read of the language (:4262-4290) and the icon set, `config.reg` / `-C`
  import (:4490-4497), `SystemPolicies.LoadFromRegistry()` (:4751),
  `LoadConfig` (:4757).
- `CMainWindow::LoadConfig` (`mainwnd2.cpp:3063-4776`) reads into the global
  `CConfiguration` and many other globals and **applies while reading**
  (toolbar bands are inserted at :4289) — there is no single "after load"
  point for an overlay.
- `SaveConfig` (`mainwnd2.cpp:1785-2837`) clears and rewrites list sections
  (`ClearKey` at :1975, :2006, :2039, :2060, :2634, :2674, :2774).
- **The funnel**: `::OpenKey/CreateKey/GetValue/SetValue/ClearKey/DeleteKey`
  (`salamdr2.cpp:2392-2448`) → `RegistryWorkerThread`; about 1,030 core
  calls and about 773 plug-in calls (plug-ins use
  `CSalamanderRegistryAbstract`, `spl_base.h:537-544`, implemented on the
  same funnel, `plugins1.cpp:1604-1614`). Bypasses: the update-check state
  (`updcheck.cpp:64-75`), about 85 direct `RegOpenKeyEx` sites, import/export
  through reglib (`salamdr2.cpp:3049-3256`), `OpenKeyAux/GetValueAux`
  (`regwork.cpp`).
- **An existing admin channel**: `config.reg` next to the exe, else in
  `%APPDATA%\Tandem Commander`, is imported **at every start** of the
  installed edition (`salamdr1.cpp:3824-3833`, `salamdr2.cpp:3093`). It acts
  as a reset rather than a default, the `%APPDATA%` copy is user-writable,
  and `-C <file>` replaces it. Documented in
  `help/src/hh/salamand/customize_configuration.htm`. Keep it
  (constitution II), add the new mechanisms beside it.

### 5.3 Proposed design

- **A. Reader and table**: header-only `src/common/salpolicy.h` with
  `saltests`; each entry has a stable public name, type, range, the
  configuration value it maps to (or "feature flag"), the config page and
  control IDs. Loaded once right after `MigrateConfigurationRoot`, **before**
  the early language and icon-set reads, into an immutable snapshot. A wrong
  type or an out-of-range value is ignored and reported, never half applied;
  an allow list that cannot be read denies (fail closed). Only listed
  entries are overridable; public names are decoupled from internal value
  names.
- **B. Overlay in the funnel**: track handle → relative path for keys under
  the root (thread-safe; plug-ins call from other threads). `GetValue` of a
  mandatory entry returns the policy value; of a recommended entry only when
  the user has none. `SetValue/DeleteValue/ClearKey/DeleteKey` of a
  mandatory entry are skipped — the policy is never written into the user's
  configuration and the user's value returns when the policy is lifted. A
  locked list key skips its `ClearKey` + rewrite. This covers `config.reg`,
  `-C`, Import, the 245 import and **every plug-in, old ones included,
  without an ABI change**. The configuration backup handles
  (`mainwnd3.cpp:7727-7760`) must not be overlaid.
- **C. Fresh profiles**: apply recommended values to `Configuration` at the
  `!LoadConfig` branch (`salamdr1.cpp:4757-4787`); a `DefaultConfigurationFile`
  policy (a `.reg` on a share) imported only when the user's root does not
  exist yet (seed once, unlike `config.reg`).
- **D. Explicit checks** for what bypasses the funnel: update check and
  install, the 245 import offer and wizard, the Plugins Manager, Export/Import
  commands, Command Shell, password storage.
- **E. UI**: after each page's `ttDataToWindow`, disable the controls the
  table lists (`CConfigurationDlg`, 30 pages, `cfgdlg.h:1259-1300`); one
  banner "Some settings are managed by your organization"; menu enablers for
  runtime toggles; a *Help > Managed policies* dialog (name, value, source,
  status applied/ignored/unknown, reload, copy as text) — the equivalent of
  `edge://policy`; the same list in the bug report. New strings → the
  two-stage `.slt` refresh.
- **F. Plug-ins**: values reach old plug-ins through B, but their own
  dialogs cannot grey anything out. Either plug-ins include `salpolicy.h`
  and read the real policy key, or an appended interface (112:
  `GetPolicyState(name)`, `GetPolicyValue(name, type, buf, size)`) with a
  contract. Third-party plug-ins can only be governed by blocking them.
- **G. Portable edition**: honours HKLM/HKCU policies (reading is not
  writing); an optional `DisablePortableEdition` is advisory — real
  enforcement is AppLocker/WDAC.
- **H. Refresh**: v1 reads at start and shows "policies changed — restart"
  when `RegNotifyChangeKeyValue` on the two keys fires (Intune and scripts
  do not broadcast); `WM_SETTINGCHANGE "Policy"` / `RegisterGPNotification`
  for Group Policy. A full live apply (snapshot swap +
  `CCfgRefreshState` + `RefreshAfterConfiguration`) must run in the idle
  part of the main loop (rule 421). Today a `"Policy"` broadcast (every 90
  minutes under GPO) falls into the "unknown change, rebuild everything"
  branch (`mainwnd3.cpp:2081-2125`).

### 5.4 ADMX / ADML

- One self-contained pair `TandemCommander.admx` + `<locale>\TandemCommander.adml`;
  `<target prefix="tandemcommander" namespace="TandemCommander.Policies.TandemCommander"/>`,
  **no `<using>`**, own `supportedOn` entries per version (referencing
  `windows.admx` would force Intune admins to upload it first; VS Code does
  the same).
- Categories: root "Tandem Commander" with Command execution, Network &
  drives, Plug-ins, Updates, Configuration, Credentials; a parallel
  "Default settings (users can override)" tree for recommended policies.
- `class="Both"` by default; booleans REG_DWORD 0/1; enums decimal; lists as
  a subkey with values `1..n`; **no comboBox** (Intune import refuses it).
- `revision` bumped on every change; policy `name` and `valueName` are
  immutable forever — deprecate, never rename or reuse.
- **One source of truth**: `policies/catalog.json` → `tools/policy/gen_policies.py`
  (hand-run, output committed) emits the ADMX, every ADML, the C++ table
  header, the admin reference page and an OMA-URI sheet. `tools/check_policies.py`
  in `build.cmd` and CI: generated files up to date; every policy has an
  enforcement site and a test; names unchanged against `policies/history.json`;
  every ADML has the en-US string set; XSD validation through .NET
  `XmlSchemaSet` (schema text from MS-GPREG Appendix B).
- **ADML languages**: Intune accepts only en-US; GPMC users benefit from the
  11 enabled languages, generated complete in one run with English fallback
  (a mismatched ADML in the central store produces GPMC errors). Reuse the
  machine-translation stage of `tools/translate` on
  `policies/translations/<lang>.json`; pin the formal register.
- **Shipping**: release asset `tandemcommander-<ver>-policy-templates.zip`
  and a copy in `{app}\policies\`; the installer never writes
  `C:\Windows\PolicyDefinitions`.
- **Delivery**: central store `\\<domain>\SYSVOL\<domain>\Policies\PolicyDefinitions`;
  Intune *Imported Administrative templates* (limits: 20 ADMX, 1 MB, en-US
  only; **a newer ADMX with the same namespace cannot be uploaded** until
  the profiles and the old ADMX are deleted — keep the namespace stable and
  document the procedure); Intune OMA-URI ingestion
  (`./Device/Vendor/MSFT/Policy/ConfigOperations/ADMXInstall/TandemCommander/Policy/TandemCommanderAdmx`,
  values `./{Device|User}/Vendor/MSFT/Policy/Config/TandemCommander~Policy~TandemCommander~<Category>/<Policy>`;
  the U+F000 list separator is *not verified*); Configuration Manager has no
  ADMX engine (GPO, baselines writing `Software\Policies`, or co-management);
  no domain: Intune Remediations, PowerShell, `LGPO.exe` for tests.
- **Testing**: pure rules in `saltests`; hidden-desktop probes through the
  Debug seam into a scratch HKCU key (a standard user cannot write
  `Software\Policies`, measured in 445; the hidden desktop cannot elevate);
  real HKLM, `gpupdate`/`gpresult`, an Intune test tenant and `msiexec` are
  person steps (VM or Windows Sandbox).

## 6. Capability inventory and candidate policies

### 6.1 Windows Explorer policies today

| Policy | State | Gaps |
|---|---|---|
| all | read from **HKCU only** (`salamdr5.cpp:1491,1503`; only `NoDotBreakInLogicalCompare` also HKLM, :1532-1540), **once at start** (`salamdr1.cpp:4751`) | no HKLM, no refresh |
| `NoRun` | command line (`mainwnd3.cpp:4963,4991`), Command Shell (`cmdshell.cpp:149`) | not the User Menu (`mainwnd4.cpp:818`), associations, Find-open, plug-ins |
| `NoDrives` | hides drives in the drive menu/bars (`drivelst.cpp:2569`) | a typed path still opens — Microsoft's meaning too |
| `NoViewOnDrive` | **commented out** (`salamand.h:665,719`, `salamdr5.cpp:1509`) | the policy that actually blocks a drive |
| `NoFind` | `fileswn5.cpp:687` | a plug-in's own Find opens first (:680-686) |
| `NoNetHood`, `NoNetConnectDisconnect` | honoured | — |
| `RestrictRun` / `DisallowRun` | `GetMyCanRun` compares the leaf after the last `\` of the **whole command** (`salamdr5.cpp:1453-1483`, `editwnd.cpp:487`) | `regedit /s x` passes `DisallowRun`; under `RestrictRun` almost any command line is refused; the allow list **fails open** when it cannot be loaded (`salamdr5.cpp:1517-1518`) |
| `DisableCMD` | not read | PowerShell/pwsh/Terminal/Git Bash/Custom presets of the Command Shell (`common/salshell.h:21-29`) bypass it |
| `DisableRegistryTools` | honoured by the Registry Editor plug-in since 474: HKCU and HKLM, read at every entry point, any non-zero value refuses the panel, Find, Export and edits with a message (`regedt/utils.cpp`, rule `common/salregtoolspolicy.h`) | the core reads no HKLM Explorer policy yet (row above); only checked by a probe through a Debug seam - the real keys are a person check |
| `NoControlPanel`, `NoSecurityTab`, `NoFolderOptions` | left to the shell | *not verified* that the shell blocks them when called from our process |

The help page `help/src/hh/salamand/appendix_grouppolicy.htm` is still
branded Open Salamander, lists only HKCU and is not shipped (decision
`help-contents-fails-no-manual-shipped`). These policies are advisory, not a
security boundary; the ADMX texts must say so (real enforcement: NTFS
permissions, AppLocker/WDAC).

### 6.2 Capabilities an administrator controls

- **Network**: new-version check / download / install (`updcheck.cpp:450`,
  `updinstall.cpp:1113`); FTP (plain, no FTPS — OpenSSL not shipped) and
  SFTP (libssh2 with OpenSSL 3.5 since feature 572 - not a FIPS-validated
  module, and the Windows policy "Use FIPS compliant algorithms" has no effect
  on it), both on; Markdown Viewer remote images (`mdview/remotefetch.cpp:38`,
  off until chosen per window); Git Client runs `git.exe`, background fetch
  off by default (`gitclient/gcconfig.h:60`); links that open the browser
  (`CM_FORUM`, About, Plugins Manager); e-mail files through Simple MAPI
  (`CM_EMAILFILES`, `mainwnd3.cpp:4218`, a DLP concern); WebView2 only in
  mdview and codeview (Microsoft's WebView2 policies apply); `checkver` is off.
- **Plug-ins**: 21 of 32 on; risky: Registry Editor, Undelete (raw volume
  reads), Portables (WPD — a DLP channel), Git Client, FTP, SFTP; off but in
  the tree: Automation (Active Scripting), CheckVer, Network.
- **Command execution**: command line (`editwnd.cpp:481-550`, `cmd /C|/K`),
  Command Shell presets incl. Custom (`cfgdlg.h:429-431`), User Menu
  (`mainwnd4.cpp:818-1300`, no policy check), external viewers/editors/archivers,
  associations, `salopen.exe`.
- **File operations**: Recycle Bin (`UseRecycleBin`), attributes, EFS
  (`CM_ENCRYPT`, `mainwnd3.cpp:4431`), Permissions (:5417), Undelete. No wipe.
- **Credentials**: FTP, proxy and SFTP passwords — AES-256 under a Master
  Password, otherwise only scrambled (`pwdmngr.cpp:67-126`, `PRIVACY.md:339-343`);
  PBKDF2-HMAC-SHA1 with 1000 iterations (`common/dep/crypt/fileenc.h:59`), no
  DPAPI; Git Client has its own DPAPI store (`gitclient/gccred.cpp:631`).
  **Export Configuration writes the stored passwords to any file**
  (`CM_EXPORTCONFIG`, `mainwnd3.cpp:3721`).
  *Since feature 531*: without a Master Password DPAPI (current user; the portable
  edition still scrambles), with one AES-256-GCM and PBKDF2-HMAC-SHA256, 600,000 rounds.
- **Configuration movement**: Import (`:3813`), Import from Altap/Open
  Salamander (`:3826`, first-start offer `cfgimpdlg.cpp:756`), `config.reg`.
- **Defaults**: language, theme, icon set, skill level, visible drives,
  cloud/WSL drive items, hidden files, confirmations, history.

### 6.3 Candidate policies (Must = needed for a corporate pilot)

| # | Category | Policy | Type | Pri |
|---|---|---|---|---|
| 1 | Windows | Read Explorer restrictions from both hives and refresh | behaviour | Must |
| 2 | Windows | Implement `NoViewOnDrive` on every route (path change, copy/move targets, Find, command-line `cd`) | behaviour | Must |
| 3 | Windows | `NoRun`/`RestrictRun`/`DisallowRun` also for User Menu, associations, archivers, Find-open; parse the program from the command | behaviour | Should |
| 4 | Windows | Honour `DisableCMD` in the command line and all shell presets | behaviour | Should |
| 5 | Windows | Registry Editor honours `DisableRegistryTools` - **done in 474** | behaviour | Must |
| 6–7 | Updates | Disable the update check; update level (off / notify / download / auto) — also gating `--updatetest` and the plan armed for start-up completion (420) | bool, enum | Must |
| 8 | Network | Disable FTP / SFTP / plain FTP only | bool | Should |
| 9 | Network | Block Markdown remote images | bool | Should |
| 10–11 | Network | Disable Git background fetch; disable links that open the browser | bool | Nice |
| 12 | DLP | Disable Email Files | bool | Should |
| 13–15 | Plug-ins | Disabled list; allow list; block adding plug-ins / plug-ins from outside the install folder | list, bool | Must |
| 16–19 | Execution | Disable command line; Command Shell / allowed presets; lock User Menu editing; lock external viewers/editors/archivers | bool, list | Should/Nice |
| 20–21 | Files | Mark-of-the-Web propagation on extraction (off / on / follow Windows); block running executables from archives | enum, bool | Must/Should |
| 22–24 | Files | Force Recycle Bin; force confirmations; disable Undelete / EFS / Permissions | bool | Should/Nice |
| 25–27 | Credentials | Disallow saving passwords; require a Master Password; disable the Git Client store | bool | Must/Should |
| 28–30 | Configuration | Disable Export (contains passwords); disable Import / Salamander import / first-start offer; lock the Configuration dialog (whole or per page) | bool, list | Should |
| 31–34 | Defaults | Language, theme, icon set, skill level (recommended); hidden-drive mask; hide cloud/WSL items; history off | enum, bool | Nice/Should |
| 35 | Privacy | Crash-report folder / omit memory excerpts / retention | text, bool | Nice |
| 36 | Global | "Managed by your organization" in locked UI | behaviour | Should |

## 7. Plug-in governance

- **A plug-in loads from anywhere.** `CPluginData::InitDLL`
  (`plugins1.cpp:2278-2299`) treats `DLLName` as relative to `<exe>\plugins\`
  unless it starts with `X:` or `\\`; relative names are joined without a
  `..` check (:2287-2288). The plug-in list and each `DLLName` live in the
  user's HKCU key (`plugins2.cpp:1392,1412`); *Add…* accepts any `.spl`
  (`dialogs5.cpp:721-809`). A standard user can make the signed program load
  any DLL at every start — not a privilege gain, but a bypass of an
  application allow list that trusts the signed exe.
- Auto-install loads every `*.spl` under `plugins\` on a new version
  (`plugins2.cpp:3458-3544`); `plugins.ver` may list absolute/UNC paths
  (:2985-2997).
- Language modules are loaded as images (DllMain runs): plug-in `.slg`
  (`plugins1.cpp:1849,1876,1925`) and the main one, whose file name comes
  from HKCU unvalidated (`salamdr1.cpp:4282,4363`).
- No signature check on plug-ins (the only `WinVerifyTrust` checks the
  update installer). Release builds sign `.spl` and `.slg`.
- Open Salamander plug-ins (≤103) are refused only after `LoadLibrary` and a
  call into them (`plugins1.cpp:2299,2348-2363`) — not a security control.
- **One choke point**: every route passes `InitDLL`. Controls there need no
  ABI change: install-folder-only (resolve with `GetFinalPathNameByHandleW`),
  allow/deny by **folder name** (`ftp\ftp.spl` → `ftp`, matching
  `plugins.cfg`; display names are known only after the plug-in's code ran),
  optional signature mode (move `UpdiVerifySignature` to `src/common`, a list
  of thumbprints / a subject, hold the file open against a swap), lock the
  Plugins Manager (`CM_PLUGINS`, `IDB_PLUGINADD/REMOVE/TEST/UNLOAD`).
- A blocked plug-in stays in the in-memory list with a "blocked by policy"
  flag (the list is saved at exit; removing it would destroy the user's
  settings) and fails quietly (today `IDS_UNABLETOLOADPLUGIN`, `plugins1.cpp:2308`).
- Force-enable / reconciliation at every start (today only on a new version
  or `plugins.ver` stamp).
- Plug-in-side policies (FTP/SFTP saved passwords, SFTP host keys —
  accepted on first use, `sftp/hostkeys.h:7` — mdview remote content,
  Registry Editor) need code in the plug-in; a core policy *requiring* a
  Master Password covers FTP and SFTP at once (both call
  `IsUsingMasterPassword`).
- App Control (WDAC) checks every image load regardless of extension; one
  publisher rule allows the program's signed plug-ins and blocks unsigned
  ones — the strongest control available today; a sample supplemental policy
  would help admins. AppLocker DLL rules on `.spl` / `.slg`: *not verified*.
  Loading `.slg` as data (`LOAD_LIBRARY_AS_IMAGE_RESOURCE|AS_DATAFILE`) stops
  them running code (trap: `GetModuleFileName(hSLG)`, `salamdr2.cpp:3422`).

## 8. Updates and lifecycle

- **Today** (123, 420–422, 442): daily `GET https://api.github.com/repos/tandemcommander/tandemcommander/releases/latest`
  (`salupdcheck.h:42-44`; fixed User-Agent, no identifiers, no cookies,
  WinHTTP with the system proxy, 12 s); levels `sulNotify`, **`sulOffer`
  (default: download, verify, offer *Install Now*)**, `sulAutomatic`
  (`salupdinstall.h:45-57`); downloads to `%LOCALAPPDATA%\Tandem Commander\Updates`;
  the installer runs with `/SP- /SILENT /SUPPRESSMSGBOXES /NORESTART /CLOSEAPPLICATIONS /RESTARTAPPLICATIONS`
  + `/ALLUSERS|/CURRENTUSER` (`salupdinstall.h:437-457`), chosen by which
  `_is1` entry names the program folder (`updinstall.cpp:318`); `--updatetest`
  exists in Release builds.
- **Defaults of managed installations** (feature 534, decision of 2026-12-21;
  contract `specs/534-managed-update-defaults/contracts/managed-updates.md`):

  | Installation | User | Windows | Self-update |
  |---|---|---|---|
  | all users | administrator | one interactive session | the user's level |
  | all users | not an administrator | one interactive session | **notify only** |
  | current user | any | one interactive session | the user's level |
  | any | any | multi-session (RD Session Host, Enterprise multi-session) | **notify only** |
  | MSI (none exists yet) | any | any | **notify only, always** (§4.3) |

  Notify only = no download, no plan, no installer start, no download link; the
  user's stored level has no effect. Decided in one place,
  `UpdiDecideNotifyOnly` (`src/updinstall.cpp`); an administrator's policy
  overrides the default there in both directions, except for an MSI install.
- **Downgrade** (534): the Inno installer (`InitializeSetup`) refuses to replace
  a newer version of the same install mode, silent or not, with exit code 1 and
  a log line `Feature 534: refused`; going back = uninstall, then install.
  Installers up to 0.6.1 do not have the check.
- Switching off is a per-user HKCU value only (`Settings\Update Check`,
  `updcheck.cpp:18-26`, `updinstall.cpp:25`); nothing in HKLM or `Policies`.
- **In a managed fleet** (the state analysed on 2026-12-13; the first point and the
  downloads on an RDS host are *done by feature 534*): a standard user on a per-machine install gets a
  download and an *Install Now* that ends in a UAC credential prompt; AppLocker's
  default rules block executables in `%LOCALAPPDATA%`; per-user installs
  drift from the deployed version; on an RDS host every session downloads
  its own copy (about 9.5 MB) and the "other instance" / "installer running"
  checks see only the own session (`updinstall.cpp:651-673,1873-1916`;
  mutex `Local\`, `updcheck.cpp:32`); 60 unauthenticated GitHub API requests
  per hour per IP fail behind a NAT; authenticating proxies never work.
- **Recommendations**: an update policy (§6.3 6–7) gating every self-install
  path; notify-only by default for per-machine installs used by a
  non-administrator and on multi-session hosts (*done by feature 534*); MSI installs never
  self-update; a `SECURITY.md` support policy instead of an ESR branch
  (latest MINOR supported, security/data-loss fixes as PATCH, the previous
  MINOR for 30 days — releases come every ~2 weeks, so an LTS line is not
  sustainable for one maintainer; *done by feature 533*); an "For administrators" section in every
  release note (policy/ADMX, installer switches and exit codes, network
  endpoints, configuration migration, plug-in interface, minimum OS, known
  issues); a rollback statement (all installers stay published; uninstall,
  install the older version, import exported settings); later a static
  update manifest on a CDN instead of `api.github.com`.
- **Certificate renewal**: the update check pins thumbprints
  (`salupdinstall.h:200-202`); the renewed certificate's thumbprint must ship
  one release **before** it signs anything, or every installed copy refuses
  the new installer. The certificate (Certum "Open Source Developer",
  `CN=Open Source Developer Pavel Stupka`) expires 2027-08-03. *Feature 535*:
  the dated steps and the procedure for a stolen key are in
  `backlog/RELEASE.md`, *Standing dates*; what administrators change is in §9.1.
- winget: `PavelStupka.TandemCommander`, InstallerType `inno`, machine scope
  (`tools/winget/templates/installer.yaml.in`); open items
  `winget-manifest-fixes-from-072-audit`, `winget-per-user-scope-entry`.
  Intune's "Store app (new)" uses only the `msstore` source; community
  packages need a Win32 app wrapping winget or tools such as Winget-AutoUpdate.

## 9. Security review

Ordered by how likely a corporate security review flags it.

1. **Vendored libraries**: bzip2 1.0.6 in the core (`common/dep/bzip2/bzlib_private.h:39`,
   `src/salbzip2.cpp`) and 1.0.5 in TAR (`plugins/tar/bzip/bzlib_private.h:39`)
   **lack CVE-2019-12900** (`decompress.c:289-290` checks only `nSelectors < 1`;
   the array holds 18002, `bzlib_private.h:125,257`) — a crafted `.bz2` /
   `.tar.bz2` writes past a heap array; TAR also lacks CVE-2010-0405. *Done by
   feature 471: one vendored bzip2 1.0.8 for the core and TAR (`common/dep/bzip2/readme.txt`).* zlib
   1.2.11 (`common/dep/zlib/zlib.h:40`, CVE-2018-25032; CVE-2022-37434 not
   reachable), SQLite 3.28.0 (`utils\sqlite.dll`, only for the Google Drive
   database, `shiconov.cpp:58-93`), libssh2 "1.11.1_DEV" (unmatchable by
   scanners). *Done by feature 532: zlib 1.4, SQLite 3.55.0, libssh2 as the
   1.11.1 release.* 7-Zip 26.03 lacked the
   security fixes of 26.04-26.06. *Done by
   feature 553; the engine is 7-Zip 26.06.* unrar is off.
2. **No `SECURITY.md`, no SBOM, no advisory channel** (*`SECURITY.md` and the
   advisory channel done by feature 533; the maintainer switches private
   reporting on in the repository settings*); `doc/third_party.txt`
   lacks versions for md4c and the Code Viewer bundle (SQLite's was added by
   feature 532); nothing tracks CVEs of vendored code. *Done by feature 560:
   the list `tools/sbom/components.json`, a CycloneDX SBOM attached to every
   release, a weekly check against NVD and OSV (`.github/workflows/vulnerabilities.yml`).*
3. **Mark of the Web is not propagated** (*done by feature 554 for everything
   unpacked or opened from an archive, always, without a policy of ours;
   Windows' own SaveZoneInformation setting is honoured; FTP/SFTP downloads
   and Git checkouts stay open*). As found: `Zone.Identifier` appears only in
   the stream-ignore list (`fileswn6.cpp:1898`) and a ZIP comment
   (`plugins/zip/add.cpp:1112`); no `IAttachmentExecute` / `IZoneIdentifier`;
   the 7-Zip plug-in does not use 7-Zip's zone mode. Files extracted from a
   downloaded ZIP/7z/TAR/CAB/ISO — also files opened from an archive through
   the disk cache — lose the internet zone, so Office Protected View, the
   "block macros from the internet" policy and SmartScreen are skipped.
   Explorer, 7-Zip (22.00+) and WinRAR propagate it. Plain copy keeps it
   (`worker.cpp:2370`) unless *Ignore ADS*. FTP/SFTP downloads and Git
   checkouts get no mark either.
4. **DLL search order**: no `SetDefaultDllDirectories` / `SetDllDirectory("")`
   in the core (only `tcgitaskpass.cpp:453` with `/DEPENDENTLOADFLAG:0x800`);
   the current directory follows the panel (`fileswn3.cpp:157`); bare-name
   loads of `mapi32.dll`/`msoemapi.dll` (`mapi.cpp:28-34`), `cldapi.dll`
   (`shiconov.cpp:1204`), `mscoree.dll` (`peviewer/pefile.cpp:2526`);
   plug-ins through plain `LoadLibraryW` (`common/salfileio.cpp:266`). *Done
   by feature 560: libraries of Windows come from System32 only, ours by full
   path; the program's folder, the current folder and PATH are not searched
   (`src/common/saldllpath.h`, `tools/check_dll_loads.py`).*
5. **Signing identity**: individual Certum certificate (`O=Open Source Developer`
   — rules and renewal: §9.1; SmartScreen reputation is per
   certificate). *Feature 535*: the text of every GitHub release from the one
   after 0.6.1 carries the SHA-256 of both files (`release.py body`).
6. **Hardening flags**: no `/CETCOMPAT` on any of 27 binaries; no `/Qspectre`,
   `/sdl`; `fcremote.exe` without CFG and `/GS` (`fcremote_base.props:13,21`).
   *Done by feature 560 except `/sdl`; `/Qspectre` is the compiler option, without
   Visual Studio's Spectre-mitigated libraries.*
7. **Saved passwords**: see §6.2.
8. **App control and Defender**: child processes `fcremote.exe`,
   `tcgitaskpass.exe`, `git.exe`, external archivers; the ASR rule "block
   executables unless they meet prevalence" may hit new builds; Controlled
   Folder Access needs `tandemcommander.exe` allowed; the portable ZIP itself
   is unsigned (its content is signed).
9. **Provenance**: releases built and signed on the maintainer's workstation;
   no attestation, no `/Brepro`. *Feature 535*: the server builds the unsigned
   Release tree on every push to `main` and every pull request, and all actions
   are pinned by commit (`tools/check_workflow_pins.py`). Attestations need a
   release built on the server, i.e. cloud signing.
10. **Crash reports**: plain text in `%LOCALAPPDATA%\Tandem Commander`,
    never uploaded or deleted; contain paths, command line, memory excerpts,
    drive and share mappings (`PRIVACY.md:256-269`).
11. **WebView2 SmartScreen off** (`PRIVACY.md:549`) — justified (local
    content); expect the question.

### 9.1 Publisher rules for AppLocker and App Control (WDAC)

Read from the files of 0.6.1 on 2026-12-23 (feature 535) with
`Get-AppLockerFileInformation` and `New-CIPolicyRule -Level Publisher`; the
rules themselves were not enforced on a test machine. Text for the administrator
guide, once its home is decided.

**AppLocker**

| Field | Value |
|-------|-------|
| Publisher | `O=OPEN SOURCE DEVELOPER, L=TÁBOR, S=JIHOČESKÝ KRAJ, C=CZ` |
| Product | `TANDEM COMMANDER` (installer, program, plug-ins, `english.slg`; **empty** in the translated language modules) |
| File name | e.g. `TANDEMCOMMANDER.EXE`, `ZIP.SPL`; empty in the installer |
| Version | the file's own: the program 0.6.1.200, the ZIP plug-in 1.4.0.200, the installer 0.0.0.0 |

- The publisher holds **no CN**. `O=Open Source Developer` is what Certum writes
  for every such certificate, so the publisher alone also matches another holder
  from the same town. Restrict the rule to the product `TANDEM COMMANDER`;
  the translated language modules then need a rule of their own (path or hash) where DLL rules
  are on.
- A minimum version is of no use for the installer: its version reads 0.0.0.0.

**App Control (WDAC)**, level *Publisher*

| Field | Value |
|-------|-------|
| Signer name | `Certum Code Signing 2021 CA` |
| CertRoot (TBS) | `FE3E46CAAE9B3738657E194D23BEC1433CE0F8C8C83136E6563C6DDEE64F58865A267B30A81D5114F3CC6D23A301B03F` |
| CertPublisher | `Open Source Developer Pavel Stupka` |

The same rule covers the program and its plug-ins. The Microsoft runtime DLLs in
the folder (`vcruntime140*.dll`, `msvcp140.dll`, `concrt140.dll`) keep Microsoft's
signature and need Microsoft's rule.

**What a renewal changes**

| Rule | Same subject, same issuing CA | Otherwise |
|------|------|------|
| AppLocker publisher | nothing | a changed `O`, `L`, `S` or `C` needs a new rule |
| WDAC publisher | nothing | a changed `CN` or issuing CA (its TBS hash) needs a new rule |
| By certificate (WDAC *LeafCertificate*, a thumbprint) | a new rule | a new rule |
| By file hash | a new rule with every version, always | the same |

Keep the old rule while versions signed with the old certificate are installed.
After a stolen key, deny the old **leaf certificate** in App Control (level
*LeafCertificate*, TBS hash
`C2D6B3BBE3DC8A4F212F19B03B05786C10EE5BCE23DED07440AA0C93A6132E6C`), never the
publisher, which the new certificate shares. AppLocker has no rule by
certificate: there only the publisher with a minimum file version tells the
releases apart.

## 10. Multi-user, RDS, AVD, Citrix, FSLogix

| Risk | Finding | Evidence |
|---|---|---|
| High | Updates on shared hosts (§8); Restart Manager cannot close another session's copy → exit 5 and rollback for a deployment that does not drain the host | `setup/tandemcommander.iss:127-135`, `RmShutdown` docs |
| High | A UI language without a shipped `.slg` (Polish, Italian, Swedish, Japanese…) shows a modal language selector before the main window; Cancel exits. On mandatory / non-persistent profiles: at every logon. The language is read before `config.reg`, so an admin cannot preset it. The 245 import offer appears once per fresh profile where an old Salamander configuration exists. | `salamdr1.cpp:4299-4353`, `dialogs2.cpp:1011-1057`, :4954-4957 |
| Medium | `Global\TandemCommanderLoadSaveRegistry_<SID>` with an Everyone descriptor: another user on the same host can create it first; `Enter()` waits forever → the program hangs at start. Same pattern: `FirstInstance` (TEMP cleanup skipped), `LegacyCfgSession`. *Done by feature 473: the three objects live in a private namespace bounded by the user's SID; the lock's wait asks Retry / Cancel after 20 s.* | `dialogs4.cpp:197-219,243`, `tasklist.cpp:381`, `mainwnd2.cpp:1072` |
| Medium | `config.reg` re-imported at every start (§5.2) | `salamdr1.cpp:3824-3833` |
| Medium | System-DPI-aware only (no PerMonitorV2): blurry on mixed-DPI RDS and reconnects | `src/manifest.xml`; only WebView2 hosts switch (`webhost.cpp:43-72`). *Done by feature 536: the main window, Find, the internal viewer, the dialogs and progress windows are per-monitor v2 and follow a change; windows a plug-in opens on its own thread (File Comparator, PictView, FTP logs, …) stay system aware - the right size, but blurry on a monitor whose scaling differs from the one at sign-in.* |
| Low | Main thread `ABOVE_NORMAL` on shared hosts; a WebView2 process tree kept per user; a failed HKCU write shows a box per value | `salamdr1.cpp:4097`, `webkeeper.cpp`, `regwork.cpp:65,232` |

- **Per-user state**: HKCU (roams); `%LOCALAPPDATA%\Tandem Commander`
  (WebView2 tens of MB, `Updates\`, crash reports, Git credentials) —
  recommend excluding `WebView2` and `Updates` from FSLogix containers;
  `%APPDATA%\Tandem Commander` (import backups, export default); `%TEMP%`
  disk cache. Nothing in ProgramData; no writes into Program Files.
- **Kernel objects**: the process list, copy-hook memory, update-check mutex
  and File Comparator channel are session-local (correct); Git Client pipes
  use PID + random name and `PIPE_REJECT_REMOTE_CLIENTS`.
- **ARM64**: no native build; the x64 build runs emulated; an ARM64 Explorer
  could not load `salextx64.dll`.

## 11. Fit with the project

- **Constitution** (`.specify/memory/constitution.md` v4.0.0):
  - I Build reproducibility — the MSI is built by `build.cmd` (`msi`, `dist`);
    clarify that installer toolchains are pinned prerequisites outside the
    vendoring rule.
  - II Backward compatibility / identity — three new permanent identities
    (policy root, ADMX namespace, UpgradeCode); policies are absent by
    default, so the opt-in rule holds; `config.reg` keeps its meaning.
  - IV Windows commitment — "Windows 11 and newer" is the biggest fit
    problem: corporate RDS/VDI hosts commonly run Server 2019/2022 (Windows
    10 based) and Windows 10 Enterprise LTSC is widespread; Server 2025 is
    Windows 11 based. Ties to `decide-windows-version-floor`.
  - V Plug-in architecture — blocking at load time needs no ABI change; a
    policy query service is append-only (interface 112, contract).
  - VI UI consistency — the "managed" marker follows the dialog house style
    and both themes; a lock icon needs a Fluent 2 file and a dark variant
    (`check_iconset.py`, 416).
- **Standing rules affected**: "configuration only through
  `SalamanderConfigurationRoots[0]`" (343) needs a stated exception for the
  policy reader; `check_portable_regsites.py` markers; the two-stage `.slt`
  refresh for every new string; `PRIVACY.md` in the same change (its scope
  line names the program, installer and portable ZIP — the MSI joins; what
  the MSI writes; policies that change network behaviour);
  `backlog/RELEASE.md` and `release.py artifacts` (MSI, policy templates);
  winget.
- **Admin documentation** has no home yet (no manual ships; the website's
  sources are not in this repository; the README holds the silent-install
  section).
- **Nothing earlier**: no backlog item, decision, rejection or spec touched
  MSI, ADMX, Intune or Configuration Manager before this analysis.

## 12. Roadmap (phases)

- **Phase 0 — decisions and quick wins** (independent of MSI and GPO):
  the decisions of §13; bzip2 fix and dependency updates; `SECURITY.md`;
  notify-only updates for non-administrators and multi-session hosts (*done, 534*); the
  language fallback without a dialog; hardening flags; Inno fixes and a
  deployment guide for today's installer; the certificate-renewal plan.
- **Phase A — policy foundation** (works for Inno and portable too): reader
  and funnel overlay; update policies; ADMX/ADML generator and check;
  managed UI and diagnostics; administrator guide; Explorer policies
  completed.
- **Phase B — MSI**: WiX build; coexistence with Inno and the updater;
  release integration; install matrix in a VM / Windows Sandbox.
- **Phase C — feature control and hardening**: plug-in governance; Mark of
  the Web; DLL search order; password protection; credentials /
  configuration / execution policies; machine defaults for new profiles;
  shared-host fixes; SBOM and CVE check; ADML translations.
- **Phase D — reach**: catalogue listings; release provenance; PerMonitorV2.

## 13. Decisions for the maintainer

1. MSI toolchain: WiX v7 (accept the OSMF EULA) or WiX v5; vendored nupkg
   with a local feed or the extracted `wix.exe`.
2. MSI scope (per machine only?) and coexistence with an Inno install
   (refuse or migrate; the reverse guard in Inno).
3. *Decided 2026-12-25 (option A), recorded in `policy-layer-foundation`.* The policy root (permanent): `Software\Policies\Tandem Commander`? HKLM
   only or also HKCU? Mandatory only or also recommended? A malformed value:
   ignored or most restrictive? Start-only with a restart note, or live?
   Does the portable edition honour policies, and is `DisablePortableEdition`
   offered?
4. *Decided 2026-12-25 (option A: Windows 11 and Server 2025).* Supported platforms: Windows 11+ only, or also Server 2022/2025 and
   Windows 10 LTSC (constitution IV).
5. *Decided 2026-12-21 (option A), done by features 533 and 534.* Update default for managed installs (`sulOffer` → notify-only for
   non-administrators and multi-session hosts?); MSI installs never
   self-update?; the support window (latest MINOR, or +30 days).
6. *Decided 2026-12-25: always, without a policy.* Mark of the Web: propagation as the default behaviour (a security fix in
   itself) or only by policy.
7. *Decided 2026-12-25 (option A: by policy only), recorded in `plugin-governance-enforcement`.* Plug-ins: install-folder-only by default even without policy; signature
   check in the program or rely on WDAC; `.slg` as data; interface 112.
8. *Decided 2026-12-25 (option A: `docs/admin/`).* Where the administrator guide lives: the website, an in-repository
   `docs/`, or the manual (ties to `help-contents-fails-no-manual-shipped`).
9. *Decided 2026-12-25 (option A: Windows Sandbox first).* Test infrastructure: VM, Windows Sandbox, an Intune test tenant, a test
   domain; who runs the elevated rows.

## 14. Not measured (needs a probe or a person)

- A SYSTEM-context silent install (Inno and MSI) while the program runs in a
  user session: close and restart behaviour.
- A standard user on a per-machine install at the default update level.
- Presetting `Settings\Update Check` before the first start and its effect
  on `MigrateConfigurationRoot` / fresh-configuration detection (343).
- Removing an MSI plug-in feature after the user loaded that plug-in.
- AppLocker DLL rules on `.spl` / `.slg`.
- The U+F000 list separator in OMA-URI values.
- Whether the shell enforces `NoControlPanel` / `NoSecurityTab` for our calls.
- `DisableCMD = 2` with `cmd /C` and `/K`.
- Total Commander's exact `RestrictInterface` values (forum sources only).

## 15. Sources

- Intune custom ADMX import (limits, en-US only, replace procedure):
  https://learn.microsoft.com/intune/intune-service/configuration/administrative-templates-import-custom
- Win32 app ADMX ingestion (restricted keys, OMA-URI):
  https://learn.microsoft.com/windows/client-management/win32-and-centennial-app-policy-configuration
- ADMX-backed policies: https://learn.microsoft.com/windows/client-management/mdm/understanding-admx-backed-policies
- Policy refresh message: https://learn.microsoft.com/previous-versions/windows/desktop/Policy/receiving-a-policy-refresh-message
- RegisterGPNotification: https://learn.microsoft.com/windows/win32/api/userenv/nf-userenv-registergpnotification
- ADMX schema (MS-GPREG Appendix B): https://msdn.microsoft.com/library/6e10478a-e9e6-4fdc-a1f6-bdd9bd7f2209
- Access denied on `Policies\Microsoft`: https://patchmypc.com/blog/admx-ingestion-and-access-denied-0x80070005/
- WiX OSMF FAQ: https://docs.firegiant.com/wix/osmf/faq/ ; release notes: https://docs.firegiant.com/wix/whatsnew/releasenotes/
- MSIRESTARTMANAGERCONTROL / MSIRMSHUTDOWN:
  https://learn.microsoft.com/windows/win32/msi/msirestartmanagercontrol ,
  https://learn.microsoft.com/windows/win32/msi/msirmshutdown
- RmShutdown (sessions): https://learn.microsoft.com/windows/win32/api/restartmanager/nf-restartmanager-rmshutdown
- Intune LOB apps: https://learn.microsoft.com/intune/app-management/deployment/add-lob-windows
- winget manifest: https://learn.microsoft.com/windows/package-manager/package/manifest ; pinning:
  https://learn.microsoft.com/windows/package-manager/winget/pinning
- Enterprise App Management: https://learn.microsoft.com/intune/app-management/deployment/enterprise-app-management
- Patch My PC requests: https://docs.patchmypc.com/patch-my-pc-publisher/manage/about-tab/application-request
- AppLocker default rules: https://learn.microsoft.com/windows/security/application-security/application-control/app-control-for-business/applocker/understanding-applocker-default-rules
- GitHub REST rate limits: https://docs.github.com/rest/using-the-rest-api/rate-limits-for-the-rest-api
- PowerToys Group Policy: https://learn.microsoft.com/windows/powertoys/grouppolicy
- VS Code enterprise policies: https://code.visualstudio.com/docs/enterprise/policies
- Windows Terminal Group Policy: https://learn.microsoft.com/windows/terminal/group-policy
- Firefox policy templates: https://mozilla.github.io/policy-templates/ ; OMA-URI examples:
  https://mozilla.github.io/policy-templates/oma-uris
- Edge policy configuration: https://learn.microsoft.com/deployedge/configure-microsoft-edge
- WinSCP administration: https://winscp.net/eng/docs/administration
- KeePass enforced configuration: https://keepass.info/help/kb/config_enf.html
- Greenshot configuration: https://getgreenshot.org/faq/what-is-the-best-way-to-control-greenshots-configuration-at-install-time/
- Total Commander installer: https://ghisler.ch/wiki/index.php/Installer ; ini settings:
  https://ghisler.ch/wiki/index.php/Ini-settings
- Notepad++ MSI (8.8.8): https://notepad-plus-plus.org/news/v888-released/
- GPLv2 FAQ (internal use): https://www.gnu.org/licenses/old-licenses/gpl-2.0-faq
