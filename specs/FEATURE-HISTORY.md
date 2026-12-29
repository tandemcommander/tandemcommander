# Feature History — per-feature notes

What each feature changed, why, the traps it met and where its evidence
lives. These notes were the *Recent Changes* section of `CLAUDE.md` until
2026-10-09; they were moved here unchanged so that they are no longer loaded
into every session. `CLAUDE.md` keeps only the rules that follow from them.

**How to use this file**

- Do not read it whole (about 145 KB). Find the feature by number —
  search for `^- NNN-` — or by area in the index below, and read that entry.
- An entry is a summary. The full record is in `specs/NNN-*/` (`fix-log.md`,
  `closing-report.md`, `research.md`, `contracts/`, `probe/`).
- **New features add their entry at the end of this file**, not to
  `CLAUDE.md`. Only a rule that must change how *future* work is done gets one
  line in `CLAUDE.md` § *Standing rules*.
- Entries describe the state when the feature closed. Later features may have
  changed it (noted where known); open items are tracked in the backlog
  `backlog/BACKLOG.md` (since 242; entries before it cite the retired
  `specs/NEXT-WORK.md`, kept in git), user-visible changes per version in
  `CHANGELOG.md`.

**Index by area** (feature numbers)

| Area | Features |
|------|----------|
| Build, signing, installer, winget, CI | 002, 050, 072, 077, 080, 091, 428, 441, 443, 447, 456, 496, 535, 560, 568 |
| Backlog and project tooling | 242, 243, 247, 265, 342, 344, 371, 411, 412, 414, 415, 419, 426, 429, 435, 437, 438, 439, 470 |
| Releases and pre-release reviews | 056, 068, 243, 343, 533 |
| Translations (pipeline, policy, pins) | 038, 039, 055, 409, 462 (Git terminology, access-key clashes), 517 (popup and string identity, menu check), 549 (Chinese, Russian, Ukrainian; layout measured with the real fonts, plural rule, Chinese access keys); string additions in 084, 101, 106, 123, 420, 421, 551 (names in the language list) |
| Rebrand, identity | 046 |
| Encoding: UTF-8 / WTF-8 contracts, names, dialogs, titles | 052, 058, 066, 068, 069, 075, 092, 093, 100, 101, 121, 248, 256, 261, 264, 283, 289, 300, 379, 381, 397, 398, 445, 446, 453, 464, 465, 519, 520, 521, 522, 526, 527, 530, 546 |
| Long paths, buffers | 088, 095, 097, 098, 121, 251, 259, 270, 274, 276, 280, 286, 291, 293, 295, 298, 299, 301, 304, 305, 311, 315, 380, 386, 389, 392, 468, 469, 498, 516, 518, 523 (whole-program regression suite), 524, 525, 528, 529, 542, 545 |
| Data-loss guards (same file, links, safe replace, pack over source) | 098, 099, 103, 105, 106, 107, 119, 249, 253, 263, 268, 272, 281, 292, 294, 296, 297, 343, 390, 391, 406, 433, 539, 545, 559 |
| Archives in the core, disk cache, external archivers | 084, 095, 096, 097, 108, 109, 112, 144, 252, 260, 273, 275, 306, 308, 309, 310, 316, 317, 318, 319, 321, 325, 326, 327, 328, 329, 330, 331, 332, 333, 334, 335, 336, 337, 338, 339, 340, 349, 350, 351, 352, 353, 354, 355, 356, 357, 358, 359, 360, 361, 362, 363, 364, 365, 366, 367, 368, 369, 370, 377, 378, 382, 383, 393, 394, 395, 396, 400, 401, 402, 403, 471, 475, 478, 479, 484, 488, 492, 499, 500, 501, 502, 505, 509, 554, 555, 559, 561 |
| ZIP plug-in | 086, 094, 106, 110, 113, 119, 271, 290, 320, 399, 480, 481, 490 |
| 7zip plug-in (engine 26.06, RAR) | 087, 089, 093, 113, 553 |
| Plug-in interface 107/108/109/110/111/112/113/114, closing for an update (Restart Manager) | 080, 088, 118, 121, 245, 428, 432, 449, 527, 528, 548, 562 |
| Git Client plug-in (window, Git engine, operations, Undo, LFS, progress window, New Tab page, sidebar, repository lock, tab order and drag) | 449, 451, 452, 455, 457, 458, 459, 460, 461, 462, 463, 466, 483, 503, 504, 507, 508, 510, 545 |
| WebView2 viewers (Markdown, Code) | 081, 085, 262, 314, 408, 424, 430, 450, 497 |
| Privacy and security | 083, 085, 086, 090, 123, 420, 421, 422, 467, 473, 495, 533, 534, 543, 554, 555, 557, 558, 560 |
| FTP / SFTP | 051, 056, 085, 090, 094, 099, 116, 121, 258, 269, 277, 279, 288, 303, 323, 341, 345, 347, 348, 384, 385, 410, 476, 477, 487, 529, 531, 532, 538, 541, 550 (dark wait windows), 564 |
| PictView | 105, 111, 120, 267, 427, 440, 485, 511, 537, 545 |
| Undelete | 114, 115, 148, 324, 489, 491, 506, 559 |
| File Comparator, Renamer, Database Viewer, Checksum, Disk Map, RegEdit | 102, 104, 117, 118, 121, 143, 147, 254, 257, 266, 278, 287, 387, 388, 427, 474, 482, 486, 494, 513, 514, 529, 540, 545 |
| Display scaling (per-monitor DPI), interface font, text size of Windows | 536 (viewers: 424), 570 |
| Crash reporting, antivirus findings | 077, 079 |
| Cloud status icons | 058, 059 |
| Panel Tree view (Alt+1: tree rows, root, empty-folder look, refresh pause, twins) | 454, 565 |
| User-facing features (Command Shell, panel tabs, new version check, quick search filter, settings import, network drive names, UNC share lists) | 071, 078, 123, 244, 245, 246, 284, 285, 312, 313, 346, 372, 373, 374, 375, 376, 404, 405, 407, 413, 416, 417, 418, 420, 421, 422, 423, 425, 431, 442, 444, 448, 454, 512, 534, 544, 547, 548, 562 (phone panel: listing, F3, Enter, thumbnails), 563, 566 (Dark: flash of Configuration), 567 (name of the 8.3 column) |

## Feature notes

Order is the order in which the entries were written (roughly chronological;
a few early ones are out of sequence).

- 002-msvc-x64-build-script: Added Windows Batch script (.cmd) + MSBuild (from VS2022), vswhere.exe
- 038-translations-build-integration: 12 shipped languages (English + 10 existing + new machine-translated Ukrainian) x 20 enabled modules; `.slt` import is strictly positional, so translation source is always regenerated from a current-structure English template
- 039-language-build-policy: which languages ship is now a committed policy (`enabled = on|off` in `translations/languages.cfg`), honoured by the build on every run; 3 non-Latin-script languages disabled pending a menu rendering defect, source retained
- 046-tandem-commander-rebrand: product renamed Newt Commander → Tandem Commander (`tandemcommander.exe`, registry root `HKCU\Software\Tandem Commander\0.1`, TandemCommander*/TCExten_* kernel/IPC names, tandemcommander.org, new installer AppId, new icon/artwork from `tools/brand/`); no config migration; upstream `salamand*`/`SALAMANDER_*` names retained
- 050-code-signing: on-demand release signing — `build.cmd full release sign [setup]` signs all shipped PE artifacts (exe/dll/spl/slg, ~206 files) via idempotent sweep `tools/codesign/sign_release.ps1` + compiles a signed Inno Setup installer (`setup/build_setup.cmd [sign]`, `#ifdef SIGN` in the .iss); default builds never sign (per-target hook `sign_with_retry.cmd` is a no-op unless `TC_CODESIGN=1`); Release trees no longer contain `.pdb/.lib/.exp` (redirected to `obj\` by `src/Directory.Build.targets`, cleaned + installer-excluded as safety nets)
- 052-fix-plugin-name-encoding: Plugins Manager showed mojibake names of
  not-loaded plugins in non-English UI. Root cause: `CPluginData::Name` had no
  defined encoding — CP1250 from a loaded plugin (`LoadStringA`) but UTF-8 from
  the feature-004 registry facade — and the name column used the ANSI listview
  call. Fix: plugin metadata is **UTF-8 by contract** (normalized at intake via
  `SalLegacyToU8Alloc`, see `specs/052-.../contracts/plugin-metadata-encoding.md`),
  name column renders via `SalListViewSetItemTextU8`, 15 mixed-composition
  sites converted to `LoadStrU8`, `tools/check_encoding.py` tracks the contract
  identifiers, **`build.cmd` now fails when python is missing** (guard can't be
  silently skipped). ZIP plugin renamed to literal "ZIP" in all languages
  (was machine-translated as "postal code" in cs/sk/fr/es/zh), pinned in
  `translations/ui-overrides.json`. No registry migration — stored values were
  verified intact; the defect was display-only.
- 056-prerelease-review: release gate for **0.1.2** (build 186, released
  2026-08-07). Multi-agent review (6 independent perspectives — memory,
  concurrency, network security, credentials, encoding, tooling/data — with
  adversarial verification) over the whole `v0.1.1..HEAD` delta (features
  052–055). All four code-safety perspectives judged the delta itself clean;
  the only shipped-product regression was F1 (SFTP: Duplicate on the now-transient
  Quick Connect row produced an empty bookmark — `dialogs.cpp` gates it on
  `isBookmark` like Save/Rename/Delete). Deferred, non-shipping: a dev-only
  `addrows.py` bug left the 3 disabled languages' `sftp.slt` 5 rows short (fix
  before re-enabling them); pre-existing `plugins1.cpp` fixed-buffer patterns.
  Gates G1–G9 green (full Debug+Release build, saltests 1145/0, SFTP harness
  7/7 + leak check, key-format fixtures 66/0, slt round-trip, cs+en smoke,
  version sweep). Report: `specs/056-prerelease-review/review-report.md`.
- 055-contextual-retranslation: every machine-provenance UI string outside the
  SFTP plugin (≈3,300 entries, 8 enabled languages × 19 modules) re-translated
  with usage context — the feature-051 method applied product-wide. Tooling:
  `translate.merge --redo-machine` (demotes all `machine` `.origin` entries to
  gaps; human/skip untouched by construction) + repeatable `--exclude-module`;
  `uicontext._DOMAINS` now covers all 20 enabled modules. Latent pipeline
  defects fixed: translations identical to their English were re-sent to DeepL
  on every run (match.py now trusts the sidecar), `dedupe_accelerators` was
  exponential on salamand's large menus (proper Kuhn visited-set sharing:
  >4 min → 0.3 s per language) **and rewrote accelerators inside human
  translations** (human/skip rows are now frozen obstacles), overrides that
  matched the engine's output lost their `human` provenance, contexts were
  built 16× instead of once. 20 pins added to `ui-overrides.json` (mdview
  View-menu strings across 7 languages, theme names, plugin name). Run cost
  52,728 DeepL chars; verification: provenance-scoped diff over 59,360
  entries proves human/skip entries byte-identical (0 violations); details in
  `specs/055-contextual-retranslation/run-notes.md`.
- 051-fix-sftp-keyauth-hang: fixed whole-app freeze on private-key connect. Root cause was in vendored libssh2: `_libssh2_pem_parse_memory`'s scan loops never terminate when the expected PEM marker is absent (`readline_memory` cannot signal EOF), and the WinCNG in-memory loader only understood classic RSA/DSA PEM — so an OpenSSH-container key (ssh-keygen's default since OpenSSH 7.8) spun the CPU forever on the UI thread. Patched pem.c (bounds guards, documented in `src/common/dep/libssh2/readme.txt` "Local patches"), added openssh-key-v1 RSA/ECDSA import + classic-PEM passphrase decryption to the WinCNG memory path, real libssh2 error codes on key-load failures. Plugin side: connect runs on a worker thread with a cancellable wait window (prompts stay on the UI thread via a `cpHostKey`/`cpPassphrase`/`cpPassword` retry handshake), the socket stays non-blocking so libssh2's timeout is actually enforced, key-format gate rejects PKCS#8/ed25519/.ppk up front, error classification by code (not message substrings), password fallback on a server-rejected key, dead-transport detection + reconnect, cancellable F3 download. Test harness reworked onto the product's `publickey_frommemory` path with a hang watchdog (`test/run_keyauth.cmd`, 7 scenarios) plus key-format fixtures in `test/build_and_run.cmd`
- 058-fix-cloud-status-icons: three feature-004 regressions-by-omission
  garbled the UTF-8 panel path in code still treating it as ANSI, breaking
  every folder whose path contains non-ASCII characters (e.g. Google Drive's
  `G:\Můj disk`): no cloud sync-status overlay badges (icon-reader wide
  prefix converted via CP_ACP, `fileswn1.cpp`), generic file icons
  (`SHILCreateFromPath` CP_ACP, `geticon.cpp`), and silently dead
  auto-refresh causing a busy-cursor re-list on every window activation
  (ANSI `FindFirstChangeNotification` in `snooper.cpp`, 3 sites). All three
  converted to the house pattern `SalU8ToW`/`SalU8ToWAlloc` + CP_ACP
  fallback (legacy plugin callers of `GetFileIcon` keep working); new W
  overload in the HANDLES layer. The provider was never the trigger — ASCII
  OneDrive paths worked all along. Contract:
  `specs/058-fix-cloud-status-icons/contracts/path-encoding-icon-pipeline.md`.
- 066-fix-surrogate-filenames: files with unpaired UTF-16 surrogates in the
  name (legal on NTFS, e.g. `Lone<U+D800>surrogate.txt`) could not be deleted,
  copied, moved, renamed or viewed — the feature-004 intake
  (`SalConvertFindDataW`) substituted U+FFFD on the strict-conversion failure,
  so every operation recomposed a nonexistent path. Fix: the house converter
  pair `SalWToU8`/`SalU8ToW` is **WTF-8** — `SalWToU8` is total (a lone
  surrogate encodes as its 3-byte sequence `ED A0 80..ED BF BF`), `SalU8ToW`
  additionally accepts exactly those sequences and still rejects every other
  malformed input (the "valid UTF-8, else ANSI" heuristics depend on that);
  byte-identical to UTF-8 for all valid Unicode names. Display
  (`SalU8ToWDisplay`, `CStaticText::SetText`) decodes to the true unit
  (Explorer-parity notdef glyph). WTF-8-aware probes: registry facade both
  directions (`SalRegQueryValueExW8` read side had been *lenient* — stored
  surrogate values loaded as U+FFFD), `CopyTextToClipboardU8`,
  `SalLegacyToU8Alloc`; the F8 recycle-list build in `fileswn8.cpp` converted
  leniently and was the one residual operational site. Contract:
  `specs/066-fix-surrogate-filenames/contracts/name-encoding-wtf8.md`;
  saltests 1221/0 incl. a real-NTFS facade round trip (`TestWtf8FileOps`).
- 069-finish-encoding-fixes: implemented the contained remainder the 068 review
  handed off — **31 of its 34 confirmed findings fixed** plus D01–D05, in 11
  groups, one commit each. Three items were **already fixed** and are recorded
  verify-closed (F-P1-03 by X06/X07, F-P2-10 by X02 — it is the same site as
  F-P6-02, found twice by two perspectives — and the jump-list half of F-P1-25
  by X03), and five site references in the findings proved stale, so every task
  now begins with a "still defective at HEAD?" check. Highlights: the command
  line inserts the name you see (six lines at the sink — the control already
  writes and reads its text through the wide house helpers, so no selection
  offset, word-break callback or `WM_CHAR` unit moves; a name outside the code
  page now inserts as `?`, which needs the Unicode control of cluster B-1);
  Compare Directories, the archive-edit *Copy To…*, Explorer drops, shortcuts,
  the SFX/link/batch-wrapper operations, help and `config.reg` under an accented
  install path, `$(SalDir)`, the cloud entries (all three producers — the
  "OneDrive-specific" framing was refuted), the external archivers (**both**
  directions of the OEM boundary in one change, because they cancelled each
  other), volume/subst/label information with the Drive Information template
  (one commit — two of its rows render correctly *only* while their arguments
  stay code-page bytes), shares, the viewer's default conversion and caption,
  and the ZIP overwrite line. Two fixes were made **differently from the
  finding's own suggestion** after tracing the consumers: `CCodeTablesData::Name`
  is *not* re-encoded (those bytes reach plugins through
  `EnumConversionTables`, and `dbviewer`/`filecomp` persist them), so the
  viewer's stored default is repaired in the lookup instead; and the help chain
  moves as a whole (producer + search + `HtmlHelpW`), with the wide help call
  guarded because `dwData` may carry an ANSI topic/keyword/`HH_FTS_QUERY` from a
  plugin. New shared helpers: `SalU8TrimIncompleteTail` (drops a *torn* trailing
  UTF-8 sequence and leaves a complete character alone — the obvious version of
  this eats an accented last character) and `SalU8ToOEM`/`SalOEMToU8` for the
  archiver console boundary. Guard: `signed-char-name-byte` retired (its premise
  is void under `/J`) in favour of `acp-byte-table-on-name`, which is now the
  cluster B-2 work list (33 hits); `acp-title-seed` added and proven; strict
  stays `TOTAL: 0`, draft 183 → 148. saltests 1257 → **1289**. Plugin ABI
  untouched (interface 106). **Process**: four independent regression reviews,
  **two REJECTED** and corrected — a progress title blanked in five languages,
  and a half-converted chain that would have made the shell copy a stray
  `DROPFAKE` folder because the ANSI shell extension could not recognise the
  name. Deferred with written reasons, not dismissed: the five systemic clusters
  B-1–B-5, nine named sites (incl. `icncache.cpp`'s icon location and the
  DROPFAKE pair), and six newly found defects — the first of which,
  `codetbl.cpp:873`, is a one-byte buffer overflow and should be fixed first.
  Handoff: `specs/069-finish-encoding-fixes/REMAINING-WORK.md`; record:
  `closing-report.md`.
- 068-encoding-regression-review: product-wide review of encoding handling
  (the whole core, not one release delta) after feature 067 showed a defect in
  a surface earlier features were believed to cover. Seven charted perspectives
  inventoried 2,529 candidate sites across 8 boundaries; **76 findings raised,
  60 confirmed** by independent refute-first verifiers (8 refuted, 4 latent,
  2 by-design, 2 withdrawn). **9 fixes**, each accepted by a third agent that
  did not write it: command-line stack overrun (261-byte buffer vs a 765-byte
  name), taskbar jump list (ANSI `IShellLink` → mojibake *and* wouldn't open),
  per-drive remembered directory lost each restart, disk-cache/temp cleanup
  dead under a non-ASCII `%TEMP%` (incl. the `RemoveTemporaryDir` plugin
  service), rubber-band over-selection, a **regression feature 052 itself
  introduced** (`dialogs5.cpp:495`), ZIP overwrite prompt, filecomp blank
  title. Guard `tools/check_encoding.py` gains 3 strict rules (9 total), each
  **proven to fire** on a planted defect; 4 stay report-only behind deferred
  fixes; `signed-char-name-byte`'s premise is void — the product compiles
  with `/J`. saltests 1229 → **1257**. Plugin ABI untouched (no
  `src/plugins/shared/` or forwarder diff; interface 106).
  **Deferred with evidence, not dismissed** — 6 systemic clusters, each
  feature-sized: 88 of 90 dialogs are ANSI windows (non-ACP input becomes `?`
  and is *persisted* by Change Directory / Find / user menu), ACP byte tables
  behind all name comparison (`Č.txt` != `č.txt`), the undocumented UTF-8
  `GetErrorText` (~27 plugin sites; a naive sweep would *regress* FTP),
  `AlterFileName` (also drives Change Case, which renames on disk), the
  plugin-facing ANSI services (FR-009 freeze), and the remaining facade
  migration. Report: `specs/068-encoding-regression-review/review-report.md`.
- 059-fix-onedrive-syncing-badge: the sync-in-progress badge (blue arrows)
  now shows as in Explorer. Windows exposes cloud state through two
  channels; folders in a pending state are claimed by NO overlay handler
  (all seven OneDrive `IsMemberOf` return S_FALSE) — Explorer draws them
  from `PKEY_StorageProviderState` (documented "Property for the cloud file
  state icon"), which the overlay-only pipeline never read (missing since
  Open Salamander). Fix: property fallback in
  `CShellIconOverlays::GetIconOverlayIndex` — only when every handler
  declined AND the panel path is under a CFAPI sync root
  (`CfGetSyncRootInfoByPath`, cldapi.dll dynamic; `G:` letter drives are
  not CFAPI → unchanged); states {4,5,6,10} map to the synthetic overlay
  `TandemCloudSyncPending` (own icon `src/res/syncpend.ico`, generator
  `tools/brand/gen_overlay_syncpend.py`; disable-able via the existing icon
  overlay config). `GPS_DELAYCREATION|GPS_BESTEFFORT` keeps content
  property handlers from running (no hydration, no failures on malformed
  documents). Integration exposed + fixed a latent upstream RTC bug:
  uninitialized `HRESULT res` in `GetIconOverlayIndexAuxAux` when a reader
  slot is NULL. `cfapi.h` cannot be included at `_WIN32_WINNT=0x0601` —
  the two needed ABI-stable declarations are mirrored locally.
- 071-configurable-command-shell: the **Command Shell** command (`Num /`,
  `Ctrl+/`, Commands menu, toolbar button — one handler, `CM_DOSSHELL` →
  `CMainWindow::OpenCommandShell` in `src/cmdshell.cpp`) opens a user-chosen
  program: presets *Command Prompt* (default = the old `%COMSPEC%` launch,
  bit-for-bit), *Windows PowerShell*, *PowerShell 7*, *Windows Terminal*
  (`-d .`), *Git Bash*, or a *Custom* program + arguments (`$(FullPath)` = panel
  directory **without** a trailing backslash, root excepted — the User Menu
  *Initial Directory* meaning, table `CommandShellArgsExpArray` in
  `execute.cpp`; `$[ENV]`). Preset table + locate algorithm live in
  `src/common/salshell.*` behind an injectable probe (52 saltests checks with a
  fake machine; PowerShell 7 is looked up alias/MSIX first because its MSI is
  being phased out). Setting = 3 values under `Configuration` (`Command Shell
  Preset|Program|Arguments`), no config-version bump. New Configuration page
  *Command Shell* (`IDD_CFGPAGE_CMDSHELL`, `CCfgPageCmdShell`) inserted after
  *Hot Paths* — the hard-coded `mode == 3` page index in
  `CConfigurationDlg` moved 21 → 22; not-found presets are marked and refused
  on OK; empty Custom fields pre-fill from the previous preset. Encoding:
  `SalGetEnvVarU8` (wide env read) now also serves the shared `$[ENV]`
  expansion in `DoExpandVarString`; new `SafeGetOpenFileNameW` for the
  Browse button; launch errors composed from `LoadStrU8` with a Help button
  to the new manual topic `configuration_cmdshell.htm` (first help page
  authored after the rebrand: "Tandem Commander" + "© 2026 Pavel Stupka";
  the other 236 pages still carry the 2023 Open Salamander footer — a
  separate follow-up). Known/kept: `SalCreateProcess` never forwarded
  `lpTitle` (since feature 004) — untouched; Windows refuses a starting
  directory ≥ 259 chars for every program — the launcher retries with the 8.3
  form. Translations: `ui-overrides.json` pins make the page name follow each
  language's existing *Command Shell* menu term (cs "Příkazový řádek", de
  "Eingabeaufforderung", fr "Interpréteur de commandes", nl "Opdracht Shell",
  ro "Comanda Shell", sk "Príkazový riadok") and keep the corpus' formal
  register. GUI matrix (quickstart §3–§6) is a human step; see
  `specs/071-configurable-command-shell/fix-log.md`.
- 072-winget-distribution: Tandem Commander is published to the **Windows
  Package Manager** catalogue as `PavelStupka.TandemCommander` (moniker
  `tandemcommander`), so `winget install tandemcommander` / `winget upgrade`
  work - the product's first update path. The catalogue stores no binary, only
  three YAML manifests pointing at the GitHub release asset and pinning its
  SHA256, so publishing = a pull request to `microsoft/winget-pkgs`. Tooling in
  `tools/winget/`: the **templates are the source of truth** for all catalogue
  metadata (authoring comments are stripped on generation, so submitted
  manifests stay conventional - consequence: no line inside a YAML block scalar
  may start with `#`), and one entry point `publish.ps1` (Windows PowerShell
  5.1, `sign_release.ps1` tier) derives the version from
  `setup/tandemcommander.iss`, the release date **and release notes** from
  `CHANGELOG.md`, downloads the published asset, **verifies its Authenticode
  signature against `tools/codesign/codesign.cfg`**, hashes it, renders,
  `winget validate`s, and with `-Submit` hands the directory to `wingetcreate`.
  `.github/workflows/winget-publish.yml` runs the same script on
  `release: published` (pre-releases skipped) and degrades to
  generate-and-validate when `secrets.WINGET_PAT` is absent - the first
  workflow in the repository to use a secret. **No product file changes
  behaviour**: the plan called for adding `commandline` to
  `PrivilegesRequiredOverridesAllowed` in `tandemcommander.iss` so winget could
  pass `/ALLUSERS` / `/CURRENTUSER` in a silent install, plus a version gate
  keeping older releases from advertising a scope they could not honour. Both
  were **refuted by testing and removed**: Inno Setup enables the command-line
  scope switches for the `dialog` override mode too, which the installer has
  always had - a probe with the installer's exact privilege configuration
  installed per-user silently with no elevation. So `=dialog` stays (plus a
  comment: **do not narrow it, winget depends on it**), and 0.1.5 already
  offers **both** scopes. What replaces the gate is an invariant check -
  `publish.ps1` refuses to generate if that directive is missing, so the
  manifests can never advertise an install mode the installer would reject.
  `MinimumOSVersion: 10.0.19041.0` states what the binaries can run on
  (`_WIN32_WINNT=0x0601`), not the Windows 11 the project markets; winget
  refuses to install below it. `ProductCode` is the Inno key `{AppId}_is1` and
  must move with `AppId` or upgrade detection silently breaks. Real installs,
  the workflow run and the first (irreversible, public) submission are manual -
  see `specs/072-winget-distribution/quickstart.md` and `fix-log.md`.
- 075-fix-small-hardening: closed the six defects that were **recorded but not
  fixed** — the five from `069/REMAINING-WORK.md` §3 (which feature 069's own
  charter forbade it to touch, having no finding behind them) plus the Code
  Viewer test-runner note from 074. One commit per defect, each independently
  reviewed: `CCodeTables::GetCodeName` (**two** overflows, not the one recorded
  — a name of exactly the caller's buffer length wrote one byte past it *and*
  an unbounded `convert.cfg` name overran a 1024-byte stack scratch; one
  bounded `lstrcpyn` replaces both), the viewer's coding-menu default read
  before it was set, a NULL conversion name faulting inside the plugin-facing
  `GetConversionTable`, the viewer title torn mid-character on paths over 259
  bytes (the one user-visible item), the File Comparator's unbounded header
  copy, and `run_tests.cmd`'s Node-version-dependent verdict
  (`--experimental-detect-module`; detection is the default from Node **22.7**,
  not 22.12). **Plugin ABI untouched** — no `src/plugins/shared/` diff,
  interface 106, `saltests` unchanged at 1353/0 by design (contract C14: none
  of the sites is reachable from a test exe that links only `src/common/`).
  **Process, and the reason to keep it**: the independent review REJECTED the
  File Comparator fix — its walk-back ran unconditionally and ate the last
  character of an *untruncated* code-page name, reachable because
  `fcremote.exe` is an ANSI build — while the build, the tests and the evidence
  probe were all green; the same trap had been written into the *viewer title's*
  design hours earlier and simply not applied. Reviews also corrected three
  factual claims in the feature's own records. Evidence: a committed probe
  (`specs/075-fix-small-hardening/probe/`) compiling the verbatim pre- and
  post-fix bodies in canary arenas, 37 checks — its first two failures were
  fixture bugs, and after each review it gained the fixture class that would
  have caught what the reviewer found. **Still owed**: the GUI scenarios S1–S5
  and gate G6 need a person; this session could not drive the application or a
  debugger, which is recorded rather than worked around. Ships with 0.1.8;
  its changelog text is in that section of `CHANGELOG.md`.
- 077-fix-antivirus-findings: implements findings 3.2 and 3.3 of the 076
  antivirus false-positive review (`specs/076-avast-false-positive-review/`).
  **(a) The Visual C++ runtime ships application-locally**: every shipped
  module links the CRT dynamically but no release ever carried
  `vcruntime140.dll`, `vcruntime140_1.dll`, `msvcp140.dll`, `concrt140.dll`;
  on a machine without the redistributable the installer finished and the
  program failed with "VCRUNTIME140.dll was not found" (the likely "problem
  with the installation" of the user report). `build.cmd release` (full and
  incremental) now calls `src/vcxproj/copy_vc_runtime.cmd` (redist version
  from `VC\Auxiliary\Build\Microsoft.VCRedistVersion.default.txt` of the
  `vswhere`-located VS, no absolute path) and then
  `tools/check_runtime_deps.py`, a stdlib PE import-table closure check that
  fails the build if any shipped PE imports a runtime DLL missing from the
  tree root; the installer packages the tree recursively and needed no
  change. `tools/codesign/sign_release.ps1` exempts validly Microsoft-signed
  files (never re-signed, `Exempt (Microsoft): 4`) and refuses a
  runtime-named file without a valid Microsoft signature (contract:
  `specs/077-fix-antivirus-findings/contracts/signing-exemption.md`, amends
  050 section 1). **(b) The in-process kernel32 patch is gone**:
  `callstk.cpp` no longer rewrites `kernel32!SetUnhandledExceptionFilter` in
  memory (`VirtualProtect` + `WriteProcessMemory` trampoline, an inline-hook
  pattern behaviour shields flag); the filter is registered normally and
  `CallStk_ReassertTopLevelExceptionFilter()` re-registers it from the
  15-second `IDT_ADDNEWMODULES` timer (`AddNewlyLoadedModulesToGlobalModulesStore`).
  `WriteProcessMemory`/`VirtualProtect` left the import table. Verified
  twice each: builds, checker negatives, loaded-module origin
  (`probe/check_loaded_crt.ps1`), crash parity with a cdb-injected fault
  (`probe/crash_inject.ps1`, app + zip.spl; the injected thread must be the
  window-owning one, woken by `WM_NULL` after `.detach`; with a debugger
  attached the registered filter is never called), re-registration under a
  breakpoint (`probe/reassert_filter.ps1`), signing sweep + negative
  (`probe/sign_exempt_negative.ps1`), silent per-user install/uninstall,
  saltests 1353/0. **Found on the way, out of scope**: the crash-reporting
  helper loaded `dbghelp.dll` only from its own `utils\` directory, which is
  not shipped, so no minidump has ever been produced in any release (text
  report only); and an old bug report left in `%LOCALAPPDATA%\Tandem
  Commander\` made the helper offer it at start-up while the main thread
  blocked (both gone with the helper in feature 079). **Owed human step**: the literal start on a clean
  Windows without the redistributable (Windows Sandbox / VM, admin needed).
  Record: `specs/077-fix-antivirus-findings/fix-log.md`.
- 078-panel-tabs: **panel tabs** (version 0.1.8, build 192 — the feature
  that bumped the version). Design Model A:
  each panel keeps its single `CFilesWindow`; a tab is a remembered view state
  (`CPanelTab` in `src/paneltabs.*`: location in external form, view template,
  sort, filter, cursor, selection, scroll, its own `CPathHistory`); switching =
  capture -> pre-set sort/filter/view -> the **unchanged** `ChangeDir` ->
  restore, so archives and plugin file systems keep their own leave rules
  (`CHPPFR_CANNOTCLOSEPATH` reverts everything; the SFTP plugin v1 closes on
  leave and reconnects from the saved password without a prompt). Strip
  `CTabWindow` (`src/tabwnd.*`) is owner-drawn on the shared `ItemBitmap` with
  the caption palette, never takes focus, and owns its context menu; pure rules
  (title derivation incl. WTF-8, index arithmetic, record clamping) live in
  `src/common/saltabs.*` under `saltests` (1353 -> 1405). Persistence: `{Left,
  Right} Panel\Tabs\<n>` subkeys + `Active Tab`, legacy values unchanged for
  the active tab, written only with the configuration; `Configuration\Panel
  Tabs` (default 1, documented exception to the opt-in principle). Left/Right
  menus gain a *Tabs* submenu (removed while off), 21 `CM_*` ids 2860-2880,
  Ctrl+Shift+T/W/PgUp/PgDn reserved in `IsSalHotKey` (Plugins Manager refuses
  them); the Appearance page got the checkbox and its three groups moved down
  12 dialog units. Plugin ABI untouched (interface 106), no
  `THIS_CONFIG_VERSION` bump. Verified by a PowerShell GUI driver against the
  Debug build (SFTP container, archive-update prompts, accented/Chinese/lone-
  surrogate titles, 20-tab overflow, skill levels, hotkey refusal, fresh and
  0.1.7-shaped registries). **Open**: two Debug-CRT leak reports of one
  88-byte block from a plugin module unloaded before the dump (six other runs
  clean; DBWIN listener recipe in the fix-log), and one unreproduced wrong
  landing after a USB drive arrived during the archive leave prompts -
  `SwitchToTab` now brackets `ChangeDir` with `BeginStopRefresh`/
  `EndStopRefresh` like the Change Directory dialog. Translations: 12 strings x
  8 languages via `translate.merge`, pins under `_feature_078` in
  `ui-overrides.json` (de *Registerkarte*, three close-confirmation strings
  repaired by hand). Record: `specs/078-panel-tabs/fix-log.md`,
  `closing-report.md`.
- 079-remove-salmon-crash-reporter: the out-of-process crash reporter
  (`utils\salmon.exe`, `src/salmon/`, `src/salmoncl.*`, its solution project,
  dialog `IDD_SALMON_MAIN` and 41 strings) is **gone** — antivirus engines
  flagged the helper (a background process holding the main process open to
  read its memory), its upload had been off since 0.1.0 and it never produced
  a minidump (no `dbghelp.dll` shipped, 077). The application now does the two
  things the helper did for it: it names the report
  (`TC<shortver>-YYYYMMDD-HHMMSS[-n].TXT`, pure formatter
  `src/common/salbugreport.*` under `saltests`, 1405 → 1427) and creates
  `%LOCALAPPDATA%\Tandem Commander` on demand (previously a report was
  silently lost when the folder did not exist), writes the same text report
  as before (`CreateFileW`, wide path end to end), and shows the closing
  message (`IDS_BUGREPORT_SAVED` / `_NOTSAVED`, `LoadStringW` — not
  `LoadStrW`, whose critical section the crashing thread may hold) from the
  bug-report thread with a new `MessageDone` handshake in
  `CCallStack::HandleException`, inline fallback, a re-entry guard for a
  nested fault on the handling thread and a guard for a crash inside the
  bug-report thread itself; exit code stays 1. No start-up prompt about old
  reports, no `Bug Reporter` registry key access, `CProcessListItem::SalmonPID`
  is `Reserved1` (same offset, always 0) so older instances (0.1.7, earlier
  0.1.8 development builds) and this build share the
  process list; `EnableExceptionsOn64` moved into `salamdr1.cpp`. `build.cmd`
  deletes a stale `utils\salmon.exe` from older output trees (MSBuild rebuild
  cleans only projects still in the solution and the installer packages the
  tree). Translations: two-stage refresh twice; **DeepL returned the informal
  register** for de/fr/nl/es (pinned formal under `_feature_079`), and the
  merge tool's string-table identity is the *bundle ordinal*, so removing
  whole 16-id bundles displaced 46 rows per language into DeepL — repaired
  from HEAD by script, dry run 0 gaps (tooling defect recorded, not fixed).
  Verified: full Debug + Release builds, crash probe (app + zip.spl targets,
  report path in the message text, BM_CLICK dismissal, exit code 1), Task
  List Break via `tools/salbreak`, start-up probes with stale reports and a
  fresh registry (backup/restore verified key by key), signing inventory,
  runtime-dependency check. The intermittent Debug-CRT 88-byte leak at exit is
  the 078 one (dump captured, `#File Error#(84)`), not new. No version bump
  of its own — it ships with 0.1.8 (the `## [0.1.8]` section of
  `CHANGELOG.md`), plugin ABI untouched (interface 106).
  Records: `specs/079-remove-salmon-crash-reporter/fix-log.md`,
  `closing-report.md`; probes under `probe/`.
- 080-restart-manager-upgrade: **closing for an update** (Restart Manager),
  ships with 0.1.8, no version bump of its own. The backlog's diagnosis
  (*"the program does not end when the installer asks"*) was **refuted by the
  reproduction it demanded**: updates over a running 0.1.7 failed because of
  `salmon.exe` — a process without a window cannot be closed by the Restart
  Manager, which then fails the *whole* request in milliseconds without asking
  the main program; feature 079 had already removed that. The real defects,
  measured first: an installer's request (`WM_QUERYENDSESSION` /
  `WM_ENDSESSION` with `ENDSESSION_CLOSEAPP`) ran the complete *interactive*
  exit inside the question, so a running file operation or an open plug-in
  viewer (the default F3 viewer) made the installer time out after 5 s, left a
  prompt on an unattended machine, and the program exited by itself when the
  prompt was answered later; the program was not started again; upgraded
  installations kept `salmon.exe`. Fix: **decide at the question**
  (side-effect-free `CMainWindow::DecideCloseApp` → pure
  `SalCloseAppDecide`, reasons D1–D8 in `src/common/salcloseapp.*` under
  `saltests`, 1427 → 1527), **act at the instruction** by re-entering the
  existing exit handler synchronously with the global **`UnattendedClose`**
  set — every prompt site on the exit path takes its negative branch without
  showing anything (`mainwnd3/4`, `fileswn2`, `plugins1`, `finddlg1`,
  `regwork`); it is the *opposite* policy of `CriticalShutdown` and is not
  exposed to plug-ins. The branch in `WM_ENDSESSION` is selected by the
  message, not by our agreement (a forced close delivers the instruction to a
  program that declined — measured), and the one `WM_CLOSE` the Restart Manager
  sends afterwards is swallowed. Scope guard: close-app flag set, critical
  flag clear, `SM_SHUTTINGDOWN` 0 — sign-out, shutdown, critical shutdown and
  the normal exit are untouched. `RegisterRestartForUpdates()`:
  `RESTART_NO_CRASH|NO_HANG|NO_REBOOT`, command line = identity only
  (`-t`, `-i`), state through the stored configuration. **An open plug-in
  window declines the update** — closing viewer windows silently needs a
  plug-in-visible signal (interface 107), handed over in `REMAINING-WORK.md`.
  Installer: the stale helper is deleted from `[Code]` at `ssPostInstall`,
  **never via `[InstallDelete]`** — entries of that section are registered
  with the Restart Manager, which brings exit 5 back for a running 0.1.7
  (measured; comment in the `.iss`). Verified with six committed probes
  (`probe/rm_probe.ps1` performs Inno Setup's Restart Manager sequence without
  an installer; `rm_protocol_dummy.ps1` logs what the Restart Manager really
  sends): 5/5 silent updates exit 0 and restart, busy states decline in 0.0 s
  with nothing on screen, configuration saved by the unattended close equals a
  manual exit's, upgraded file list identical to a fresh install; independent
  review: no blocker, three SHOULD-FIX fixed. Traps: `Start-Process -Wait`
  waits for the process *tree* (the restarted program is Setup's descendant —
  also corrected in 072 quickstart §2b), Git Bash rewrites `/SWITCH` arguments
  into paths, Setup ignores `/DIR` while an installation with the same AppId
  exists (447 measured the opposite with Inno Setup 7: `/DIR` wins and the old
  folder keeps its files). Owed to a person: the elevated machine-wide update, a real
  `winget upgrade`, real sign-out/shutdown. Records:
  `specs/080-restart-manager-upgrade/closing-report.md`, `fix-log.md`.
- 081-mdview-shared-webhost: **one WebView2 host in the product**, ships with
  0.1.8, no version bump of its own, plugin ABI untouched (interface 106).
  Feature 070 lifted the hosting code to `src/common/webhost/` and built the
  Code Viewer on it but left the Markdown Viewer on its own 984-line copy
  (`webview.{h,cpp}`, `CMdWebHost`) — the duplication
  `architecture/11-webview2-integration.md` exists to prevent. That copy is
  **deleted**; mdview now configures `CTcWebHost`/`CTcWebKeeper` from a
  COM-free `webglue.{h,cpp}` holding only what is its own (the `doc.html` +
  `img/<n>` server with the WinHTTP consented fetch, the key map, the
  pre-065 folder janitor, the keeper's window-class identity), and the
  viewer window owns the `DocVersion` that cache-busts the document URL, as
  codeview's does. `MdKeeperArmed()` dropped (dead). The
  browser-arguments literal existed **three** times — including in
  `webkeeper.cpp`, whose comment claimed to include the one definition and
  did not — and is now `TcWebBrowserArguments()` in `webhost.cpp`, guarded by
  `rg -c "disable-features=msWebOOUI" src/` == 1. **mdview gained the shared
  host's stricter posture** with no visible change for ordinary documents:
  a content policy on the served document, downloads and permission requests
  refused, script dialogs off, the close-during-cold-start guard, the Debug
  lockdown read-back. Deliberately preserved: a broken `img/<n>` still
  answers **404**, not the host's 403. **The trap the contract now
  documents**: `TcWebResponse::Data` is read *after* `Serve` returns, so image
  bytes live in a scratch buffer owned by the callback — a vector local to the
  lambda dangles (codeview never met this; its answers outlive everything).
  Evidence: Debug + full Release builds; 29 generator assertions via the new
  `tests/mdview_htmlgen_test/build_and_run.cmd` (the `.vcxproj` was never
  committed — a gap open since 021); `check_csp_compat.py` shows the control
  document and the harness sample with **0 blocked references** under the new
  policy; `mdview_probe.ps1` 24 checks (smoke, 9 hostile fixtures, keeper
  warmth over 65 s, crash re-arm, 10 close-during-cold-start cycles,
  cross-plugin warmth from the Code Viewer); `render_diff.ps1` **0 of 729,144
  pixels differ** from the preserved pre-migration build
  `build\tandemcommander\Debug_x64_prefix081\` (**do not delete it** before
  the on-screen pass). **The independent review (no blocker, 3 SHOULD-FIX, all
  fixed) found that `CTcWebKeeper` allocated its state lazily and had no
  destructor — 88 bytes leaked per plugin per session since feature 070, even
  in a session where nothing was ever viewed** (the disarm on the unload path
  allocates it too). `sizeof` measured independently as exactly **88**, which
  matches the *"one 88-byte block from a plugin module unloaded before the
  dump"* that 078 and 079 both record as unexplained — **the most likely
  explanation of that leak, not proven**; check whether it is gone the next
  time that report appears. Also fixed: the image scratch buffer held the last
  served image (up to 64 MB) for the viewer window's life, and a comment in the
  shared keeper justified itself by a code path that does not exist. Owed to a
  person: `quickstart.md` § A–D — the network monitor over the hostile corpus,
  the *Keep the rendering engine ready* toggle, plugin unload/reload, dark
  menus. Records:
  `specs/081-mdview-shared-webhost/closing-report.md`, `fix-log.md`.
- 083-privacy-policy-winget: **`PRIVACY.md`** — the product's first privacy
  statement, written because winget moderators ask credential-storing
  packages for a `PrivacyUrl` (072 REMAINING-WORK § P0). Evidence first:
  four independent read-only inventories (main app + installer, FTP/SFTP +
  password manager, the WebView2 viewers, the other 16 plugins) plus a
  `dumpbin /imports` scan of all 26 shipped modules — only `ftp.spl`,
  `sftp.spl`, `mdview.spl` (WinHTTP, remote images after consent) and the
  exe (`mpr`/`netapi32` for network drives and shares, `wsock32` ordinal 10 =
  `inet_addr` only) import anything network-capable. The statement says the
  unflattering parts plainly: saved passwords without a Master Password are
  only obfuscated, FTP is unencrypted and FTPS unavailable, crash reports hold
  paths, the full command line and drive serial numbers (never sent), remote
  images send `OpenSalamander-mdview`, uninstall leaves all per-user data.
  Every sentence is mapped to evidence (`specs/083-…/fix-log.md` claim map)
  and was checked by an independent reviewer and a reader test. The winget
  locale template gained a literal `PrivacyUrl` to `blob/main/PRIVACY.md`
  (answers 200 only once merged and pushed); `publish.ps1` unchanged. Contact
  is the public issue tracker only, because GitHub private vulnerability
  reporting is still disabled — enabling it and adding the second contact
  line is the maintainer's step. The update rule is in *Key Facts*
  ("Privacy statement"). Defects found on the way (F1 — a password typed as
  part of an address, `ftp://user:password@host`, is saved in plain text in
  the Quick Connect, Change Directory and command-line histories — first;
  F3 — a Markdown document can open the browser without a click; F8
  withdrawn) are recorded as NEXT-WORK item 7, not fixed. The independent
  review caught two false claims in the first draft (a shell-extension
  registration that 0.1.8 never performs — the code is gated on a DLL that
  is not shipped), so cite *reachable* code, not just existing code; fixing any of them updates
  `PRIVACY.md` in the same change. No product code changed.
- 084-archiver-cleanup: **external archivers work for the first time.**
  - **What was broken.** Every external archiver operation since 0.1.0 failed
    with "Unable to execute new process ...\utils\salspawn.exe". The helper
    started every archiver, but it was built only in the `Utils (Release)`
    configuration, into `plugins\Intermediate\`, and no release ever
    contained it. Of the 12 known archivers, 7 were MS-DOS programs that
    64-bit Windows cannot run.
  - **What it is now.** The archiver is started **directly**
    (`PackRunArchiver`, `src/pack3.cpp`) in a **kill-on-close job object**,
    behind a wait window with **Cancel**. Esc cancels too; a listing honours
    the caller's "Reading list…" window instead of opening its own. The
    `salspawn` project is deleted (solution: 80 projects).
  - **Two archivers left.** Index 0 = **7-Zip console** (new, UID 13): browses
    (`7z l -slt -ba`, pure parser `src/common/sal7zlist.*`) and unpacks ARJ
    and LZH/LHA. Index 1 = **RAR (WinRAR console)**: packing only, UID 2 and
    index kept so stored `rar;r##` associations stay valid. JAR, ACE, ARJ,
    PKZIP, LHA, UC2, every DOS row, the floppy presets, the OEM column parser,
    `PackUC2List` and the ARJ/RAR5 hacks are deleted.
  - **List files.** New variable `$(ListUnicodeFullName)` gives a UTF-16LE
    list file with a BOM. 7-Zip 22.01 rejects 4-byte UTF-8 (emoji) in a UTF-8
    list. Custom entries keep their OEM/ANSI behaviour.
  - **Hiding (FR-017).** `RefreshAvailability` (at `CheckData`, the Locations
    page OK, and after Autoconfiguration; UNC paths not probed) drives three
    things: `CanBrowse` (`BuildArray` skips records of missing or
    non-browsing archivers), `CanPack` (the runtime "can pack" sites), and
    `IsPackerOffered`/`IsUnpackerOffered` (Pack/Unpack combos now map
    positions through item data).
  - **Autoconfiguration** finds 7-Zip and WinRAR through the registry and
    Program Files before any disk scan.
  - **Configuration version 106.** `PackMigrateArchiversTo106`, with pure
    decisions in `src/common/salarcmig.*`, removes entries that use a removed
    archiver's variable (edited or not, clarification Q4) and the floppy
    presets. It rewrites the untouched 0.1.8 RAR packer default, deletes the
    RAR unpacker default, adds the 7-Zip unpacker and the `arj` / `lzh;lha`
    associations, and runs once before `CheckData`.
  - **Traps the reviews caught.**
    - `PackErrorHandler` shows every ID >= `IDS_PACKQRY_PREFIX` (11101) as an
      OK/Cancel question, so error strings live in 11072-11074.
    - The default 7-Zip unpacker without `-o"$(TargetPath)"` silently
      overwrote files in the target (blocker).
    - Without `-ba` an archive comment injected fake entries.
    - On a volume without 8.3 names the archiver path went unquoted
      (`D:\Program.exe`).
    - A user command quoting the variable now expands to `""path""` and is
      normalised.
  - **Translations.** The merge tool keys string rows by bundle *ordinal*,
    so removing two bundles would have displaced 456 rows per language.
    `probe/rekey_stringtables.py` re-keys the committed `.slt` and `.origin`
    to the new bundle numbering before the merge: 15 gaps per language,
    5,696 DeepL characters, `IDS_PACKERR_EXEMISSING` pinned formal with the
    real UI names. Python TLS to DeepL needs `SSL_CERT_FILE` = certifi.
  - **RAR out of the box (stage S7) is blocked** on NEXT-WORK item 8, the
    upgrade of the vendored 7-Zip 16.04 (RAR RCE CVEs) to 25.x. The
    maintainer accepted the "unRAR restriction" licence of the RAR decoder
    already inside `7za.dll` (documented in `doc/third_party.txt`).
  - **Status.** saltests 1527 → 1647. Plugin ABI untouched (interface 106).
    The GUI probes (`probe/gui_probe.ps1`, `make_cfg_fixtures.ps1`) were
    written but **not run**, at the maintainer's request; they are owed.
    Records: `specs/084-archiver-cleanup/fix-log.md`, `inventory.md`,
    `closing-report.md`.
- 085-privacy-defect-fixes: **the privacy defects 083 recorded are fixed**
  (NEXT-WORK item 7, F1–F7; F9 left), `PRIVACY.md` updated in the same change.
  - **F1, passwords in typed addresses** never reach a history: one pure rule,
    `src/common/salurlpwd.*` (compiled into core, saltests and the FTP plugin),
    applied to the *history copy* only — never to the value the operation uses.
    Three forms: single value (part ends only at `/`; FTP accepts spaces and
    quotes in a password), command line (word ends, except a quoted URL), FTP
    address field (`SalStripAddressPassword`, the plugin passes its FS names).
    `%3A`/`%40` count. Sinks: Change Directory, Copy/Move target (core dialogs,
    and via `CSalamanderGeneral::AddValueToStdHistoryValues` for
    `CopyHistory`/`ChangeDirHistory` — no ABI change), Find *Look in*
    (`HistoryComboBox(..., stripPasswords)`), command line, FTP Quick Connect;
    histories are also cleaned after load. Location stores (Alt+F12, tabs, hot
    paths) record the FS-reported path, which never holds the FTP password.
    First review **REJECTED** (spaces/quotes kept the password) — fixed.
  - **F3**: the shared WebView2 host forwards a cancelled navigation to the
    link handler only if `get_IsUserInitiated`; because that flag is
    *transient* activation, mdview also renames raw-HTML `http-equiv` to
    `data-tc-equiv` (`htmlgen.cpp AppendRawHtml`; its first version was
    REJECTED: md4c sends a raw-HTML line break as its own call, so `=` on
    the next line bypassed it — the name is now renamed at a call's end too).
  - **F2**: mdview's fetch moved to `remotefetch.*` (no PCH, probe-buildable):
    UA `TandemCommander-mdview`, cookies + automatic authentication off, 2xx
    only. The probe's negative control showed the old code **sent an
    `Authorization` header** (Windows logon) on a 401 Negotiate/NTLM.
  - **F4/F5**: one environment-options builder for host and keeper
    (`webenvopts.h`), `IsCustomCrashReportingEnabled = TRUE`; mismatched
    options make the later environment fail (per Microsoft, not measured), so a
    0.1.5–0.1.8 instance running at the
    same time cannot share the engine (viewer says "engine unavailable").
  - **F6** `BCryptGenRandom` salts; **F7** SFTP cancelled Master Password prompt
    no longer saves a scrambled secret (FTP parity).
  - Found, not fixed: the ZIP plugin's AES salt still uses `rand()` (NEXT-WORK
    item 7). saltests 1647 → 1816, htmlgen 29 → 38. GUI steps owed
    (`quickstart.md` G1–G6). Records: `specs/085-privacy-defect-fixes/fix-log.md`.
- 086-zip-aes-salt: **encrypted ZIP archives get unpredictable salts.** The
  ZIP plugin's AES salt (`add.cpp`) and the random bytes of each ZIP 2.0
  header (`crypt.cpp CryptHeader`, 10–11 of its 12) came from `rand()` seeded once per run with
  time ^ pid — predictable (one guessable 32-bit seed), repeated only across
  runs with an equal seed. Both, and the core password manager (085 F6), now
  use **`SalGenRandom`** in the header-only `src/common/salrandom.h`
  (`BCryptGenRandom`, links `bcrypt.lib` by pragma) — header-only because the
  ZIP project cannot compile a shared `.cpp` from `src/common` (its sources
  find `precomp.h` beside themselves). New security-relevant random bytes
  MUST come from it. Format unchanged; old archives keep their salts. SFX
  archives cannot use AES (`add_del.cpp:112`). saltests 1816 → 1829; probe
  `specs/086-zip-aes-salt/probe/zip_salts.py` (self-test against 7-Zip); GUI
  round trip owed (`quickstart.md`). Records: `specs/086-zip-aes-salt/fix-log.md`.
- 087-7zip-2603-rar: **the 7zip plugin runs on 7-Zip 26.03 and reads RAR.**
  - **Engine** (`src/plugins/7zip/7za/`, pristine 26.03 subset + one patch):
    only 7z, RAR (1.5-4) and RAR5 (3 formats; 16.04 had 53), built from the
    upstream `Format7z` bundle plus the RAR set. The one local patch is the
    thread trampoline in `C/Threads.c` (`TC_7ZIP_CALLSTACK`, every engine
    thread runs through the plug-in's call-stack object - proven by
    `probe/fakespl.c`, negative control included); everything else and the
    retired 16.04 patches are in `7za/TC-PATCHES.md`. 26.03 seeds 7z AES IVs
    from `RtlGenRandom` (16.04: time + pid). `7zwrapper.dll` (no caller) is
    gone - solution 79 projects; installer `[Code]` and `build.cmd` delete a
    stale copy.
  - **Item names are cleaned** (`src/common/salarcname.h`, header-only,
    `SalArcCleanItemPath`): `..`, absolute/drive/UNC paths, ADS (`name:x`)
    and reserved names could be written outside the target by **every
    earlier version**; cleaned at listing and again in the extract callback
    (the security boundary). Links (`kpidSymLink`/`kpidHardLink`) are never
    extracted - also those marked only by the Unix mode in the attributes
    (RAR4, Unix-made 7z); the count is reported (`IDS_LINKS_SKIPPED`).
  - **RAR**: handler chosen by signature (`SalArcDetectFormat`), volumes via
    `IArchiveOpenVolumeCallback` (siblings of the first part only), memory
    requests bounded by min(4 GiB, RAM/2) (`AnswerArchiveMemoryRequest`),
    read-only (no `IOutArchive` -> "not supported"). Registration:
    configuration version **4**, `AddPanelArchiver("rar;r##", view only)`;
    a fresh plug-in installation takes over the core's `rar;r##` record
    (WinRAR stays its packer), an **upgraded** one can only extend its own
    7z record (`plugins1.cpp` `updateExts`) - 084 contract M2's expectation
    corrected.
  - **26.03 API traps**: `Z7_*` COM macros, every callback `throw()`
    (`catch (...)` in them; `std::map::operator[]` replaced by `find`);
    `Extract()` returns S_OK with per-item errors (the 16.04 "JRY FIX" is
    retired) - `Decompress` maps any per-item error or skipped link to
    `OPER_CONTINUE` and **callers require `== OPER_OK`**, else *Unpack and
    delete* deletes a partly failed archive (review blocker); `g_IsNT` must
    be true for `LoadLibraryW`; 0.1.8 sent the word size as `VT_I4`, which
    both engines reject (probe `props`), so it now takes effect.
  - **Results the old code did not know** (second review, REJECT): RAR5
    reports `kWrongPassword` after the output file exists - file deleted,
    password forgotten, operation stopped; every other failed result asks
    *delete or keep*. `Cleanup` on Cancel deletes only a file opened for the
    current item (`HaveOutFile`) - 0.1.8 could delete the user's own file
    after *Skip* + Cancel. *Unpack and delete* hands every opened RAR part to
    the core (`OpenedVolumes`) and keeps the archive when the listing was
    incomplete (`ListingIncomplete`).
  - **Password prompt** (087 said "code-page characters only"): wrong - the
    password was garbled for every non-ASCII character since 0.1.0; fixed by
    feature 093. The password is wiped (`WipeUString`) on close, after a
    failed open and after an operation with errors.
  - Evidence: `specs/087-7zip-2603-rar/probe/` (`7zdrive.exe` drives any
    `7za.dll`; `run_engine_probe.py`: 23 RAR files of the 084 fixtures,
    7z round trips checked by 7z.exe 22.01, hostile names, memory bound,
    timing). saltests 1829 -> 1900. GUI pass owed (`quickstart.md`). Records:
    `specs/087-7zip-2603-rar/fix-log.md`.
- 088-plugin-interface-107: **plug-in interface 107 - an update goes through
  with viewer windows open, and the path-buffer contract is true.**
  - **Interface** (pure append, plug-ins built for 104-106 keep loading):
    `IsUnattendedClose()` (TRUE while an installer closes the program through
    the Restart Manager - `Release(parent, FALSE)` must then show nothing) and
    `SetWindowClosesUnattended(hwnd, closes)` (a plug-in declares a top-level
    window that holds nothing to lose). The declaration is a **window
    property** (`SALCLOSEAPP_WINDOW_PROP`), so `DecideCloseApp` reads it with
    `GetProp` - no message, no side effect, gone with the window. Contract:
    `specs/088-plugin-interface-107/contracts/plugin-api-v107.md`; history in
    `spl_vers.h`; overview of 105-107 in `architecture/06`.
  - **Who declares**: codeview, mdview, pictview, dbviewer at `WM_CREATE`;
    `Release` closes with `CloseAllWindows(FALSE, 5000)` (never forced).
    PictView withdraws the declaration while it shows an image that exists
    only in the window (pasted, scanned, captured - review finding). FTP no
    longer asks "cancel existing operations?" on that path. A viewer's own
    dialog, and every other plug-in's window, still declines. `UnloadAll`
    stops at the first refusal during an unattended close.
  - **Buffers**: `SAL_MAX_PATH_UTF8` and `CSalMaxPathBuffer` are in
    `spl_base.h`; the headers said `MAX_PATH` for buffers the core fills with
    up to 98,302 bytes (`GetNext/PreviousFileNameForViewer`,
    `SalSplitGeneralPath`, `SalSplitWindowsPath`, `CheckAndCreateDirectory`'s
    `firstCreatedDir`). PictView and the Database Viewer overflowed a
    260-byte stack buffer in a deep folder - fixed. A plug-in built for < 107
    gets only names that fit `MAX_PATH`; longer ones are stepped over
    (`GetFileNameForOldViewer`, rule in `src/common/salplugver.h`).
  - Evidence: `probe/viewers_probe.ps1` (10/10: four viewers alone and
    together agree in 1.4-1.6 s, dialogs decline in 0.0 s, normal exit
    unchanged), `longpath_probe.ps1` (10/10 on a 349-character path),
    `oldplugin_probe.ps1` (the 0.1.8 PictView, interface 106, in the new
    core: loads, no overflow, still declines). saltests 1900 -> 1918.
    Records: `specs/088-plugin-interface-107/fix-log.md`.
- 089-7zip-followups: **the three leftovers of 087's reviews.**
  - **One RAR association.** `AddPanelArchiver(exts, edit FALSE, updateExts
    TRUE)` - an installed plug-in adding view-only extensions - used to append
    them to the plug-in's own first record, so an updated configuration got
    `7z;rar;r##` with the plug-in as packer while a new one got the core's
    `rar;r##` record taken over with WinRAR as packer. Now a record whose
    **external unpacker can never browse** (`CArchiverConfig::NeverBrowses`,
    i.e. no list command by design - RAR console) is taken over for viewing,
    the same extensions leave the plug-in's other records, and extensions the
    plug-in already serves are not added twice; everything else goes through
    the unchanged legacy code (tar, uniso, unmime rely on it). 7zip plug-in
    configuration version **5** repeats the registration once. Helpers:
    `src/common/salarcassoc.h`. Probe `probe/assoc_probe.ps1`: the real 0.1.8
    configuration, two 087-development shapes and a first start all end with
    `rar;r##` = packer 1 / unpacker plug-in and `7z` = plug-in / plug-in.
    Registry layout: `Packers & Unpackers\Archive Association\<n>`
    (`Extension List`, `Packer Index`, `Unpacker Index`; a plug-in is
    `-Index-1`).
  - **`splunicode.h` is WTF-8** (was excluded from 066): strict Windows
    conversion first, then the core's routine ported header-only - so every
    plug-in opens a path with a lone surrogate, and the 7zip plug-in's
    `U8ToUString`/`UStringToU8` keep such names. Malformed input still fails
    (ftp, uncab, renamer use the failure to detect legacy text). Parity with
    the core in saltests; the reviewer brute-forced 181,789,444 cases.
  - **7z update matching** uses the cleaned name (`CArchiveItem::Name`,
    `NameIsStoredName`): a file added into a cleaned-name folder replaces
    instead of duplicating; among several items with one name the really
    stored one is replaced. Found on the way: a matched **directory** item was
    dropped from the archive, and on a Move a file that met a folder's name
    was not packed but its source was deleted - both fixed.
  - saltests 1918 -> 2039. Interface stays 107. Records:
    `specs/089-7zip-followups/fix-log.md`.
- 090-ftp-anonymous-default: **privacy defect F9 closed.** The FTP plug-in's
  placeholder for anonymous logins was `name@someserver.com` - an ordinary
  domain - and went to every anonymous server. It is now
  `anonymous@example.com` (RFC 2606). The rule for a stored value is pure and
  header-only (`src/common/salftpanon.h`, `SalFtpAnonymousOnLoad`): the old
  placeholder in any letter case is replaced on load, anything else is the
  user's and is kept; no configuration version bump (idempotent).
  `PRIVACY.md` updated in the same change. saltests 2039 -> 2055. Records:
  `specs/090-ftp-anonymous-default/fix-log.md`.
- 091-workflow-actions-node: **the workflows are off the Node 20 actions** -
  `actions/checkout` v7, `actions/upload-artifact` v7, `actions/github-script`
  v9, `microsoft/setup-msbuild` v3 (eight `uses:` lines, nothing else);
  `ilammy/msvc-dev-cmd@v1` stays (no Node 24 release exists). **Not run** -
  nothing is pushed from an implementation session; verified statically
  against the upstream tags (`runs.using`, inputs, breaking changes).
  **Finding for the maintainer**: `actions/checkout` refuses fork
  pull-request code under `pull_request_target` since v7.0.0 and, backported
  on 2026-07-20, on every older major too - so `pr-comments-guard.yml` has
  failed for labelled fork pull requests since then; opting in
  (`allow-unsafe-pr-checkout: true`) or retiring the upstream
  comment-translation workflows was a security decision - **decided
  2026-10-02: opted in** (the job only preprocesses the checkout with
  `clang -E`, read-only token, maintainer's label required; never add a
  step there that runs code from the checkout).
  Record: `specs/091-workflow-actions-node/fix-log.md`.
- 092-name-identity-unicode: **"the same name" is the file system's rule**
  (encoding cluster B-2, core identity part). The core compared names with
  code-page byte tables applied to UTF-8 bytes: `Č.txt` != `č.txt`, and on
  CP1250 `ĥ.txt` == `Ĺ.txt` (their second bytes fold together).
  - **Helpers** (`src/common/salunicode.*`, contract
    `specs/092-name-identity-unicode/contracts/name-identity.md`):
    `SalNameCompareOrdinalCI`, `SalNameEqualOrdinalCI`,
    `SalPathEqualOrdinalCI`, `SalPathHasPrefixOrdinalCI` -
    `CompareStringOrdinal(..., TRUE)` for WTF-8, the legacy fold for text
    that is not, a total order over both. **New identity decisions in the
    core MUST use them**; `SalNameEqualCI` (linguistic) is for searching only.
  - **Traps**: 7 case pairs have different UTF-8 lengths (U+023A/2C65 ...),
    so no byte-length guard before the comparison, and after a prefix test
    index the path by the count the helper returns; no character outside
    ASCII equals an ASCII letter (`ı`, `ſ`, Kelvin are different names).
  - **Converted** (73 comparisons, four reviewed stages): finding an item by
    name (focus after refresh, viewer next/previous), overwrite / delete /
    rename decisions (`worker.cpp`, `RenameFileInternal`, 8.3 collisions,
    `SalSplitGeneralPath`'s rename gate), core path identity (history,
    archive identity, prefix tests), and the sorted name lists (`SortNames`
    + its searches - both sides in one change).
  - **Not converted, by decision**: the comparison services exported to
    plug-ins, `CSalamanderDirectory`, the panel sort, masks, *Change Case*,
    the disk-cache keys, x86-only code - listed in NEXT-WORK item 5 with the
    defects found on the way (first: delete-then-retry on a server that
    folds more than Windows; an unbounded `StrICpy` at `fileswn9.cpp`).
  - Guard: `acp-byte-table-on-name` is **strict** (drive-letter look-ups
    excluded). saltests 2055 -> 12,828. Probes: `probe/build_and_run.cmd`
    (NTFS arbitrates), `focus_probe.ps1`, `timing_probe.ps1`, `run_perf.cmd`.
    GUI steps owed (`quickstart.md`). Records:
    `specs/092-name-identity-unicode/fix-log.md`.
- 093-unicode-dialogs: **text outside the code page in Find, Configuration,
  the command line, and the 7zip password** (encoding cluster B-1).
  - **The premise was measured in the product and was wrong.** Research on
    windows in a process without the comctl32 6 manifest said "a dialog
    created with `DialogBoxParamA` has code-page controls". In the product
    (manifest present) `Edit` and `ComboBox` are Unicode controls regardless
    of the entry point: Change Directory, Pack, Unpack, Select, filter lose
    nothing. **Measure in the product before converting anything**
    (`probe/dialogs_probe.ps1`: IsWindowUnicode, prefill, set, posted
    characters).
  - **What loses text** - two causes only: (1) a **code-page message loop**
    (`GetMessageA`/`IsDialogMessageA`/`DispatchMessageA`) converts typed
    characters before the window sees them: Find's thread loop, the
    Configuration holder (`common/sheets.cpp`), and the main loop's
    `IsDialogMessage` are wide now; (2) a **code-page `CWindow` attached to a
    text control** flips it: attach helpers of text fields with
    `CWindow::AttachToWindowKeepKind` (`CComboboxEdit`, the in-place list
    editor, the command line's `CEditWindow`/`CEditLine`). Plain
    `AttachToWindow` on an edit is a defect; `CStaticText`/`CButton` stay
    code-page (they pass `char*` text and go to plug-ins). Contract:
    `specs/093-unicode-dialogs/contracts/dialog-unicode.md`.
  - **Menu mnemonics** compare UTF-16 (`IsMenuBarMessageEx`,
    `SalMnemonicMatchW`); the plug-in-facing `IsMenuBarMessage` is unchanged.
    The Debug build used to crash on Alt+`ř` in the main window (RTC cast).
  - **Command line**: `WM_CHAR` switch on the whole unit (cut to a byte,
    U+010D was Enter), word break and Ctrl+Backspace on UTF-16, selection
    offsets in units (`SalU8OffsetToW`), drop target wide.
  - **Overflow**: `EditLine`/`SalGetWindowTextU8` cut at a whole character
    (`SalWToU8Truncate`) instead of a code-page re-read.
  - **7zip password**: winliblt's `EditLine` returns UTF-8, four consumers
    read it as `CP_ACP` - every non-ASCII password was garbled since 0.1.0
    (archives made elsewhere did not open; archives made by the plug-in need
    the garbled password elsewhere). Now UTF-16 from the field to the engine.
    **Legacy form** (`src/common/salarcpwd.h`, verified against the old code
    on 800,776 cases) is tried **per item**: a preference test on a second
    handler, pass 2 over refused items with the other form, pass 3 for a
    damaged item's partial output; unrequested and declined items of a
    failed block are not errors. Three reviews (REJECT: one form per archive
    broke mixed archives; REJECT: a successful extraction counted as failed;
    ACCEPT). Also fixed: a wrong password on a content-encrypted archive did
    nothing and said nothing. The ZIP and SFTP prompts were examined by
    feature 094 (they do not use that `EditLine`).
  - **GUI probes run on a hidden desktop**: `tools/run_on_hidden_desktop.ps1`
    (CreateDesktop, no admin) - the maintainer works on the machine. Limits:
    no real keyboard; a menu popup may close by itself there (probe artefact,
    proven on both builds). Probes share `HKCU\Software\Tandem Commander`
    with an installed instance (backup/restore of the whole key).
  - saltests 12,828 -> 12,973. Interface stays 107. A real-keyboard pass is
    owed (`quickstart.md`, menus first). Records:
    `specs/093-unicode-dialogs/fix-log.md`.
- 094-plugin-password-encoding: **ZIP and SFTP passwords are the text that
  was typed.** Measured first (`research.md`): neither plug-in had the 7zip
  plug-in's defect - passwords inside the system code page always worked and
  7-Zip opens what the ZIP plug-in writes.
  - **ZIP, the real defect**: the ANSI plug-in read the Unicode field with
    `GetDlgItemTextA`, so a character outside the code page became `?`
    (a Cyrillic password on a Czech Windows = `??????`, opened by any other
    word of that length); UTF-8-keyed archives never opened, OEM-keyed AES
    ones neither; 255 characters were cut to 254; the password was in the
    call-stack text of a crash report.
  - **Forms** (`src/common/salzippwd.h`, header-only, contract
    `specs/094-plugin-password-encoding/contracts/zip-password-forms.md`):
    the typed text is UTF-16; **packing** uses code-page bytes when the text
    is representable (strict, no best fit) - unchanged, what 7-Zip opens -
    else UTF-8; **unpacking** tries code page, OEM, UTF-8 and `oldread` (what
    the old read produced, incl. the 254-byte cut) **per item**. Verified
    against the old read on a real edit control: 486,246 cases, 0
    mismatches.
  - **Classic encryption: verify first, write once.** Its check lets a wrong
    key through 1 time in 256, so when more than one form passes, each is
    verified by decoding the item without output (`ClassicVerify`) before the
    target file is touched; none verifies = wrong password. One passing form
    = the old path, unchanged.
  - **Self-extracting archives keep the old read** (the stub is a separate
    unchanged program with its own prompt).
  - **SFTP**: secrets of 512+ UTF-8 bytes were re-read through the code page;
    fields now take 511 characters, the whole buffer chain is 2048 bytes
    (`SFTP_SECRET_BUF`), no code-page fallback. FTP: not changed (UTF-8
    bytes verbatim; long-password edge recorded).
  - No new strings; interface stays 107; `PRIVACY.md` updated (crash report).
    saltests 12,973 -> 13,032. Probes on the hidden desktop: ZIP 56 of 57
    rows (previous build 33; the 57th, a self-extractor row, cannot be driven
    in a Debug tree), SFTP 11 rows. Independent review ACCEPT. Records:
    `specs/094-plugin-password-encoding/fix-log.md`.
- 095-archive-path-buffers: **the archive-path buffers, and what the premise
  got wrong.** The backlog said an unbounded `StrICpy` of the panel's archive
  path into `buf[MAX_PATH]` overruns the stack. It **could not**:
  `ChangePathToArchive` cuts the archive path to 259 bytes
  (`lstrcpyn(backup1, archive, MAX_PATH)`, the only non-empty writer of
  `ZIPArchive`), and the archive listing refuses inner paths and names over
  255 bytes (`AddFile`, in bytes) - every one of the four buffers fit its
  maximum, one of them exactly. The four sites (`fileswn2/5/6/9.cpp`) now
  build the disk-cache name in exact-size heap strings
  (`src/common/salheapstr.h`, `CSalHeapString`; its folding copy is
  byte-for-byte `StrICpy` - the cache key must not change, see 092).
  - **The real defect it fixed** (found by the reviewer, not by the author):
    `ExecuteFromArchive` ignored the result of two bounded appends, so with
    archive + inner folder + name >= about 520 bytes Enter / F4 asked the
    plug-in for the *folder* ("File not found").
  - **Found, not fixed** (NEXT-WORK item 5): an archive at a path over 259
    bytes cannot be opened and the cut can open *another* archive; an edited
    file with an accented name may not be packed back.
  - Lesson: a probe whose negative control does not fail is a finding -
    check reachability (every writer, in bytes) before fixing an "overflow".
    saltests 13,032 -> 13,102. Probe `probe/longarc_probe.ps1`: 60/0
    (previous build 56/4). Records:
    `specs/095-archive-path-buffers/fix-log.md`.
- 096-archive-edit-accented: **an edited file with a non-ASCII name is packed
  back into its archive.** In every release so far, editing `článek.txt`
  inside an archive (F4 or Enter) and leaving the archive lost the edit
  without a word: `CFileTimeStamps::CheckAndPackAndClear` (`salamdr3.cpp`)
  looked the temporary copy up with the code-page `FindFirstFile` on a UTF-8
  path, did not find it, and dropped it as "unchanged" - a consumer feature
  004 missed when it moved the producer to UTF-8. Fix: `SalFindFirstFile`;
  **only "not there" may drop an item**, any other look-up failure keeps it
  (offered for the update); wide `SetCurrentDirectory` before packing; the
  Archive Update list shows deep names whole. Found by the probe of 095,
  measured first (`research.md`). Probe `probe/archedit_probe.ps1`: 17 of 17
  cases updated (before: the 7 ASCII-named ones). The maintainer's standing
  instruction since this one: serious defects found on the way go to the
  backlog and are then fixed one by one. Records:
  `specs/096-archive-edit-accented/fix-log.md`.
- 097-archive-long-path: **archives in deep or accented folders open, and a
  path is never cut.**
  - **What was wrong**: `ChangePathToArchive` copied the archive path, the
    inner path and the focus name with `lstrcpyn(..., MAX_PATH)` - a silent
    cut at 259 **bytes** (about 130 accented characters), even inside a
    UTF-8 character. Enter did nothing, or an error named the cut path, or a
    file at the cut path - **another archive** - was opened (probe: on all
    three routes).
  - **S1 - refuse, never cut**: `IDS_TOOLONGPATH`, panel untouched, silent on
    refresh; `refusedTooLong` out-flag (do NOT key on `noChange` /
    `CHPPFR_INVALIDPATH`: a dead archive in history sets those too - the
    review's blocker). Same for `-L/-R/-A` (519-byte fields, layout shared
    between instances - not widened), hot paths, the path-field menu, drops
    on the directory line and the command line.
  - **S2 - make it work**: the rule `SalArchiveNameFitsHandler`
    (`src/common/salplugver.h`): under 260 bytes always; longer only for a
    plug-in **built for interface 107+** (up to `SAL_MAX_PATH_UTF8 - 1`);
    external archivers and older plug-ins keep 259 (backstops in the
    `CPluginData` archive wrappers and in front of the external-archiver
    code in `pack1/2.cpp`). About 20 core buffers on the plug-in route became
    heap strings (`CFileTimeStamps::ZIPFile`, the F8 question, `GetPanelPath`,
    crash-report lines, title, history `IsTheSamePath`, ...). The inner path
    keeps 259 bytes (`CSalamanderDirectory` is shared with plug-ins).
  - **Plug-in contract (comment only, no version bump - 107 was never
    released)**: `spl_arc.h` states the archive name may be up to
    `SAL_MAX_PATH_UTF8 - 1` bytes for plug-ins built for 107+;
    `SalGetTempFileName` accepts a long base path for such plug-ins (their
    buffer must then be `CSalMaxPathBuffer`; demoplug fixed).
  - **Evidence** (hidden desktop): `probe/arcwork_probe.ps1` 390 PASS / 0
    FAIL - ZIP, 7z, TAR at 200-7,000 bytes: enter, view, unpack, edit +
    update, delete, add, two panels, history, tabs; reviewer's ladder to
    20,000 bytes; `arcpath_probe.ps1` 55 / 0 with the twin archive never
    opened. Three reviews: S1 ACCEPT, S2 REJECT (history stuck on a dead
    archive entry + four remaining cuts), S2 ACCEPT. saltests 13,102 ->
    13,119.
  - **Found, queued in NEXT-WORK item 5**: a crash navigating disk folders
    ~7,500+ characters deep (`BuildHotTrackItems`); a typed 260+ byte file
    path in Change Directory overruns `shortenedPath`; a 7zip message buffer.
    Records: `specs/097-archive-long-path/fix-log.md`.
- 098-long-path-overruns: **four long-path defects of every release**, found
  by the 097 review and measured first (`research.md`):
  - **Directory line crash** at ~7,500 characters: `CHotTrackItem`
    (`stswnd.h`) kept pixel widths and offsets in `WORD` - now `int`.
  - **Change Directory to a typed file path of 260+ bytes**: `strcpy` into
    `shortenedPath[MAX_PATH]` (`fileswn3.cpp`) - heap now; `ClipboardPastePath`
    refuses instead of cutting and reads `CF_UNICODETEXT` as UTF-8 (it fed
    code-page bytes to a UTF-8 consumer); UNC-copy and `CShares::GetUNCPath`
    appends bounded.
  - **Silent loss when packing from a folder of 260+ bytes**:
    `CPanelTmpEnumData::WorkPath` was cut at 259 bytes and `_ReadDirectoryTree`
    returned success - sub-folder contents were left out (also built-in ZIP /
    7z). `WorkPath` heap, walk buffer `SAL_MAX_PATH_UTF8`, per-level data on
    the heap (Debug frame ~1.5 KB, Release ~290 B), depth limit 1,000 levels
    reported, never silent. External packer refuses sources of 260+ bytes.
  - **The review's blocker - the lesson**: making the silent link scan
    report "too deep" by *stopping* made `Pack` read the early stop as "no
    links", and *Move* then deleted files behind a junction **outside the
    selection**. Rule now: a scan that could not check everything is "a link
    was found" (warning, delete off). Any "is it safe to delete" check must
    fail closed.
  - **Found, next** (NEXT-WORK item 5): F6 / drag-and-drop *Move* into an
    archive has no link check at all - deletes files behind a junction
    (every release).
  - Probes (hidden desktop): `probe/fix_probe.ps1` 107 / 0 (before: 50 / 34:
    crashes, assertions, 16 of 16 packings losing files); regressions 095,
    096, 097 unchanged. Reviews: REJECT (the junction blocker), ACCEPT.
    Records: `specs/098-long-path-overruns/fix-log.md`.
- 099-move-into-archive-links: **moving into an archive or to FTP never
  deletes files behind a link.** In every release, F6 / drag & drop / paste
  with Move of a folder holding a junction or a directory symlink (or of the
  link itself) into an archive packed the files *behind* the link and deleted
  them - only the Pack dialog's Move had a link check. Now one helper,
  `ScanMoveSelectionForDirLinks` (`fileswn7.cpp`; 098's fail-closed scan:
  0 = no link and everything checked, 1 = link or not everything checked,
  2 = Esc), runs before every move into an archive (`FilesAction` in
  `fileswn8.cpp`, `DragDropToArcOrFS` in `fileswna.cpp`, the Pack dialog);
  on 1 the existing warning `IDS_DELFILESAFTERPACKINGNOLINKS` ("this is not
  possible ...") is shown and F6 / drag & drop cancel before anything is
  packed. **FTP plug-in had the same loss** on upload-Move: `ListLinkAsEmpty`
  (`operats*.cpp`) lists a link (or a folder whose attributes cannot be read)
  as empty, so nothing behind it is uploaded or deleted; the link is removed
  and an empty folder created on the server. SFTP never descended into links.
  Probe `probe/linkmove_probe.ps1` 24 / 0 (before: 14 / 10, the file behind
  the link deleted in all 8 link cases); the reviewer drove FTP against a
  local pyftpdlib server on both builds. Rule for any future "move" route:
  call the helper first. Records: `specs/099-move-into-archive-links/fix-log.md`.
- 100-cjk-focus-name: **window titles keep characters outside the code page.**
  A backlog note said "Change Directory to a CJK file name shows `f??.txt`";
  measured: focus and file were right, only the **title** of every code-page
  ("ANSI") top-level window lost the characters - `SetWindowTextW` on an A
  window stores through the code page. Helper `SalSetWindowTitleW`
  (`src/common/winlib.*`; header-only `SplSetWindowTitleW` in
  `splunicode.h`): `SetWindowTextW` first (every handler and subclass still
  sees `WM_SETTEXT`), then - for a top-level window (`WS_CHILD` clear) of the
  calling thread - compare the stored title (`InternalGetWindowText`) and
  correct it with `DefWindowProcW(WM_SETTEXT)`. **Controls keep plain
  `SetWindowTextW`** (the trick would bypass a control's procedure).
  `IsWindowUnicode` is not a reliable test (a `TTF_SUBCLASS` tooltip makes the
  internal viewer report Unicode while storing code-page text). Used by every
  viewer, File Comparator (worker sends `WM_USER_SETTITLEW` to the window's
  thread), DiskMap, the main window (its "unchanged?" check reads
  `InternalGetWindowText` - it had re-set the title on every refresh), some
  dialogs. Probe `probe/cjk_focus_probe.ps1` 77 / 0. Found, not fixed: the
  tray tip garbles non-ASCII names. Records:
  `specs/100-cjk-focus-name/fix-log.md`.
- 101-small-leftovers: the minor items left by 097-100. Tray icon through
  `NOTIFYICONDATAW` (`SalU8ToWTruncate`: cut at a whole character); clipboard
  path paste any length; *Copy UNC name* refusals show `IDS_TOOLONGPATH`
  (owner = the calling window, Find included); `SalPathIsWithinOrdinalCI` for
  share matching (it had no component-boundary check since Open Salamander);
  drag image capped to the monitor width; **three new strings** 14182-14184
  (unreadable / too deep, in free slots of the 14181 bundle - no re-key)
  translated by `translate.merge` (6,488 DeepL characters, 17 pins under
  `_feature_101`: DeepL drifted to the informal register for de/fr/nl/es, a
  Czech word in Slovak, the wrong Hungarian word for "folder");
  `SalU8EllipsizeMiddle` shortens names in those messages visibly. 096's
  probe flake explained: F4 acts only after the idle-time command-enabler
  refresh - the probe now waits for idle. saltests 13,119 -> 13,278. Review
  ACCEPT. Records: `specs/101-small-leftovers/fix-log.md`.
- 102-filecomp-unicode-names: **the File Comparator compares the files you
  name.** Its engine already opened files wide; the routes around it lost
  names: the dialog's path combos had a **code-page subclass** (the 093
  lesson again: `SetWindowLongPtrW`/`CallWindowProcW` now), history, drop
  and Browse were code-page calls, and **`DragQueryFileA` / `GetCommandLineA`
  use best-fit mapping** - `voilà` -> `voila`, `ＡＢ` -> `AB`: an existing
  look-alike file was compared silently. `fcremote.exe` (CRT-free external
  diff entry) sent code-page bytes to a plug-in expecting UTF-8 - broken for
  every non-ASCII name since 004. Now: wide everywhere; plug-in-local
  `LoadStrU8` (on `SG->LoadStrW`); heap name buffers; the header bar
  shortens a long name *before* `DT_PATH_ELLIPSIS` (quadratic: 28 s per
  repaint at 30,000 units); fcremote builds absolute paths itself
  (`FcAbsoluteNameW`, `fcproto.h`) because `GetFullPathNameW` strips a
  trailing dot from intermediate folders (`L.\f.txt` -> `L\f.txt`: another
  file); channel version "2" in the mapping name (a mismatch fails cleanly,
  `-w` no longer waits forever), messages bound-checked and copied once.
  winliblt gained an opt-in `AttachToWindowKeepKind` (other plug-ins
  unchanged byte for byte). The reviewer explained a one-time Debug
  "Buffer is too small" assert: history written by two threads at start-up
  (receiver now starts after `LoadConfiguration`; `HistoryLock`). Probe
  `probe/filecomp_probe.ps1` 95 / 0 (decoys never compared). Records:
  `specs/102-filecomp-unicode-names/fix-log.md`.
- 103-same-file-delete-guard: **the source is never "the existing target".** A rename or
  move that met "already exists" decided by the NAMES that the target was another file and
  deleted it; on a server that folds more than Windows (NFC/NFD on macOS) the target was the
  source. Reproduced without a Mac: `specs/103-.../probe/davnorm.py`, a standard-library WebDAV
  server folding like macOS (the redirector answers such a rename with 183; WebDAV reports file
  id 0) - the build before 103 **deleted the file** on Quick Rename, F6, F6 without the overwrite
  question, and F6 between `\\localhost@port` and `\\127.0.0.1@port` (copy onto itself, then
  the source deleted - nothing blocks `CREATE_ALWAYS` on a WebDAV alias). NTFS itself answers
  success for its own aliases (hard link, 8.3 name, junction); copies onto SUBST / `\\localhost\C$`
  / junction aliases survived only by the source's share mode (after "overwrite x with x?").
  Rule, header-only `src/common/salsamefile.h` (+ UTF-8 facade in `salfileio`): identity = volume
  serial + file id (128-bit `FileIdInfo` mirrored for 0x0601) from a `FILE_READ_ATTRIBUTES`
  open, metadata when there is no id; rename/move onto (possibly) itself -> **self-checking
  temporary name** (`src` -> `salXXX` -> `tgt`; if the target survives, it is another file and
  the old handling follows; never the source's own name as the temporary one); copy (and a move
  between roots) onto itself -> "Cannot copy/move a file to itself." (existing strings, own
  Skip All). Sites: `DoMoveFile`, `RenameFileInternal`, `DoCopyFile`, Renamer `MoveFile` +
  `CopyFile`, PictView rename; a symbolic link / junction moved onto what it points at is refused
  (it deleted the file before - second review). No new string, interface 107. Probe 62/0
  (pre-103 55/7: six losses); saltests 13,326 -> 13,438. Review: 4 SHOULD-FIX fixed, re-review ACCEPT. Records:
  `specs/103-same-file-delete-guard/fix-log.md`.
- 104-plugin-unicode-names: **the plug-ins use the names you give them** (NEXT-WORK item 5,
  sub-item 5, the 102 class in the other plug-ins). Measured first; the backlog's list was
  mostly wrong - the eight "code-page subclasses" carry no names (except ZIP's path label,
  display), the `DragQueryFile` A calls only count, the `CreateFileA` fallbacks are unreachable,
  `salpvenv.exe` is not built, shipped or reachable since 006. The real defects, all
  reproduced on the build before (`Debug_x64_pre104`): the **Renamer** attached winliblt's
  code-page `AttachToWindow` to its Mask / New name / Search / Replace edits and manual list
  and ran code-page loops - a new name `voilà.txt` became `voila.txt` (with "overwrite?" for the
  existing one), `Ж*.txt` became the wildcard `?*.txt` (other files selected); and the
  plug-in-facing **`SafeGetOpenFileName` / `SafeGetSaveFileName` / `GetTargetDirectory` are code
  page by contract** (best fit), so the Database Viewer opened `voila.csv`, PictView copied into
  `voila\` and its Save As offered to replace `voila.bmp`, the FTP save dialogs overwrote
  look-alikes and failed for every accented name, the CAB plug-in took the next volumes from
  `voila\`, Undelete opened `voila.ima`.
  - **Helpers** (`src/plugins/shared/splfiledlg.h`, header-only, no interface change):
    `SplGetFileNameU8` (an `OPENFILENAMEA` whose *names* are UTF-8 and *texts* code page, run
    as `Get{Open,Save}FileNameW`, the core's retry kept, offsets in bytes; no hooks) and
    `SplBrowseForFolderU8` (`SHBrowseForFolderW`); `SplShowNameTooLong` = Windows' own text for
    `ERROR_FILENAME_EXCED_RANGE` (no new string). **New plug-in code that asks for a file or
    folder MUST use them, never the core services.** `splunicode.h` `SplDrawWindowTextW` paints
    a path label wide (long text shortened first - 102's `DT_PATH_ELLIPSIS` lesson).
  - **winliblt `EditLine`**: WTF-8 both ways; a text whose UTF-8 form does not fit is
    **refused** - it was re-read through the code page (best fit). The core cuts at a whole
    character (093 D4); plug-in buffers are 260-byte names. **A refusal must never be stored as
    an empty value or acted upon** (review B1: the FTP Connect dialog stored an EMPTY password):
    `EditLine` records each field's buffer size (`WinLibSetTextLimit`) and
    `CDialog`/`CPropSheetPage::ValidateData` refuse a field that does not fit before Validate -
    one message, nothing transferred; code that reads a field outside that path checks
    `WinLibTextFits` (FTP Connect's kill-focus handlers). Audit of every caller in fix-log T010.
    The dbviewer CSV separator (one code-page byte) no longer goes through `EditLine`.
  - Renamer: `AttachToWindowKeepKind`, wide loops, the menu bar still fed code-page characters
    (plug-in-facing `IsMenuBarMessage`), mask/history/manual list/filter/editor UTF-8. PictView
    Save As: `GetSaveFileNameW` with its hook (the hook reads a code-page copy of the filter -
    only `nFilterIndex`/`lCustData` from the W struct). ZIP and CAB labels: Unicode subclass.
    Regedt Find loop wide, its editor launch ported from the Renamer. FTP/SFTP field readers
    refuse instead of re-reading. Disabled plug-ins listed, unchanged.
  - **Found, not fixed** (NEXT-WORK item 5, sub-item 5 queue): **PictView Save As onto an
    existing file deletes it, then fails** (WIC cannot encode, every release since 006 - data
    loss, first); Undelete's FAT `Replace0xE5` garbles CJK names on restore; FTP password
    fields keep a code-page subclass; checksum lists in the code page.
  - Probe `probe/plugnames_probe.ps1` (hidden desktop, decoys, a local FTP log server):
    50 PASS / 0 FAIL / 6 NOT DRIVEN (before: 47 rows showing the old behaviour). saltests
    13,438 -> 13,487. Regressions 093, 094 ZIP + SFTP, 099, 102, 103 as baseline. Review 1:
    REJECT (B1), fixed; re-review ACCEPT (S1: the pre-check skips read-only, disabled and
    hidden fields and only UTF-8 values get a size; NIT 1: an unchanged long password saved by
    0.1.8 keeps working). Records: `specs/104-plugin-unicode-names/fix-log.md`.
- 105-pictview-saveas-loss: **PictView's Save As saves, and never loses the file it
  replaces.** Measured first: worse than the 104 record - since feature 006 Save As saved
  *nothing* (14 types offered, every one "Unable to save the image": the WIC engine stubbed file
  output and its `PVIsOutCombSupported` said "supported" to everything), and an existing target
  was **deleted before** that failure (every format; also in a folder that denies creating
  files, also on Esc). Not lost before: a file held open elsewhere, the shown image ("in use");
  a read-only file never reaches PictView (Windows' Save dialog refuses it).
  - **Rule** (`src/common/salsafereplace.h`, header-only, wide): write `pvXXXX.tmp` next to the
    target (`SalCreateTempNextToW`, CREATE_NEW, any length), flush, close, then
    `SalReplaceWithTempW`: `ReplaceFileW` (attributes/ACL kept; fails with 5/32/2 leaving both
    files intact - measured), `MoveFileExW(REPLACE_EXISTING)` only for "not supported", a new
    name `MoveFileExW` without replace; a failure keeps the target (read-only put back) and the
    caller deletes the temp - except when the target is already gone: the new file is moved in
    or kept and named. "Gone" means not-found only (`SalPathIsGoneW`). **New code that replaces
    a user's file MUST use it.**
  - **Engine** (`wicengine.cpp`): `WicPlanOutput` table (BMP 16/256/gray/555/565/24, PNG and
    TIFF 16/256/gray/24 + bilevel, JPEG gray/24, GIF 16/256/gray as 8bppIndexed; TIFF
    none/LZW/Deflate/PackBits/Default=LZW, CCITT bilevel only), real `PVIsOutCombSupported`,
    `WicEncodeImageToFile` (a no-copy `IWICBitmapSource` over the shown DIB - flips, then the
    clockwise turn, progress/Esc every 16 rows; palette, converter, options, a file-handle
    `IStream` that keeps the first system error), `WicDetachSource` (the decoder holds the shown
    file without `FILE_SHARE_DELETE`: released after the new file is complete, the window reloads).
    `PVSaveImage` file output stays refused (wallpaper unchanged). Comments are UTF-8:
    `VT_LPWSTR` is converted to the code page by the PNG tEXt and TIFF writers (`?`, measured),
    so JPEG/GIF/TIFF get the UTF-8 bytes and PNG `tEXt` (ASCII) or `iTXt`.
  - **Dialog**: the language's type list filtered to BMP/GIF/JPEG/PNG/TIFF (no string change; the
    stored index stays a whole-list index); GIF interlace/89a and TIFF strips disabled (no
    encoder counterpart); *File > Save As* back in the menu; the suggested name no longer
    overflows a 260-byte stack buffer (every release, 87+ CJK characters).
  - Same one-step replace for *Regenerate thumbnail* and the *Rename* overwrite (both
    unreachable). No new string, no interface change (107), no registry change; `PRIVACY.md`
    mentions the `pvXXXX.tmp`. Probe `probe/saveas_probe.ps1` (hidden desktop, GDI+ decode,
    headers read by hand): 56 PASS / 0 FAIL / 4 NOT DRIVEN, 0 files
    lost (the build before: 7 / 49 / 4, 8 existing files deleted). saltests 13,487 -> 13,555.
    Records: `specs/105-pictview-saveas-loss/fix-log.md`.
- 106-zip-overwrite-source: **a pack never writes its archive over a file it packs.** Measured
  first (`research.md`), worse than the 103 note: a multi-volume ZIP whose volume name was a
  selected file (`a.z01`/`a.z04` for `a.zip`) lost that file after "Overwrite?" Yes - on a Copy
  too (volume 1 was created before the files were even listed), and with Move broke the archive
  and deleted the other files; any spelling (case, 8.3, `\\localhost\C$`) and a hard link. A
  declined "Overwrite?" for volume 2+ deleted the declined file. And the core's Pack dialog
  *Overwrite* deleted a selected file named like the archive before any packer ran (ZIP, 7-Zip).
  Now: `SalPackOutputIsSource` / `SalPackTargetInSelection` (`salsamefile.h`, pure: same id incl.
  hard links, or no ids + equal metadata = yes); the ZIP plug-in lists the files before creating
  any output and checks every existing volume / self-extractor against all of them (only when
  such an output already exists) - refused before the question with the new `IDS_PACKEDSOURCE` (1255,
  free slot, 8 languages pinned under `_feature_106`; review SF-1: no size filter - a hard link
  written through its other name is listed with a stale size); `TempNameOurs` - a failed multi-volume
  pack deletes only a volume it created; the core's *Overwrite* checks the selected items and the
  archive's folders and says "Cannot copy a file to itself." (behaviour change: an old archive
  that is itself selected can no longer be overwritten by packing it - deselect it). Unchanged,
  measured without loss: ordinary ZIP pack/F5/F6 into a selected archive (its open handle blocks
  the read), 7-Zip (the old archive ends up inside), TAR (no packing); SFX unreachable; RAR not
  driven. Interface 107, no registry change. saltests 13,555 -> 13,588. Probe
  `probe/packself_probe.ps1` 70/0 (before: 49/17 plus the two review rows failing). Found, not fixed: partial volumes after a failed
  multi-volume pack; the last volume not renamed when `name.zip` exists; `translate.merge
  --module zip` would re-lay out 510 controls. Records: `specs/106-zip-overwrite-source/fix-log.md`.
- 107-folder-alias-move: **a folder is never copied or moved onto another path of itself** (103's
  leftovers NIT 4 and NIT 5, measured first). On the build before, F6 of a folder "into the same
  place" through `\\localhost\C$`, `\\127.0.0.1\C$`, a mapped drive, SUBST, a second WebDAV server
  name - and on the same drive through a junction, the 8.3 spelling of a folder above it or a WebDAV
  NFC/NFD spelling - deleted its empty subfolders; F6 into itself or into its own subfolder through
  an other-root alias moved the whole content one level down and deleted the originals; a junction
  below the target pointing back into the source lost an empty folder of the source; a junction moved
  onto itself through UNC was deleted. No file content was lost (103 refuses files), copies lose
  nothing (a copy into itself stays a snapshot copy - decision). Fix: `DirTargetIsSource107` in
  `BuildScriptDir` (top-level folder of every copy/move route: F5/F6, paste and drag & drop via
  `BuildScriptMain2`, the plug-ins' `MoveFiles`), only when the target differs from the source by name:
  `T\name` exists and is the source -> refuse; a move whose target `T` or a folder above it is the
  source -> refuse ("Cannot move a directory to itself.", a copy "Cannot copy a file to itself." - no
  new string). `T`'s chain is read once per operation (`CDirChainScope107`) along the written path and
  the final path (a junction in the middle). Worker: `DoCreateDir` refuses a merge into the source
  folder itself before "Confirm Directory Overwrite" (Skip leaves the subtree and its deletions out; a
  move fails closed). Rules in `src/common/salsamefile.h`: `SalDirIsSame` (ids; without ids equal times
  AND the same path below the server name up to case/NFC; one side with an id and one without = two file systems, so WebDAV
  uploads are not refused), `SalDirChainHolds`, and for hard links `SalSameDirEntry` +
  `SalDecideExistingTargetEx`: the same directory entry through an alias (holding folders' identities +
  `FindFirstFile`'s stored names) is refused as "to itself", another link keeps the old handling; facade
  `SalSameDirEntryU8`, `SalGetFinalPathU8Alloc`, `SalPathsBelowServerLooselyEqualU8` in `salfileio`.
  Independent review ACCEPT with two false refusals fixed: a folder in a snapshot (shadow-copy device
  or `@GMT-` path; `SnapshotTag`, read only by the folder checks via `volumeTraits`) is never the live
  one, so restoring from Previous Versions merges; FAT ids count only with equal times; on WebDAV (no
  ids) the whole path below the server name must agree - both sides resolved first (a mapped drive ->
  UNC, `DavWWWRoot` dropped; the targeted re-check REJECTED a typed-text version that let a mapped
  drive and the `DavWWWRoot` form fail open) - so backup updates with equal folder times merge. Interface stays 107, no registry change. Probe
  `specs/107-folder-alias-move/probe/folderalias_probe.ps1` 206/0 (pre-107 157/21 + 18/6: every FAIL
  a source-tree change); paste and drag & drop NOT DRIVEN (hidden desktop) - a person's pass owed
  (`quickstart.md` step 5); snapshots and FAT rule-tested only; 103's `davnorm.py` now answers
  `PROPFIND /` (the `DavWWWRoot` form). saltests 13,588 -> 13,756. Records:
  `specs/107-folder-alias-move/fix-log.md`.
- 108-archive-edit-name-collision: **edited archive members whose names
  collide are tracked and packed back apart** (for ZIP see the plug-in
  caveat below). NEXT-WORK item 5 (left by 092), measured first
  (`research.md`): `CFileTimeStamps::AddFile` (`salamdr3.cpp`) called two
  members "already present" when their UTF-8 names fold together in the code
  page (CP1250: `ĥ`/`Ĺ`, `Í`/`Ý`, `ž`/`ż`, U+4E5D/U+4E4D, `м`/`о` - 19,015
  BMP pairs, `probe/collision_set.py`); the caller then released the second
  member's temporary copy, so the disk cache deleted it under the editor and
  the edit was never offered for the update. 7z lost the edit; ZIP lost the
  whole second MEMBER, because the ZIP plug-in's update matching
  (`CompareStringA` + `NORM_IGNORECASE` on UTF-8, `zip/add.cpp`) replaced it
  after an overwrite question. The inverse was real too: Change Directory to
  `arc.zip\DIR` (stored `Dir`) gave one member two copies through the two
  spellings and the second pack replaced the first edit.
  - **Rule** (`src/common/salarcedit.h`, header-only on 092's helpers): an
    edited member = its temporary copy, folder + name by the file system's
    rule (`SalEditedCopyIsSame`); one packer call = the same folder in the
    archive byte for byte + the same folder on disk by the rule
    (`SalEditedCopiesPackTogether`); the disk cache already gives two members
    two files and one member one file (092's `ContainTmpName`). Result: for
    7z both edits of a pair are packed back; for ZIP only when the two
    copies share one temporary folder - otherwise the ZIP plug-in's own name
    matching can still lose one (review row `split_zip`, also before 108).
  - **Stored spelling**: `GetZIPPathAsStored108` (`fileswn6.cpp`, declared in
    `fileswnd.h`) maps each typed folder of the panel's archive path to the
    listing's stored name when they are one name by the rule
    (`SalArcTakeStoredSpelling`); used by `ExecuteFromArchive` (cache name,
    archiver name, `AddFile` folder - packing never creates a `DIR` spelling)
    and by `ViewFile` (F3 keeps sharing F4's copy). The panel keeps the typed
    path. A folder matched only by the byte fold (merged by the listing)
    stays as typed. Trap (review NIT 3): tar extracts case-sensitively under
    a case-insensitive listing - a typed `arc.tar\DIR` over merged `Dir`/`DIR`
    folders now asks for `Dir\b.txt` (worked before only by luck).
  - Kept: two members equal by the rule in one folder stay refused for F4
    (092's message) - nothing can be lost there.
  - **Not fixed, queued (NEXT-WORK item 5; next 109, then 110)**: 109 - the
    disk cache keys an ARCHIVE by its code-page lower-cased name -
    `ĥ.zip` and `Ĺ.zip` share their
    members' copies; F4 in the second (other panel) opened the first's copy
    and the update packed it into the second archive, silently (measured,
    `-CacheKeyRows`, both builds); 110 - the ZIP plug-in's name matching
    (add, delete, extract) - editing one member of such a pair, packing the
    two in separate calls, or F5 of such a file into the archive, deletes the
    other member after an overwrite question.
  - Review ACCEPT (no code change); its SF1/SF2 corrected the ZIP claims in
    the records.
  - Probe `probe/namecoll_probe.ps1` + `arcfix.py` (archives read back by
    Python `zipfile` / `7z.exe`): 28 / 2 (the two ZIP single-edit rows, the
    plug-in), pre-108 14 / 16. Regressions unchanged: 096 17/17, 097 arcwork
    subset 120/0, 106 packself 70/0/4, 092 focus 10/10. saltests 13,756 ->
    13,835. Interface stays 107, no new string, no registry change. Records:
    `specs/108-archive-edit-name-collision/fix-log.md`.
- 109-disk-cache-archive-key: **an archive's temporary copies belong to
  that archive only.** NEXT-WORK item 5 queue entry 1 (from 108) and 092's
  "disk cache" item. The disk cache keyed an archive by its code-page
  lower-cased name (`LowerCase` on UTF-8) and compared keys with `strcmp`.
  Measured first (`research.md`), wider than recorded:
  - `ĥ.zip` / `Ĺ.zip` (CP1250 folds their bytes together) in two panels:
    one shared copy; leaving the archives packed it into BOTH (each ends
    with the first one's file + both edits); F3 in the second was given the
    first's file, also with a pending edit. ZIP and 7z, every release.
  - The flush took the bare key as a PREFIX: leaving `p.zip` flushed
    `p.zip.zip`'s copies; a copy being edited there was marked out of date
    and the next F4 (`CCacheData::GetName` -> `CleanFromDisk`) extracted
    the member over the unsaved-to-archive edit - lost silently.
  - Both panels on one archive: the copies were kept "for the other panel"
    also when a refresh reopened the archive because another program had
    changed it - F3 showed the old content (`stale-same`). The first 109
    version spread this to the SUBST pair it unifies; its own probe row
    caught it.
  - Case and 8.3 spellings already arrive canonical (`ChangeDir`
    enumerates each component); SUBST and `\\localhost\C$` gave one member
    two copies - the second update replaced the first edit.
  - **Key rule** (`salunicode.{h,cpp}`): `SalNameIdentityKeyAlloc` -
    `strcmp(key(a), key(b)) == 0` <=> `SalNameEqualOrdinalCI(a, b)`; valid
    WTF-8 through `SalNameIdentityFoldUnit` (ntdll `RtlUpcaseUnicodeChar`,
    proven equal to `CompareStringOrdinal`'s classes over all 65,536 units
    in saltests - `LCMapStringEx` upper case is linguistic and was not
    used), legacy text = 0xFF + `CharLowerA` per byte (tiers never meet).
    New byte-compared identity keys MUST use it.
  - **Core, both sides in one change**: one key per open archive
    (`CFilesWindowAncestor::ZIPArchiveCacheKey`, `GetArchiveCacheKey`,
    set by `SetArchiveCacheKey109` in `ChangePathToArchive`, forgotten by
    `SetZIPArchive`) for F3 (`fileswn5`), F4 (`fileswn6`; the archiver's
    name taken after the key's own length), both flushes (`fileswn2`
    `PrepareCloseCurrentPath`, `fileswn9`; key + `\`) and the
    "other panel shows this archive?" test (keys equal AND the archive
    still has the size/time the other panel listed). Same file under another spelling: the
    other panel's key is taken when size/time match and
    `SalArchiveSharesCacheKey` (`salsamefile.h`: equal usable ids, equal
    known snapshot, FAT also equal metadata) says one file; uncertain = own
    key. An EQUAL key is never trusted alone (review blocker: a key taken
    from `T:\arc.zip` outlived the re-pointed SUBST and shared another
    file's copies): `SalArchiveCacheKeyChoice` reads the identity whenever a
    share could happen; an equal key without certainty (other than the same
    name with no sign of another file) gets a unique suffix (0x01 + counter).
    The freshness test compares with the OTHER panel's listing (the
    refresh marker -1 of `RefreshForConfig` / `RefreshPanelPath(force)` made
    it flush a copy the other panel still edited); `OfferArchiveUpdateIfNeeded`
    takes name OR key. Queued (NEXT-WORK item 5, 2a): a flush can mark a copy
    with a pending edit out of date at all (pre-existing). `cache.cpp`
    unchanged (plug-in keys byte-compared by contract); dead
    `CCacheData::NameEqual` removed; `CSalHeapString::Adopt`/`Swap`.
  - Probe `probe/diskcache_probe.ps1` (F3 through an external viewer that
    logs what it was given; SUBST / UNC / re-pointed drive rows): 18 / 0;
    pre-109 9 / 9 (incl. `stale-same`). Regressions unchanged: 108 namecoll 28/2 (the
    known ZIP plug-in rows) and `-CacheKeyRows` now 2/0, 096 17/17, 097
    arcwork subset 120/0, 095 longarc 60/0. saltests 13,835 -> 13,973.
    Independent review: REJECT (the equal-key blocker) - fixed; re-review ACCEPT
    (left: equal size + 100 ns time under one re-pointed letter; the OOM key fallback).
    Interface stays 107, no new string, no registry change. Records:
    `specs/109-disk-cache-archive-key/fix-log.md`.
- 110-zip-plugin-name-matching: **the ZIP plug-in replaces only the member
  that has the added file's name.** NEXT-WORK item 5 entry 2 (found by
  108), measured first (`research.md`): `CZipPack::MatchFiles`
  (`zip/add.cpp`) compared member names with `CompareStringA` +
  `NORM_IGNORECASE` on the UTF-8 bytes - a LINGUISTIC comparison of
  code-page text (not the core's byte fold): on CP1250 21,925 BMP pairs
  were one name (`probe/zip_collision_set.py`). F5 of `ĥ.txt` into an
  archive holding `Ĺ.txt` asked to overwrite and replaced it (both present:
  two questions, both deleted); an F4 edit of one member deleted the other
  (108 rows `hL1_zip`/`hL2_zip`, review `split_zip`); *Yes* then *Skip*
  lost the edited member and stored the other twice; in a Unix ZIP the
  added file took the OTHER member's spelling and was then "not found".
  - **Rule** (`src/common/salzipname.h`, header-only, contract
    `contracts/zip-member-identity.md`): two valid WTF-8 names by
    `CompareStringOrdinal` on UTF-16 (= 092's `SalNameEqualOrdinalCI`,
    brute-force parity in saltests), legacy (non-WTF-8) text by the old
    `CompareStringA` with its equal-length guard, never equal across; no
    byte-length guard for UTF-8 (7 case pairs differ in length); a prefix's
    covered bytes are counted on the member (`SalZipNamePrefix`);
    `SalZipMemberIs` keeps the old case rule (DOS folder + name ignore
    case, Unix folder respects it). The ZIP project cannot compile shared
    `.cpp` files - the header carries the core's WTF-8 decoder.
  - **Behaviour change**: `č.txt` into `{Č.txt}` (and U+2C65/U+023A ...)
    now asks to overwrite, as `a.txt`/`A.txt` always did; ASCII names of
    one character unchanged, longer ones only from "two" to "one" (Czech
    locale: `cHata.txt` = `chata.txt` now - the old linguistic comparison
    read "ch" as one letter); OEM-named members follow the UTF-8
    rule after `ProcessName`. F5 into a folder pair the core's listing
    merges adds beside instead of replacing (recorded, entry 4).
  - **Review SF1, old defect fixed**: several members one name with the
    added file (`{ax, Ax, AX}`; with 110 also `{čx, Čx, ČX}`) - *Yes* for
    one and *Skip* for another deleted the first and never stored the new
    file. `CAddInfo::Replaced` (`add_del.h`): after a *Yes*, *Skip* / *Skip
    all* / an unopenable source keep only that member. Invariant: a member
    is deleted only if the file replacing it is stored. Probe trap: with
    nothing left to add the plug-in skips the deletions too - test with a
    second file in the operation.
  - Also fixed: `CountFilesInRoot` (`del.cpp`) ignored case in a Unix ZIP -
    deleting the last file of `Dir` beside `DIR` lost the folder; it now
    uses the selection's test (`Unix ? memcmp : MemICmp`). The Unix
    spelling copy grows its buffer (the member's spelling can be longer).
  - Not changed, by decision: delete/extract selection (files by index +
    exact name - correct; folders by the listing's byte fold),
    `FindFile` (index-based).
  - Found: a BACKSPACE byte in a comment of 108's `salarcedit.h` (fixed);
    CR/NUL/TAB bytes in `tools/run_on_hidden_desktop.ps1`'s usage comment
    (recorded).
  - Probe `probe/zipname_probe.ps1` + `zipfix.py` (own ZIP writer/reader:
    UTF-8, OEM, raw-byte, Unix members; F5, F6, F8, F5 out, F4): 42/0,
    pre-110 10/21 + review rows 3/8. Regressions: 108 namecoll 30/0 (was
    28/2), 106 packself 70/0/4, 094 ZIP 56/1 (X1 as before), 096 17/17.
    Independent review ACCEPT (SF1, SF2 fixed). saltests 13,973 -> 14,140. Interface stays 107,
    no new string, no registry change. Records:
    `specs/110-zip-plugin-name-matching/fix-log.md`.
- 111-pictview-shown-image: **PictView renames, deletes and saves over the
  image it shows.** The PictView entries of NEXT-WORK found by 103 and 105,
  measured first (`research.md`): Rename of the shown image failed with 32
  (NTFS and WebDAV), **Delete** of it too ("File in use" - not in the
  backlog), a second viewer window on the file blocked Save As, Rename and
  Delete; every opaque 32-bit PNG/TIFF/ICO asked "the alpha channel will be
  lost", "2 colors"/CCITT were never offered, the title said 16777216 colors
  for every image (the engine reports its 32-bit rows); the wallpaper
  commands could not write and then called
  `SystemParametersInfo(SPI_SETDESKWALLPAPER, NULL)` (documented: revert to
  the default) - read, never run; TIFF tag 270 UTF-8 only, JPEG COM with a
  NUL; a failed save over the shown image reset zoom and mirror.
  - **Release/retake** (`render1.cpp`): before Rename, Delete and the
    replace step of Save As every PictView window showing the file
    (105's `IsShownFile`) lets its WIC decoder go (`WicDetachSource`);
    afterwards `sfaSame` re-attaches without a reload (`WicReattachSource`:
    new decoder on the current name, same container + frame count, the DIB
    untouched - zoom, mirror, rotation stay), `sfaChanged` reopens at the
    same zoom (the saving window drops its mirror - it is in the file),
    `sfaGone` titles `<Deleted>`. Other windows (own threads) via
    `WM_USER_RELEASEFILE`/`_RETAKEFILE`, `SendMessageTimeout(SMTO_NORMAL |
    SMTO_ABORTIFHUNG, 5 s)` to a snapshot of `ViewerWindowQueue`
    (`CViewerWindowQueue::GetWindows`); message data copied per window and
    never freed after a time-out; a loading window keeps the file (fails "in
    use" as before). Not chosen: `FILE_SHARE_DELETE` (pending-delete names on
    FAT/SMB, files changing under the viewer).
  - **Source format** (`WicGetSourceFormat`, pure rules in
    `src/common/salpvsource.h`): the palette's size decides (a 2-color GIF is
    8bppIndexed), `SupportsTransparency` = alpha channel, alpha use recorded
    at decode (`CompositeOverBackground` returns it). `PVImageInfo::Colors`
    stays TC32 (pipette/histogram read the rows by it). Used by the alpha
    question (only real transparency), Save As default depth / mono list /
    "2 colors" + CCITT, title, Image Information.
  - **Wallpaper** (`render2.cpp`): 24-bit BMP via `EncodeReplaceSafe` (105's
    temp + replace, shared with Save As) into `%LOCALAPPDATA%\Tandem
    Commander\PictView_Wallpaper.bmp`, wide registry, `Prev*` backup,
    `SPI_SETDESKWALLPAPER` with an explicit path (never NULL); a failed save
    changes nothing. **Dry-run seam** `TC_PICTVIEW_WALLPAPER_DRYRUN` (a log
    file) in the only two writers (`WpRegWrite`, `WpApply`): probes MUST use
    it - the hidden desktop shares the user's wallpaper; the probe refuses
    without the seam in `pictview.spl` and checks the real values before and
    after. `PRIVACY.md` updated.
  - **Comments**: TIFF outside ASCII = tag 270 UTF-8 (Windows' own
    `System.Title` practice, read back as UTF-8 - measured) + XMP
    `dc:description` (`/ifd/xmp/<xmpalt>dc:description/x-default`); JPEG COM
    NUL removed after the commit (`JpegDropCommentNul`).
  - Found, recorded (NEXT-WORK): pipette and histogram read the 32-bit rows
    as 3 bytes per pixel (every release since 006); a Rename onto a file
    another window shows still fails (120 measured "Access is denied", 5);
    GIF comments UTF-8 - all three closed by 120.
  - Probe `probe/shown_probe.ps1` + `pilcheck.py` + `mkfix111.py` (hidden
    desktop, Pillow decode, WebDAV via 103's `davnorm.py` - `dav-fold`
    drives 103's guard in PictView for the first time): 83/0/2; pre-111
    49/28/7 (`-NoWallpaper`). Review REJECT (B1: a window that moved on was
    given the old file's name or `<Deleted>`; S1: a window encoding or
    printing let go and freed its image; S2: Restore without a backup removed
    the wallpaper; S3: multi-page title) - fixed: the retake acts only on the
    released, still detached image (`WicIsDetached`), `OpenFile` drops the
    release, operation ids in every message (a take-back acts only for the
    operation the window let go for - re-review `r-cross`) + a 1-s timer for
    lost retakes, re-attach only for
    the same file id + size + write time, `<Deleted>`/new name only for the
    operation's own path (hard links), `ImageBusy` refuses during encode and
    print, the wallpaper backup written only after SPI succeeded. Regressions: 105 saveas 56/0/4, 103 samefile 62/0, 104 PictView rows 4/0, 088 viewers 7/3 as on 105 (PictView rows pass; Code/Markdown Viewer rows fail on the hidden desktop on every build). saltests 14,140 ->
    14,169. No new string, interface 107, no registry format change.
    Records: `specs/111-pictview-shown-image/fix-log.md`.
  GUI re-run of the final protocol (2026-10-05 evening, fix-log T015): 85 / 0 / 2 (r-cross PASS;
  pre-111 50 / 29 / 7), regressions 105 56/0/4 (0 lost), 103 62/0.
- 112-cache-pending-edit: **a flush of the disk cache never throws away a
  pending edit.** NEXT-WORK item 5, queue entries 2a (109's review) and 3.
  With both panels on one archive and an F4 edit pending in the left one,
  the right panel's flush (after its own update, or after reopening an
  archive another program changed) marked the left copy out of date; the
  next F3 / F4 of that member deleted it and extracted the member over the
  edit - the stamp then matched and nothing was offered (every release;
  only while the left panel did not refresh in between: automatic refresh
  off, a share without notifications, Ctrl+R in the right panel).
  - **Rule** (`src/common/salcacheedit.h`, `CSalCacheEditPin`): the panel's
    lock on a tracked copy is a core-only EDIT lock (`crtCacheEdit`,
    `CACHE_LOCK_EDIT` in `LockObjFlags`, was `LockObjOwner`); a flush that
    meets it defers the out-of-date mark (`StaleAfterEdit`), set in
    `CCacheData::WaitSatisfied` when the last edit lock goes - then an
    unused copy is deleted at once (109's freshness kept). A mark set
    between look-up and lock is taken over; `GetName` guards the invariant.
    Without an edit lock the rule is the old one step by step (plug-ins
    unchanged; saltests random parity).
  - **F4** (`ExecuteFromArchive`): stamp, `AddFile` (three results,
    `CFileTimeStampsAddResult`) and the edit lock BEFORE the launch, under
    `BeginStopRefresh`; a copy that cannot be tracked is released and not
    edited (`IDS_PACKERR_NOMEM`) - it used to be deleted under the editor;
    the stamp of an existing copy was read after the launch (a fast editor's
    write became "unchanged").
  - Research correction: R re-entering the changed archive cannot reach the
    copy (109 gives it a unique key).
  - Trade-off (review SF1): an UNTOUCHED tracked copy is pinned too - after
    another program changed that member, the panel that opened it shows and
    edits the old content until Ctrl+R / leave; a size/time "untouched" test
    was rejected (it can extract over an edit). Follow-up: a per-member
    "changed in the archive since F4" warning (needs a string).
  - The launch uses a heap copy of the copy's name (the record's `TmpName`
    lives only as long as its lock; a forced Ctrl+R during the launch).
  - Probe `probe/diskcache_edit_probe.ps1` (refresh off / `net use` drive
    with no refresh, controls with refresh on, the left panel's refresh
    detected): results below. saltests 14,169 -> 14,236. Interface stays
    107, no new string, no registry change. Records:
    `specs/112-cache-pending-edit/fix-log.md`.
  GUI runs (2026-10-06 night): new probe 14 / 0 (pre-112 4 / 10, every loss row fails there), 109 18/0,
  108 30/0 and 2/0, 096 17/17.
- 113-zip-read-error-skip: **a file that cannot be read while it is added
  into an archive no longer costs the member it replaces.** The 110 note,
  measured by code reading (no GUI that day) and wider: the ZIP plug-in's
  `DeleteFiles` left the replaced members out BEFORE `PackFiles` read the new
  files, so *Skip* / *Skip all* of a source that could not be opened or read
  lost the member; with "temporary copy" off also *Cancel*, a cancelled
  progress and any error while packing.
  - **Rule**: a member is deleted only if the file replacing it is stored.
    Temporary-copy mode (default): `MatchFiles` records each replaced
    member with its owner and central record (`CReplacedMember`), and
    `RestoreReplaced` copies it back from the untouched original byte for
    byte, the record relocated (`src/common/salzipmember.h`:
    `SalZipMemberSpan`, `SalZipRelocateCentralRecord` - zip64 block patched,
    extended or put FIRST; review S1: the plug-in's `UpdateCentrDir`
    assumed zip64 is the first block - now found by id,
    `SalZipCentralRecordOffsetPos`). In-place mode: pack first, then
    `DeleteReplacedAfterPack` compacts away only the stored files' members
    (`DeleteFiles(dataEnd)` + `DeleteAfterPack`, the added files' offsets
    moved, uninterruptible). Trap: the compaction reads what was just
    written through the same `CFile` - flush the output buffer and extend
    `CFile::Size` (writes never update it) first.
  - Also fixed: AES - the MAC write replaced the error of a skipped or
    cancelled file (stored incomplete, a Move deleted the source, Cancel went
    on); a use after free of `SourFile` on the Skip path; a double free of
    `NewCentrDir`; `DeleteFiles` refuses a member whose end passes the next
    member ON DISK (`SalZipNextMemberOffset`; a 12-byte data descriptor moved
    the rest of the archive 4 bytes, or silently cut the first 4 bytes of the
    untouched member after it, both modes) and
    updates offsets only after a successful move. 7-Zip plug-in, the same loss (an *Overwrite* leaves the
    item off 7-Zip's plan, `S_FALSE` drops the file): Retry / Cancel only for
    a replacing file (`CUpdateInfo::Replaces`), and a file skipped in a Move
    is no longer deleted (`CanDelete`).
  - saltests 14,236 -> 14,327. Performance note: the bound and `UpdateCentrDir`
    walk the directory once per deleted member (n x d). Interface stays 107, no string, no registry
    change. Probe `probe/zipskip_probe.ps1` + `zipskip.py` (37 rows: locks
    held by the probe - "open" / byte-range; temporary copy, AES adding,
    in-place, 7z): results below. Records:
    `specs/113-zip-read-error-skip/fix-log.md`.
  GUI runs (2026-10-06 night): zipskip 37 / 0 (pre-113 11 / 26), 110 42/0, 106 70/0/4, 094 56/1 (X1).
- 114-undelete-names: **Undelete restores files under their own names, from
  the volume chosen.** The 104 note, measured by code reading (no GUI that
  day) and wider.
  - **The FAT rule ran on UTF-8 names of every file system**: `Replace0xE5`
    turned a first BYTE 0xE5 into '$' and `FixDamagedName` asked for every
    such name - every name starting with U+5000..U+5FFF (NTFS, exFAT, FAT
    long names) was listed as '$' + mojibake and restored under another name.
    The rule now lives on the 11 raw bytes of a FAT short-name entry
    (`src/common/salfatname.h`, `SalFatShortNameToW`: 0xE5 -> '$' + record
    flag `FR_FLAGS_NAMEFIRSTCHARLOST`, 0x05 -> the real 0xE5, OEM code page,
    NT case bits 0x08 / 0x10 on A-Z as Windows shows them); only a flagged record
    opens the Damaged Filename dialog; "All" keeps one UTF-8 character.
  - Also on the FAT route: short names were OEM bytes handed on as UTF-8;
    deleted long names were lost unless the first character was ASCII (the
    lost byte was guessed in the ANSI code page - Windows writes the OEM
    byte of the first character it KEEPS and DROPS what it cannot write;
    nothing kept = a hash form `191D~1.TXT` that cannot be linked back; now
    `SalFatLostFirstByteCandidates`, first checksum match wins - the checksum
    is a bijection of the first byte, so never all 256); unpaired surrogates
    became U+FFFD (now WTF-8).
  - **Volume layer W** (`os.cpp`, `salvolpaths.h`): `GetVolumePathNameA` on a
    UTF-8 path through a mount folder outside ASCII returned the parent's
    volume - **another volume was opened**; the mount column was code page /
    best fit. A path that does not fit is left out or refused, never cut.
  - Sweep: an NTFS stream name over 259 UTF-8 bytes matched the default
    stream (its runs joined the unnamed stream); stack overruns
    (`IDS_TEMPDIR` 226 bytes in Ukrainian into 200, `AddNumberSuffix` for two
    equal 300+ byte names, FAT LFN loop, exFAT name entries); error texts in
    UTF-8; EFS capability on W.
  - saltests 14,327 -> 14,383. Interface stays 107, no string, no registry
    change. Probe `probe/undelnames_probe.ps1` + `make_images.py` (FAT12,
    exFAT and a duplicate-name exFAT image written byte by byte - no admin,
    no volume opened): results below; mount points need admin (person step,
    owed). Records: `specs/114-undelete-names/fix-log.md`.
  GUI runs (2026-10-06 night): undelnames 30 / 0 / 4 (pre-114 27 / 1 / 4, every predicted defect seen), 104 3/0.
- 115-undelete-leftovers: **Undelete's Restore Encrypted Files walks any
  depth, {All Deleted Files} drops true duplicates only, one name for
  Windows is one name.** The three "found by 114" items, measured by code
  reading (no GUI that day) and wider.
  - **Restore Encrypted Files** (`restore.cpp`): the source panel's path
    was read into MAX_PATH unchecked (a deeper panel gave "" - relative
    names); `GetDirSize` appended unchecked into that buffer - a name that
    did not fit left the PARENT's path, the parent was listed again: a
    stack overflow at 259 bytes (also a 2-byte overrun); junctions back to
    an ancestor and a target inside the selection recursed without end.
    Now an iterative walk (heap stack of searches) on heap paths of
    `SAL_MAX_PATH_UTF8`; a name that does not fit, an unlistable folder and
    a folder the walk is already in (103's identity - usable 128/64-bit
    ids only - or the normalised final path: an ancestor, the target, a
    folder the restore created) are reported -
    Skip / Skip all / Cancel with the system's text, no new string.
  - **{All Deleted Files}** (FAT, `fat.h RemoveDuplicateFiles`): the
    memcmp of DSSize bytes of the 44-byte `DATA_POINTERS` never removed a
    true duplicate (a directory cluster read twice) and removed a different
    file of up to 20 bytes with the same name. Now size + every data-runs
    block, against every kept item of a run of equal names.
  - **Name identity**: `src/common/salnameorder.h` - the core's
    `SalNameCompareOrdinalCI` / `SalNameEqualOrdinalCI` header-only for
    plug-ins that cannot compile salunicode.cpp (saltests parity);
    `String<char>::NameCmp` in the restore list's and the FAT listing's
    numbering, the duplicate removal and the path lookup.
  - The plug-in's path lookup: exact name first, then the rule (case-only
    pairs are not numbered on NTFS / exFAT).
  - Sweep: a failed backup-form restore deleted
    `<name>` instead of `<name>.bak` (and a named-stream-only record the
    existing base file), `UndeleteGetResolvedRootPath`
    overrun, the main restore's target cut, uninitialised EFS context
    closed, short `.bak` taken as a backup.
  - saltests 14,383 -> 14,401. Interface stays 107, no string, no registry
    change. Probe `probe/undelleft_probe.ps1` + `make_images115.py` (FAT12
    / exFAT images byte by byte, deep / long / junction folders for the
    encrypted route - plain files, no EFS certificate needed or made; the
    command gets Ctrl+Shift+U through the registry for the session):
    results below; real EFS backups NOT DRIVEN (person step). Records:
    `specs/115-undelete-leftovers/fix-log.md`.
  GUI runs (2026-10-06 night): 23 / 0 / 2 (pre-115 shows every defect incl. the stack overflow), 114 30/0/4.
- 116-ftp-passwords: **FTP passwords are the text that was typed, in any script and up to 100
  characters.** Measured first (`research.md`; scratch `probe/m116_subclass.cpp`): the password
  fields' `CPasswordEditLine` was a code-page subclass - every character outside the code page
  became `?` or a best-fit look-alike when typed, shown or read (`voil<U+00E0>` reads as `voila`),
  and since the Connect dialog re-reads its password field on every focus loss, a password stored
  correctly (typed as `ftp://user:password@host`) was saved back as `????` by tabbing through the
  field. Now `AttachToWindowKeepKind`; *Show password* reads, composes (`LoadStrW`) and copies
  (`CopyTextToClipboardW`) UTF-16. The secrets (password, account, proxy and anonymous passwords)
  hold `SAL_FTP_SECRET_BUF` = 301 bytes - the UTF-8 of any 100 UTF-16 units their fields accept
  (`FTPSecretEditLine` keeps the 100-unit limit), so they are never "too long" or cut; login
  commands are built in `FTPLOGINCMD_MAX_SIZE` buffers (static_assert: the longest built-in line,
  `PASS $(Password)@$(ProxyPassword)`, 608 bytes) and the workers pass their real 1,001-byte
  buffer. Wire unchanged (UTF-8 bytes in USER / PASS / ACCT, no UTF8 negotiation); stored format
  unchanged (the scramble's length field takes 999 bytes) - a password over 100 bytes is cut to
  100 by 0.1.8 and older (documented). **The stored-bytes rule** (`SalFtpFieldShowsStored`,
  `src/common/salftpsecret.h`): a field that still shows exactly what the stored value is shown
  as keeps the stored BYTES, any other text is read, an empty field is always read - so a 0.1.8
  code-page password works in Connect, the proxy dialog and the login-error dialog's *Retry* (104
  T012). Do NOT use `EM_GETMODIFY` for such a decision: `WM_SETTEXT` (UI Automation, password
  tools) clears it and the filled-in text would be ignored. User name, address and initial path
  NOT widened (parts of the plug-in's paths) - 104's refusal stays. SOCKS 5 carries 255 bytes
  (RFC 1929): the proxy dialog refuses more, the send never cuts. A refused transfer never stores
  (the proxy dialog had stored an empty value since 104) and the login-error dialog restores its
  values. Shared wipes: `EditLine`'s UTF-16 copy, `SplWToU8`'s buffer on failure. Plug-in
  interface 107, no new string, PRIVACY.md unchanged (reason in fix-log). saltests 14,401 ->
  14,441. Code-only review ACCEPT. Probe
  `probe/ftppwd_probe.ps1` (+ `ftplog_server.py`, 127.0.0.1): results below. Records:
  `specs/116-ftp-passwords/fix-log.md`.
  GUI runs (2026-10-06): 51 / 0 / 4 (pre-116 shows every defect after a probe-only expectation fix).
- 117-checksum-lists: **checksum lists are read in the encoding they were written in** (NEXT-WORK
  plug-in leftovers item 4, from 104). Measured first (`research.md`): coreutils and 7-Zip write
  UTF-8, PowerShell 5.1 writes UTF-16 LE with a mark (`>`), UTF-8 with a mark (`Out-File -Encoding
  utf8`) or the code page with best fit (`Set-Content`: `voila`, `???`), Open Salamander and Total
  Commander the code page (TC: UTF-8 with a mark for Unicode names). The plug-in read only plain
  UTF-8: code-page names "missing", marked UTF-8 and UTF-16 md5/sha lists refused; every `./x` /
  `dir/../x` line "missing" since 004 (`\\?\` keeps `.` and `..`); the existence check was
  `FindFirstFileW` - `???.txt` matched `abc.txt`; its own md5/sha lists were unreadable by
  coreutils (CRLF) and 7-Zip (comment line).
  - **Rules** (`src/common/salcsumlist.h`, header-only): the encoding is decided **once per file**
    (mark; UTF-16 by NUL parity with strong dominance; UTF-8 if the whole file is WTF-8; else
    `GetACP()`; trailing NULs ignored), never per line; OEM never guessed; exact conversion, an
    undecodable byte -> 0xFF (`SAL_CSL_BADCHAR` - not 0x1A: white space is trimmed at a line start
    and would name another file) and the name is "missing" (shown U+FFFD); a NUL inside a line is
    0xFF, never a line end (a cut name is another file's); names with controls, `* ? < > " |` or a
    `:` (streams) are "missing" without a look-up; `GetFileAttributesExW` (no patterns, a folder
    is missing); `.` / `..` / `//` resolved, never above the drive or share; **an absolute name is
    used only on the list's own drive or share - any other, every UNC / `\\?\` / `\\.\` spelling
    included, is "missing" without any file-system call** (review B1: a UNC look-up connected to
    any server a list named and sent the user's NTLM hash); GNU-escaped lines unescaped.
  - **Writing**: md5/sha* lists UTF-8, LF, no comment line (coreutils and 7-Zip read them); SFV
    unchanged.
  - saltests 14,441 -> 14,576 (all single bytes of 18 code pages: never ASCII). Offline model
    `probe/m117_model.cpp` 58 / 0. Code-only review: REJECT (B1 above; S1: one trailing NUL
    refused a list 0.1.8 read), fixed. Probe `probe/csumlist_probe.ps1`: results below. Found,
    not fixed: a path over 780 bytes aborts the Verify. Interface stays 107. Records:
    `specs/117-checksum-lists/fix-log.md`.
  GUI runs (2026-10-06): 82 / 0 (pre-117 60 / 0 showing every old defect), sha256sum and 7z read the saved list.
- 118-plugin-update-close: **an update goes through with a finished comparison, map or
  verification open** (NEXT-WORK item 4 "Left", interface 107 used as is). Read the 088 contract's
  "running operation" as work whose interruption changes or loses data: a read-only computation
  whose only product is the view (comparison, disk scan, verification) holds nothing to lose, also
  while it runs (recorded in `architecture/06`). Declared: the File Comparator window (cancelled
  silently while comparing), Disk Map's map, Log window and tooltip, Checksum's Verify window, and
  a Checksum Calculate window only while EVERY hash type it calculated is saved and unchanged -
  one save writes one type, five are calculated by default (`HoldsWork` / `SavedTypes` with the
  identity of each saved file / `UpdateClosesUnattended` / `WindowsHoldingWork`; a save forgets
  the types whose file it truncates at the open and counts its own only after `ferror`/`fclose`
  succeed - code review S1/S2). Never: the Batch Renamer (masks, Undo), every
  dialog and message box. `Release()` during an unattended close: `CloseAllWindows(FALSE, 5000)`,
  `KillAll(FALSE, 5000)`, and a silent refusal (closing nothing) while a window with work is open
  (Compare Files dialog, Calculate with work, any renamer window). Fixed on the way: a comparator
  closed while comparing lost the close and showed the result's box when the worker finished at
  that moment; Disk Map freed its thread records before its threads ended (write into freed memory
  after a refused `Release`); `CDiskMap::Abort()` used a finished scan worker after handing it
  over to delete itself (`CWorkerThread::AbortAndSelfDelete`); Disk Map still loads in 103-106
  cores, so it calls the 107 services only when `SalamanderVersion >= 107`. Recorded: Disk Map's
  `Release` has no guard for a box or menu opened in between. Other plug-ins' windows recorded (research R6): RegEdit
  Find and FTP Logs / Welcome still decline (declared by 121). saltests 14,576 (unchanged). Probe
  `probe/update_close_probe.ps1` (20 rows, `-Expect fixed|before`) on
  `Debug_x64_118` and `Debug_x64_pre118`: results below. Records: `specs/118-plugin-update-close/fix-log.md`.
  GUI runs (2026-10-06): 20 rows 58 / 0 (pre-118 67 / 0: every plug-in row declined); a real installer update is owed to a person.
- 119-packing-leftovers: **the five leftovers of 106 - no stray volumes, no misnamed set, and a pack
  into its own archive refused with the archive's name.** Measured by code reading (no GUI run was
  allowed that day; the probe followed, results below). (1) A failed multi-volume ZIP pack deleted only the current volume
  - volumes 1..n-1 stayed (Cancel, a source that cannot be opened, a declined "Overwrite?", 106's
  refusal at volume n). Now `CreateNextFile` records every volume it creates with the identity from
  its handle (`CSalPackCreatedFiles`, header-only `src/common/salpackvol.h`) and a failure deletes
  each recorded volume only while its name still holds that file (`SalPackCreatedMayDelete`);
  kept whenever unsure (no file ids: only with the recorded creation time and written size -
  code review SF1); removable media: only the volume still being written (`NextDisk` stops calling
  a closed volume "ours" before the disk can change - SF2); nothing once the archive is complete
  (`outputComplete` - a Move's clean-up failure used to delete the last volume when WinZip names
  were off). A pre-existing volume name overwritten after *Yes* goes with the set (decided).
  (2) The last volume's rename to `name.zip` never replaces and was unchecked: with `name.zip`
  existing (Add) the set ended with `name.z0N` and a Move deleted the sources. Now refused before
  anything is created with the plug-in's existing, translated `IDS_CANTMULTIVOL` (its use had been
  commented out since Open Salamander) where the rename will happen (`SalMultiVolFinalNameTaken`:
  fixed disk, sequential + WinZip names, no SFX); a failed rename is reported and fails the pack.
  (3, 4) The core refuses every pack into an archive that is one of its own sources (106's
  `PackArchiveIsSelectedSource`, now shared) on the Pack dialog - before the "Add or Overwrite?"
  question, which is no longer asked then - F5 / F6 and drag & drop / paste, before any packer:
  ZIP's sharing violation and 7-Zip's archive-inside-itself + "Delete Error (32)" are gone.
  **Behaviour change**: such a pack is refused as a whole - deselect the archive. (5) The refusal
  names the archive: `ShowPackIntoItselfRefusal` = `CFileErrorDlg` with `IDD_ERROR3` and the
  existing copy / move "to itself" text (no new string; "deselect" in words would need one -
  recorded). The check pre-filters plain files when certain (usable ids, one link, the archive's
  real folder known - SF5) and takes the archive's folders from the resolved path too. Also:
  `DetectRemovable` asks `X:\` (also behind `\\?\`), UNC never removable. The probe library
  `fix_probe_lib.ps1` now refuses the Default / Winlogon desktop for every probe (exit inside a
  dot-sourced file ends only that file - it ends the process; opt-out
  `TC_PROBE_ALLOW_VISIBLE_DESKTOP=1`). Interface 107, no registry change, no string. saltests
  14,576 -> 14,655. Probe `probe/packleft_probe.ps1` (106's rows with 119 expectations + L, K, P
  (paste - NOT DRIVEN without a clipboard), Czech; 110 RUN + END rows)
  on `Debug_x64_119` / `Debug_x64_pre119`: results below. Records:
  `specs/119-packing-leftovers/fix-log.md`.
  GUI runs (2026-10-06): 104 / 0 / 8 (pre-119 69 / 35, incl. both sources lost by Move into an existing k.zip), UNC rows pass, 099 24/0, 110 42/0, 113 37/0; paste/drag by hand owed.
- 120-pictview-leftovers: **PictView's pipette and histogram read the real
  pixels; a Rename onto a file another window shows goes through; a
  rotation survives a new background color.** The "Found by 111" entries of
  NEXT-WORK, measured first (`research.md`) with a harness that compiles
  the plug-in's own `wicengine.cpp` + `PixelAccess.cpp` twice (working tree
  / git revision) and compares with Pillow (`probe/pixharness/`).
  - **Pipette / histogram**: the WIC engine hands out 32-bit rows for every
    image (`PV_COLOR_TC32`, stride width x 4); the reader took 3 bytes per
    pixel - pipette wrong for 3 of 4 pixels of every row of every image,
    all histogram channels wrong (2,295 mismatches over 9 fixtures; now 0).
    One pure reader for both, `src/common/salpvpixel.h`
    (`SalPvReadRowPixel`, `SalPvHistogramRow`, `SalPvShownToRow`), bounded
    by the engine's own rows (`WicGetRowsSize`). Also: a mirrored image
    showed the pixel opposite the cursor (the viewer mirrors at draw time,
    the rows never are), `ClientToPicture` overflowed 32 bits zoomed into a
    large image. Other consumers checked: clipboard and print draw through
    `PVDrawImage`, thumbnails take 32-bit rows, Save As / wallpaper encode
    the DIB - correct.
  - **Rename onto a shown target**: the target's windows let it go after
    "Yes" (`ReleaseShownFile(target, own FALSE)` around the replacing
    `MoveFileExW`) and then show what the name holds (`sfaReplaced` = the
    `sfaUnknown` rule: a hard link re-attaches, else reopen at the same
    zoom); busy windows keep it (refused with "Access is denied", 5, as
    before).
  - **Rotation** (105's record): `WicSetBkHandle` re-decoded lazily without
    the viewer's turns (drawn squeezed, saved unturned) - the engine counts
    `Turns` and turns a frame it decodes again (`RedecodeTurned`).
  - **GIF comment, decided**: ASCII as is, other text UTF-8 (GIF has no
    Unicode alternative - the encoder refuses XMP, measured); no change.
  - Found, recorded: the print preview is empty since 006 (`PVSaveImage`
    with scaling refused by the WIC engine).
  - saltests 14,655 -> 17,423. No new string, interface 107, no registry
    change. Probe `probe/pv120_probe.ps1` (hidden desktop; the pipette rows
    only with `-VisiblePipette` on the visible desktop - the pipette follows
    the real cursor): results below. Records:
    `specs/120-pictview-leftovers/fix-log.md`.
  GUI runs (2026-10-06): 17 / 0 / 5 (pre-120 15 / 2: rename onto a shown target "Access is denied" (5), rotation lost); 111 85/0/2, 105 56/0/4; pipette + histogram rows need an unlocked visible desktop (owed).
- 121-small-batch: **eleven small defects of the backlog, measured first** (`research.md`; no GUI
  run was allowed that day - the probe runs followed, results at the end). Find's *Look in* holds any path the program can (`SAL_MAX_PATH_UTF8`, limit
  `SAL_MAX_PATH_W` units; a panel path that does not fit is left out, never cut - it was cut at 259
  bytes, inside a character too; heap copies behind it, `CSearchForData::Dir` was an unbounded
  `strcpy`; `src/common/salfindtext.h`). The message box breaks lines only inside a word wider than
  the box, after a path separator when it can (`SalMsgWrapBreaks`, `src/common/salmsgwrap.h`) - it
  cut every paragraph at its edge. Every core copy command reports a failed copy with the system's
  reason under "Copy To Clipboard" (`CopyTextToClipboardU8Report` / `WReport` /
  `ShowClipboardCopyError`; the copy functions leave the reason in `GetLastError`; the echo variant
  was silent too); the plug-in services unchanged. UTF-8 error fields get `LoadStrU8` (8 sites;
  only a code page lacking the language's letters showed it). Disk Map's log list view is Unicode
  (`NFR_UNICODE`, `SplDisplayTextToWAlloc`). `SplBrowseForFolderU8` enables OK only for a
  file-system item and resolves NetHood folder shortcuts (whole class id). The File Comparator's
  `Release` closes windows that register while it waits (the fcremote "rejected to unload" race).
  Checksum reports a failed save. FTP refuses a typed user name / host / password that does not fit
  (`SalFtpTypedLoginTooLong`, "too long path" - a cut was another account or server), wipes the panel
  login's last command and secret copies, cuts display texts at a whole character
  (`SplU8CopyTrunc`). RegEdit's Find (while idle) and FTP's Logs / message windows are declared for
  an update (interface 107). Item 12 (Save dialogs opening another folder, found by 117's GUI run)
  measured and reverted: Windows records each program path's first initial folder
  (`ComDlg32\FirstFolder`) and opens the last-used folder when asked for that one again; only
  `IFileDialog::SetFolder` overrides it. Romanian `IDS_CANTMULTIVOL`
  capitalised and pinned. Code-only review ACCEPT (its NITs fixed: a code-page tail kept, the
  clipboard block freed, the RegEdit declaration withdrawn before the thread, Disk Map's
  `FormatMessage` buffer). No new string, interface 107, no registry change. saltests 17,423 ->
  17,498. Probe `probe/batch121_probe.ps1` (`-Expect fixed|before`): this build every row PASS (K0
  reported), the build before shows every old behaviour (S1 "rejected to unload" 6/6); regressions
  101, 102, 117 clean, 118 58/0 after the item 12 revert. Records: `specs/121-small-batch/fix-log.md`.
- 123-new-version-check: **the program tells the user about a newer version** - a notification
  shortly after start-up (on by default, about once a day), *Help > Check for New Version*, a
  line in the About dialog, an option on Configuration > General. No version bump of its own.
  - **Source**: one `GET https://api.github.com/repos/tandemcommander/tandemcommander/releases/latest`
    (measured comparison of the alternatives in `source-analysis.md`: 60 requests/hour per IP,
    a `User-Agent` is mandatory, an unauthenticated `304` still counts against the limit).
  - **The program never opens an address from the network.** `src/common/salupdcheck.h`
    (header-only, pure, in saltests) builds the installer and release-notes addresses from the
    validated version; the answer must contain exactly those (tag = canonical
    `v<a>.<b>.<c>`, asset `tandemcommander-<ver>-x64-setup.exe` in state `uploaded`, not a draft
    or pre-release). **Consequence for releases: the installer keeps that name and a release is
    published with its asset attached.** A small strict JSON reader lives there too (it does
    not check the text encoding - do not reuse it for text that is shown).
  - **Request** (`src/updcheck.cpp`): WinHTTP in **asynchronous** mode on a worker thread,
    `winhttp.dll` delay-loaded (`sal_base.props`); fixed `User-Agent`
    `TandemCommander-updatecheck`, no version, no identifier; cookies, authentication and
    redirects off or the request is not sent; one 12 s deadline for the whole request, enforced
    by the worker (`UpdAwait`); a cancel never touches WinHTTP from the main thread. The first
    version was synchronous and cancelled by closing the handle from the main thread - Microsoft
    forbids that, and it could not bound a dripping server.
  - **State**: `HKCU\...\0.1\Update Check`, written at once and read fresh (not part of
    `Configuration`, so the option holds across instances and with *Save configuration on exit*
    off); one claim per interval under the mutex `Local\TandemCommanderUpdateCheck`; 24 h after
    an answered attempt, 1 h after an unreachable one. Contract:
    `specs/123-new-version-check/contracts/stored-state.md`.
  - **Notification** (`src/upddlg.cpp`): a **modeless** dialog owned by the main window - it
    declares `SALCLOSEAPP_WINDOW_PROP` (an installer's update goes through with it open) and,
    when the user is working, appears without taking activation or focus: **a dialog's
    `WM_INITDIALOG` must return FALSE for that** (TRUE gives the first control the focus and
    with it the activation, even for a hidden dialog - the first review's blocker). Links post
    commands that are **not** their control ids (an `SS_NOTIFY` static sends `WM_COMMAND` with
    its own id on every click), and `CUpdateLink` takes Enter itself (an `IDOK` redirect cannot
    tell Enter on a link from the default button's access key).
  - Debug-only seams for probes (`TC_UPDATECHECK_URL` loopback, `..._PRETEND_VERSION`,
    `..._OPENLOG`); absent from Release (checked by string search).
  - `PRIVACY.md` changed in the same change: this is the first time the program contacts the
    internet without being asked. Default-on is a documented exception to the opt-in principle
    (as panel tabs, 078).
  - **Verification**: tests designed and run by independent agents in two rounds - a behaviour
    probe on the hidden desktop against a fixture server (`probe/updcheck_probe.ps1`, final run
    238 PASS / 0 FAIL / 2 NOT DRIVEN), an adversarial differential test of the parser against
    Python's `json` (3.77 million inputs, no security defect), two refute-first code reviews
    (1 blocker + 8 should-fix over both rounds, all fixed). saltests 17,498 -> 18,184. Real
    endpoint checked with Debug and Release builds. 8 languages (Czech pinned whole; 10,376
    DeepL characters).
  - **Traps of the session**: Bash here-documents in the agent shell collapse doubled
    backslashes (two generated literals and one probe script were corrupted - write scripts with
    the editor tools); a hung helper probe left the product's registry key in probe state
    twice (restored from a verified backup); the Restart Manager restarts the program on the
    *visible* desktop.
  - Owed to a person: design acceptance, real keyboard / mouse / screen reader, a real browser
    download, a real installer update; at the next release the "newer" path in a Release build
    and one antivirus scan. Records: `specs/123-new-version-check/closing-report.md`,
    `fix-log.md`.
- 124-regedt-key-text: **Registry Editor's panel texts are UTF-8** (GitHub issue #3, for 0.1.10).
  The plug-in gave the panel code-page text where the core displays UTF-8: the word for a key
  (`IDS_KEY`), the selection templates, the name of the `(Default)` value, the preview of text
  values, date and time of a key. Measured on 0.1.9 first (nine languages): the **information
  line** was garbled (it has no fallback), the **Size column was right** - a cell that is not
  valid UTF-8 is drawn as code page (`fileswn4.cpp`) - so the report's "or the Size column" did
  not reproduce, and the report's patch would have **broken the plug-in's Find window**, which
  converts the same text with `CP_ACP` (built as a negative control: `KLĂŤÄŚ`). The fix keeps the
  word twice (`KeyText` UTF-8, `KeyTextW` wide), never cut (a text that does not fit becomes
  `KEY`); `LoadStrU8` local to the plug-in; the text-data preview is UTF-8 with `...` after a
  whole character. The first version fixed only the key word and the selection text - the
  **independent review found the rest of the same line** (`(Default)`, value data: wrong in all
  nine languages, English included).
  - **Reading owner-drawn text in a probe**: `specs/124-regedt-key-text/probe/shotocr_lib.ps1` -
    `PrintWindow` (works on the hidden desktop), crop of a child window, `Windows.Media.Ocr`
    (only the Czech recognizer is installed) at three sizes; verdict classes `exact`, `folded`
    (diacritics), `near` (one letter, words of 12+ letters). U+FFFD is read as some other letter,
    so garbled text does not match. Keep the crops and look at them; the recognizer returned
    nothing for a short English line at one size.
  - `LoadStrW` of the core never returns NULL or an empty text (a missing string gives
    `ERROR LOADING WIDE STRING`). `tools/check_encoding.py` does not scan `plugins/`.
  - View-mode commands: `CM_ACTIVEMODE_1 + template index`; Detailed is index 2 (2972).
  - Probe `probe/regkey_probe.ps1`: 0.1.9 PASS 48 / FAIL 33, fixed PASS 81 / FAIL 0. Left out:
    column names (code page in the whole program), the plug-in's message boxes (issue #7).
- 125-unc-server-shares: **`\\server\` offers the server's shares** (GitHub issue #5, for 0.1.10).
  An incomplete UNC path went only to a Network plug-in (`GetFirstNethoodPluginFSName`), and
  none ships (`nethood=off`, 007): "A share name is missing in the path specified". The issue
  proposed `nethood=on`; measured first - it works and builds unchanged, but the Debug build
  reports **"Detected memory leaks!" at every exit** after the plug-in was used (it terminates
  its threads with zero wait), a missing server opens an empty panel silently, and an audit found
  more (research R2). **The plug-in policy was not changed** - recorded as a decision for the
  maintainer in `specs/NEXT-WORK.md` section D. The core got a fallback for exactly that branch
  of `CFilesWindow::ChangeDir`: `CUncSharesJob` (`shares.cpp`; worker thread, `NetShareEnum`
  level 1, `WNetOpenEnumW` when the list is refused, registered with `AddAuxThread`),
  `CFilesWindow::PickServerShare` (`fileswnb.cpp`; 400 ms quiet, then the safe wait window with
  the existing "Checking path" text; a `CMenuPopup` under the directory line like the directory
  history), pure rules in `src/common/saluncserver.h` (saltests). No new string. `PRIVACY.md`
  changed in the same change.
  - **Traps**: `small` is a macro of the Windows headers (`rpcndr.h`); a wait loop that polls
    `UserWantsToCancelSafeWaitWindow()` must call `GetAsyncKeyState(VK_ESCAPE)` once first or an
    Esc pressed earlier cancels it (review); a core worker thread needs the `F` -> `FEH` -> `FBody`
    shape and `AddAuxThread` (review); at start-up an untitled `#32770` is the splash screen.
  - **Probing a popup menu**: it is owner-drawn (`PopupMenuClass`) and takes posted
    `WM_KEYDOWN`; the text recognition misreads short names with `$`, so the list is checked by
    choosing the k-th item and reading the path the program then tries from the reopened Change
    Directory field. The wait window's Esc / Close read the real keyboard and mouse - NOT DRIVEN.
  - Debug-only seam `TC_PROBE_UNC_SHARES` / `_DELAY` / `_ERROR`
    (`specs/125-unc-server-shares/contracts/probe-seam.md`); absent from Release (string search).
  - Probe `probe/unc_probe.ps1`; saltests 18,184 -> 18,277.
- 126-package-api-late-bind: **no static import of the package functions** (GitHub issue #6, for
  0.1.10). `CSalShellOsProbe::GetPackagePath` (`src/common/salshell.cpp`, feature 071) called
  `GetPackagesByPackageFamily` (Windows 8) and `GetPackagePathByFullName` (Windows **8.1**)
  directly; as static imports of kernel32 they stop the loader on older systems before the
  program's own "You need at least Windows 7" check - no window, no message (0xC0000139). Now
  `SalShellResolvePackageApi` (`GetProcAddress`, no cached state) + `SalShellPackagePath` (the
  lookup with the two functions as a table; NULL = "not found"). **Windows 11 stays the only
  supported system**; the failed start was not reproduced (no such machine) - verified were the
  import tables: 796 -> 794 static imports, the two removed, none added; 0 of 218 PE files of the
  Release tree import them.
  - `specs/126-package-api-late-bind/probe/pe_imports.py`: a PE import-table reader in pure
    Python (`list`, `delay`, `find`, `diff`, `check`) - use it when a "does not start" report
    names a missing function.
  - Known, outside the change (review): the installer ships no UCRT (Windows 7 needs
    KB2999226); `codeview.spl` / `mdview.spl` import `advapi32!EventSetInformation` (Windows 8+)
    through `WebView2LoaderStatic.lib`.
  - saltests 18,277 -> 18,304; `saltests --package-path <family>` prints the real lookup
    (compared with `Get-AppxPackage` by `probe/package_live.ps1`).
- 127-mixed-template-texts: **a `LoadStr()` template with a UTF-8 name or `GetErrorText()`**
  (GitHub issue #7, for 0.1.10). The composed bytes are not valid UTF-8 when the translation has
  non-ASCII letters; UTF-8 sinks fall back to the code page and the name / Windows error text
  comes out as mojibake (English cannot show it). Measured on 0.1.9 in Czech first: Find log,
  Find status line, a Copy error box - all three of the report. The report listed 21 + 4 places;
  an inventory of every such composition (`specs/127-mixed-template-texts/probe/scan_mixed.py`,
  46 of 130 in the core) and a read of every sink found about 45, among them **a generated file
  name** (`IDS_NEWNAME_COPY`), the Find window's title, the View With / Edit With menu, and five
  Registry Editor messages. Fix: template through `LoadStrU8`, bounded composition,
  `SalU8TrimIncompleteTail` after a composition with a path; `LoadStrU8` wraps and converts again
  instead of answering `ERROR LOADING STRING` at the end of its buffer.
  - **The reverse rule** (the review rejected the first version, which was green everywhere):
    when a template becomes UTF-8, every other piece and the sink must be UTF-8 too. Three
    regressions were caught: the Copy / Move subject ends in `CProgressDialog::SetDlgTitle`, which
    used `SetWindowText` (A) and a 200-byte buffer - now composed wide (`ProgressTitlePieceToW`,
    `SalSetWindowTitleW`, compare with `InternalGetWindowText`); `codetbl.cpp` had a `LoadStr()`
    argument and A-API paths (`MsgPath()`); `salamdr1.cpp` a second code-page piece.
  - **Right as they are** (both parts code page - do not "fix"): the font description
    (`dialogs4/5.cpp`, `LOGFONTA`), plug-in file names in the start-up progress (`plugins2.cpp`,
    069), `callstk.cpp` (`RegEnumKeyExA`, marked for the guard). After the fix the inventory lists
    exactly 18 rows.
  - Deferred to NEXT-WORK: `GetCommonFSOperSourceDescr` and `salamdr3.cpp` folder-creation texts
    (wrapped by plug-ins in code-page sentences), the other plug-ins (137 candidates, FTP 86).
  - Guard: `mixed-composition` counts `GetErrorText(` as a UTF-8 argument and `params.Text =` /
    `log.Text =` as sinks (22 findings before, 0 after). It is a 14-line heuristic; it has no
    reverse rule.
  - Traps: `_snprintf_s(buf, _TRUNCATE, ...)` needs an array, not a pointer parameter; a line
    inserted after the body of a brace-less `if` / `else` lands outside it; a function with
    `__try` cannot hold an object with a destructor; PowerShell `(F 1 'a' + "b")` passes `+` as an
    argument; "Copy to the same folder" is refused - the generated copy name comes from Paste.
  - Probe `probe/mixed_probe.ps1`: 0.1.9 Czech FAIL 6, fixed PASS 13 / FAIL 0 / NOT DRIVEN 1
    (the copy name: the clipboard held data the probe may not overwrite).
- 128-shortcut-target-unicode: **Enter on a `.lnk` reads the target wide** (GitHub issue #8, for
  0.1.10). The report had a picture only (`ARCHIV.lnk`, error 123). Cause found by measuring:
  `CFilesWindow::Execute` (`fileswn2.cpp`) and `FocusShortcutTarget` (`fileswn0.cpp`) used
  `IShellLink` = `IShellLinkA`; the target arrived as code-page bytes into UTF-8 code and the path
  check answered `ERROR_INVALID_NAME` for **every target with a non-ASCII letter**. Feature 069
  had fixed the same thing for the drop-target code only. Now `IShellLinkW` through one
  header-only rule, `SalShellLinkGetPathU8` (`src/common/salshelllink.h`: whole path or failure,
  `S_FALSE` = no path), with the real buffer sizes instead of `MAX_PATH`.
  - Probe `probe/lnk_probe.ps1`: 0.1.9 FAIL 7 of 18, fixed PASS 18. saltests 18,304 -> 18,343
    (real shortcuts to Czech, Greek, Chinese + emoji folders).
  - Traps: `WScript.Shell.CreateShortcut` refuses a target outside the code page - write test
    shortcuts with `IShellLinkW`; *Go to Shortcut Target* enters a folder target; a saltests
    check against `%TEMP%` must use the long path form and a case-insensitive compare.
  - Left (NEXT-WORK D): `GetSHObjectName` returns code page (server links, Network plug-in only);
    drop-target code still `MAX_PATH`; A shell calls returning paths (`SHGetFolderPath`,
    `GetOpenFileName`).
- 124-128, **second verification** (2026-10-13, asked for by the maintainer): clean rebuilds,
  every probe again on the fixed build and on 0.1.9, one refute-first agent per feature with
  tests of its own, a review of the follow-up. No blocker; what it changed:
  - 124: *Copy Name / Full Name / Path* of the Registry Editor went through the code-page
    `CopyTextToClipboard` with UTF-8 text (a regression for the translated `(Default)`) -
    `CopyTextToClipboardW`; the Find window's size cell read the core's UTF-8 number text in the
    code page.
  - 125: `SalUncShareNameUsable` (no slash, no `.` / `..`); a refused list is not reported as
    "no share" when the fallback answers with nothing; the `ERROR_MORE_DATA` loop ends.
  - 127: **the inventory script had missed whole forms** - `FormatMessage` (`PackErrorHandler`,
    89 calls, now `src/common/salinserts.h`), `sprintf` with the `LoadStr` on another line
    (viewer "not found", regular expression errors, unknown variables), and the byte-wise join
    in `CMessageBox::CopyToClipboard`. Three new probe rows fail on 0.1.9.
  - Traps: a zero from `check_encoding.py` or from an inventory script is not "complete" - have
    someone search with another method; the hidden desktop cannot read the clipboard at all
    (`GetDataObject` fails), so every clipboard row is a person's step; a probe started from the
    PowerShell 7 tool needs the Windows PowerShell `PSModulePath` (`Get-FileHash` missing
    otherwise); an external archiver whose program is not found makes its extension an ordinary
    file (feature 084) - to reach the archivers' error handler point it to a file that is no
    program; `.txt` opens in the Code Viewer plug-in, the internal viewer needs an unclaimed
    extension.
  - The visible desktop does not help while the workstation is **locked**: `OpenClipboard` is
    "access denied" and nothing can be made the active window (the active one is `LockApp`). A
    probe row that presses a real key must check that the program under test is the active
    window first (`unc_probe.ps1` row W2 does).
  - Evidence: `specs/12N-*/fix-log.md`, section *Second verification*; `probe/*_verify2.txt`.
- 129-regedt-wide-inserts: **a narrow printf with `%ls` fails at the first letter above U+00FF**
  (the "C" locale; `_vsnprintf_s` gives -1 and an empty buffer, `vsprintf` stops there). In the
  Registry Editor that made the "create the target key?" question and the self-copy message
  **empty boxes**, cut the "unable to open / access key" errors, and - not a text at all - gave
  the values of different keys one name in the disk cache (F3 on `v` of two keys: one file).
  Found by the second verification of 124-128, fixed for 0.1.10. New header-only rule
  `src/common/salwideinserts.h` (`%ls` -> UTF-8 of the wide insert, whole text on the heap;
  `SalWideLowerToU8Alloc`), `FormatWideU8` and `ErrorHelperWide` in the plug-in. No new strings.
  - Probe `probe/wide_probe.ps1`: 0.1.9 FAIL 4, fixed PASS 19 in Czech and English; saltests
    18,395 -> 18,447.
  - The review refuted the first version: a UTF-8 name kept `SG->ToLowerCase`, a **byte table of
    the code page** - on UTF-8 it changes continuation bytes, so `ê` and `ú` (C3 AA / C3 BA on
    1250) became one cache name, a pair that was distinct before. Fold case on the wide text.
  - Traps: letters up to U+00FF pass `%ls` by accident - test with `č`, not `é`; a probe that
    answers boxes must press buttons in ITS order of preference (the window's order put OK
    before Cancel and the probe copied keys), and check the state afterwards; the internal
    viewer's title is the cache file of a viewed plug-in item.
  - Left (NEXT-WORK D): `peviewer/pefile.cpp` narrow `%ls`; Move and the class-name question
    not driven.
- 130-plugin-mixed-templates: **the mixed-template defect of 127 (GitHub #7) in the plug-ins** -
  a plug-in's `LoadStr` (code page) composed with a UTF-8 name or `GetErrorText`. 13 plug-ins
  changed (7zip, checksum, tar, uncab, uniso, zip, sftp, renamer, dbviewer, pictview, peviewer,
  diskmap, portables); filecomp, regedt, codeview, mdview, folders, undelete right as they are.
  **FTP is not done** (`triage/ftp.md`: facts and an eight-step plan; needs a test server and a
  decision about the log's bytes).
  - New shared header `src/plugins/shared/splloadstru8.h`: `SplLoadStrU8(gen, module, id)` (a
    per-module cache, pointer valid until unload, any thread), `SplLegacyToU8Alloc` /
    `SplLegacyToU8`. Each plug-in: `const char* LoadStrU8(int)` next to its `LoadStr`.
  - Core `src/zip.cpp`: the progress dialog a plug-in opens set its **title through the code
    page** (wrong for an accented archive name in every language) - now wide; a line cut at 299
    bytes ends at a whole character.
  - Probe `probe/plugmix_probe.ps1` (plug-in menu commands by a hot key written to the registry
    for the run, the method of 117): 0.1.9 Czech FAIL 4, Slovak FAIL 2; fixed 19 / 0 and 4 / 0;
    English identical on both builds. saltests 18,447 -> 18,471.
  - Traps: **a sentence without an accented letter works by accident** - Czech `Archiv '%s' je
    OK.` passes on the old build, Slovak `Archív` fails: pick the language per row; a locked
    archive is reported by the core, not the plug-in; a slim lock does not compile in plug-ins
    built for an older Windows macro; `SplU8TrimTornTail` on code-page text drops a final
    accented letter - trim only what was cut; a "local path" on download ends with the remote
    name (the server's bytes) - the review found it as a regression (a readable box would have
    been garbled).
  - Per-plug-in records with every composition and its verdict: `triage/*.md`; defects seen on
    the way are in NEXT-WORK D.
- 131-plugin-defect-batch: **about thirty notes of 130 ("seen by reading"), each measured first**,
  a verdict per item in `items/*.md`. Real and fixed, the serious ones: **FTP crashed on a host
  name with `%`** (`ftp://a%sb/`: the name was printed into a buffer then used as a printf format;
  `FTPDoublePercents` in `ftputils.h`); **a ZIP self-extractor favourite with a name of 50+ UTF-8
  bytes did not load and was deleted with its options at the next save** (names are UTF-8 from the
  dialog to the registry now, compared with `SalNameOrderCompareCI`); **SFTP acted on cut paths**
  (`PosixPathAppend` / `LocalPathAppend` return nothing when the result does not fit and every
  caller refuses; a move deletes nothing) and showed no or a stale reason (`SetLastErrorFromSftp`
  reads the server's status); PictView *Update Thumbnail* could not open accented paths (a
  code-page path for an engine that reads UTF-8) and cut paths at `_MAX_PATH` without a
  terminator; PE Viewer's narrow `%ls`; Undelete's virtual folder names (code page used as names);
  Renamer's stale Windows reason and its histories read with 260 bytes; DiskMap's
  `CZStringBuffer` off by one; File Comparator's 32-byte font field; 7-Zip's `((int*)&err)[1]`.
  Core: the last three code-page templates of `CheckAndCreateDirectory`, the plug-in dialog
  subject cut at `MAX_PATH`. Spanish 7-Zip "es Aceptar", "SFTP error" in seven languages (pinned).
  - **Not defects / unreachable** (recorded): the three FTP notes called most serious - `char` is
    unsigned in every plug-in (`/J` in `plugins/shared/vcxproj/plugin_base.props`), and the core
    never passes a user part of 260 bytes or more; 7-Zip's `SetWindowText` (A) on a core
    `CStaticText` is right (the control reads the bytes as UTF-8 - the W call would be wrong).
  - Probe `probe/batch131_probe.ps1`: 0.1.9 crashes, the new build shows the message. Most rows
    need a server, a volume or a special file and were not driven (list in the fix-log). SFTP
    harness 85 / 0; regressions 113, 117, 127, 129, 130 clean.
  - Three reviews, no blocker: `StrICmp` on UTF-8 folds continuation bytes through the code
    page's table (`VÍR` = `VÝR`) - a UTF-8 name is compared with the name rule; a third template
    site in the core was missed; one unchecked join in SFTP.
  - Left: NEXT-WORK D (PictView's EXIF writer can replace a malformed JPEG by a truncated one;
    SFTP's silently ended listing; FTP autorename).
- 132-pictview-thumbnail-verify: **Update Thumbnail repaired, with a rule that it cannot lose
  anything**. Measured first: EXIF.DLL (the old libexif "libjpeg" reader/writer) reported success
  for 6 of 13 shapes of JPEG it had spoiled (every APP1 parsed as Exif - **XMP became an empty
  Exif block**; the loader returns at the first thing it does not understand and the writer
  writes what was collected; 16-bit lengths wrap) - but **the command never reached it**: the
  built-in engine refused the scaled JPEG in memory since 006 (the note of 131 "possible loss,
  more files reach it now" was wrong - a premise not measured). Three independent layers:
  `src/common/saljpegkeep.h` (`SalJpegRewriteKeepsFile`: the new file differs only in ONE
  thumbnail carrier - an Exif APP1 or the JFXX APP0 blocks; bytes from SOS to the end of the file
  identical; not understood = no), the plug-in's check before `SalReplaceWithTempW`, and the
  library (no APP1 is parsed on load - raw bytes until `jpeg_data_set_exif_data` replaces the
  first Exif block; incomplete data and oversized blocks fail the save).
  `WicSaveJpegThumbnail` in `wicengine.cpp`.
  - Probe `probe/thumb132_probe.ps1` in three modes: `fixed`, `before` (0.1.9: nothing happens),
    **`oldlib`** (new plug-in + EXIF.DLL of 0.1.9: what the old library spoils is refused by the
    plug-in alone). `probe/exifdll_measure.py` calls the DLL directly (ctypes, Pillow).
  - Review (own ASan harness, 24,000 mutated files): an Exif block behind APP12 "Ducky" / APP14
    was serialised again with private tags dropped while only a JFXX block was added, and the
    rule said "same" - hence "one carrier changes" and raw Exif blocks; a wild read in libexif
    (IFD offset near 4 GB) guarded.
  - Traps: `jpeg-data.c` is ISO-8859-1 (edit bytes); the engine never sets `PVFF_EXIF` (the
    viewer's Exif dialog and auto-rotation are dead - left); owed: real camera files (MakerNote).
- 133-sftp-server-verify: **the first GUI probe of the SFTP plug-in against a server**
  (`probe/sftp133_probe.ps1` + `probe/fixture133.sh`: container `tandem-sftp`, address typed into
  Change Directory, password dialog answered, the core's commands 727-730 posted, the server's
  state read through `docker exec`). It showed 131's SFTP fixes working (on 0.1.9: no reasons, a
  file stored under a cut local name, a directory created with a 155-byte name instead of 250).
  **`CSFTPSession::ListDir` returned TRUE for a listing that ended with an error** (`rc <= 0`
  was "end"): a copy took 9 of 30 files without a word. Only `rc == 0` completes a listing now;
  `DeleteRecursive` removes a directory only when every item of it is gone (no request to the
  server "it will refuse if not empty"); messages are composed on the heap (`SFTPShowPathError`
  - 1,200 bytes lost the reason behind a long path); `sftp://` with two slashes is accepted.
  - **Premises corrected by measuring**: a move does not delete what it did not download - it
    deletes only top-level files, **a moved directory stays on the server whole** (left,
    NEXT-WORK); OpenSSH's `sftp-server` does not list names whose full path passes its `PATH_MAX`
    (4,096 = the plug-in's own limit), so the remote "too long" refusal cannot be reached with
    it - the local join can (a long target folder).
  - Seam `TC_SFTP_PROBE_LIST_FAIL` (debug only) built in FIRST with the old logic, so before and
    after come from one tree. libssh2 does not record an error for `BUFFER_TOO_SMALL` - the
    session's text is used only when its code is the call's code (review).
  - Probe notes: F-keys posted to the panel do nothing on the hidden desktop - post the command
    ids; a re-opened input dialog after an error must be cancelled, or the probe loops.
- 134-ftp-mixed-templates: **the FTP client on the rule of 127 / 130, and its log as UTF-8**.
  Map = the read-only triage of 130 (`specs/130-plugin-mixed-templates/triage/ftp.md`, about 104
  sites); measured first with a probe and **its own FTP server** (`probe/ftp134_server.py`,
  standard library: an accented tree, refusals with the name as UTF-8 / code page 1250 / none,
  a slow file, every received line logged as hex): 9 garbled texts in Czech, **2 in English**
  (the log, and a message with a code-page reply) - both only deduced by the triage. Shared
  pieces first (`LoadStrU8`, `FTPTextToU8`, the core's `GetCommonFSOperSourceDescr` as UTF-8),
  then **four parallel packages by file group with written contracts between them** (who gives
  UTF-8 after the feature: `GetProxyError`, `GetTypeNameForUser`, the log sink) - the build of
  37 files was clean at the first attempt. The log: `CLogs::LogMessage` makes every message
  UTF-8 on its own, so 85 plain texts needed no change; Save writes a BOM, Copy is Unicode.
  - SC "nothing sent changes" is measured: the server's byte logs before / after are identical
    (`probe/compare_server_logs.py`).
  - Review found one real regression: **`SplU8ToW` into a list view's 260-unit buffer returns 0
    also when the text does not fit** - a long cell that had become valid UTF-8 fell back to
    the code page with every accented letter doubled (`FTPCellTextToW`). And: a "torn tail"
    rule must not drop a code-page letter - convert the tail, do not cut it.
  - Probe traps: the `ftp\.spl$` pattern also matches `sftp.spl`; the welcome-message window
    and the "queue still holds operations" question at exit; a PowerShell 5.1 script must stay
    ASCII (a literal U+FFFD slipped in through the editor).
  - Not driven: bookmark dialogs, password prompt, Save / Copy log, FTPS - fix-log, section 5.
- 135-pictview-real-photos: **132 measured on real camera files - and it damaged a third of
  them.** `probe/exif_real_measure.py` over 91 files of the public collection
  `ianare/exif-samples`: libexif's parse-and-serialise changed or shortened the MakerNote in 23
  of 82 (Nikon 28,378 bytes -> 1,413), moved it in 3, lost IFD0 tags; the rule of 132 passed
  them all because it did not look inside the Exif block ("by design", and the 132 review had
  listed MakerNote as not checked - **a "not checked" on user data is a task, not a note**).
  Now `src/common/salexifthumb.h`: the thumbnail swapped with **no other byte moved** (cut and
  append at the end, or a new IFD1 appended and relinked), and `SalExifRewriteKeepsData` as the
  writer-independent check inside the rule. 82 of 82 the same; Pillow and WIC agree.
  - Review (ASan fuzz, 2.8 M calls): the "append" way left **the old thumbnail readable in the
    file** (privacy: people update a thumbnail after cropping) - zeroed now; allowed-to-change
    ranges must be proved to lie apart from real data (`SalExifIfdMeets`) or a wrong length in
    the file turns the Exif IFD into "thumbnail bytes".
  - Traps: `far` is a Windows macro; a Bash here-document turned `\\xFF` of a Python string
    into the byte itself inside a C++ source; `python -I` hides user-site packages (Pillow).
  - Real sample sets for file formats are worth fetching before a writer ships, not after.
- 136-ftp-verify-rows: the rows 134 left "read and reviewed only" driven in the program -
  bookmark dialogs (New / Rename / Remove), the password prompt, the login error with a UTF-8
  and a code-page refusal, Save log read back from the file. Rows live in 134's probe
  (`ftp134_probe.ps1`: BMK, PWD, LOGINU8, LOGINCP, SAVELOG; the server refuses users named
  `refuse-u8*` / `refuse-cp*`). 0.1.9: 6 FAIL in Czech, 3 in English; final build 31 / 0 in
  both. No defect found - the value is that the dialogs were started at all.
- 137-names-cut-at-byte: the two "name cut at a byte" notes of 131, measured: **Quick Rename on
  a plug-in file system** cut a typed name at 259 bytes and sent it (`lstrcpyn(newName, ...,
  MAX_PATH)`, `fileswn5.cpp`) - refused now; the review found the worse twin in the **in-place
  rename line**: when the UTF-8 form did not fit 259 bytes a "legacy A call" supplied the name
  through the code page, best-fit and cut. **FTP automatic rename** cut the shortened name at a
  byte: with an accented name the download failed with error 123 (not "another name", as the
  note said) - `SplU8WholePrefixLen` in `splunicode.h`. Rows QR250 / QRLONG in the SFTP probe of
  133 and AUTOREN in the FTP probe of 134 (the plug-in's setting written to
  `Plugins Configuration\FTP` for the run).
  - A whole-character cut can keep ZERO characters - then fail, do not create `.txt`.
  - Linux servers hold 255 bytes per name, so the cut 259-byte name was refused by the test
    server; the defect needs a server with longer names. Measured facts beat the note.
- 138-sftp-move-directory: **Move from an SFTP server moves directories** (they were copied and
  stayed whole). Each item removes its own source: a file after `RemoveMovedFile` confirmed the
  local size equals the server's (asked again), a directory when every item was moved. **The
  review found the loss path before the commit**: two remote names that are ONE local file
  (case, `a:b`/`a?b` -> `a_b`, trailing dots, 8.3 alias) - the second download overwrote the
  first after an ordinary "overwrite?" question and both sources were removed. The operation
  now remembers what it wrote **by file identity** and never writes such a file again. Also: no
  resume in a move; the local directory must really exist; one box for refused removals.
  - Rows M1, MTREE, MKEEP, MSKIP, MCASE, MBLOCK in the SFTP probe - the verdict is the server's
    and the disk's state, file by file.
  - Whenever a download becomes a delete: think of name collisions on the receiving side.
- 139-sftp-no-silent-overwrite: **SFTP replaces nothing without a question and never before
  the replacement is whole** (final review of the cycle; all of it in 0.1.9). Upload: `lstat`
  the target, ask (`ConfirmOverwriteRemote`), write to `.tcpart-<8 hex>` in the same directory
  (`OpenWriteNew` = CREAT|EXCL; the name does not derive from the target's - NAME_MAX), confirm
  the size, `Rename(temp, target, replace)`. **The route is decided on the EMPTY temporary
  file** (owner, group, permission bits made equal to the old file's, or else in place at
  once) - the first version decided after the data and sent a file twice; between its two
  passes a cancel truncated the target, and the complete temp was deleted before the in-place
  write was confirmed (second review). In place (after the question, logged) only for: a link
  or non-regular target, no right to create / rename there, another owner, set-id bits.
  Download over a local file: `SalCreateTempNextToW` + `SalReplaceWithTempW`. Quick Rename:
  `Rename(from, to, FALSE)` = plain `SSH_FXP_RENAME` after an `lstat`; a case-only rename is
  decided by listing the directory. Upload restructured like 138's download (tri-state, each
  item removes its own source, `DeleteLocalTree` gone, failed `Mkdir` / listing = failure,
  only name-surrogate reparse points skipped - aloud, heap block per level).
  - Rows UPASKNO, UPASKYES, UPFAIL, UPNEWFAIL, DLFAIL, RENEXIST, RENCASE, UPSYM, UPMV, UPMOVE,
    UPLINK; seam `TC_SFTP_PROBE_XFER_FAIL="<suffix>;<bytes>"` (debug). `Row-Up`: the probe's
    keys reach the LEFT list only - the local source is on the left.
  - "A plain rename never replaces" is OpenSSH's behaviour, not the protocol's: never rely on
    it alone. After a timeout libssh2 answers the next request of the same kind with the old
    reply - a failed request must mark the session dead (`NoteTransportError`).
  - The core shows its Copy / Move dialog again when a plug-in's operation fails: a probe
    that answers OK to everything loops.
- 140-sftp-dead-session: **after a timeout libssh2 leaves the request "sent" and answers the
  next request of the same kind with the OLD reply** (`session.h` `BLOCK_ADJUST`, `sftp.c`
  per-request `*_state`; stat / lstat / setstat share one). So a timed-out request ends the
  session: every `CSFTPSession` request returns at once on a dead session without calling the
  library (`NoRequest`), handles of a dead session are not closed through it (a leak until
  exit, never a double free), every loop in `operats.cpp` stops and removes nothing after it,
  one box. **Dead = every negative return code except SFTP_PROTOCOL, BUFFER_TOO_SMALL,
  BAD_USE** (`SftpRcIsDeadTransport`; the first version listed the dead codes and missed the
  raw keepalive / re-key results - review); a code read from `libssh2_session_last_errno` is
  judged by the narrow list of 051 and never EAGAIN (the library leaves EAGAIN there after a
  successful read). `ChangePath` reconnects once instead of returning FALSE - on a refresh
  the core would leave the file system. Special files: `SftpDownloadKind`, a stat following
  links before anything local is created (also `ViewFile`). Refused chmod / chown / mtime:
  counted, one box.
  - Rows DEADCOPY, DEADDEL, DEADMOVE (seam `TC_SFTP_PROBE_TIMEOUT_AT="<path suffix>"`, debug),
    SPZERO, SPFIFO. On 0.1.9 a link to `/dev/zero` reached 392 MB while the probe waited.
  - The 133 listing seam does not mark the session dead on purpose (its rows test the
    listing error path).
- 141-mask-name-cut: **`MaskName` cut silently at its buffer** (`lstrcpyn` for a NULL mask,
  `endBuf` otherwise) and its callers gave it `2 * MAX_PATH` (+200): measured on 0.1.9 - Copy
  / Move of a 250-CJK-letter name failed with error 123 (cut inside a letter at byte 719),
  Quick Rename likewise at 519, and a 256-letter name was renamed silently to 173 letters.
  The rule is now `src/common/salmaskname.h` (`SalMaskNameU8`: the whole result or an EMPTY
  buffer + "cut"); the core calls `MaskNameChecked`; `RenameFileInternal`, the Copy / Move
  script builder (two sites + the typed-mask buffer in `BuildScriptMain`) and Edit New File
  refuse instead of cutting; a result over 255 UTF-16 units is "name too long"
  (`SalNameTooLongForFileSystemU8`). `?` and literals consume whole UTF-8 characters (ASCII
  name + ASCII mask byte-identical to before: 12 million differential cases; the plug-in
  service `MaskName` follows). FTP upload autorename: `src/common/salftpautoren.h`
  (`SalFtpWholePrefixLen` steps back at most 3 bytes and only onto a lead byte - code-page
  names must not shrink to nothing as with `SplU8WholePrefixLen`).
  - Probe `specs/141-mask-name-cut/probe/maskname_probe.ps1` (CP250, MV250, CPD250, CP200,
    QR250, QR200, QR256). A one-element array handed to a PowerShell script block arrives as
    a string - `$x[0]` is then its first letter: cast `[string[]]`.
  - Old crash fixed on the way: OpenVMS autorename, `a_123;1` already renamed (`semicol` not
    moved with the text; `memmove` size -1).
- 142-pictview-thumb-unicode: **EXIF.DLL got wide exports** `EXIFReplaceThumbnailW`,
  `EXIFGetInfoW` (appended; the old ones are CP_ACP wrappers over the same code, converted
  with `MB_ERR_INVALID_CHARS` like the CRT's `fopen`). The plug-in looks the wide export up
  first and passes the `SplU8ToWExtAlloc` form - the same form its own read / compare /
  replace use - and falls back to `U8ToDLLPathAlloc` with an older DLL. Before: on a volume
  without 8.3 names a name outside the code page could not be updated at all (OK-only "Disk
  full?" box per file). **The six old ordinals are pinned in `exif.def`** - appending two
  exports made the linker renumber three of them. After FALSE the library sets
  `GetLastError` (`ERROR_INVALID_DATA` = refused file); the new file is created over the
  plug-in's temporary file (`CREATE_ALWAYS`, no delete first - the name stays reserved).
  `ThumbWriteFailed`: Skip / Skip all / Cancel; three separate skip-all flags (`FL_SKIP_ALL`
  replace, `FL_RO_SKIP_ALL` read-only question, `FL_WRITE_SKIP_ALL` write); read-only put
  back after an agreed replace.
  - Rows UNI, UNIXMP in `thumb132_probe.ps1` (`-UniRoot <folder on a volume without short
    names>`; on this machine C: has short names, D: and E: do not).
  - `jpeg-data.c/.h` are ISO-8859-1: edit by bytes.
- 143-diskmap-release-guard: **a Disk Map window is never destroyed inside one of its loops.**
  Measured on 0.1.10 (`probe/result_pre143.txt`): the program's normal exit crashed (access
  violation in freed `CShellMenu`) with the map's context menu or a shell command's window (the
  Delete confirmation runs on the map's thread inside `InvokeCommand`) open, and an installer's
  close with the menu open was NOT declined (a popup menu is no undeclared window) and crashed the
  same way - 118's record "milliseconds" was wrong. Rule `src/common/salloopclose.h` (header-only,
  `TestLoopClose143`): the window counts its loops (menu, own box, shell command;
  `GUI.LoopGuard.h` RAII scopes - the shell scope covers the WHOLE shell menu functions, shell
  extensions may pump messages in an STA call); `WM_CLOSE` first in `WndProc` (before
  `HandleMenuMessage`, which gets every message while a menu is open): inside a loop the close is
  pending, `EndMenu`, `IDCANCEL` to the thread's enabled `#32770` owned by the map (never while a
  shell command runs), closed by a posted `WM_CLOSE` when the last loop ends. File > Exit and Esc go
  the same way (`CloseOrDefer`; review MEDIUM). While inside a loop the map withdraws its 107
  declaration (`SetWindowClosesUnattended(h, FALSE)`), `DiskMapLoopsOpen` counts it and `Release`
  refuses an unattended close; when `KillAll` gives up, `Release` posts `WM_APP_CLOSEABANDONED`
  and the pending close is dropped (review LOW: the map closed by itself after "force? No"). A
  forced unload during a shell command still terminates the map's thread (Debug: leak reports) -
  the force semantics of every release. Probe `probe/release_guard_probe.ps1` (E0-E6, M1-M3,
  U1-U4): 34 / 0, control 27 / 7; 118 rows M1-M4, X1 11 / 0. saltests 21,794 -> 21,829. Review: File > Exit / Esc through `CloseOrDefer` (MEDIUM); the abandon drops only Release's request (`DISKMAP_CLOSE_FROM_RELEASE` in `wParam`; second round).
- 144-archive-key-repointed-drive: **the key choice of 109 compares with the identity the other panel
  read at ITS open.** Measured on 0.1.10: both panels on `T:\arc.zip`, the SUBST letter re-pointed
  from A to B between the opens (twins: equal size and time) - the second panel's F3 showed A's
  member and its F4 edit was packed into B (B's member replaced, silently): `SetArchiveCacheKey109`
  read BOTH identities through the names at the second open, and both names named B. Now
  `CFilesWindowAncestor::ZIPArchiveIdentity` is taken from the very handle that gives the archive's
  date and size (`SalFileIdentityFromHandle` + `SalFileIdentityVolumeTraits`, passed to
  `SetArchiveCacheKey109(listedIdentity)`), the other panel's archive is never read by name there
  (also no wait on a dead share); `SalArchiveCacheKeyChoice` unchanged. `ZIPArchiveCacheKeyFailed`:
  a key that could not be built (memory) is never rebuilt from the name (it could equal the other's)
  - uses of the key refuse until the archive is reopened. 109 probe case `resubst-both`. Results:
  109 probe 19 / 0 / 0 (renet driven), 108 30 / 0 and 2 / 0, 112 14 / 0. **Left (review MEDIUM,
  feature 145)**: pending F4 edits are packed back into the file the name names NOW.
- 145-pending-edits-repointed: **a pending edit is packed back only while the archive's name still
  leads where it led at the open.** Measured (control `Debug_x64_pre145`): a panel on `T:\arc.zip`
  with an F4 edit pending, the letter re-pointed to a twin - leaving packed the edit into the twin
  (its member replaced); a refresh did not notice (size and time only). The decision is the FINAL
  PATH, not the file id: archivers update by renaming a new file over the archive (a new id at the
  same place - control `replace-pending` must keep packing). The panel keeps `ZIPArchiveFinalPath`
  from the open's handle (`SalGetFinalPathOfHandleU8Alloc`, split from 107's helper);
  `ArchiveNameLeadsElsewhere(name, h)`: the final paths differ (both known) or 144's volume serial
  differs (another volume at the letter). Used in the refresh's change test (reopen) and in
  `CheckAndPackAndClear` before `PackCompress` (refused like a failed pack: `IDS_UPDATEFAILED` -
  Yes retries, No = Archive Update with *Copy Selected To...*); `RereadZIPArchiveFinalPath` after
  a successful pack (a symlinked archive replaced by a file). 109 probe: op `replace`, per-step
  `Want`, a `PackFailedHook` in `Serve`; cases `resubst-pending`, `replace-pending`,
  `resubst-refresh`, `resubst-back` 4 / 0 (control 1 / 3); whole 109 23 / 0; 108, 112 unchanged.
  Left: archive operations through a re-pointed name (146); false refusals after a server
  re-spelling / DFS failover (one refused pack, recorded).
- 146-archive-ops-repointed: **no archive operation through a name that leads elsewhere than when the
  panel listed it.** Measured: F8 on x.txt through a re-pointed `T:` deleted the twin's x.txt; F4
  through it, then the letter pointed back, put the twin's member into the first archive (review).
  `CFilesWindow::RefuseOperationIfArchiveMoved(parent, name)` - the ACTING panel only, 145's
  `ArchiveNameLeadsElsewhere`; the existing `IDS_ARCHIVEREFRESHEDIT` note (not when edits are
  pending - the refresh shows it) and `WM_USER_REFRESH_DIR`. Checked RIGHT BEFORE the archive is
  touched (after the confirmations): `PackUncompress` / `PackDelFromArc` in `UnpackZIPArchive`,
  both `PackUnpackOneFile` (F3 / F4, as a failed unpack), packing into the target panel's archive
  (`FilesAction`, `fileswna.cpp`), the paste of copied archive items (`salshlib.cpp`). Do not post
  `CM_LEFTREFRESH` / `CM_RIGHTREFRESH` from code - they zero the stop counters. 109 probe ops
  `delete`; cases `resubst-delete`, `resubst-f4back` (controls FAIL); whole 109 25 / 0; 108, 112
  unchanged. Left: paste of items copied before the panel left / reopened; no final path from
  the redirector = only the volume serial.
- 147-plugin-close-boxes: **measured first: with a File Comparator or Checksum box OPEN, a normal
  exit closes cleanly and an installer's close declines** (both defer their close while a box is
  open - `CM_EXIT` / `WM_CLOSE` close the owned dialogs and repeat); probe K1-K3 7 / 0 before and
  after. By reading: Checksum's `WM_DESTROY` waited `INFINITE` without handling messages while a
  worker's `DialogError` (owner = that window, `DialogBoxParam` -> `EnableWindow` = a send to it)
  could block - a deadlock; now the wait handles SENT messages only (`PM_QS_SENDMESSAGE`) and
  closes a box that slipped through, and `SafeReadFile` / `SafeOpenCreateFile` show no box once the
  worker's `Terminate` is set. File Comparator: the fcremote receiver ended at the start of
  `Release` is started again when `Release` returns FALSE without force. 118 probe 58 / 0. Left:
  the comparator's hex view may show a stray box during `WM_DESTROY` (no crash);
  `CFileMapping::Destroy` keeps `FileSize`.
- 148-undelete-numbering: **equal deleted names are numbered past every name the list holds.**
  Measured: two deleted `a.txt` and a deleted `a (1).txt` restored together - "overwrite
  `a (1).txt`?" (Yes lost the third file's content). `src/common/salnumbername.h` (header-only):
  `SalNumberedNameAlloc` (AddNumberSuffix's rule, byte-identical without a collision),
  `SalPickNumberedNames` - per original name the next number whose result is neither a kept name
  nor one chosen before (`SalNameOrderCompareCI`); sorted sets with binary search (the first
  version was quadratic - {All Deleted Files} holds thousands of `Thumbs.db`). Used by
  `CFileList::RenameDuplicateFiles` (fs2.cpp, the restore list) and the FAT listing (`fat.h`, only
  deleted items numbered); the FAT recursion no longer stops at a one-item folder (pre-existing).
  114 probe: image kind `num`, row `num`; 114 33 / 0 / 4, 115 23 / 0 / 2; saltests +13.
- 149-checksum-long-lines: **Checksum Verify takes a list line of any length.** Measured: a line
  whose relative path had 817 bytes stopped the whole Verify ("Cannot finish operation because
  of too long name.", no window). `FILEINFO::fileName` is a malloc'ed `char*` (destructor); the
  loader sizes the name by the line and the path by the folder + name (`ParseDigest`,
  `SalCslBuildPath` fail only for a small buffer); the Focus button refuses a path longer than
  `Focus_Path` instead of cutting it; `SetDispInfoText` shows a name longer than the list view's
  260-character label with a leading ellipsis (it was EMPTY - review). Probe L1; 117 82 / 0.
  Left: the core's `FocusNameInPanel` cuts at `MAX_PATH + 200` (NEXT-WORK 5a).
- 150-focus-name-long-folder: **"show this file in a panel" never cuts the path.** Measured:
  Checksum's Focus of a file in a 589-byte folder - "Error Changing Directory" with the path cut at
  byte 459 (`FocusNameInPanel`: `lstrcpyn` into `MAX_PATH + 200`). Whole `CSalHeapString` copies;
  a name of `SAL_FIND_NAME_U8` or more (no file's name; `NextFocusName`) refused. Review: the same
  in `PostFocusNameInPanel` (the "name is too long" boxes' Focus - static buffers of the panel's
  limits, the message is posted), PictView's `Focus_Path` (MAX_PATH -> 3 x MAX_PATH, refused
  beyond), the Plugins / Shares dialogs. Probe F1; 149, PictView 120 unchanged.
- 151-plugins-dialog-focus-path: **the Plugins dialog's Focus builds the plug-in's path whole in
  UTF-8** (`GetModuleFileNameU8`, `CSalHeapString FocusPlugin`) - it was `GetModuleFileName` A +
  an unbounded `strcat` into `MAX_PATH`. Regression row P1. The loader's same pattern: NEXT-WORK
  item 19 (the install-path chain).
- 152-pictview-print-preview: **PictView's print preview shows the picture** - empty since 006:
  `CreatePreview` asked `PVSaveImage` for scaled raw rows, which the WIC engine refuses
  (`PVC_UNSUP_OUT_PARAMS`). Drawn now like the print: `PVSetStretchParameters` (signed = mirror) +
  `PVDrawImage` into a DIB, the viewer's stretch given back (`CPrintParams::DisplayStretchX/Y`, and
  the live one again after the dialog). `SelectRect` is in the coordinates of the picture *as
  shown* (mirrored). The cache is keyed on `bSelection` too. **Trap:** the preview control answers
  `WM_PRINTCLIENT` so a probe can capture it - `PrintWindow` of the *dialog* (flags 0) works on the
  hidden desktop, `PrintWindow` of a child control returns FALSE; a viewer check comparing only the
  picture's box passed the negative control (compare the colors' counts). Probe 21/0, control 7
  FAIL. Print-side leftovers: NEXT-WORK 6a.
- 153-archive-member-changed-warning: **the Archive Update dialog marks a file whose member
  another program changed in the archive since the F4** (112's trade-off SF1). The F4 keeps the
  member's listed size/time and the archive file's time/size (`CFileTimeStampsArcStamp`);
  `CFileTimeStamps::MarkChangedInArchive` compares the archive file first and lists it again
  (`PackList`, a temporary directory) only when it changed; rules in `salarcedit.h` (+ saltests).
  New string 12174 (`IDS_ARCUPDATECHANGEDINARC`), eight languages; the list's horizontal extent is
  set now. **Trap:** after a FAILED `ListArchive` the plug-in data must not be released - the
  7zip plug-in deletes them and leaves the pointer set (review CRITICAL, measured: a crash).
  Limit: the same size and time = unchanged. Probe 11/0, the build before 5/6.
- 154-drain-loops-wide: **typed text survives the core's drain loops** (093's leftovers). Nine
  loops that dispatch to windows during an operation take the wide forms (the end of suspend
  mode, the worker's suspension, start-up, `WM_QUERYENDSESSION`, the external archiver's wait,
  registry work, Compare Directories' and ZIP's progress, the viewer thread). Measured: Cyrillic
  typed into the command line while the suspend-mode drain runs arrived as `???`. **Trap:** a
  probe that posts after a sent activation races the main loop (2 of 4 caught) - hold the
  target thread (SuspendThread) while posting. Menus unchanged (code-page mnemonics against
  code-page texts). Probe 7/0, before 6/1 (7 of 7 runs).
- 155-refusal-texts: **refusals say what is refused** (item 10). Core 12161-12163 (folder copied
  onto itself, moved into itself / a subfolder, pack into itself with "leave it out of the
  selection"), Renamer 1243/1287 (a file / a folder moved onto itself; the Renamer has no copy
  mode - its copy onto itself is a cross-root rename). A folder copied onto itself BY NAME is now
  refused at the folder (it descended and the first file was refused "a file"; an empty folder
  not at all). **Traps:** DeepL's informal register (pins); `translate.merge --module renamer`
  re-lays out 159 controls - keep only the string entries. Probe 10/0, before 3/7.
- 156-drag-image-text: **the selection's "N files" text in languages with accents** (a user report
  for 0.1.9: the drag image read "vybran? 2 soubory"). `ExpandPluralFilesDirs(..., u8 = TRUE)` in
  `CreateDragImage` (drawn as UTF-8 since 043) and in the Copy/Delete-from-archive and Pack subjects
  (`LoadStrU8` templates - the mixed string was shown through the code page: "Kop?rovat 5 soubor?
  z archivu do" garbled in the template). **Rule:** a text built by `ExpandPlural*` takes the
  encoding of its sink. Probe 10/0 (Czech UI), before 8/2; the drag image is a person step.
- 157-ftp-infoline-plural: **the plug-in API `ExpandPluralBytesFilesDirs` returns UTF-8** (contract
  in `specs/157-*/contracts/`; interface 107 unchanged): the FTP client's information line read
  "bajt? v 3 vybran?ch souborech" (a code-page template around UTF-8 numbers, drawn as UTF-8).
  By reading (the information line exposes no text); a person step.
- 158-case-sensitive-overwrite: **a case-sensitive folder offers the overwrite of another file**
  (item 11): Quick Rename / F6 `a.txt` -> existing `A.txt` (another file) asks to overwrite instead
  of "(183) already exists" - only when `SalFileIdMatch` proves two files (`provenOther`, also for
  the 8.3-name clean-up); 092's case-only exclusion stays otherwise. A decision recorded. Probe
  10/0, before 7/3.
- 159-portables-infoline: **the Portables information line at the device level as UTF-8**
  (`SplLoadStrU8`; it was code page - "vybran? za?izen?"). By reading; a person step.
- 160-drop-into-long-archive: **drop / paste into an archive of a 260+ byte name** (item 12):
  `CTmpDragDropOperData::ArchiveOrFSName` on the heap; the packer is asked before an empty archive
  is deleted and recreated (review). The clipboard copy FROM such an archive needs the shell
  extension - not shipped, unreachable (its copy hook is code page and cuts at `MAX_PATH`).
  By reading (no OLE drag or clipboard on the hidden desktop); a person step.
- 161-portables-plural: **Portables "N selected devices" takes its plural** (upstream): the
  pattern `{2:s|0||1|s}` named a parameter that does not exist, `ExpandPluralString` stopped at
  the brace; a pattern per language pinned in `ui-overrides.json` (cs "2 vybraná / 5 vybraných
  zařízení"). **Trap:** `{n:...}` is 1-based and a group without an index takes the NEXT
  parameter. Checked with a port of the expander (`probe/plural161.py`).
- 162-ftp-long-typed-path: **a typed FTP path is never cut at `FTP_MAX_PATH` - measured, no
  change** (item 13). The core hands a plug-in at most 259 bytes of user part
  (`ChangePathToPluginFS`, `ChangeDir` "plugins do not support longer paths",
  `ChangeAndListPathOnFS` `user[MAX_PATH]`; the F5 target field, 121): 242 bytes of path reach the
  server whole, 243 are refused by the core; the plug-in keeps 300 / 609. Find *Look in* has no
  maximum (`CSalPathBuf`). **Trap:** a plug-in's own buffers over `MAX_PATH` are not reachable
  through the core - judge a plug-in cut by the core's cap first (121 had judged by reading).
- 163-identity-leftovers: **a long name no longer stays selected after a dialog** (item 14).
  `SelectFocusedItemAndGetName` cut the temporarily selected name at `MAX_PATH` bytes: a 260+ byte
  UTF-8 name stayed selected after Quick Rename / Change Attributes / Change Case / Pack / Email /
  Convert, and the next Delete with the focus elsewhere asked to delete it (probe 9 / 3 before,
  12 / 0 after). Now `CSalHeapString`; `UnselectItemWithName` on `SalNameEqualOrdinalCI`; Find's
  relative ignore kind on `SalFindIgnoreRelativeMatch` (`salfindignore.h`; the old byte fold
  missed Č/č and merged ĥ/Ĺ); Undelete's view key on the heap. **Trap:** a probe that deletes
  `*.txt` here sends them to the maintainer's Recycle Bin ("Use Recycle Bin For") without a
  question - use another extension and switch the bin off.
- 164-zip-delete-cost: **deleting many members from a large ZIP in n log n** (item 15). Per
  deleted member `DeleteFiles` walked the central directory twice (113's bound
  `SalZipNextMemberOffset`, `UpdateCentrDir` with a memmove): 30,000 / 15,000 took 21.9 s (Debug),
  quadratic. `salzipdelete.h`: a sorted offset index (binary search) and one pass
  `SalZipApplyDeletions` after the loop for the members processed so far; only when the directory
  reads whole, the members ascend strictly and memory suffices - else the old code. After: under
  0.5 s, 100,000 / 50,000 1.0 s. saltests compare it with a byte-level port of `UpdateCentrDir`
  on random directories (a mutation control fails them). **Trap:** the plug-in's entry counts are
  16-bit (165).
- 165-zip-entry-count: **ZIP archives of 65,535+ entries get the right count** (found by 164's
  review). The counts lived only in the end record's 16-bit fields: Pack of 70,000 wrote 4,464,
  Add to 66,000 wrote 464, deletions counted down from 0xFFFF; zip64 end records only for size or
  offset. Now 64-bit counts in `CEOCentrDirRecordEx`, derived when written
  (`salzipcount.h` `SalZipEndRecordCounts`, zip64 from 65,535 on), a changed archive is written
  with its walked record count (repairs archives earlier versions wrote). **Traps:** a
  self-extracting archive keeps 16-bit counts (its stub reads the end record where zip64 records
  would go); the data was intact all along - Python's zipfile walks by size, so a count check
  must read the end records themselves (`probe/zipcount.py`).
- 166-translation-layout: **the translation drift measured; the Markdown Viewer's configuration
  translated** (item 16). The ZIP drift is 063's check box allowance (about 20 lines per
  language). The Markdown dialog 310 (088) was English in all 8 languages - translated, the notes
  that needed three lines in two pinned. `widen` no longer grows past a group box frame.
  **Measured: 711 clipped labels** in the shipped translations (English 0) -
  `probe/layout_check.py`; the merge cannot fix them (no free space). **Traps:** `--dry-run`
  writes nothing - measure drift with a real merge and `git checkout`; the program's dialog font
  is `MS Shell Dlg` (not `2`); a probe must not run while the maintainer's own instance runs.
- 167-binary-cosmetics: **the 076 cosmetics** (item 17): `utils\sqlite.dll` has a version resource
  (`src/vcxproj/sqlite/sqlite.rc`), every Release binary is built with `/guard:cf`
  (`src/Directory.Build.targets`; `fcremote` opts out with `TcNoControlFlowGuard` - no CRT, no load
  config, LNK4266), the dead `SalGetProcessId` (`ZwQueryInformationProcess`) removed. Release
  probes 097, 119, 127, 088 identical to Debug. **Trap:** a project without the CRT gets the CFG
  flag without effect - check `dumpbin /headers /loadconfig`, not the flag alone.
- 168-probe-artefacts: **item 18's probe artefacts explained** - 088 `viewers_probe` N3 counted
  Windows 11's UAC input indicator windows; 093's Find-menu rows broke after the first popup was
  closed by the Find window's start-up (the probe now lets it settle: 6 / 6 clean). **Trap:** a
  posted Esc to any window of the thread ends `CMenuBar`'s loop (`PeekMessage(NULL)`) - a
  hypothesis that the loop survives was wrong; log the popup's thread (0 = already gone).
- 169-change-case-utf8: **Change Case renames accented names correctly** (B-4, 068 F-P5-13).
  `AlterFileName` folded UTF-8 bytes with the code page's tables: Change Case renamed
  "žluťoučký kůň.txt" to "żLUťOUďKý Kůň.TXT" (a valid, different name), "ελληνικα" to
  "ελληνΥΪα", failed with error 123 for others; the panel's name format option showed the same.
  `salaltername.h`: whole characters via `LCMapStringEx` (invariant), only same-length mappings -
  the name keeps its byte length (callers' buffers). saltests: 168,000 ASCII cases equal to the old
  algorithm. **Trap:** `fix_probe_lib`'s `Find-Ctl` finds edits and combo boxes only - a probe
  that sets radio buttons through it sets nothing (look the button up; `BM_CLICK`).
- 170-install-path-unicode: **the program starts from an install folder outside the code page**
  (item 19, the install-path chain). `GetModuleFileName` A gave '?' (a per-user install under a
  user name in another script): the language module did not load - the program did not start -
  and no plug-in would have loaded. `SalLoadLibrary` / `SalGetModuleDirU8` (`salfileio.h`), the
  start, the language dialog, `CLanguage::Init`, the plug-in loader and its folder searches wide;
  the Add plug-in dialog wide. Probe 21 / 0 (before 8 / 4; also the first start after an update:
  20 of 20 plug-ins kept). **Trap:** a copy of the build in a temporary folder shares the registry
  key - `Plugins.ver Version (x64)` = 0 forces the first-start processing for a test.
- 171-install-path-rest: **toolbar icons, conversion tables and sqlite.dll from such a folder**
  (after 170): `svg.cpp` (the toolbar fell back to the old bitmaps - seen in a picture),
  `codetbl.cpp` (no conversion table), `shiconov.cpp` (`sqlite.dll` for the Google Drive folder)
  by UTF-8 paths, wide. **Trap:** `PreloadAllConversions` enters a critical section that
  `FreePreloadedConversions` leaves - an early return there is still paired.
- 172-core-save-dialogs: **the core's file dialogs are wide** - the export of the configuration
  (a Cyrillic name failed as `??????.reg`), the viewer's Copy to File (refused EVERY accented name,
  Czech too, with 123: the A dialog returns code-page bytes, the consumers are UTF-8) and Open
  File, `BrowseCommand` / `BrowseDirCommand` of the configuration's *Browse...*. Probe 16/10 ->
  26/0. **Traps:** the Vista dialog's name field is `Edit` 1001 in a `ComboBox` (not 1148) - a
  probe that does not find it may click Save into the user's folder (it wrote
  `%APPDATA%\Tandem Commander\config_.reg` once); `BrowseCommand`'s fields keep `MAX_PATH` bytes -
  a longer name is refused. Left (NEXT-WORK 5c-5e): the viewer's overwrite deletes before it
  moves, a failed export deletes the old file, the export writes '?' for letters outside the code
  page (reglib reads with A functions).
- 173-viewer-copy-replace: **the viewer's Copy to File replaces in one step** (`SalReplaceWithTempW`,
  rule 105; string 12164 names a temporary file that kept the only copy). **Trap for probes:** on
  Windows 11 NTFS a delete with another `FILE_SHARE_DELETE` handle open is POSIX-immediate - the
  classic "delete pending, the move fails" needs FAT or SMB; measure what delete-then-move loses
  instead (attributes; the creation time survives by NTFS name tunnelling). **Translations:**
  `translate.merge` now also re-lays out ~20 controls per language (166's `widen`) - commit only the
  new entry unless the layout is the subject.
- 174-config-export-unicode: **the configuration export is UTF-16 v5 and never deletes a backup**:
  reglib's system registry (core build) works through the W functions with UTF-8 names and
  `SalRegQueryValueExW8` / `SalRegSetValueExW8` data; the dump is composed in memory and written as
  "Windows Registry Editor Version 5.00" through a temporary file and `SalReplaceWithTempW`; a v5
  import becomes UTF-8. Before: Cyrillic values exported as '?', a Cyrillic key name made the whole
  export fail, a failed export deleted the existing file. **Compatibility:** REGEDIT4 files of older
  versions are code page and keep importing (names via `SalLegacyToU8Alloc`, data via the W8
  helper's code-page tolerance, DBCS scanning only for REGEDIT4).
- 175-replace-in-one-step: **Files > Convert and Quick Rename replace in one step** - Convert
  through a flushed temporary file and `SalReplaceWithTempW` (before: the converted file lost its
  alternate data stream - delete + move made a new file), Quick Rename onto an existing file with
  `MOVEFILE_REPLACE_EXISTING`. **Probe trap:** after a failed Quick Rename the dialog opens again
  - a probe that answers it retries the rename.
- 176-pack-overwrite-safe: **Pack with "Overwrite" keeps the old archive until the new one
  exists** - the archive is moved aside (`arcXXXX.tmp` in its folder), deleted after a successful
  pack, put back after a failed or cancelled one (before: deleted first - a failed pack lost it).
  Probe `overwrite_probe.ps1` is 119's probe with its own cases.
- 177-move-over-one-step: **closed by measurement** (no code change) - F6 Move onto an existing file
  deletes the target, then moves; a source held open without `FILE_SHARE_DELETE` fails the first
  move with 32 before that branch (probe `move_over_probe.ps1`: the target kept). Only a lock that
  appears between the delete and the move loses the target.
- 178-fsoper-descr-long-name: `GetCommonFSOperSourceDescr` keeps a name it is given whole (it was cut
  at `MAX_PATH`, possibly inside a letter - the FTP upload's caption); not driven (no FTP server).
- 179-pictview-print-fit: PictView's print mirrors by a stored negative size only with Fit off (the
  preview's rule, 152) and computes the full-image size with `MulDiv` (no 32-bit wrap); not driven.
- 180-errortext-inserts: system error texts with inserts (193, 216, 34) are formatted - every insert
  becomes "..." (`src/common/salfmtinserts.h`: FROM_SYSTEM | ARGUMENT_ARRAY; not IGNORE_INSERTS,
  which leaves a '%'); before: "System error 193, text description is not available.". Use the header
  for any new FormatMessage of a system error.
- 181-shortcut-long-folder: a `.lnk` in a folder of more than MAX_PATH bytes / characters opens
  (Enter, Focus Shortcut Target) - `SalShellLinkLoadNameAlloc` (`salshelllink.h`): the Load name on
  the heap, `\\?\` from MAX_PATH characters on.
- 182-shortcut-error-long-name: Focus Shortcut Target on a broken `.lnk` with a long name crashed
  ("Stack memory corruption": `sprintf` into `char[MAX_PATH + 300]`) - the text on the heap. Its
  review's sweep found more of the class (NEXT-WORK 5j, feature 183).
- 183-message-overruns: seven message texts with a name or path composed on the heap (ViewFile /
  EditFile, Email files, Make file list, force close, reinstall, a DOS packer) and the unpack
  dialog offered only a target that fits (measured: a Debug assertion at F5 from an archive with
  the other panel 1,062 bytes deep).
- 184-pack-unpack-name-cuts: `PackListName` (`pack1.cpp`) - a name for an external archiver's list
  file whole or refused (`IDS_PACKERR_PATH`); the `CharToOem` fallback was unbounded and could
  outgrow the UTF-8 name; a drop-unpack target over MAX_PATH refused. Not driven.
- 185-truncate-tail-trim: nine cut message texts end at a whole letter; an environment variable
  name of MAX_PATH bytes or more is not looked up cut; a message box's URL goes to the clipboard
  whole, as UTF-8. Not driven.
- 186-archiver-message-inserts: the external archivers' "command line too long" passes the whole
  command line (two routes `strcpy`-ed up to 1,040 bytes into `char[1000]`); "path too long" shows
  the UTF-8 path. Not driven.
- 187-share-name-too-long: `SalGetFullName` says "too long" (`IDS_TOOLONGPATH`) for a UNC server or
  share part over MAX_PATH - it said "a share / server name is missing" and offered the share list.
- 188-cloud-folder-detect: Dropbox and Google Drive detection read the shell folders as UTF-8
  (`SalGetFolderPathU8`) - the code-page `SHGetFolderPath` A failed `FileExists` under an account name
  with diacritics. Not driven.
- 189-regedt-multisz-end: Registry Editor - a `REG_MULTI_SZ` is one line whatever the number of NULs
  at its end (`salmultisz.h`, panel and Find); the Find window's copy of a text value is always
  terminated (it read past it: debug-heap fence bytes in the Data cell); its regexp search trims
  the NULs at the end, not a fixed 2 / 4 bytes. Windows adds a NUL when it reads back a text stored
  without one. Probe `multisz_probe.ps1` 3 / 4 -> 6 / 0 (+ RX, blocked by 190).
- 190-regedt-find-number: Registry Editor Find - `useNumber` / `number` set in regexp and hex mode
  (passed uninitialized to the search thread: a Debug run-time check box stopped the search).
  Refuted: a sign extension in the big-endian compare (plug-ins build with `/J`). Probe
  `find_number_probe.ps1` 3 / 3 -> 6 / 0; the 189 probe 8 / 0; negative control of 189's trim.
- 191-regedt-find-input: Registry Editor Find - the time fields' `char[20]` read with `MAX_KEYNAME`
  (stack overrun), a quoted hex pattern unbounded into `patternA[512]` (fatal memcpy overlap), a
  code-page pattern over 512 bytes (length -1 to memcpy) - all refused in `Validate` with a message
  (`IDS_LONGDATA` / the bad time format), `ConvertHexToString` takes its buffer size. `Error()`
  appends `GetLastError()`'s text - clear it first. Probe `find_input_probe.ps1` 3 / 1 (+ 0 / 2)
  -> 5 / 0.
- 192-regedt-find-numbers: Registry Editor Find - "0x" before a hex number (the help promised it),
  `HexStringToNumber` refuses a 17th digit (`ret >> 60`; the /10 test dropped the top digit),
  numbers compared only at their exact size; the Find item and the panel listing read a DWORD /
  QWORD only from a value that has its bytes (a `malloc(0)` buffer when all values are empty).
  Probe `find_numbers_probe.ps1` 2 / 3 -> 5 / 0.
- 193-unc-job-exit: the share list's job of a worker ended at exit (`TerminateAuxThreads`) is freed
  (`CUncSharesJob::FreeAbandoned`, a list under an `SRWLOCK`; not a job ended inside `realloc`); the
  Debug call-stack monitor queue is a `_CRT_BLOCK`. **Trap:** since Vista `TerminateThread` frees
  the thread's stack - its `CCallStack` lives there; every thread ended so (icon reader, CheckPath,
  cache handles, plug-in threads) leaves a `CallStacks` entry into freed memory: never read through
  that list's entries. Debug seam `TC_PROBE_UNC_CANCEL`; leak dumps read with `dbwin_lib.ps1`.
  Probe `unc_abandon_probe.ps1` 1 / 1 -> 2 / 0.
- 194-drop-shortcut-target: the drop target (`shellsup.cpp` `GetCurrentDir`) reads a shortcut with
  `SalShellLinkLoadNameAlloc` / `SalShellLinkGetPathU8` into a heap buffer (was `MAX_PATH` both
  ways; a long UTF-8 name went to a cut code-page fallback). Not driven (OLE drag = real mouse).
- 195-case-sensitive-copy: F5 Copy `a.txt` -> `A.txt` (or a folder) within a case-sensitive folder is
  a copy to another name (`fileswn6.cpp` `CopyTargetIsAnotherName`): a target that does not exist,
  or - in a folder whose `FileCaseSensitiveInfo` says so - one the identity read THROUGH links
  proves another file. Different ids alone prove nothing (path-derived ids on some mounts).
  Probe `cs_copy_probe.ps1` 7 / 3 -> 12 / 0.
- 196-renamer-case-sensitive: the Renamer overwrites an existing `A.txt` when renaming `a.txt` in a
  case-sensitive folder, proven another file ONLY by the temporary-name route (different ids and
  metadata are no proof before a delete: path-derived ids); the name rule `SalNameOrderEqualCI`
  instead of the code-page `StrICmp`. Probe `ren_cs_probe.ps1` 6 / 2 -> 8 / 0.
- 197-deep-junction-delete: **data loss** - F8 (no Recycle Bin) of a junction in a folder of 780+
  characters, or of a folder holding one, deleted the TARGET's files: the delete script took a
  reparse directory for a link only when `GetReparsePointDestination` succeeded, and it failed past
  `WCHAR[3 * MAX_PATH]`. Now any length, and `DeleteAsDirLink` fails closed (tag unreadable or a
  name surrogate = a link). **Rule: a destructive recursion never descends into a reparse
  directory it could not prove a plain one.** Probe `deepjunc_probe.ps1` 9 / 3 -> 12 / 0.
- 198-rename-proof-temp-name: Quick Rename and the worker's move prove an existing target "another
  file" for two spellings of one name ONLY by the temporary-name route (158 took different ids -
  no proof on path-derived-id mounts). Not driven (no such mount); 158's probe 10 / 0, 103's 46 / 0.
- 199-renamer-short-name: **data loss** - the Renamer renaming to another file's short (8.3) name
  ("LONGFI~1.TXT") asked "overwrite?" and deleted "longfilename.txt"; now the clash is moved aside
  for the rename and back (`TargetIsOnlyShortNameOfOther`, as the core's Quick Rename); such a name
  never reaches the delete branch (a failed move aside - the file held open - is a rename error).
  Probe `ren_83_probe.ps1` 3 / 1 -> 6 / 0.
- 200-pictview-rename-case: PictView's Rename of the shown image - the 092 name rule instead of the
  code-page `StrICmp`, and for two spellings of one name an overwrite only when the temporary-name
  route proves another file (as 196 / 198). Probe `pv_cs_probe.ps1` 4 / 1 -> 5 / 0.
- 201-short-name-clash-held: Quick Rename and F6 to another entry's short (8.3) name - when moving
  that entry aside fails (held open), never the overwrite question for it (Yes replaced the other
  file; F6's Retry after the other program let go would have); the move's error instead.
  Probe `short_clash_probe.ps1`.
- 202-pictview-short-name: PictView's Rename of the shown image to another file's short (8.3) name
  asked "overwrite?" and Yes replaced that file; now it is moved aside for the rename and back
  (`PvTargetIsOnlyShortNameOfOther` / `PvMoveAsideShortNameClash`, as the Renamer, 199); a failed
  move aside, or a folder where it cannot be told whose name it is, is the rename's error.
  Probe `pv_83_probe.ps1` 6 / 3 -> 9 / 0.
- 203-create-short-name-clash: the create paths' 8.3 clash - when moving the other entry aside
  fails (held open), `SalCreateFileEx` / `SalCreateDirectoryEx` report that error, never "it
  exists" (F5 asked to overwrite the other file; a copied folder was merged into the other folder),
  and `SafeFileCreate` (archive plug-ins) shows the create error instead of the overwrite question
  (Yes replaced the other file's content), at any path length (`salshortname.h`). FTP / SFTP
  downloads are not covered (205). Probe `create_clash_probe.ps1`.
- 204-unpack-short-name-folder: an archive member's folder that is only another folder's short
  (8.3) name went INTO that folder (and a same-named file there was replaced after a question
  under the member's path). During a plug-in's unpack the core knows its target
  (`CUnpackRootScope`); below it `MakeUnpackFoldersOwn` (from `CheckAndCreateDirectory` and
  `SafeFileCreate`) makes such a component a folder of its own (203's move aside); components that
  cannot be 8.3 are never looked up; the typed target keeps resolving. Probe
  `unpack_dir_probe.ps1` 6 / 4 -> 22 / 0 (ZIP, TAR, 7-Zip, Alt+F9, a drive root).
- 205-download-short-name-clash: FTP / SFTP downloads to a local name that is only another
  entry's short (8.3) name - SFTP replaced the other file and downloaded into the other folder,
  FTP's re-check turned the core's error back into "exists" (join / overwrite / resume). Now
  `SplPathIsOnlyShortNameOfOther` (`splshortname.h`, proven only); SFTP creates through the core's
  `SalCreateFileEx` / `SalCreateDirectoryEx` (203's move aside), FTP never sets `alreadyExists`
  for such a name (its automatic rename still numbers it). Probe `sftp205_probe.ps1` 4 / 4 ->
  14 / 0; FTP not driven.
- 206-renamer-short-name-folder: the Renamer's folder step (`CheckAndCreateDirectory`) - the
  backlog's "renames the other folder to its short name" is a no-op on NTFS (measured), but the
  step copied the found long name into `char old[MAX_PATH]` (a 230-letter folder: a stack
  overrun) and, in the relative-path mode, `LONGDI~1\x.txt` went into `longdirname` and offered
  `longdirname\x.txt` for overwriting (Yes replaced it). The case is adjusted only for the folder's
  own name (`SalNameOrderEqualCI`), `old` on the heap; a folder proven another's short name is
  created of its own (`SalCreateDirectoryEx`; `BuildScript` does not take the target for existing)
  - relative-path mode only (a full path is the user's own). Probe `ren_dir83_probe.ps1` -> 10 / 0.
- 207-renamer-long-source-path: the Renamer copied a path into `char dir[MAX_PATH]` on Undo
  (`MoveFile`, the source's original name) and with "Remove source path" - a selected item of 90 CJK
  letters (274 bytes, an ordinary path) failed "Buffer is too small"; heap copies now. Its review
  found worse: in a panel folder of 260+ bytes `GetPanelPath` failed unchecked, `Root` stayed empty
  and the items became `\name` in the root of the current drive - Batch Rename is refused there
  before its dialog. Probe `ren_long_probe.ps1` -> 8 / 0.
- 208-renamer-case-utf8: the Renamer's `ChangeCase` applied code-page byte tables to UTF-8 names and
  stripped diacritics through `CP_ACP` - lower / mixed / stripdia of a Czech name and upper of a CJK
  one were refused "(123)", upper changed only ASCII. Now on UTF-16 (`CharLowerBuffW`,
  `CharUpperBuffW`, `NormalizeString`), returning the new UTF-8 length (callers updated); the
  script's comparators by `SalNameOrderCompareCI`. Probe `ren_case_probe.ps1` 5 / 5 -> 12 / 0.
- 209-renamer-subdir-reload: the Renamer's `ReloadSourceFiles` expanded a folder item as `Root +
  Name` - a renamed folder lies elsewhere: after a full-path run (`Root` emptied) "name\*.*" was
  read relative to the current folder, after `x` -> `sub\x` the folder `Root\x`. Now from the
  parent of the item's full name. Probe `ren_subdir_probe.ps1` -> 8 / 0.
- 210-renamer-utf8-search: the Renamer's case-insensitive search folded UTF-8 BYTES through the
  code page (cp1250: 8A / 9A - "E-caron" replaced in "C-dot x.txt": a wrong name written, both the
  core's Boyer-Moore and the plug-in's regex); now a same-length fold by characters
  (`salu8fold.h`) over a copy, the engines case-sensitive / ASCII-only; whole words and the cut
  arguments by characters; the "nothing to do" shortcut only for identical bytes. Probe
  `ren_search_probe.ps1` 7 / 5 -> 16 / 0.
- 211-diskmap-long-name: Disk Map built an item's full name into 781 bytes and SKIPPED a part that
  did not fit - a file of a long name in a deep folder got its folder's path, and the shell menu's
  Delete offered the FOLDER for permanent deletion (measured). Now no name at all when a part does
  not fit (`GetNameAux`); the menu, the default command and Focus refuse (a beep); the shell gets
  `SplU8ToW` (WTF-8), never `CP_ACP`. Probe `diskmap_long_probe.ps1`; 143 34 / 0.
- 212-temp-dir-links: `RemoveTemporaryDir` / `RemoveEmptyDirs` (`salamdr3.cpp`) walked into every
  subdirectory - a junction or directory symbolic link inside a temporary folder had its TARGET's
  files deleted. A directory link (`DeleteAsDirLink`, 197's fail-closed decision) is now removed as
  a link and never walked, also the folder passed in. By reading only; driving it (the start-up
  `SAL*.tmp` sweep with a junction inside) is owed.
- 214-copy-dialog-text-fits: `CCopyMoveDialog` / `CCopyMoveMoreDialog` limit the field in UTF-16
  units but read UTF-8 into the caller's buffer, cutting what does not fit (also a history entry):
  F5 out of a ZIP to `tgt\A\sub\` (CJK, 263 bytes) unpacked into `tgt\A` (measured). A `Validate`
  measures the whole text and refuses (`IDS_TOOLONGPATH`). Probe `cm_text_probe.ps1` 4 / 0; 204
  22 / 0. The same cut elsewhere (Make File List, user menu, viewers / editors) is in NEXT-WORK.
- 213-attrs-case-links: `BuildScriptDir` walked into a junction for Change Attributes, Change Case
  and recursive Convert with subdirectories - the target's files (outside the selection) got the
  attributes, were renamed, were rewritten (measured, also a selected junction). A directory link
  (`DeleteAsDirLink`, fail closed) is not walked for these; its own entry still changes. Probe
  `attrs_case_link_probe.ps1` 4 FAIL -> 8 / 0. Left: the link's own op reaches the target folder
  for compression / times.
- 215-ftp-long-name-command: the FTP listing cut names over 255 bytes (the limit before interface
  104) and every command went to the cut name (`DELE` / `RNFR <255 bytes>`, measured with a local
  test server `probe/ftpmini.py`). Names up to 765 bytes kept; command buffers `FTP_CMDBUF_SIZE`
  everywhere (the worker passed 501 for 1,001); no cut or empty command; the local disk work never
  works on a cut name (`TooLong` / `NameCut`); VMS folder names, Solve Error, the lock. Probe
  `ftp215_probe.ps1` 3 FAIL -> 12 / 0. Server paths over 300 bytes and the local long-path side are
  NEXT-WORK.
- 216-ftp-ssl-error-text: `ssl.cpp` `EncryptSocket` gave `ERR_error_string` 200 bytes (OpenSSL
  1.0.1c needs 256) and made its log lines unbounded into 256 bytes with `LoadStr` (a near miss,
  not server-reachable; letters lost outside the system code page). `name[256]`, `buffer[1024]`,
  `_snprintf_s`, `LoadStrU8` (also the certificate lines of `ctrlcon1.cpp`). By reading; 215 12 / 0.
- 217-sftp-failed-handshake: the intermittent "Unable to exchange encryption keys" + Debug leak box
  (which also held the exit): libssh2's WinCNG backend hashed a raw (EC)DH secret with a leading
  zero as a non-minimal mpint (~1/256), and `session_free` kept the server's host-key object when
  the exchange failed before NEWKEYS. Reproduced by a proxy flipping a byte of the server's signed
  reply (`probe/fakessh.py` FLIPSIG); local libssh2 patches (trim, dtor, CNG handles). Probe
  `sftp217_probe.ps1` 18 / 0; the teardown's 1 ms deadline (`Disconnect`) is NEXT-WORK.
- 218-callstack-terminated-threads: a thread ended by `TerminateThread` left its `CCallStack` (on its
  freed stack) in `CallStacks`; `CallStk_TerminateThread` suspends it, `ForgetThread` NULLs the
  slots by memory region (`VirtualQuery`; never reading an entry - the first version read other
  entries and was rejected: plug-in threads' are freed too), then terminates; the report skips NULL.
  Five core sites; by reading; smoke 8 / 0, 22 / 0. Plug-in kills (`auxtools.cpp`) are NEXT-WORK.
- 219-deep-link-delete-rows: 197's rows not driven, driven: directory symbolic links in folders of
  41-874 characters and F8 on the deep folder holding one, and the Recycle Bin by masks with
  junctions - only the link removed (PASS on the build before). Found: a link whose target is stored
  as `\\?\C:\...` could not be followed (Go to Shortcut Target "path invalid") -
  `SalReparseNameAsPath` (salreparse.h, saltests) makes the long / NT form a path (not a name with a
  trailing dot / space component). Probe `deeplink219_probe.ps1` 17 / 1 -> 20 / 0.
- 220-sftp-leftovers: SFTP F3 on a file of mode 000 showed nothing - `ViewFile` says every failure
  (as the download); `Disconnect` gave a dead session 1 ms and the channel's close timed out - the
  whole session leaked (a stalled server through `probe/fakessh.py` `stallT`): a failed teardown step
  is repeated after `shutdown(SD_BOTH)`. Probes 6 / 0, 4 / 0. Left (libssh2): a partly sent packet,
  open handles of a dead session, a server's DISCONNECT.
- 221-moved-aside-restore: an entry moved aside to `salNNN` for an 8.3 clash stayed there with only a
  trace when the move back failed. `SalMoveFileBack` (retried ~1 s) on every move-back; Quick Rename
  and the worker's move say where it stays (existing strings). By reading; 201 6 / 0, 203 14 / 0.
  The create paths (no window) still only trace - NEXT-WORK.
- 222-name-length-units: a ZIP with a member of 274 bytes (90 CJK letters - a valid name) could not
  be opened: `CSalamanderDirectory::AddFile` and `SalIsValidFileNameComponent` limited a name to 255
  BYTES. Now 255 UTF-16 units for files (folders keep 255 bytes - their contents' path part is
  limited; the review's MUST: else partial listings), `SalNamePrefixBytesU8`, whole-character cuts,
  the ZIP listing skips a too-long item, uniso's path buffers widened. Contract note. Probe
  `editname222_probe.ps1` 5 / 3 -> 10 / 0.
- 223-uniso-crafted-image: the ISO plug-in used lengths from the image unchecked (an HFS+ name into
  `wchar_t[256]`, Rock Ridge entry lengths, directory records); checked now. Rock Ridge names in a
  continuation area (CE) are followed - a 200-letter name was extracted as 146 letters (measured with
  a `genisoimage -R` image); never a cut name. Probe `iso223_probe.ps1` 4 / 0. HFS+ B-tree loader:
  NEXT-WORK.
- 224-ftp-utf8-server-names: `FTPU8NameToServer` sent any non-ASCII name the code page could hold in
  the code page - on a UTF-8 server `DELE caf\xE9.txt` (550; every Czech name out of reach). Now the
  code page only for texts a listing / PWD gave in it (a process-wide set; whole names, components,
  leading parts); else UTF-8 - a policy: new names go in UTF-8 to legacy servers too. Probe
  `ftp224_probe.ps1` (ftpmini in utf-8 / cp1250) 3 FAIL -> 16 / 0. Per-server flag: NEXT-WORK.
- 225-user-menu-long-names: the User Menu's enumeration cut a panel path of 260+ bytes; for the
  up-dir item / an empty panel (no name - `ExpandCommand2` refuses only path + name) the command ran
  in the cut folder. Refused now ("name too long"). A first, wider version was rejected by the review
  (it changed nothing else and ran a partial .bat). By reading. The .bat's `CharToOem` of UTF-8 text:
  NEXT-WORK.
- 226-user-menu-batch-encoding: the User Menu's "through a shell" batch file converted its UTF-8
  command line and folder with `CharToOem` (ANSI in) - every non-ASCII name garbled; its current
  folder was set with the A `SetCurrentDirectory` (failed for such folders - System32). Now the
  text is collected (`salbatchtext.h`, saltests): ASCII as before; exact OEM form -> a chcp line +
  OEM bytes; else UTF-8 between chcp 65001 and back; an unpaired surrogate refused. **chcp.com by
  its absolute path** (review: a bare `chcp` ran a planted chcp.bat - control confirmed); `cd /d
  ... || exit /b 1` (a missing Initial Directory ran the command in the panel's folder);
  `SalSetCurrentDirectoryU8`. Probe `um226_probe.ps1` 11 FAIL -> 28 / 0. Trap: a shell with
  `NoDefaultCurrentDirectoryInExePath` set hides the planted-file case - the probe removes it.
- 227-compare-dirs-long-names: measured, no defect - Compare Directories cuts a 260+ byte subfolder
  name, but the panel path + the cut name never fits its MAX_PATH paths: refused "too long name"
  (probe `cmp227_probe.ps1`). The Find window's `CompareName1/2` likewise end empty. No code change.
- 228-dragdrop-archive-long-source: `DragDropToArcOrFS` (drag & drop / paste into an archive or a
  plug-in FS) listed the source folder cut at 259 bytes - an error, or an ancestor / a sibling with
  the same start whose items' flags were taken (the 099 link check could pass a junction on a Move).
  Whole path now (`CSalMaxPathBuffer`, heap messages). By reading (needs drag & drop or the
  clipboard). Review found the case-sensitive duplicate overrun: NEXT-WORK.
- 229-user-menu-batch-special-chars: values the User Menu inserted into its batch file (`call`
  lines) went raw - '%' expanded twice ("a%OS%b.txt" -> another existing file), quoted '^' doubled,
  unquoted '&' ran another command, lists split at ','. Batch mode in `DoExpandVarString`
  (`salbatchtext.h`, saltests): inserted values only - '%' x4 (x2 on the `cd` line, a second
  `ExpandInitDir`), '^' / unquoted `&|<>` refused (quote state incl. quotes inside the value),
  `AddToListOfNames` quotes delimiters, cmd `/V:OFF`. Probe `um229_probe.ps1` (decoys) 14 FAIL -> 34 /
  0. Trap: a command-line path has %VAR% expanded - probes enter such folders from the parent.
- 230-dragdrop-case-sensitive-names: `DragDropToArcOrFS` added a second case-insensitive match as a
  "duplicate" - in a case-sensitive folder an unselected A.txt packed (Move: deleted) beside a.txt,
  `nameFound` overrun. Byte-equal first (`salnamerun.h`, saltests); a case-insensitive-only item only
  as the unique fallback in a folder that is not case-sensitive (`SalDirIsCaseSensitive`, from 195) -
  review: sources may give another case. By reading (drag & drop / clipboard).
- 231-case-sensitive-reselect: `IsCaseSensitive()` was FALSE for disk panels - Reselect, Restore
  Selection, tabs, Hide Selected Names took a.txt and A.txt of a case-sensitive folder for one. Now
  `DiskDirCaseSensitive` (set per disk listing, `SalDirIsCaseSensitive`); Restore Selection compares
  by the panel's rule. Probe `resel231_probe.ps1` 3 FAIL -> 8 / 0. Review found 004's
  `CmpNameExtIgnCase` tie-break (Compare Directories): NEXT-WORK.
- 232-compare-dirs-case-only-names: 004's NFC/NFD tie-break in `CmpNameExtIgnCase` made case-only
  pairs unequal - Compare Directories marked Readme.txt / README.txt different everywhere, a refresh
  lost the selection after a case-only rename. Tie-break now `SalNameCompareOrdinalCI` (equality =
  the same name; NFC/NFD stay apart), result -1/0/1; the refresh merge moves flags to another case
  only without an exact old twin. Probe `cmp232_probe.ps1` 4 FAIL -> 16 / 0.
- 233-ftp-long-server-paths: measured, no defect of the audit's kind - a typed / entered FTP path of
  ~260+ bytes is refused by the core, the queue refuses sub-paths over 300 bytes (`FTPPathAppend`);
  only a PWD reply over 300 bytes is cut (an ancestor under its own name). Probe `ftp233_probe.ps1`.
  ("A tree download left nothing on disk" was withdrawn: the probe's control row shows the same -
  a probe defect.)
- 234-user-menu-item-folder: a User Menu command without an Initial Directory used the process-wide
  current folder - the Find route set none (System32, or a panel's folder set by another thread).
  Now the item's folder: `lpDirectory` (direct), cmd's start folder + a `cd /d` line per item folder
  change (batch), a differing UNC item folder refused. Find route NOT DRIVEN (a popup menu); panel
  route + 226 / 229 probes green. Two reviews (MUSTs: several folders, UNC).
- 235-find-list-of-names-folders: `$(ListOfSelectedNames)` from Find results in several folders ran
  once in the first folder with bare names - other files there. Now the full names (no fitting
  message for a refusal; decision in the fix-log); help updated. By reading.
- 236-menu-hotkeys-utf8: `AssignHotKeys` could put '&' inside a UTF-8 letter (a code-page "letter"
  byte); now ASCII letters only (`salmenuhotkey.h`, saltests); "&&" is a literal '&'. Note: the core
  builds with /J - `UpperCase[char]` never indexes negatively.
- 237-popup-menu-mnemonics: popups compared the typed ANSI byte with the byte after '&' (UTF-8 items'
  accented mnemonics never matched; C4 of "&Č" matched "ä"). Now characters: `SalMenuKeyMatch`
  (`SalMnemonicMatchW`, as the menu bar since 093). Limits: a DBCS / 65001 key byte matches nothing
  (a wide popup loop owed); `WM_MENUCHAR` passes no character (upstream) - NEXT-WORK.
- 238-literal-percent-paths: a command-line / typed path always had %VAR% expanded - "p%OS%q" opened
  "pWindows_NTq". Now the part up to the last '%' component existing as written wins (`salpctpath.h`,
  saltests); not checked: network paths (stall), a relative path starting with a defined variable
  (stray "%APPDATA%" folders). Probe `pct238_probe.ps1` 4 FAIL -> 14 / 0. Two reviews.
- 239-check-encoding-plugins: `check_encoding.py --plugins` - a report-only scan of `src/plugins`
  (never fails; third-party code skipped): 78 findings (424 draft), the list in the feature folder.
- 240-dragdrop-long-folder-name: a dragged / pasted folder of 255+ bytes (AddDir's limit, 222) ended
  `DragDropToArcOrFS` silently; now "too long name". By reading. Nested / F5: 241.
- 241-pack-long-nested-folder: `ReadDirectoryTree` ended with `SALENUM_ERROR` and no message when
  `AddDir` refused a 255+ byte folder name - F5 / F6 into a ZIP "succeeded" packing nothing. Now
  "too long name" + `SALENUM_CANCEL` (nested and selected); the custom packer gets a parent window.
  Probe `pack241_probe.ps1` 2 FAIL -> 8 / 0.

- 242-backlog-system: planned work moved out of `specs/` into `backlog/` - `BACKLOG.md` (row order =
  priority; sections In progress / Next / Decisions / Person steps / Inbox / Parked / Rejected; a
  legend that is the vocabulary), one folder per item `items/<slug>/desc.md` (15-key header + fixed
  sections), `RUNS.md`, `RELEASE.md`. `tools/backlog/backlog.py` (stdlib only) owns every change and
  the check (18 rules); skills `/tandem-backlog` (management; agents only add to Inbox) and
  `/tandem-backlog-implement` (one item through the whole Spec Kit flow; lock in `.git`, measure
  first, stop rules, fast-forward of local `main`, never pushes). `specs/NEXT-WORK.md` deleted, the
  five REMAINING-WORK files kept with a note; 128 items migrated by 7 agents with a 696-row ledger
  (`specs/242-backlog-system/migration-ledger.md`). Traps: a circular `see` between two migration
  parts lost the 072 audit (found at consolidation); the release gate of 0.1.10 and 10 Code Viewer
  person rows were lost until the review; after a stopped run the branch number (counts branches) and
  specify's folder number (counts `specs/` only) differ - the run passes `SPECIFY_FEATURE_DIRECTORY`;
  item text on a command line runs as shell code (backticks) - never on a command line; the Bash tool
  collapses a doubled backslash even in single quotes; `sync` dropped hand-written rows (fixed). Tests 58, mutation
  check `probe/mutate.py` 31 / 32 (the survivor equivalent); three refute-first reviews.
  - Extended 2026-10-17: `import-github --label 'ai backlog' [--dry-run]` imports every open issue
    with the maintainer's label not held yet; skips pull requests, `fixed` / `duplicate` / `invalid` /
    `wontfix`, and an issue whose `source: github#N` is in the git history of `backlog/items` (its
    item was removed - a removed item leaves no other record). Type from labels, `labels:` line in
    `issue.md`; the skill judges severity from the text (reference.md §3 *GitHub labels*). Tests 68;
    a refute-first review: `http.client` errors escaped as a traceback, `--dry-run` did not validate
    the area, a title with no ASCII slug had no recovery, history matched `issue.md` text (fixed).
- 243-tandem-release-skill: `/tandem-release <x.y.z>` prepares the tree so that the version is released
  the same day; `tools/release/release.py` (stdlib) owns the mechanics - `status` (state derived from
  local + remote tags, the source and the changelog; refusals: released tag, lower version, MAJOR.MINORA
  change, dirty tree, backlog lock, detached HEAD, passed copyright year), `stamp` (the eight *Release
  records* of `backlog/RELEASE.md`: version/build = previous tag's build + 1, changelog fold of every
  unreleased section into `## [x.y.z] - date`, PRIVACY chain shift, product lines, release notes skeleton;
  BOM/EOL kept, idempotent), `check` (24 rules) and `summary` (exact replica of `publish.ps1`'s winget
  summary, matches the recorded 0.1.9 manifest). The skill asks when not on `main`, for open gating person
  steps and an open release decision, reviews the delta, writes the lead `**Build N.** <Kind> release.`,
  the privacy sentence, the notes, *Status* / *Current release*, and commits once; never builds, tests,
  tags or publishes. Constitution 3.2.0 (changelog groups optional, lead required, one record list).
  Traps: a first paragraph is a lead only when it starts with `**Build ` - prose entries (0.1.9's form)
  were dropped by the first fold (review); the release notes, *Status* and *Current release* must be
  rewritten on every run (a re-run on another day folds new work in; `check` catches stale dates and
  ranges, not stale content); a newer tag only on the remote must be seen (build numbers would repeat);
  the question tool offers at most four options. Tests 44; refute-first review: 9 findings, all fixed.
- 244-quick-search-substring-filter: **quick search finds text anywhere in a name and shows only the
  matches** (option *Configuration > Panels*, on by default - a documented exception to Constitution
  II; cleared = the 0.1.10 quick search, probe-identical). While a search runs, `Dirs`/`Files` are
  non-owning *visible arrays* (whole-struct copies of the matches); the full listing waits in
  `QFFullDirs`/`QFFullFiles` with visible->full maps, and every per-copy state is written back
  whole. So commands, selection commands and plug-ins act only on what is shown, and hidden items
  keep their selection. Lifetime inverted: `CancelUI`, focus loss, menus, dialogs, scrolling and
  clicks keep the search; it ends at Esc, empty text, a path change (before `RefreshPathHistoryData`),
  a tab switch, the other panel, a refresh that leaves no match or focuses a non-matching item, the
  option switched off, and close. `RefreshDirectory` suspends and resumes; `ChangeSortType` sorts the
  full listing. Pure rules in `src/common/salquickfilter.h`: prefix as 0.1.10 (901 saltests cases),
  substring and the new mode's prefix on **keys** (NFD + invariant lower case, byte offsets per
  unit, built once per search). The searching panel is tinted (`SalQFTint`: a share of the caption
  colour kept apart from the cursor, selection and full-row backgrounds; per-panel brush; icons
  through the non-virtual `CIconList::DrawOnBk`); the directory line shows `Search: <text> (<n> of
  <total>)`. Traps:
  - `FillIntersectionRegion` took the brush argument but still filled with `HNormalBkBrush`
    (untinted icon cells, found by the capture probe).
  - Waking the icon reader that the caller had put to sleep crashed the close path (freed names);
    wake only if it ran.
  - A per-position `SalNameEqualCI` cost seconds per keystroke on non-ASCII names (review).
  - A drop from an archive/FS ended the source search before the posted unpack/copy read the
    selection (hidden selected items would be extracted - review).
  - A colour change at start added the system root to the Back history.
  - Sorting the visible arrays would break the maps.
  - Bash here-documents collapsed `\x` escapes in a saltests edit.
  - New mode drops the old comparison's linguistic extras (`ss` = sharp s).
  Tests: saltests 22,737 -> 23,037; probes `specs/244-*/probe/` (functional 45 rows, option off
  identical, captures 5 views x 5 schemes, Configuration page in 9 languages, Release perf 100k:
  <= 32 ms typing, 335 ms first keystroke over 100k non-ASCII names = the list layout, filed); two
  review rounds (four agents).
- 245-settings-import-salamander: **Options > Import Settings from Salamander** - a five-page wizard
  (source, what/how, saved passwords, preview, result) that brings settings of Altap Salamander
  2.5-4.0 / Open Salamander 5.0 into TC; offered once at the first start of a fresh configuration
  (existence check only). Constitution 4.0.0 (principle II: the old keys are never written, read only
  in a user-started import). The source root is read ONCE (`KEY_READ`, wide API, limits 8 levels /
  64 KiB per value / 32 MiB, truncation tracked per key) into a snapshot tree (`CSalCfgKey`); pure
  rules in header-only `src/common/salcfgimport.h` (saltests). Engine `src/cfgimport.cpp`: per group
  plan (lines `+ = ~ - ! x`) -> preview -> consent when anything current is replaced or removed
  (FR-010c) -> guard (other instance, Find/viewer windows) -> backup (`ExportConfiguration` into
  `%APPDATA%\Tandem Commander\Settings backups\before-import-*.reg`, restore with `-C`) -> groups
  all-or-nothing -> `RefreshAfterConfiguration` (factored out of `WM_USER_CONFIGURATION`) ->
  `SaveConfig`. Defaults never change a current setting: list groups *Add*; viewers (rows go before
  the current `*.*` row = a change), option groups, colours, templates and whole-plugin settings are
  unticked. Options come from an allow-list table (mirrored in saltests against the forbidden list);
  an option and its masks/text are one unit. Interface **108**: `SetPluginSettingsImport` +
  `CSalamanderSettingsImportAbstract` (read-only source view, report sink, password services); FTP
  (`ftpimport.cpp`) merges bookmarks, proxies and server types, builds complete copies and swaps them
  in. Passwords: source master password verified by its verifier (code-page bytes, <= 127 bytes);
  never stored weaker without consent; TC's own master password asked before the preview. The 057
  script `utils/migrate-altap-settings.cmd` is retired. Debug-only seam `TC_CFGIMPORT_AUTORUN` /
  `TC_CFGIMPORT_TEST_ROOT` (fixtures under `HKCU\Software\Tandem Commander Test 245`). Traps:
  - Add mode replaced a plug-in command's DEFAULT shortcut (it kept only user-assigned ones).
  - `AskForMasterPassword` always shows its dialog: ask only when not entered.
  - The FTP loaders validate a bookmark's proxy UID against the CURRENT list and `LoadPassword`
    reads the registry directly: the handler reads raw UIDs and password blobs itself.
  - `SALAMANDER_ROOT_REG` is NULL before the first save of a fresh configuration (the offer never
    showed); a fresh start picks the system language, so the offer needs translated strings.
  - Review: Replace re-numbered proxy UIDs (the default proxy pointed at another server); a commit
    that cleared lists before copying; a `__try` that swallowed plug-in crashes and then saved the
    half state; the preview and the import deciding passwords differently; "Use Recycle Bin" without
    its masks (permanent deletes); a program check reaching UNC paths; a failed plan still applied;
    viewer rows before `*.*` silently changing what opens files.
  - `SalWToU8Alloc(name, 0)` returns NULL: the default (unnamed) value needs its own case.
  - Translated formats that mix `%s` with `%d` crash when a translation reorders them: numbers are
    formatted to text first.
  - Bash here-documents collapse backslashes (`L'\\'` became `L'\'`): edits go through files.
  - DeepL ran with `formality=prefer_less` (informal) against a formal corpus: new strings are
    translated with `merge.py --formality prefer_more`. The rebrand step renamed "Altap
    Salamander" in our own texts (dialog captions too - they have no id of their own):
    `translations/brand-exempt.json`. `merge.py` keeps an id's machine text when its English
    changes: remove the row from the `.slt` to get it translated again.
  Tests: saltests 23,037 -> 23,491; e2e matrix `probe/ci245_e2e.ps1` (S0-S14, 94 checks), UI
  probe `probe/ci245_ui.ps1` (U1-U5, 29 checks; Release 5); two review rounds (five agents).
- 246-network-drive-labels: **mapped network drives show their Windows name** ("Archiv
  (\\server\share\path)") in the Change Drive menu and the drive bar tooltip, and the **drive
  bars' disconnected icon follows Windows** (a user report; same in Altap Salamander). Measured
  first (three agents, `analysis.md` G): Explorer's name is `_LabelFromReg` under
  `HKCU\...\Explorer\MountPoints2\##server#share#path` (rename or GPP drive map; keyed by path,
  case-insensitive; `\` -> `#`, `#` kept); the server volume label is NOT what Explorer shows.
  Every red-X state producible here has the letter ABSENT from `GetLogicalDrives` (the menu already
  showed icon 31); the stale icon was the drive bars' change detection, which compared only
  `GetLogicalDrives() | remembered` - a remembered drive's state change leaves it equal (baseline
  negative control: bar image unchanged after activation and after Alt+F1 open/close). Fix: pure
  rules in header-only `src/common/salnetdrive.h` (key name, name cleaning, "Name (path)" text with
  '&' doubling, `SalNetDriveFitU8`, state rule) with saltests; `drivelst.cpp`: remote path from
  `WNetGetConnectionW` (also returned, with 1201, for a remembered unavailable drive), name from the
  registry (wide; REG_EXPAND_SZ expanded as Explorer does), text on the heap (never cut; unnamed
  drives unchanged); disconnected = letter missing OR `ERROR_CONNECTION_UNAVAIL` OR
  `WNetGetConnection3W(WNGC_INFOLEVEL_DISCONNECTED)` (exported by mpr.dll, absent from the 10.0.26100
  SDK headers: resolved at run time); `CachedNetDisconnectedMask` compared by
  `RebuildDriveBarsIfNeeded`, also on main window activation (`WM_USER_END_SUSPMODE`, quiet - no
  message box, also in the rebuild it triggers); the tooltip reads the name at hover time and
  shortens only the NAME (whole character + U+2026) to fit the 5000-byte tooltip buffer;
  reconnection (`ExecuteItem`) takes the remembered path from Windows, never the shown text (fixed
  doubled '&'). Debug-only seam `TC_PROBE_DRIVES_DUMP` (`contracts/probe-seam.md`). Traps:
  - `DriveText + 2` was also the remote name for reconnection - a label in the text would have
    broken it; the doubled '&' and a cut path already reached it.
  - The tooltip fallback `strcpy` into the 5000-byte buffer overflowed once the stored text was no
    longer capped (review); a huge policy name cut the tooltip's path away (independent test).
  - The quiet activation check rebuilt the bars through a non-quiet `BuildData` (review).
  - The probe's own folder was emptied at start and deleted the baseline copy kept in it.
  - The tooltip hover cannot be driven on the hidden desktop (`GetCursorPos` / `WindowFromPoint`):
    the seam calls the tooltip function at each bar check instead.
  - Bash here-documents collapsed `\\` in a saltests edit again (CLAUDE.md rule 123).
  Left: the reconnection chain stays code page / MAX_PATH (backlog
  `remembered-network-drive-with-a-non-code-page-or-long-path`, pre-existing); "letter listed,
  server off", the hover and third-party network providers are a person step
  (`check-network-drive-names-and-disconnected-icons-with-a-real`).
  Tests: saltests 23,491 -> 23,731; probe `probe/run246.ps1` (fixed 0 FAIL, baseline negative
  control); independent black-box suite `test-independent/` (performance: menu +3.2 ms, activation
  no extra cost); two review rounds.
- 247-backlog-run-loop: `/tandem-backlog-implement` item after item without a person -
  `tools/backlog/loop-start.sh` (+ `loop-pause.sh` / `loop-resume.sh` / `loop-stop.sh` /
  `loop-status.sh`, one-line wrappers of `tools/backlog/loop.py`, stdlib). One fresh
  `claude -p '/tandem-backlog-implement <slug>'` per item, session id chosen by the loop, stream-json
  log per item in `.git/tandem-backlog-loop/logs/`, claude's unattended retry mode
  (`CLAUDE_CODE_RETRY_WATCHDOG=1`) waits usage limits out in-process. The outcome comes only from
  `RUNS.md` (a row of the item) and the run lock; an interrupted run (limit, error, stall, Ctrl+C,
  a killed loop, a reboot) is continued in the same session (`--resume`) with bounds, and only while
  it holds its own lock (item + taken after the run started + the same `started` once seen). The loop
  prechecks lock / `main` / clean tree / `check` / an eligible item and waits instead of starting a
  refused run; nothing eligible = wait (no `nothing-to-do` runs); 3 `blocked` in a row stop it.
  pause = finish the item then wait; stop = finish then end; Ctrl+C = hard stop (kills claude's
  tree, the next start continues). Skills: *Continued run* (§0.11), `/tandem-backlog` refuses
  changes while a run holds the lock or a loop runs unpaused. Traps:
  - the lock file has no session id: a manual run of the same item taking the lock first made the
    loop's refused run look stalled and be continued into the other run's tree (review MUST); the
    fix then dropped a refusing *continuation* and waited for ever on its own lock (review 2).
  - Git Bash kills loop and claude together without the signal handler - the next start must
    say what happened (registry of a cut GUI probe) and continue; process groups do not help there.
  - a `rejected` rate event before a successful end only means claude waited; `Context limit
    reached` is not a usage limit; each attempt is judged by its own part of the log.
  - Git Bash collapses `\\` of a JSON argument to a native program (rule 123 again).
  - `test_backlog.py` fails at `main` (fixture folder not in git) - Inbox item
    `backlog-fixture-empty-specs-folder-missing`.
  Tests 57 (fake claude; Ctrl+Break, pause/stop, orphan claude as processes), mutants 38/39 caught
  (1 near-equivalent), e2e with the real claude 5/5 three times; two refute-first reviews. Person
  step `backlog-loop-person-checks` (typed Ctrl+C in mintty, the first real usage limit).
  - Amended 2026-10-23 (maintainer session, after 312 / 314 blocked only for translations and 320
    idling ~1.5 h on a killed reviewer): a run does the two-stage `.slt` refresh itself (stop-rules
    §2.13: `--formality prefer_more`, changed English set to `english_fallback` by the template's
    `[KIND n]` key, gap and `--budget` guards, read-back pins, layout drift committed), records an
    unreachable secondary part of *Expected* as an Inbox item and closes (§2.14), merges a moved
    `main` into its branch (SKILL.md step 9, conflict table + backlog recipe, guard on the item),
    carries over a stopped branch's work (4.6, also from `origin/`), closes a confirmed
    not-reproduced item and a split parent, three review rounds, never idles on a reviewer that
    stopped. The loop kills and continues a run whose wakeup ticks report nothing changed twice
    with no background task (`IDLE_WAKEUPS` 2, `MAX_NUDGES` 3; only a tick started by
    `loop_wakeup` counts, any other turn start resets): replayed over all 111 run logs it fires
    once, in 320 (log line 967). Three refute-first reviews of the rules, one of the watchdog.
  - Amended 2026-10-24 (341 failed: its third reviewer, running a probe longer than 10 minutes,
    was killed three times): `claude -p` stops background tasks 10 minutes after the last turn
    (`CLAUDE_CODE_PRINT_BG_WAIT_CEILING_MS`, read as a number of ms, 0 = no limit); the loop now
    sets it to 2 hours (`BG_WAIT_CEILING_MS`, a caller's own value kept) and SKILL.md step 7 ends
    every turn that waits for a reviewer with a fallback wakeup. The message was in 12 run logs
    since 2026-10-20.
  - Amended 2026-10-24 (maintainer's request): one command `bin/backlog.sh start|pause|resume|
    stop|status` replaced the five `tools/backlog/loop-*.sh` wrappers (the loop's messages and the
    skills name it); `--help` lists the commands and every `start` option, `<command> --help`
    the options of one. Rule: every script in `bin/` answers `--help` -
    `tools/test_bin_help.py` (a script without it fails the test, measured); `test_loop.py`
    checks that the overview names every visible option of `start`.
  - Superseded by 342 (2026-10-25): the loop is `bin/backlog-loop.sh` (`bin/backlog.sh` is the
    backlog tool), and the run output is in `.agent-traces/`, not `.git/tandem-backlog-loop/logs/`.
- 248-folders-column-names: **the Desktop view's column headers were mojibake** on a non-English
  Windows (GitHub issue #13): the Folders plug-in (`fld:`) handed the shell's column names to the
  core as UTF-8 (feature 004), the core draws column names in the code page (MBCS build, `TextOutA`)
  - "Typ položky" showed as "Typ poloĹľky". Now the plug-in converts them to the code page with
  `SalWToCodePageWhole` (new header-only rule `src/common/salcpfit.h`, usable by plug-ins): no
  best-fit (a character outside the code page shows as "?", never a lookalike letter), a name that
  does not fit is cut at a whole character (never half a surrogate pair or a double-byte
  character, never empty - `CColumn::Name` must not be empty), no flag on the UTF-8 system code
  page and a retry without it on `ERROR_INVALID_FLAGS`. Maintainer's decision: fixed in the plug-in
  only, plug-in interface unchanged; cell texts stay UTF-8 (104). Every core reader of
  `CColumn::Name` is code page (header paint and width in `filesbx2.cpp`; menu, sorting, view
  configuration use the ID). Traps: `WideCharToMultiByte` with an output size of 0 returns the
  needed size instead of failing; the header line is the top of the panel's list window (a crop
  above it reads the directory line); a probe that OCRs the list must not log what it read (the
  user's file names). Limits: code points, not graphemes; Czech UI on a 1252 system shows "?".
  From backlog item `drobna-chyba-textu-v-hlavicce-pro-zobrazeni-plochy-v-cestine`. Probe
  `folders248_probe.ps1` COL2 / COL3 FAIL -> PASS 6 / FAIL 0 (OCR of the header on the hidden
  desktop, cs-CZ, ACP 1250); saltests `TestCpFit248` (22 checks, 24,297 -> 24,319, negative
  controls caught); two refute-first reviews (no MUST; empty name -> whole-character cut, checks
  that pin the pair cut and the flag retry). Inbox: duplicate shell columns after a view-mode
  switch; the interface does not document column names as code page.
- 249-temp-walks-junctions: copying files out of a folder inside an archive browsed through an
  external archiver (Archive associations -> 7-Zip, F5 / drag & drop) moved the files of a junction's
  TARGET into the target folder, without a question, when the unpacker restored that archive folder
  as a junction: `PackUniversalUncompress` (`pack1.cpp`) finds the extracted subfolder by taking the
  first directory at every level of its `PACK*.tmp` folder, and `MoveFiles` then moved that
  folder's content (the link was the root of the move, so the link question never came). Now a
  directory on the archive path that `DeleteAsDirLink` takes for a link (197, fail closed, cloud
  placeholders are folders) refuses the unpack before anything moves: `IDS_PACKERR_GENERAL` with the
  path and the system text of `ERROR_REPARSE_POINT_ENCOUNTERED` (no new string), the temporary
  folder removed by 212 (the link as a link), `FALSE` to the caller. 212's start-up `SAL*.tmp` sweep
  is now driven (a junction inside, its target kept). The ZIP self-extractor's own
  `_RemoveTemporaryDir` (`selfextr.cpp`) removes a reparse directory as an entry - source only: its
  standalone `selfextr.vcxproj` does not build here (D8003) and no `.sfx` ships; `sfx7zip/install.c`
  has the same walk, unreachable (Utils configuration only). Reach: 7-Zip 22.01's own `x` refuses
  "dangerous" links and re-targets a WIM junction inside its output, so it needs an unpacker that
  restores a junction (another executable set as the 7-Zip executable). Traps: "Reload Environment
  Variables" (on by default) rebuilds TMP from the registry at start - a probe that points TMP at a
  fixture must turn it off; the start-up question comes seconds after the main window; a probe
  answers Yes only to "delete 1 temporary directory". Limits: the message names the removed
  temporary path (Inbox); a link restored outside the archive path is moved as a link or asked
  about (existing Move). From backlog item `temp-dir-walks-follow-junctions`. Probe
  `tempjunction249_probe.ps1` (fake `7z.exe`: `l` -> real 7-Zip, `x` -> a junction) UNPACK FAIL ->
  PASS, DEEP (second level) FAIL -> PASS on a control build, SWEEP / PLAIN PASS; 8 / 0; one
  refute-first review (no MUST; its variant MERGE row confirmed the link question; the fix-log's
  claim about the self-extractor's project corrected).
- 250-damaged-highlight-entry: a damaged entry of the panel item highlighting list (no readable
  `Masks`: missing, empty key, wrong type, over `MAX_PATH` bytes) hung the start-up - `LoadConfig`
  advanced and closed the entry key only after a readable `Masks`, so it re-opened the same key forever
  (silent 100 % CPU, or the same "Error Loading Configuration" box again and again); the low-memory
  `continue` did the same - now every round advances and closes its key and the damaged entry is skipped
  (the existing box at most once). Traps: the splash is a button-less `#32770` - a probe must not count
  it as a box; the shared probe library only *notes* the Debug handle monitor ("monitored handles"), a
  probe that claims no leaked key must fail on it itself. Limits: a skipped entry is not written back
  on exit; the settings import still ends its list at a damaged source entry, and the viewers, editors
  and User Menu loaders end theirs and the save erases the later entries (both Inbox). From backlog item
  `a-damaged-highlighting-entry-hangs-the-program-at-start-up`. Probe `hlt250_probe.ps1` 3 / 5 FAIL
  (no main window) -> 28 / 0; one refute-first review (no MUST; its negative control on an unfixed
  build and on a leaked User Menu key confirmed the probe; KEYS rows added).
- 251-dialog-text-fits: text typed into a field that fits the field (UTF-16 units) but not the
  program's buffer (UTF-8 bytes, CJK three each) was cut at a whole character and used - Make File
  List wrote its list into another file (a 274-byte name cut to 67 letters, no `.txt`) and lost a
  long line format's tail; the user menu / viewers / editors stored a shorter Command, Arguments or
  Initial directory (another program would run); hot paths stored path and name as `?` (a code-page
  fallback); the drives page's "go to" path and Edit New's "Save as default" were stored cut; the
  browse buttons started from a cut path - now each refuses with "The path specified is too long."
  (no new string), the dialog open, the item selected, the field marked. One rule `SalWTextFitsU8` /
  `SalU8TextFits` (`salunicode`, saltests), `SalWindowTextFitsU8` / `SalGetWindowTextU8Alloc`
  (winlib), `DlgItemTextFitsU8` (214's check generalised). Pages that store on every keystroke keep
  the whole text in their (heap) items and refuse in `Validate`, which runs on OK and on leaving the
  page; their loaders' sizes are the limits (`MAX_PATH`, `USRMNUARGS_MAXLEN`, `HOTPATHITEM_MAXPATH`).
  Traps: the Configuration dialog's OK button is id 5 - a posted IDOK reaches the page only; a page
  that keeps whole text must also *reload* it whole (`CHotPathItems::PeekName` / `PeekPath`; the
  fixed-buffer reload showed mojibake and let one more edit store a cut path - review 1); hot path
  labels now end at a whole letter (`GetDisplayName`). Limits: the masks, the filter, the volume
  label and the hot path in-place label edit (stores a cut name) still cut (Inbox, `leftover:251`);
  the directory menu's and `CCompareArgsDlg`'s browse checked by reading. From backlog item
  `dialog-typed-text-cut-to-caller-buffer`. Probe `dlg251_probe.ps1` 26 / 16 FAIL -> 42 / 0 (4
  exact-fit controls and a short one); 214's probe 4 / 0; two refute-first reviews (one MUST fixed, rows added; the
  second without MUST).
- 252-archive-case-sensitivity: 7-Zip (7z, rar), TAR and SFTP listings never declared
  `SALDIRFLAG_CASESENSITIVE` - in an archive holding a.txt and A.txt, Paste could extract the other
  twin, Store / Restore Selection and Reselect took both, Hide Selected Names hid both; folders D and
  d were merged and TAR (byte-exact extraction) extracted only one of them, silently. Now 7-Zip and
  TAR build the listing case-sensitively and clear the flag afterwards unless a folder holds case
  twins (`salcasetwins.h`, saltests: byte-different names equal by `SalNameOrderCompareCI` or by the
  legacy fold `StrICmp` - both are used on archive names); SFTP always (as FTP). Traps: deciding
  after a case-insensitive build is too late (the merge hides the twins), a second read of a TAR is
  costly - so build CS, then clear; an archive spelling one folder in two cases is split now (known
  change); 7-Zip needs `-ssc` to make twin fixtures. Limits: Paste and SFTP by reading (person step);
  ZIP keeps its Unix-only rule; a TAR folder entered in another case extracts nothing (pre-existing,
  Inbox). From backlog item `archive-plugins-declare-case-sensitivity`. Probe `arc252_probe.ps1`
  6 FAIL / 10 -> 16 / 0 (negative control: TAR always case-sensitive fails TAR-CONTROL); one
  refute-first review (no MUST; rationale corrected, content check added).
- 253-attrs-link-own-entry: Change Attributes on a junction / directory symbolic link compressed,
  uncompressed and re-timed the folder the link points to (213 had stopped only the walk into it) -
  now `DoChangeAttrs` takes a directory link (`DeleteAsDirLink`, fail closed, asked only for an
  entry listed with the directory and reparse bits) and opens it with `FILE_FLAG_OPEN_REPARSE_POINT`
  for compression and times (the link's own state, measured on NTFS); an encryption change of such
  a link is refused (`ERROR_NOT_SUPPORTED` under "Error Changing Encryption" - EncryptFile / DecryptFile
  follow a link; not `ERROR_INVALID_FUNCTION`, which switches encryption off for the rest of the
  operation). Decisions in `salreparse.h` (saltests). Traps: `$PSScriptRoot` is empty in a probe's
  parameter default (PS 5.1); a cross-process `DTM_SETSYSTEMTIME` needs the SYSTEMTIME in the
  target process; no EFS certificate may be created on the build machine. Limits: encryption not
  driven (person step); file symbolic links still reach their target (Inbox). From backlog item
  `change-attrs-on-link-reaches-target`. Probe `attrs_link253_probe.ps1` 4 FAIL -> 10 / 0 (1 NOT
  DRIVEN), 213's probe 8 / 0; one refute-first review (no MUST).
- 254-renamer-regex-letters: the Renamer's regular expressions stepped and classified BYTES of
  UTF-8 names - `.`, `[ž]`, `[^l]`, `\w`, POSIX classes, a global empty match took a piece of a
  letter (the new name refused "(123)"), `а\b` replaced the FIRST Cyrillic а ("ЖAба" - a wrong name
  written), `ž+` / look-behind / case-insensitive `\xC5\xBD` / "Σ" vs "ς" missed; plain Whole words
  took a combining accent for a word end ("Cafe" -> "Tea" made "Teá"). Now units (`salu8letter.h`:
  a valid character, a WTF-8 surrogate, else one byte; stepping back = stepping forward), the class
  a variable-length operand (ASCII / lone-byte bitmap, explicit byte members, NEG, type tests,
  code-point ranges), letters classified by `GetStringTypeW` and, outside the BMP and for marks,
  `icu.dll` (System32, optional); `\x` escapes forming one letter and `\ž` are one folded letter;
  `SalU8FoldCodePoint` folds the final sigma; history by `SalNameOrderEqualCI`; the preview sort was
  already by letters (004). Traps: ASCII ranges keep the old byte loop exactly (an escaped end is
  exclusive, reversed wraps) - checked 330,000 ASCII cases identical; byte ranges like
  `[\x80-\xFF]` cover a letter all of whose bytes they hold (review 2); Windows calls a precomposed
  "é" C3_NONSPACING and gives no type to Mc marks or non-BMP letters; Python edits of C sources
  turn `\x..` in replacement strings into bytes - use chr(92). Limits: case-insensitive ranges
  compare folded letters; `(?<=ab|ž)` now refused. From backlog item
  `renamer-regex-single-byte-classes`. Probe `ren_regex_probe.ps1` 17 / 19 FAIL -> 25 / 0 (50 / 0
  with END rows); 210 16 / 0, 196 / 199 / 206-209 pass; two refute-first reviews (M1 escaped
  letter taken as its lead byte - fixed; S1, S2, review-2 S1 fixed).
- 256-popup-wide-mnemonics: a popup menu took the typed key through a code-page loop - a character
  outside the keyboard layout's code page arrived as '?' (and ran an item whose hot key is '?'), a
  posted U+010D as 'c', a DBCS one as bytes; the owner question (`WM_MENUCHAR`) carried no character,
  so owner-drawn shell-extension items (TortoiseSVN) never answered; the Find window compared a
  hidden control's code-page hot-key byte with a virtual key ("R&&D" gave 'D'). Now the popup loop is
  wide (`PeekMessageW` / `DispatchMessageW`, `OnChar(WCHAR)`), the question is
  `MAKEWPARAM(key, MF_POPUP)` sent in the owner's own kind (a W send to a code-page window scrambles
  wParam - measured), select / execute answers are carried out for a valid item of a popup built from
  a Windows menu (`SalMenuCharAnswer`), and Find matches by virtual key (ASCII, as before) and by
  `WM_SYSCHAR` character (`SalDlgHotKeyW` and friends, `salmenuhotkey.h`, saltests). Traps: honouring
  MNC_EXECUTE made an uninitialized `LRESULT` in `CFilesBox` dangerous (review 1 MUST - all answers
  start at 0 now); `DefWindowProc` answers 0. Limits: the menu bar's own loop (F10, then a letter)
  stays code-page (Inbox `menubar-loop-wide-mnemonics`); the panel's background / New menus and the
  Find window lose the owner's answer (Inbox `menuchar-owner-routing`); real keyboards, IMEs,
  DBCS / UTF-8 systems and TortoiseSVN are a person's (`popup-hot-keys-real-keyboard-256`). From
  backlog item `menu-popup-loop-wide-mnemonics`. Probe `pm256_probe.ps1` 3 FAIL -> 6 / 0; two
  refute-first reviews (M1, S1 fixed; S2 recorded).
- 257-regedt-find-words-hex: Registry Editor Find - a regexp with Whole words judged the characters
  around a match from the start of the value, not of its line (on the 2nd+ line of a list a whole
  word was missed and a fragment found); an empty regexp with Whole words found nothing; a letter
  of 2+ code-page bytes inside `'...'` of a HEX pattern became one 0x00 byte (every non-ASCII
  letter with a UTF-8 code page) and the length check counted one byte. Now the rule gets the line
  (`SalRegFindWholeWordInLine`), an empty regexp is the empty pattern (everything), and
  `SalHexPatternToBytes` (`src/common/salregfind.h`, saltests under 65001 / 932 / 1250) converts
  each `'...'` at once with the plain pattern's `WideCharToMultiByte(CP_ACP, 0)` and counts the same
  bytes (too long refused, never cut). Traps: a regexp's `patternALen` carries its NUL for
  `Set(PatternA)` - only the empty one gets 0; a whole-file clang-format re-flows `saltests.cpp`
  (format `--lines` only). Limits: the GUI with a UTF-8 code page is a person's
  (`regedit-find-hex-utf8-code-page-check-257`); the regexp's text buffer is still sized by UTF-16
  units on a multi-byte code page (Inbox `regedit-find-regexp-multibyte-code-page-buffer`); Whole
  words ignores the punctuation the help names (Inbox `regedit-find-whole-words-punctuation`). From
  backlog item `regedit-find-whole-words-and-quoted-hex-letters`. Probe `find_words_hex_probe.ps1`
  7 / 2 -> 9 / 0; saltests negative control 9 failed; one refute-first review (no MUST).
- 258-sftp-drop-folder-upload: an SFTP upload into an upload-only ("drop") folder - the server lets
  an account create files there but refuses `stat` / `lstat` / listing / rename / remove (SFTPGo
  "upload" without "list", hosted drop boxes) - failed for every file with "Permission denied" at
  the first `lstat` (139 refuses when it cannot tell whether the target exists; a Unix 0733 folder
  on OpenSSH already worked - measured). Now an `lstat` refused for want of a right on a live
  session takes the drop route: WRITE|CREAT|EXCL|TRUNC under the name (never a temp, no fallback),
  confirmed by size or - when the size request is refused the same way - by the acknowledged bytes
  and the checked close (`SftpUploadConfirmation`, every route; libssh2's `sftp_write` returns
  acked bytes); a failed one is unlinked once or named as a partial file. The overwrite question
  states the limits of 139's replacement (hard links keep the old content; ACL and extended
  attributes not carried - SFTP v3 cannot see them, the long name's link count must not be
  parsed). A `.tcpart-*` that a lost connection kept from being removed is remembered on the
  `CSFTPSession` (memory, 16) and offered (Yes / No) at the next upload of that session; only-copy
  temps are never recorded. Traps: TRUNC with EXCL matters only on a server that ignores EXCL -
  without it the new bytes landed over the old tail and were "confirmed" (review 3); taking a
  refused-and-hidden folder as there let a Move delete an empty local folder that never arrived,
  also on OpenSSH via a link into an unreadable folder (review 2 - reverted; Inbox
  `sftp-a-folder-uploaded-again-into-an-upload-only-folder`); the probe's test server must allow
  what the product must prevent (review 1: DROPEXIST passed by the server's own refusal); a Copy
  posted right after the reconnect of a failed upload opened nothing (Inbox
  `sftp-a-copy-posted-right-after-a-failed-upload-and-its`). Limits: earlier runs' temps are not
  looked for; a real service is a person's (`sftp-drop-folder-on-a-real-upload-only-service-and-an-acl-on`).
  From backlog item `sftp-replace-keeps-links-acls-drop-dirs`. Probe `sftp258_probe.ps1` (paramiko
  server `dropsftp.py`) 7 / 5 -> 20 / 0; negative controls CUT, DROPNOEXCL; 133's probe 76 / 0;
  three refute-first reviews (review 2 one MUST, fixed by the revert).
- 259-long-name-refusals: Paste of a file or folder into its own folder said "Cannot copy a file
  to itself." when its "- Copy" name reached 260 bytes - also for a valid name (84 CJK letters +
  ".txt"); Edit New File refused every path of 260+ bytes (a relative name in a deep folder, a
  typed long path, a 100-letter CJK name); `IsSimpleSelection` fell back to the ANSI code page
  (cut at 259 bytes) and told a too long source folder as a Unicode problem - now the copy name
  is built whole by `salcopyname.h` (`SalMakeCopyNameU8`, the Explorer rule ported) and judged
  by 255 UTF-16 units, a too long one gets the "name is too long" question (Skip / Skip all /
  Focus, 141's route) and never targets its source; Edit New File takes paths up to
  `SAL_MAX_PATH_UTF8` and says "too long name" for a name over 255 units (Windows itself answers
  "invalid name" - measured, the first answer was revised); a failed conversion refuses the
  selection and `SrcPathTooLong` says "The path specified is too long.". Traps: the probe rows
  shared a folder (ABS saw REL's file); the OVER row first accepted the old wrong "path too long"
  (review). Limits: a name with a zero-padded "(001)" stops at the first too long attempt; a new
  name of 260+ bytes is not focused; the Paste rows need the clipboard (person step
  `paste-of-a-long-name-into-its-own-folder-check-the-copy-name`); Inbox
  `paste-and-drop-of-our-own-files-keep-a-code-page-fallback`,
  `create-directory-refuses-a-relative-name-in-a-folder-whose`. From backlog item
  `core-long-name-wrong-refusals`. Probe `editnew259_probe.ps1` 7 / 3 -> 14 / 0; `TestCopyName259`
  (negative control: the old 260-byte limit fails 5); one refute-first review (no MUST).
- 260-archive-cache-long-names: F3 / F4 of an archive member with a long valid name (90 CJK letters
  = 274 bytes) said "resulting filename is too long" - the disk cache limited its temporary copy to
  259 BYTES; a .gz file's stored name was cut at 259 bytes and extracted under the cut (or, cut
  inside a letter, garbled) name - now the core's F3 / F4 ask the cache's long mode
  (`salcachename.h` `SalCacheTmpPathFitsU8`: at most 259 UTF-16 units; the plug-in services and the
  User Menu keep the byte rule - plug-ins may copy the path into 260 bytes), the edit's way back
  holds the copy's path whole (`CheckAndPackAndClear` cut at 620 bytes with `_TRUNCATE`;
  `CopyFilesTo`), the start-up cleanup walks long names (bounded at 128 levels, review 2), and the
  gzip name is read whole (64 KiB bound) and refused over 255 units with the system's "(206)"
  text. Long folders in archives: measured already reported by every route - no change. Traps:
  feature 095's 520-byte limit of the name handed to the archiver still refuses longer members
  (review 1 MUST - kept, claims corrected; Inbox
  `f3-f4-refuse-archive-members-whose-path-inside-the-archive`); the program regenerates its
  environment from the registry, so a probe cannot give it another TEMP; Bash here-documents and
  MSYS `//` arguments garbled a test insertion. Limits: the long-%TEMP% edit-back, "Copy selected
  to..." and the crash cleanup are a person's
  (`editing-long-named-archive-members-the-rows-the-feature-260`); Inbox
  `unrar-plug-in-a-member-name-over-259-bytes-overflows-a-stack`,
  `focusing-an-archive-member-with-a-very-long-name-shows`, decision
  `a-gz-file-whose-stored-name-is-too-long-for-windows-refuse`. From backlog item
  `archive-long-names-cache-folders-tar`. Probe `cache260_probe.ps1` 10 / 4 -> 16 / 0; 222's probe
  10 / 0; `TestCacheTmpPath260`; two refute-first reviews (review 1 one MUST, fixed; review 2 none).
- 261-case-twins-exact-match: in a case-sensitive folder holding a.txt and A.txt, Compare
  Directories paired a.txt with the other side's A.txt (both left twins marked, a right twin's
  partner marked different, sub-folders with other names "identical"), and the viewer's next /
  previous file, the User Menu's second compare name and Ctrl+X ghosting in the other panel took
  the first name equal ignoring case - now lookups take the byte-identical item, else the only one
  equal ignoring case (`salnamerun.h` `SalNamePickIndex`), and Compare Directories pairs a run of
  one sort key that holds twins as a set (exact names, then case-only pairs between names without
  twins; `SalTwinRunPairs`), walking the comparison's copies pairs first and sorting them back
  before the marks are transferred. Traps: a comparison chosen pair by pair (exact where a twin is
  involved) is not consistent with the sort order - the locale key ignores a soft hyphen and folds
  NFC / NFD - and stepped past a partner (review 1, measured); an ignore mask must be checked again
  after a run is rearranged (review 2); the Code Viewer plug-in (the default for .txt) has its own
  next / previous command ids. Limits: remembered folder sizes (`CDirectorySizesHolder`) are
  unreachable - unchanged; runs without twins keep 232's comparison (soft hyphen / NFD pairs can
  still be missed, pre-existing, Inbox `compare-directories-misses-a-case-only-pair-beside-a-soft`);
  Inbox `find-window-the-viewer-next-previous-file-takes-the-first`,
  `turkish-azeri-locale-index-html-and-index-html-never-compare`,
  `ctrl-x-ghosts-a-name-in-the-other-panel-that-shows-a-case`; Ctrl+X and the User Menu are a
  person's (`check-ctrl-x-ghosting-and-user-menu-compare-names-with-case`). From backlog item
  `case-sensitive-twins-first-match`. Probe `twin261_probe.ps1` 5 FAIL / 14 -> 16 / 0 (row CMPSHY
  from review 1); 232's probe 16 / 0; `TestNameRules261` (negative controls fail 7 and 5); two
  refute-first reviews (no MUST; review 1 S1 fixed by the set pairing).
- 262-codeview-code-tables: the Code Viewer (the default F3 viewer for source and text files) read a
  file without BOM that is not UTF-8 or UTF-16 only in the system code page, and its Encoding menu
  (F8) was a fixed list of five - a DOS CP852 or ISO-8859-2 text on a CP1250 machine showed wrong
  letters with no way to fix it there (070 FR-024, review F16) - now View > Encoding lists, after the
  five entries, every conversion table of the built-in viewer's Convert menu (`EnumConversionTables`,
  its order and grouping), a choice re-reads the open file through the 256-byte table and the
  system code page (what the built-in viewer draws), the status bar names the table, F8 / Shift+F8
  cycle the whole list, and a table chosen from the menu is remembered (`DefaultConvert` in the
  plug-in's key) for later single-byte files; *System code page* forgets it; nothing remembered =
  the old reading. Pure parts in `src/common/salcodetable.h`. Traps: table names are code-page
  bytes (069 B-5) and not all ASCII (convert\centeuro "Kameničtí - CP1250"; `grep` hides those
  lines), while the registry facade stores UTF-8 - the name travels code page <-> UTF-16 <-> UTF-8
  with no best fit, a failure stores ""; cycling with F8 must not change the remembered table (review
  1: one Shift+F8 on a UTF-8 file stored "ANSI - OEM" for every later file). Limits: no Auto-Select
  and no explicit Set as default (new UI strings - Inbox
  `code-viewer-no-auto-select-of-the-code-page-and-no-explicit`, which also records the UTF-8
  convert.cfg and UTF-8 system code page limits); the letters in the page are a person's
  (`on-screen-check-of-the-code-viewer-conversion-tables-feature`). From backlog item
  `codeview-code-tables-for-single-byte-files`. Probe `cvtab262_probe.ps1` (menu 5 items, 3 FAIL)
  -> 16 / 0; `TestCodeTable262` (negative control fails 1); one refute-first review (no MUST; S1
  fixed).
- 263-import-foreign-reg-keys: the start-up import of a configuration file (config.reg next to the
  exe, in %APPDATA%\Tandem Commander, or -C) wrote and deleted every key the file named - another
  program's key, HKEY_CLASSES_ROOT, a `[-HKCU\Software\<other>]` line deleting another program's
  settings - silently when the file also held our root, after a question (default No) when it did
  not - now every key and delete line must be `HKCU\Software\Tandem Commander\0.1` or below
  (`SalRegKeyIsInsideRoot`, `src/common/salregroot.h`), checked by `Parse(..., onlyUnderHKCU)` in
  both passes of `ImportConfiguration`; anything else, or a file without a key under the root,
  refuses the whole file with the existing `IDS_IMPORTCFG_NOTREG` before anything is written (the
  question `IDS_IMPORTCFG_NOTOURVER` is gone, its string stays unused). Trap: the program's own
  dump (`CKey::Dump`) writes bare lines for the parent keys `[HKCU\Software]` and
  `[HKCU\Software\Tandem Commander]` - the first version refused every real export and 245 backup
  (review 1); parent key lines are now accepted and create nothing, a value under them or a delete
  line of them refuses (`SalRegKeyIsParentOfRoot`). A probe file built with a Bash here-document got
  a NUL byte for `\0` (rule 123). Limits: the message does not name the offending key and the help
  does not state the rule (Inbox `a-refused-configuration-file-does-not-say-which-key-is`);
  `HKEY_USERS\<SID>\...` of our own key is refused (fail closed). From backlog item
  `importing-a-configuration-file-writes-every-key-of-a-foreign`. Probe `import263_probe.ps1` 3 FAIL
  of 5 rows -> 26 / 0 (export shape, clear-key round trip, a real 245 backup); `TestRegImportRoot263`
  (negative control fails 2); two refute-first reviews (review 1 MUST fixed; review 2 no MUST,
  SHOULDs done).
- 264-remembered-drive-reconnect: picking a remembered, disconnected network drive (drive bar /
  Change Drive menu) or opening a path on it reconnected it with the remembered path from the ANSI
  `WNetOpenEnum(RESOURCE_REMEMBERED)` enumeration - code page ('?' outside it) and cut at
  `MAX_PATH - 1` bytes - through the ANSI `WNetAddConnection3`; the drive stayed disconnected with
  "The path or file name "Z:\" is invalid." - now `GetRememberedNetDriveRemoteW` (wide enumeration,
  heap) gives the exact path and `RestoreNetworkDriveW` (consts.h) reconnects it: the Windows 7+
  mapped-letter flow of `RestoreNetworkConnection`, wide and unchanged (saved user name / provider
  from `HKCU\Network\<L>` matched by `SalNetDriveSameRemote`, salnetdrive.h; background attempt
  `NonBlockingWNetAddConnection3W` under the Esc wait window - it shares the thread, the wait and the
  now file-static lock with the ANSI twin, its heap strings are freed only after the thread ended;
  `CONNECT_INTERACTIVE` retry; the same messages). `CheckAndRestoreNetworkConnection`'s "listed but
  not answering" branch gives `SalCheckPath` the UTF-8 path (it got code-page bytes, wrong even for
  Czech letters). Measured: Windows refuses a remote name of 260+ UTF-16 units (67), so "long" means
  more than 259 bytes in UTF-8 / a DBCS code page; `WNetRestoreSingleConnectionW` was rejected (its
  UI variant must block the UI thread - the Esc wait window would go). Traps: a PowerShell function
  returning one line unrolls it to a string (`$rest[0]` = its first character - every row judged
  FAIL); Remove-Item of a > 255-character MountPoints2 key name throws inside `finally` and skipped
  the registry restore (restored by hand; the probe now restores first and guards every cleanup).
  Limits: `RestoreNetworkConnection` (UNC roots, Network plug-in via zip.cpp) stays ANSI - Inbox
  `logging-in-to-an-inaccessible-unc-path-with-a-non-ascii`; the credential dialog and Esc are a
  person's (`confirm-reconnecting-a-remembered-drive-on-a-password`). From backlog item
  `remembered-network-drive-with-a-non-code-page-or-long-path`. Probe `run264.ps1` baseline Q1 / Q2 /
  L1 / P1 fail -> fixed 7 rows PASS (incl. 259 characters, saved provider 1204, unreachable server
  53); 246 `itest246_pickcp` PK-Q1 / PK-Q2 reconnected exactly False -> True;
  `TestNetDriveSameRemote264`; one refute-first review (no MUST; SHOULDs done).
- 265-backlog-fixture-specs-folder: the backlog tool's tests failed on every fresh checkout
  (`test_backlog.py` 28 failures, 2 errors of 68) because the valid fixture's feature folder
  `tools/backlog/fixtures/valid/specs/243-example/` (target of the `feature-missing` rule for its
  in-progress item, 242 T010) was empty and git stores no empty folders - now a short `README.md`
  inside it keeps it in git, and the fixtures README says so; the `feature-missing` seed still
  deletes the whole folder. The redundant workaround that created the folder in 247's
  `test_loop.py` `setUp` and its e2e probe `make_repo()` is gone - with the folder in the fixture
  the probe's `mkdir` without `exist_ok` raised `FileExistsError` (missed by a consumer search of
  `tools/` only; search `specs/*/probe` too when changing a shared fixture). Limit: `test_loop.py`
  leaves each test's temporary git repository in `%TEMP%` (Inbox
  `loop-tool-tests-leave-a-temporary-git-folder-behind-on-every`). From backlog item
  `backlog-fixture-empty-specs-folder-missing`. Fresh clone: fixture `check` TOTAL 1 -> 0,
  `test_backlog.py` 28 F / 2 E -> 68 OK, `test_loop.py` 57 OK; negative control (folder deleted)
  brings the failures back; two refute-first reviews (review 1 MUST fixed; review 2 no MUST).
- 266-close-stray-box: closing the File Comparator while a binary comparison still ran could show
  a stray Retry / Cancel file-error box (and after Cancel a "close the comparison?" question) over
  the closing window - its `WM_DESTROY` waits for the worker with a pump that dispatched a hex view's
  pending `WM_USER_HANDLEFILEERROR` (147 review LOW-2) - now both views get `BeginClose()` first in
  `WM_DESTROY` and the hex view's handler returns at once once the mark is set; `CFileMapping::
  Destroy` resets `FileSize` (also removes a second "handle is invalid" box of a recompare whose
  file cannot be opened). Part (1) of the item - a forced Disk Map unload terminating the map's
  thread inside a shell command (143 row E5) - kept as the core's force semantics: the core calls
  `FreeLibrary` after a forced `Release` whatever it returns, an unbounded wait freezes the main
  window, and cancelling the shell's window reverses 143 FR-004; documented at `KillAll`, decision
  item `forced-disk-map-unload-in-a-shell-command-cancel-the-shell`. Trap (review): Disk Map's
  `InvokeCommand` runs without `CMIC_MASK_ASYNCOK`, so a confirmed shell operation in progress is
  cut off by the force too - "file kept" holds only for a waiting confirmation. Limits: the stray
  box timing is NOT DRIVEN (needs a seam); a hex recompare can still paint against the released
  sibling mapping (`Paint` uses its own stored `SiblinkSize`; Inbox
  `file-comparator-hex-recompare-error-box-from-the-released`). From backlog item
  `plugin-close-forced-unload-and-stray-box`. 143 probe E4-E6 PASS 7 / 0 (as before), 147 probe K1
  PASS 2 / 0; one refute-first review (no MUST; SHOULD-1 fixed in texts, SHOULD-2 to the Inbox).
- 267-pictview-exif-rotate: PictView's Exif information command never opened and photos with an
  Exif orientation were never turned - the WIC engine of 006 never reported `PVFF_EXIF`, the gate of
  the command, its menu enabler and the auto-rotation (the same cause 132 met for Update Thumbnail)
  - now the engine reports it for a JPEG whose decoder holds an Exif block (`/app1/ifd`, asked of
  the decoder's own metadata, no second read; 91 of 91 real files agree with an own walker), and
  auto-rotation reads the orientation through WIC (`WicGetExifOrientation`, as the panel thumbnails
  of 064) instead of EXIF.DLL's code-page `EXIFGetOrientationInfo` (a UTF-8 name would silently not
  turn). Pure rule `src/common/salexiforient.h` (`SalExifOrientTurn`: the quarter turn first, then
  the mirrors; the old table had 4 / 5 / 7 wrong). Traps: the old exception "recorded pixel size
  portrait or different - do not turn" would show 7 of the 14 standard orientation samples of the
  real set wrong (dropped; the item asks "turned by its tag"); the viewer's rotate command reverses
  its direction while a mirror is on, and a window that reopens its file keeping the view (111) kept
  the automatic mirror as the user's (review 2 S1: `fAutoMirror*`, only the user's part is kept,
  the turn is chosen for the picture); Update Thumbnail keeps 132's own file check; Pillow turns a
  TIFF on load (no oracle for "as stored"). Limits: JPEG only - TIFF / camera raw left (Inbox
  `pictview-no-exif-command-and-no-automatic-turn-for-tiff-and`); the menu item's enabled / grayed
  state is owed to a person (`pictview-check-the-exif-information-menu-item-is-offered`); the
  first reviewer fast-forwarded `main` and was interrupted mid-probe (registry restored from its
  backup). From backlog item `pictview-exif-dialog-and-auto-rotation`. Probe `pv267_probe.ps1`
  PASS 32 / FAIL 33 -> 80 / 0 (reopen rows 12 / 3 -> 15 / 0, negative control with the old table
  o4 / o5 / o7 FAIL); 132 Update Thumbnail 16 / 0, 120 20 / 0; saltests 24,757 / 0; two
  refute-first reviews (1 interrupted without a report; 2 no MUST, SHOULD S1 fixed).
- 268-damaged-list-entries: a damaged entry of the viewers, alternative viewers, editors or User Menu
  list (a required value missing or of the wrong type, masks too long or with `|` - a hand edit, an
  imported `.reg`) ended the list at start-up (`else break;` before the advance and the close) and
  left its key open; the save on exit clears the key and rewrites it from what was loaded, so every
  later entry was erased without a word (a damaged first entry: the whole list) - now the damaged
  entry is closed and skipped and the rest loads and is saved; the low-memory `break`s still end the
  list but close the key. Pure rule `src/common/salumbalance.h` (`CSalUMSubmenuBalance`): a skipped
  damaged User Menu submenu beginning takes its matching end along (the items inside move one level
  up), a damaged end loads as a plain end (named `LoadStrU8(IDS_ENDUSERSUBMENU)`, as the configuration
  page makes one); intact lists load as read, also the user's own stray end. Traps: "a cut list was
  unbalanced the same way" was wrong - a cut list only lacks an end, a skipped beginning leaves a
  stray end that stops `FillUserMenu2`, takes the toolbar to level -1 and cannot be deleted in the
  configuration page (review 1); the damaged entry's Type is read quietly (`GetValueAux`, quiet) so
  no extra box; the configuration page itself names a new end with code-page `LoadStr` (Inbox
  `the-user-menu-page-names-a-new-submenu-end-in-the-code-page`). Limits: the damaged entry itself
  is not written back; N wrong-type values show N "Error Loading Configuration" boxes (as each read
  always did); a numbering gap or an unopenable entry key still ends the list; a damaged beginning
  whose Type is unreadable leaves its end stray; the settings import still ends these lists at a
  damaged source entry (Inbox `settings-import-ends-the-viewers-editors-and-user-menu-lists`). One
  flaky probe row (WM_NULL unanswered once, about 15 s after start, not reproduced). From backlog item
  `a-damaged-viewer-editor-or-user-menu-entry-erases-the`. Probe `dmg268_probe.ps1` PASS 30 / FAIL 18
  -> 64 / 0 (4 cases added after review 1; negative control on an unfixed build fails every damaged
  row); saltests 24,778 / 0; two refute-first reviews (no MUST; SHOULDs fixed).
- 269-ftp-wtf8-listing: a name with an unpaired surrogate (NTFS allows it; WTF-8 `ED A0 80`) on a
  byte-transparent UTF-8 FTP server came back from the listing read in the code page - the strict
  `MB_ERR_INVALID_CHARS` test of `FTPListingFieldToU8` refused it: another name shown and downloaded
  (`a<U+D800>.txt` -> `aí €.txt` in cp1250), and the upload's "target exists?" check
  (`CUploadPathListing::FindItem`, the same decode) missed it - STOR **overwrote** the server's file
  without the default question. Now a pure rule `SalFtpListingFieldIsU8` (`salftplisting.h`,
  header-only; exactly `Wtf8ToW`'s set, length-bounded, NUL valid) keeps ASCII / WTF-8 bytes; the
  code-page branch of 224 unchanged. Limits: a legacy code-page name whose bytes form a surrogate
  sequence (cp1250 `í` + A0..BF + 80..BF) is now WTF-8 - an upload of its real name creates a second
  file, no overwrite; the CESU form does not round-trip on upload; PWD `lstrcpyn` cut stays (Inbox
  `ftp-pwd-and-created-path-cut`). Docker was not running: 215's `ftpmini.py` got ENC `wtf-8`
  (`surrogatepass`). From backlog item `ftp-wtf8-name-listing-round-trip`. Probe `ftp269_probe.ps1`
  DL / UP-ASK FAIL -> 14 / 0 (DL-ASK, DIR-DL added after review 1; main's `ftputils.cpp` put back
  fails DL, UP-ASK, DIR-DL); 224 probe 16 / 0; saltests 24,816 / 0 (exhaustive vs `Wtf8ToW`,
  168,420 strings); one refute-first review (no MUST; 2 SHOULD fixed).
- 270-mask-filter-label-fits: Select / Unselect and Convert masks, the panel filter, the volume
  label and the hot path list's in-place name edit (F2) read typed text into 260 bytes, cut at a
  whole character - a CJK Select mask of 88 units selected other files, Convert **converted a file
  the typed mask does not match** (measured), the filter was stored cut also with "Don't use
  filter", Drive Information called `SetVolumeLabel` with a cut label, F2 stored 86 of 100 letters.
  Now each dialog's `Validate` refuses first (`DlgItemTextFitsU8`, 251's helper; `Transfer` runs
  only after a good `Validate`); the label edit stores the whole name (`SalGetWindowTextU8Alloc`)
  and 251's page check refuses it at OK. Trap (review 1): the hot path row shows its label cut to
  `MAX_PATH`, so a second F2 started from the cut text - `LVN_BEGINLABELEDIT` seeds the edit with
  the whole display text; comctl32 treats Enter without a change as a cancel (the probe appends a
  letter). A cut volume label (>= 86 units) exceeds every Windows label limit, so it was never
  applied - refused anyway before the write. Limits: Recycle Bin / Find / viewer / compare masks
  still cut (Inbox `masks-cut-recycle-bin-find-viewer-compare`); the label goes to `SetVolumeLabelA`
  as UTF-8, the checker misses that API (Inbox `volume-label-written-through-ansi-api`); Convert's
  syntax check still reads the code page. From backlog item
  `more-typed-fields-cut-to-their-buffer-masks-filter-volume`. Probe `mask270_probe.ps1` 7 FAIL ->
  24 / 0 (12 rows; negative controls: Select check off, no seeding); 251's probe 42 / 0; two
  refute-first reviews (no MUST; NOTE 3 fixed, 2 SHOULD to the Inbox).
- 271-zip-case-twins: a ZIP made on Windows (WSL, a case-sensitive folder, .NET `ZipArchive`)
  that holds a.txt and A.txt, or folders D and d, was listed case-insensitively - Hide Selected
  Names hid both twins, Store / Restore Selection restored both, D and d were one folder whose Copy
  or Delete took both; and in a Unix-made ZIP (already listed apart) copying or **deleting only
  folder "d" also took D/x.txt** (measured) - the plug-in's operations took case sensitivity from
  the selected items, and a folder without an entry of its own carries none. Now the ZIP listing is
  built case-sensitively and keeps `SALDIRFLAG_CASESENSITIVE` for a Unix entry or 252's twins
  (`SalDirTreeHasCaseTwins`), else clears it; the decision travels in the listing's own
  `CPluginDataInterface` and Unpack / UnpackOneFile / Delete start `CZipCommon::Unix` from it.
  Traps: the listing hook alone turns the Unix delete loss on for every Windows twin ZIP (negative
  control 4 FAIL, ZIP-DEL "archive keeps: nothing"); copied files alone do not show a merge (the
  extraction writes the archive's names) - the TREE row counts the Copy dialog's folders. Limits:
  adding INTO a twin ZIP still matches case-insensitively and replaces the other twin after its
  overwrite question (measured by the review; Inbox
  `adding-a-file-into-a-zip-that-holds-names-differing-only-in`); Paste by the clipboard is a
  person's (log line on `paste-of-a-case-twin-from-an-archive-and-sftp-twins-by-hand`). From
  backlog item `a-zip-made-on-windows-that-holds-names-differing-only-in`. Probe `zip271_probe.ps1`
  6 FAIL / 16 -> 16 / 0; 110's probe 42 / 0, 164's 6 / 0; one refute-first review (no MUST; NOTE 1
  fixed, SHOULD 1 to the Inbox item).
- 272-attrs-file-link: Change Attributes on a file symbolic link (focused, or met with Include
  subdirectories in a selected folder) compressed, uncompressed and re-dated the file the link
  points to - also outside the selection - and Encrypt / Decrypt would have changed it too (253
  fixed directory links only) - now `DoChangeAttrs` takes any entry listed with the reparse bit
  that `DeleteAsDirLink` (fail closed) calls a link for a link (`SalAttrsEntryIsLink`, the directory
  bit no longer required) and opens a file link with `FILE_FLAG_OPEN_REPARSE_POINT` for compression
  and times (measured to reach the link itself); its encryption change is refused as 253's. A
  readable tag that is not a name surrogate (cloud placeholder, dedup, WOF, third-party) keeps the
  old way - probe row NONLINK (tag 0x123: the old "Error Changing Compression" 1920). The rule is
  asked only when compression, encryption or times change (review). Traps: a text-mode Python
  rewrite of `worker.cpp` wrote LF endings (restored to CRLF); the probe first matched the wrong box
  title ("Error Changing Compression", not "Error Compressing"). Limits: encryption not driven
  (person step `check-change-attributes-refuses-encrypting-a-file-link`); Convert on a file link
  fails with 1464 and changes nothing (measured outside the program, recorded in the fix-log). From
  backlog item `change-attributes-on-a-file-symbolic-link-compresses-re`. Probe
  `attrs_flink272_probe.ps1` 4 FAIL -> 12 / 0 (1 NOT DRIVEN); 253's probe 10 / 0, 213's 8 / 0; one
  refute-first review (no MUST / SHOULD; NOTE 1 and 2 done).
- 273-tar-case-root: a folder inside an archive opened by a path typed in another case
  (`t.tar\DOCS` for `Docs` - command line, Change Directory, hot path) was listed, but the panel kept
  the typed spelling as its path inside the archive and gave it to the plug-ins as the root of the
  selected names; TAR matches names byte for byte, so Copy (F5) extracted nothing, silently (7z
  copied) - now `ChangePathToArchive` stores the path as the listing spells its folders after the
  shortening loop (`SalArcPathRespell`, `src/common/salarcpathspell.h`, saltests; the first folder
  the listing's own `SalDirStrCmpEx` finds, as `GetFiles`), so every archive plug-in, the directory
  line and the history get the real names. Traps: `SAL_MAX_PATH_UTF8` is ~96 KB (heap buffer); a
  saltests local named `small` is a Windows macro; clang-format of whole files reformats unrelated
  lines. Limits: an archive with case twins in another folder is case-sensitive as a whole (252) and
  a path in another case opens its root (Inbox `a-path-typed-in-another-case-into-an-archive-with-case-twins`);
  a typed Copy target `x.7z\DOCS` from disk still packs with the typed spelling (by reading, Inbox
  `copying-into-an-archive-folder-typed-in-another-case-packs`). From backlog item
  `copying-from-a-tar-folder-opened-in-another-case-extracts`. Probe `arccase273_probe.ps1` 8 / 4 ->
  12 / 0 (negative control: the block disabled -> 8 / 4); 252's probe 16 / 0; `TestArcPathRespell273`
  (negative control 7 FAIL); one refute-first review (no MUST / SHOULD).
- 274-createdir-long-folder: F7 (Create Directory) refused a typed relative name with "The path
  specified is too long." whenever the joined path reached 260 bytes - "nd" in a 288-byte folder,
  100 CJK letters there, and even a valid 255-letter CJK name in a short folder; a name over 255
  UTF-16 units got the same wrong reason - now `CreateDir` joins with `nameBufSize =
  SAL_MAX_PATH_UTF8` (its buffer and the rest of the routine took long paths since 027; Edit New
  File was fixed the same way in 259) and judges the new folder's own name with
  `SalNameTooLongForFileSystemU8` before anything is created (also no missing parent of
  `a\<256 letters>`): "Cannot finish operation because of too long name." (Windows alone answers
  123 "invalid name" - negative control). Pack, Unpack and Make File List keep the default limit:
  their buffers are 259 bytes (not this defect). Traps: `$PSScriptRoot` is empty in a `param()`
  default (PS 5.1); a Bash here-document collapsed `\\` and put a NUL into the probe (123's trap).
  Limits: a created name of 260+ bytes is not focused; an intermediate component over 255 units and
  a path between 32,767 units and `SAL_MAX_PATH_UTF8` keep the system's answer; Inbox
  `the-question-whether-to-create-a-missing-folder-cuts-a-long`. From backlog item
  `create-directory-refuses-a-relative-name-in-a-folder-whose`. Probe `createdir274_probe.ps1`
  8 / 4 -> 14 / 0 (negative control: the name check disabled -> U256 FAIL); one refute-first review
  (no MUST; SHOULD row MULTI added).
- 275-arcmember-long-path: F3 / F4 (and Enter) of an archive member whose path inside the archive
  had 520+ bytes (feature 095's limit, kept by 260 - e.g. 200 CJK letters at the top, or 100 inside
  a folder of 84) said "resulting filename is too long" although the temporary copy fit - now the
  test is gone in `ViewFile` / `ExecuteFromArchive`; the listing bounds the path (~1,021 bytes), the
  cache's 259-unit rule is the only length refusal. Audit: ZIP, 7-Zip, tar, uniso take it (heap /
  refusing); uncab's `lstrcpyn` into 769 bytes (unreachable) refuses now; the external route
  refuses. Review 1 MUST: the Archive Update list (`AddFilesToListBox`, `buf[3 * MAX_PATH]`, result
  ignored) showed only the folder at 780+ bytes - heap line. Traps: focusing such a member shows the
  information line's "Expanded string is too large." and a posted F4 is lost while it is open (the
  probe answers it first); an F4 copy path of 649 bytes now drives 260's 620-byte edit-back fix.
  Limits: ISO / CAB by reading; Inbox `unchm-plug-in-a-member-path-over-259-bytes-overflows-a-stack`,
  `tar-plug-in-ignores-pax-extended-headers`, `archive-update-copy-selected-to-refuses-long-targets`.
  From backlog item `f3-f4-refuse-archive-members-whose-path-inside-the-archive`. Probe
  `arcmember275_probe.ps1` 9 / 5 -> 17 / 0 (without the M1 fix 16 / 1); 260's probe (ARCCAP now the
  viewer) 16 / 0; 222's 10 / 0; two refute-first reviews (one MUST, fixed; then none).
- 276-infoline-long-name: moving the cursor onto an item with a long name (an archive member of
  200 CJK letters + ".txt", 604 bytes; also a disk file on a volume without 8.3 names) showed
  "Expanded string is too large." (once per focus; twice at the start when both panels overflow) and the
  information line kept describing the previous item - the default content names the item twice
  (`$(FileDOSName)` is the name itself without a short name) and `ItemFocused` expanded into 1000
  bytes. Now the expansion is repeated into a heap buffer that doubles up to 65,535 bytes
  (`salinfolinebuf.h` `SalInfoLineNextLen`; the hot-text placements are WORDs), quietly - only the
  last attempt reports, so a malformed content or a width-padded text over the bound still shows
  its one box. Names are never cut (names alone stay under 14 KB). The plug-in route
  (`GetInfoLineContent`, 1000 bytes by contract) is unchanged. Traps: the ZIP listing refuses a
  member over 255 UTF-16 units, so the first ARCMAX row tested nothing; the information line
  exposes no text - the probe hashes its pixels (PrintWindow) with a control row; a PowerShell
  edit of the header dropped its BOM. Limits: the disk case was not driven (C: generates 8.3 names,
  changing that needs an administrator); what the line shows is checked by pixels only (person step
  `information-line-of-a-long-named-item-check-it-on-screen-276`); Inbox
  `the-information-line-keeps-using-a-freed-text-when-memory`. From backlog item
  `focusing-an-archive-member-with-a-very-long-name-shows`. Probe `infoline276_probe.ps1` 16 / 7 ->
  23 / 0; 260's probe 16 / 0, 275's 17 / 0 (its F4 rows no longer meet the box); `TestInfoLineBuf276`
  (negative control: a 1000-byte bound fails 6); one refute-first review (no MUST, no SHOULD).
- 277-ftp-pwd-path-cut: an FTP folder whose PWD reply named a path over 300 bytes - in the German AIX
  form (`257 '/path' ist ...`), or from a legacy (code-page) server whose path is longer in UTF-8 -
  was taken cut to 300 bytes: an ancestor folder. Measured with 215's `ftpmini.py` (new PWDMAP
  option: a folder "reached through a link" whose PWD names a long path, and a one-shot session
  drop): F5 of the folder, the reconnect went to the cut path and downloaded the ancestor's x.txt
  under the deep folder's name. Now the path of a "257" reply is read by `salftppwd.h`
  (`SalFtpPathFromPwdReply`, saltests: three forms, `""` escapes, only within the reply's size, a NUL
  inside refused) and refused when it - or its UTF-8 form, or a failed conversion - does not fit;
  exactly 300 bytes is accepted (the RFC form was refused one byte early). Also: Create Directory's
  report to the upload listing cache walks a long name whole and only invalidates;
  `FTPCompleteAbsolutePath` and `FTPAS400CutFileNamePart` fail instead of cutting (callers refuse);
  the opened-file lock compares names by `SalNameOrderEqualCI`; the upload's link size is skipped for
  a source path over 259 bytes. Traps: without the session drop the worker never went back by the
  cut path and the probe showed the right file; the first "refused" judge accepted the old code's
  cp1250 row (a CWD to the cut path ended in another error); a test buffer named `small` (a Windows
  macro). Limits: AS/400, OS/2 / VMS, the lock and the link size by reading (person step
  `ftp-277-real-server-checks`); folder names still compared by the code-page fold (Inbox
  `ftp-server-path-compare-code-page-fold`). From backlog item `ftp-pwd-and-created-path-cut`. Probe
  `ftp277_probe.ps1` 7 / 3 on the old code -> 10 / 0; 215 12 / 0, 224 16 / 0, 233 as recorded;
  `TestFtpPwdReply277` (negative control: the old cut 7 failed); one refute-first review (no MUST,
  no SHOULD; two NOTEs fixed: a NUL inside the path, the raw bytes of a failed conversion).
- 278-regedt-find-regexp-cp: Registry Editor Find with a regular expression, on a multi-byte ANSI
  code page (UTF-8 65001, 932 / 936 / 949 / 950), converted a key name, value name or text value
  into a space of one byte per UTF-16 unit and searched that many bytes: a non-ASCII text did not
  fit (the conversion failed, stale bytes were searched) or its end was never searched
  (`čččč bar` is 8 units, 12 UTF-8 bytes - `bar` not found). Now `SalRegFindTextToCodePage`
  (`src/common/salregfind.h`) counts the code-page bytes first, converts whole or returns -1
  (never a partial result); `CFindThread::Test` reserves the count, searches the converted count,
  and a failed conversion is no match. Traps: on code page 1250 the old and new code search the
  same bytes, so 257's probe cannot tell them apart - the call site rests on reading plus the
  person step `registry-editor-find-confirm-a-regexp-finds-the-end-of-a-non`. Limits: the
  viewer's export of a text value has the same unit-sized buffer (Inbox
  `registry-editor-view-of-a-text-value-cut-text-and-a-stray`); a DBCS trail byte can still match
  an ASCII regexp (older, not recorded). From backlog item
  `regedit-find-regexp-multibyte-code-page-buffer`. `TestRegFindTextToCodePage278` (negative
  control: unit sizing fails 12); 257's probe 9 / 0 -> 9 / 0 (regression control on 1250); one
  refute-first review (no MUST; SHOULDs: the viewer -> Inbox, the call site's proof stated).
- 279-sftp-drop-folder-again: a local folder uploaded again into an upload-only ("drop") SFTP
  folder failed whole - "Cannot create directory ...: SFTP error 4: Failure", none of its files
  sent (the server refuses the creation of the existing folder and will not show it) - now such a
  folder is "unconfirmed" (`SftpUnconfirmedDir`: mkdir FAILURE / FILE_ALREADY_EXISTS + stat
  refused for a right, both on a live session; `src/plugins/sftp/sftputils.h`): its items are
  tried (files by 258's exclusive create) and counted through `CUploadItemNote` (`Arrived` = the
  server confirmed the file, before a Move's local removal; a subfolder created / shown / with
  something confirmed); zero confirmed = one `IDS_ERR_MKDIR` box naming the folder and the Move
  keeps it; while nothing is confirmed, a creation refused with "no such file / path" ends the
  folder with one "not there" box (`SftpEndsUnconfirmedDir`, the folder's count passed through -
  review SHOULD-1). Traps: 258's first attempt (a5100148) took such a folder as there and a Move
  deleted an EMPTY one that never arrived; the old `Stat` did not record the server's status
  (`StatEx` does); the new buffers belong in the heap `CUploadLevel` (recursion). Limits: a
  creation refused for a right stays the file's own box (SFTPGo's answer for an existing file);
  with nothing confirmed the folder box follows the files' boxes (Inbox
  `sftp-a-folder-uploaded-again-whose-files-are-all-there-ends`); no real upload-only service
  (person step `sftp-a-folder-uploaded-again-into-a-real-upload-only-service`). 258's probe row
  DROPDIR2 is superseded (it now fails by design). From backlog item
  `sftp-a-folder-uploaded-again-into-an-upload-only-folder`. Probe `sftp279_probe` 12 / 8 -> 20 / 0
  (drop server + OpenSSH symlink rows; negative control: zero confirmed taken as there deletes the
  local folder in 3 rows); harness 239 -> 265 / 0; 133's probe 76 / 0; one refute-first review (no
  MUST; SHOULD-1 fixed, FR-007 driven by the reviewer).
- 280-user-menu-long-paths: the User Menu cut every value at 259 bytes - `$(FullPathLeft/Right/
  Inactive)` of a panel showing a 260-byte folder whose first 259 bytes end with a backslash gave
  the folder's PARENT (a command ran on another folder), a longer one said "not defined"; a
  command run without a shell over a selection ran for the first items and then refused a long
  name; `$(ListOfSelectedFullNames)` refused a list that fits; a too long name to compare opened
  the compare dialog empty. Now every value is whole or refused with "too long name" before
  anything runs (`salumvalue.h`, saltests): the enumeration (`UM_GetNextFileName`, now
  `UMNEXT_ITEM / END / TOOLONG` in `UM_ITEM_TEXT_SIZE` heap buffers) never cuts, `UserMenu`
  refuses an item of `MAX_PATH`+ bytes, the route without a shell prepares every command and
  starts them only when all were prepared (any refusal - also Cancel at a missing environment
  variable - now starts none, as the batch file), full paths and compare names carry "too long"
  flags, the panel's full-name list is built whole (`CSalPathBuf`, as Find). Traps: the
  enumeration's end cleared the selection - with the starts after it a failed start lost the
  selection (review 1: the caller clears it, `EndReached` + `UserMenu`'s result); a second
  compare name only guessed in the other panel must stay "no match" (review 1); a test passing
  size 300 for a 260-byte buffer opened a run-time check dialog on the visible desktop. Limits:
  a group command whose first item does not fit is refused although the list holds it (Inbox
  `user-menu-list-commands-refused-when-the-first-selected-item`); the Find route is a person's
  (`user-menu-from-find-results-in-folders-of-260-or-more-bytes`). From backlog item
  `user-menu-long-paths`. Probe `um280_probe` 15 / 5 -> 30 / 0 rows (15 cases; before re-measured
  with the final probe 23 / 5; negative controls: the old copy / starts, review 1's bugs, a
  selection never cleared - each fails its rows); `TestUserMenuValue280`; 226 / 229 / 234 probes
  unchanged; two refute-first reviews (no MUST; three SHOULDs fixed).
- 281-moved-aside-leftovers: a copy, a new folder (F5 / F7), Edit New File, an unpack or a plug-in's
  create to another entry's short (8.3) name moved that entry aside to `salNNN` and back; when the
  move back kept failing (another program holding it) the user's file stayed renamed with only a
  trace. Now every create route says "Error Renaming File - Path: "...\salNNN" - Error: reason"
  before its own error: an out record `CMovedAsideLeft` on `SalCreateFileEx` /
  `SalCreateDirectoryEx` / `MakeUnpackFoldersOwn` (with none - the plug-in wrappers - the create
  shows it itself, owner = a window of the calling thread); the worker through the new progress
  request 13, also after the user's own cancel, never when the program is exiting (a cancel from
  outside, `DoNotBeepOnClose`) nor in an unattended close (080). PictView and the Renamer retry
  their move back (`src/common/salmoveback.h`, 221's rule shared, saltests; the Debug seam
  `TC_PROBE_MOVE_BACK_FAIL` makes the race drivable, `contracts/probe-seam.md`). 221's worker-move
  report got the same whole-path form. Traps: the error dialog's painted name field cut a long
  path (review 1 - now `IDS_PATHERRORFORMAT` in a message box); a session end cancels workers
  before `CriticalShutdown` (review 2); a `BM_CLICK` reaches a disabled dialog's button and
  `$script:` in a `GetNewClosure()` block is another scope (probe traps). Limits: the message names
  only `salNNN`, not the entry's own name (needs a string - Inbox
  `left-aside-message-names-the-entry`); PictView and FTP / SFTP by reading (the Renamer drove the
  wrapper). From backlog item `moved-aside-restore-leftovers`. Probe `left281_probe` 8 / 6 -> 26 / 0
  (13 rows incl. a deep path, cancels, 221's routes), `ren281_probe` 4 / 0; 201 / 203 unchanged;
  two refute-first reviews (MUST 1 and two SHOULDs fixed).
- 283-mask-code-page-fold: a file mask of the form `*.xxx` with an accented extension compared the
  name's extension byte by byte through the code page (`CMaskGroup`'s extension shortcut and its
  table for ten or more such masks): `*.čtx` missed `A.ČTX` and its decomposed spelling, `|*.čtx`
  excluded nothing, and `*.ĥ` matched `x.Ĺ` on CP1250 - Convert rewrote a file the mask does not
  match (Select, filter, Find, Copy / Move and Recycle Bin masks share the group). Now an extension
  with any byte >= 0x80 is no shortcut mask: it goes through `AgreeMask` (whole letters, NFC +
  `CharLowerW`) like every other accented mask; ASCII masks keep the shortcut byte for byte
  (`src/common/salmaskopt.h` `SalMaskOptimizeKind`, saltests: the table, a 1.2 M-case differential
  against the old classification, the old fold's defects under an emulated CP1250 table, no UTF-8
  continuation byte folds to ASCII in any ANSI code page). The two other byte loops the item named
  (`AgreeMaskA`, `AgreeQSMaskAux`) are reached only by ASCII pairs - left. Limits: an ASCII `*.k`
  still does not match the Kelvin sign that `*k` matches (the matcher's own `CharLowerW` rule;
  under the file system's rule they are different names); an accented `*.xxx` costs the general
  matcher's conversions; archive associations (`PackIsArchive`) keep their 092-deferred byte fold.
  From backlog item `mask-matcher-code-page-fold`. Probe `mask283_probe` 14 / 6 -> 20 / 0 (10
  Convert cases; negative control with the rule disabled 14 / 6, saltests 11 failed); one
  refute-first review (no MUST; one SHOULD fixed; Inbox `mask-group-prepare-unbounded-mask-copy`).
- 284-share-root-parent: in the root of `\\server\share` without a Network plug-in (none ships)
  the way up did nothing - no `..` was listed (`ReadDirectory` added it to a share's root only for
  the plug-in), Backspace / Ctrl+PgUp / *Parent directory* had nothing to execute, *Go to root*
  re-opened the same root. Now the `..` is listed, and executing it, *Go to root* and *Open in
  other panel* on it hand `\\server\` to the panel's `ChangeDir` - the route of 125 (the plug-in
  test, `PickServerShare`, the wait window, the messages, the never-cut refusals). Pure rule
  `SalUncShareRootServerPath` (`saluncserver.h`). Every plug-in branch stays first and unchanged.
  Traps: at the root of an archive lying in a share's root `GetPath()` is the archive's folder -
  *Go to root* and *Open in other panel* are limited to disk panels (FR-006); the newly listed `..`
  is a drop target whose path (`GetCurrentDir`, `shellsup.cpp`) is `\\server\` - now refused (stop
  cursor) without the plug-in. Limits: holding Backspace ends at the share list; a list with no
  folder share says "A share name is missing" (125's text, no new string); middle click on that
  `..` does nothing (as at every root). From backlog item `share-root-parent-offers-share-list`.
  Probe `shareroot_probe` (seam of 125, `\\localhost\C$` -> `D$`): before 8 FAIL / 14 PASS ->
  22 / 0 (11 rows incl. Esc, error 53, no folder share, three regression controls); saltests +40;
  one refute-first review (no MUST, no SHOULD); person step `share-root-up-284-person-rows`.
- 285-share-list-sign-in: a server that lists its shares only to a signed-in user answered
  `\\server\` (Change Directory, and the way up of 284) with "(5) Access is denied" - now
  `PickServerShare` reads the list in at most two rounds: a refusal of the logon-failure class
  (`IsLogonFailureErr`, the class a full share path signs in for) gets Windows' dialog through
  `SignInToUncServerW` (drivelst.cpp: `WNetAddConnection3W(CONNECT_INTERACTIVE | CONNECT_PROMPT)`
  to `\\server\IPC$`, RESOURCETYPE_ANY, wide, not remembered; the messages of
  `RestoreNetworkConnection` for an unmapped path), then the list once more; cancel = Esc in the
  list; never a second dialog. Pure rules `SalUncShareListStep`, `SalUncSignInTarget`
  (saluncserver.h). Traps: `RestoreNetworkConnection` is ANSI (not reused); without
  `CONNECT_PROMPT` Windows may connect `IPC$` with the current identity silently while the list
  stays refused (review); Bash here-documents collapse `\\` in fix-log text (CLAUDE.md, 123) - use
  the editor. `PRIVACY.md` unchanged (claims checked true) - decision
  `should-privacy-md-name-the-sign-in-of-the-share-list-285`. Debug seam `TC_PROBE_UNC_SIGNIN` /
  `_KEEP` / `_LOG` (absent from Release). From backlog item `share-list-offers-sign-in`. Probe
  `signin_probe` (seams, `\\localhost`): before 6 rows "(5)" box, 0 sign-ins -> 20 PASS (10 rows
  incl. cancel, 1326, 1219, refused again, 53, list at once, a CJK server name); negative control
  FAILs; saltests +31; one refute-first review (no MUST; SHOULD 1 fixed, SHOULD 2 -> decision);
  person step `share-list-sign-in-285-by-hand-the-real-windows-dialog-on-a`.
- 286-folder-shortcut-browse: Browse For Folder (`GetTargetDirectory`, `shellib.cpp`: change drive >
  Network, Copy / Move / Find / user-menu / Drives browse, plug-ins) handed back a picked folder
  whose UTF-8 path needs more than 259 bytes in its CODE-PAGE form (`????...`, another folder,
  accepted silently), and a picked folder shortcut (network location) whose target needs 260+
  bytes as the shortcut folder itself - now both are refused ("The path specified is too long.",
  nothing picked, `path` written only on success); OK stays enabled for such a folder. Rule
  header-only in `salshelllink.h`: `SalIsFolderShortcutIni` (whole class id; `{}` matched
  before), `SalFolderShortcutTargetU8` (heap / `\\?\` names, target read whole, distinct
  "too long"). Traps: the Browse tree does not list a folder shortcut inside an ordinary folder
  (only network locations reach the code) and hides hidden folders like Explorer - `%TEMP%` is
  unreachable, probe fixture in `build\probe286` (`-FixtureBase`); `GetMyDocumentsOrDesktopPath`
  lost the same code-page fallback. Plug-in interface unchanged (`MAX_PATH`). From backlog item
  `folder-shortcut-browse-result-max-path`. Probe `fsc286_probe` pick-long FAIL -> PASS
  (pick-ctl PASS, fsc-* INFO); saltests +45 (real folder shortcuts; negative control 2 FAIL);
  one refute-first review (no MUST; SHOULD 1 fixed, SHOULD 2 -> Inbox); person step
  `confirm-a-network-location-with-a-long-target-is-refused-in`.
- 287-regedt-move-class-name: Registry Editor Copy / Move (F5 / F6) of a key into a key that
  already holds a key of the same name with another class name merged the contents silently
  (Move then deleted the source) - the "Class name of the key cannot be copied" question compared
  the source key with itself (`CopyOrMoveKey`, `fs5.cpp`: `SafeQueryInfoKey(sourceHKey, ...)` for
  the target, upstream since the first commit) - now the target's class is read and the question
  comes before that key's contents are copied (Cancel stops, Move keeps the key and those above it,
  All for the rest). The item's `fs3.cpp` buffer size was already fixed by 131. Limit: a question
  for a subkey leaves what was copied above it. Traps: `CStaticText` answers `WM_GETTEXT` with
  UTF-8 bytes (a wide caller gets them through the code page - reverse it to read a name; text
  recognition drops long path lines); `RegCreateKeyEx` gives the class to the parents it creates;
  PowerShell names ignore case (`$k` hid `$K`); take no fresh window list after an answer (the
  next question is already open). From backlog item `regedit-key-name-buffer-size-and-move-rows`.
  Probe `move287_probe` (Czech key names, Czech and English, 11 rows incl. Move, move into itself,
  nested Cancel / All / Yes): without the fix 19 / 11 -> 30 / 0; 129's probe 19 / 0; one
  refute-first review (no MUST; SHOULD changelog scope and the probe's name check fixed; Move onto
  itself through `HKEY_USERS\<SID>` deletes the key -> Inbox `registry-editor-move-of-a-key-onto-itself-through-hkey-users`).
- 288-ftp-per-server-encoding: 224's one process-wide set of code-page names sent new names (MKD,
  RNTO, STOR, typed paths) in UTF-8 to an FTP server whose listings speak the code page (garbled
  names) and a name seen in the code page on one server in the code page to another (UTF-8 server:
  550) - now each server (host without ASCII case, port, user; anonymous = none) has its own
  evidence and names (`CFTPServerEnc`, `ftputils.cpp`; rule header-only `salftpsrvenc.h`): a
  legacy server (code-page names only) gets new names in the code page, unknown and mixed servers
  UTF-8 (224's policy); evidence only from listing NAME fields and code-page 257 paths, no FEAT
  (decision item). Plumbing: `PrepareFTPCommand(srv, ...)` (all 55 sites, compiler-checked),
  `FTPGetDirectoryFromReply(.., srv)`, a thread-local `CFTPListingServerScope` around the parse
  loops (panel scope set before `LockServerTypeList` - critsect.txt forbids SocketCritSect inside
  ServerTypeListCS). Traps: `WideCharToMultiByte(CP_ACP, 0)` best-fits without the default flag
  (`señor` -> `senor`: an upload replaced the server's `senor.txt` silently - review 1 MUST) - now
  `SalFtpWToCodePageExact` (`WC_NO_BEST_FIT_CHARS` + round trip); a legacy server lists back the
  UTF-8 bytes of a name sent while it was unknown (made it "mixed"; and once legacy such a folder
  was unreachable in the code page - review 2) - names sent in UTF-8 are remembered per server;
  parser rules that re-assign a decoded column are no evidence; Bash here-docs collapse doubled
  backslashes in scripts too (use the editor). Limits: an unknown server gets UTF-8; one non-UTF-8 name decides; state not
  stored. From backlog item `ftp-per-server-encoding-flag`. Probe `ftp288_probe` (two ftpmini
  servers, cp1250 + UTF-8) 8 / 4 -> 20 / 0 (BF-UP, BF-MKD, ECHO, ECHO-RMD added by the reviews,
  failing on the earlier versions); negative control (224's rule) 9 / 3; 224 16 / 0, 269 14 / 0,
  277 10 / 0; saltests 25,226 / 0; two refute-first reviews (review 1: MUST best-fit + SHOULD echo fixed;
  review 2: no MUST, SHOULD fixed); person step `ftp-288-real-server-checks`.
- 289-drive-list-wide-texts: a CD / DVD label and a removable drive's name in the Change Drive
  menu and the drive bar tooltip, and the folder type name of the panel's *Type* column, were asked
  of Windows in the code page (`GetVolumeInformation` A in the CD thread, `SHGetFileInfo` A) - '?'
  for every character outside it, before the program saw the text; the drive list's own words
  (`LoadStr`: Local / Removable Drive, Compact Disc, floppies, Documents, Network, OneDrive (+
  Personal), Google Drive, Dropbox, As Other Panel, the free space) and the `..` type
  (`UpDirTypeName`) were code page in UTF-8-first sinks - now all wide / `LoadStrU8` /
  `PrintDiskSize(.., TRUE)` and UTF-8, never cut: header-only `saldrivetext.h`
  (`SAL_DRIVE_TEXT_U8_MAX` = 3 * MAX_PATH + 1, `SAL_FOLDER_TYPE_U8_MAX` = 241,
  `SalDriveNameTrimLetterSuffixW`), `FolderTypeName[241]`, `ReadCDVolNameBuffer[781]` copied
  whole (was `lstrcpyn` at MAX_PATH), menu buffers `2 * SAL_DRIVE_TEXT_U8_MAX + 100` with the '&'
  doubling bounded; no code-page retry after a failed wide call (069's precedent); the OneDrive for
  Business name is read back with `LoadStrU8(IDS_ONEDRIVE)`, the encoding it was composed with.
  Seam (Debug) of 246 extended: `TYPES`, `ALL` (whole list), `TIP` for every item. Traps: on a
  machine whose display language is in its code page nothing is visibly wrong - the probe reads
  the bytes and checks them with a strict UTF-8 decoder (the negative control: Czech "Místní
  jednotka", "Síť", "Složka souborů" in cp1250); `consts.h` changes rebuild everything (old
  C4018 / C4244 warnings show up). Left: a real CD / USB stick / display language outside the code
  page (person step `check-drive-labels-and-folder-type-names-outside-the-code`); subst targets
  (`MyQueryDosDevice` code-page fallback, `GetSubstInformation` cut) -> Inbox
  `a-subst-drive-whose-target-is-long-or-outside-the-code-page`. From backlog item
  `drive-list-code-page-texts`. Probe `run289` (English, Czech) 3 / 5 -> 8 / 0; sink-decoded texts
  before = after (210 lines); saltests 25,226 -> 25,237 / 0; one refute-first review (no MUST;
  N2 probe coverage of As Other Panel and N3 fixed; N4 -> Inbox).
- 290-zip-add-case-twins: copying or moving a file into a ZIP that holds names differing only in
  case replaced a member the user did not name - into `t.zip\d` of D/x.txt + d/y.txt (271 shows D
  and d apart) the question named `t.zip\D\x.txt` and Yes deleted it; adding a.txt beside A.txt +
  a.txt asked twice and kept only the new a.txt; in a Unix-made ZIP the first match below the
  panel's folder (A.txt) was replaced - the item's premise "Unix already matches exactly" was wrong:
  `SalZipMemberIs` compared only the panel's folder by case - now `CZipPack::MatchFiles` collects the
  members' names from the central directory it holds, asks 271's rule (`SalPathsHaveCaseTwins`,
  `salcasetwins.h`, part by part per folder as `SalDirTreeHasCaseTwins`) and, for a twin archive,
  matches folder and name exactly (`SalZipMemberIs` / `SalZipMemberIsOrIsIn` `nameIgnoreCase`,
  default TRUE); ZIPs without twins unchanged; low memory refuses before any question. Traps:
  `deflate.h` `#define Len` breaks `SalCaseTwinName::Len` (include before it, aggregate-init);
  comparing whole prefixes missed ordinal twins below a folder that is not valid WTF-8 (review);
  110's `r_3*` rows were twin archives and were re-baselined (one question, other members kept),
  duplicate-member rows `v_dupys` / `v_dupyc` keep its SF1 path driven. Limits: in a twin archive
  `B.txt` is added beside `b.txt` without a question (known change); a legacy-fold pair
  (h-circumflex / L-acute) makes the archive exact too; ~1-3 s per add into a 200,000-member ZIP.
  From backlog item `adding-a-file-into-a-zip-that-holds-names-differing-only-in`. Probe
  `zip290_probe.ps1` 6 FAIL / 12 -> 18 / 0 (negative control 6 FAIL); 110's 33 / 9 -> 44 / 0, 271's
  16 / 0, 108's 30 / 0; saltests 25,281 / 0; one refute-first review (no MUST; SHOULD 1-2
  and NOTE 6 fixed).
- 291-masks-cut-rest: the Recycle Bin masks (Configuration > System), the Find dialog's Named
  mask, the viewer's text / hex masks, the Compare Directories ignore masks and the Views list's
  in-place name read typed text into their buffers (260 bytes, the view name 30) cut at a whole
  character - Recycle Bin masks `R;*.kp` were stored as `R;*.k` (files the dropped mask named would
  be deleted permanently), also with another Recycle Bin choice; Find with `M*Q` searched `M*` and
  found `M.txt`; viewer and compare masks were stored cut (compare also with its box unchecked); 11
  CJK letters / 30 ASCII letters became a 9 / 29 letter view name - now each `Validate` refuses
  first (`DlgItemTextFitsU8`, "The path specified is too long.", no new string) and the view name
  edit refuses at its end, storing nothing. Traps: `HistoryComboBox` writes what it read back into
  the field, so Find's Add Current / Manage / Ignore (a `TransferData` without `Validate`) left a cut
  mask that passed the next Find - they refuse first now; choosing a stored option without Named
  kept the field through a cut read - its whole text is put back (`LoadControls`, taken before
  `Data` changes); `SalGetWindowTextWAlloc` is file-static in winlib. Limits: a refused view name
  is not kept (F2 again); a refused compare field may be disabled or hidden; Find's Containing, the
  external Unpack dialog's path / mask, User Menu compare names and the Change Icon file still cut
  (Inbox, `review:291`). From backlog item `masks-cut-recycle-bin-find-viewer-compare`. Probe
  `mask291_probe.ps1` 12 FAIL / 22 -> 34 / 0 (negative control: Add Current and option keep off,
  2 FAIL); 270's 24 / 0, 251's 42 / 0; saltests 25,281 / 0; one refute-first review (no MUST, no
  SHOULD; 3 NOTEs to the Inbox).
- 292-regedt-alias-move-self: the Registry Editor's Copy / Move decided "onto itself" by the root
  and the path text, so a key or value moved into the key that holds it under another root name
  (`HKCU\...` into `\HKEY_USERS\<SID>\...`, `HKCU\Software\Classes\...` into `\HKEY_CLASSES_ROOT\...`)
  was "moved" onto itself and deleted - the only copy; Copy asked to overwrite; a Move into its own
  subkey nested copies - now both checks of `CopyOrMoveFromFS` also compare identities: the full
  internal name the registry reports for the opened key (`NtQueryKey` KeyNameInformation via
  `GetProcAddress`; links followed), pure rule `src/common/salregkeyid.h` (case ignored, whole
  elements, a joined name refused when too long, never cut); no new string, the same-root messages.
  Traps: a predefined root handle cannot be queried (`RegOpenKeyExW(root, L"")` returns it) - roots
  get a fixed rule (HKLM / HKU constants, HKCU = `RegOpenCurrentUser`, HKCC = the opened
  `Hardware Profiles\Current`); HKCR is a merged view: an opened HKCR key reports one half but lists
  the subkeys and values of both and a Move deletes through it, so an HKCR path is each half that
  holds it (opened separately) - giving every HKCR path both halves refused real copies (review 1),
  the opened key alone let an elevated Move delete the machine half (review 2, MUST); a folder of
  two identities against one of them decides keys one by one and refuses values; a test comment
  ending in `\` swallowed the next line (C4010). Limits: values between HKCR and a half are refused
  even when they would reach the other half; the elevated cases and where HKCR creates a new key are
  owed to a person; Move into the key above the source's parent with a same-name subkey still loses
  data (predates, Inbox). From backlog item
  `registry-editor-move-of-a-key-onto-itself-through-hkey-users`. Probe `alias292_probe.ps1`
  18 / 9 FAIL -> 33 / 0 (English and Czech; HKCRBOTH negative control on the second version: FAIL);
  saltests 25,330 / 0 (negative control 1 failed); three refute-first reviews (one MUST, fixed).
- 293-infoline-realloc-pair: when a panel's directory line or information line (`CStatusWindow`) had
  to show a text longer than any before and memory ran out between the two `realloc` calls of
  `SetText` (`Text`, then `AlpDX`), it stored neither result, so a block that had moved left the
  window holding released memory (crash or heap corruption at the next paint, `SetText` or
  destructor) - now the growth goes through `src/common/salgrowpair.h` `SalGrowBufferPair`: each
  successful result is stored at once, the capacity rises only when both grew, a fresh block of a
  buffer that had none is released again (an uninitialized text block would have no terminator);
  the old text stays shown. Traps: the Debug core defines `_CRTDBG_MAP_ALLOC`, so the CRT overload
  calls `realloc` / `free` inside lambdas, not by address; a test that keeps using blocks after a
  failed CHECK turns a regression into a hang or crash (review SHOULD) - the cases stop early;
  restoring a header with `cp` keeps its timestamp, touch it before an incremental build. Limits: the
  low-memory case is proven by the `saltests` seam (a fake heap failing chosen calls, moving every
  block, marking released ones) and a reading proof, not on the running program; `CStaticText::SetText`
  (src/gui.cpp) and `CStatusWindow::SetSize` have similar low-memory defects (Inbox
  `a-dialog-status-text-and-the-panel-size-field-crash-when`). From backlog item
  `the-information-line-keeps-using-a-freed-text-when-memory`. No probe; saltests 25,440 / 0
  (negative control, the old rule: 13 failed); one refute-first review (no MUST, one SHOULD fixed).
- 294-regedt-move-above-parent: the Registry Editor's Copy / Move (F5 / F6) of a key into the key
  above its parent, when the key held again the chain of names from that target down to itself (in
  the simplest case a subkey of its own name: `A\K\K\K` moved as `A\K\K` into `A\`), wrote the
  innermost keys onto the moved key and Move then deleted it - their values lost without a box, also
  through `HKEY_USERS\<SID>` (upstream; review of 292) - now, after 292's identity test, the path of
  the source below a target that holds it (`SalRegKeyIdBelow`, `src/common/salregkeyid.h`) is looked
  up below the source (`SafeRegKeyHoldsPath`, heap-joined, never cut): found = the key is refused
  with the existing "Can't move/copy a key to itself." box (OK skips, Cancel stops) before anything is
  written; another open error = the existing open-error box (fails closed). A merge into the key
  above the parent without the repeated chain stays allowed (refusing every target that holds the
  source would have broken it). Traps: a Bash here-doc collapses doubled backslashes inside Python
  too (a mutation for the negative control silently did not apply - use the editor); the first run
  of 292's probe gave one "opened no dialog" flake (re-run clean). Limits: a registry link in the
  target tree pointing into the source is still followed (Inbox
  `registry-editor-move-through-a-link-in-the-target-tree`); HKCR across halves needs admin (existing
  items). From backlog item `registry-editor-move-of-a-key-into-the-key-above-its-parent`. Probe
  `above294_probe.ps1` 14 / 10 FAIL -> 24 / 0 (English and Czech); 292's probe 33 / 0; saltests
  25,458 / 0 (negative control 1 failed); one refute-first review (no MUST, no SHOULD; its scratch
  rows drove case, multi-selection and access denied).
- 295-statictext-grow-buffers: when a dialog's static text (`CStaticText` - the file name and status
  of every progress dialog, many other dialog texts, plug-ins' static texts) had to show a text longer
  than any before and a later of its up to five `realloc` calls (`Text`, `TextW`, with an ellipsis
  style `AlpDX`, `Text2`, `Text2W`) failed, `SetText` freed the earlier results - one of them the
  block `Text` still referred to - and kept `TextW` replaced: crash, double free or heap corruption at
  the next paint, `SetText` or destructor; `CStatusWindow::SetSize` wrote `Size[0]` before checking
  `malloc` - now the growth goes through a variadic form of 293's rule, `SalGrowBuffers` /
  `SalGrowBuffersWith` in `src/common/salgrowpair.h` (each buffer its element type and an `Extra`
  over the shared capacity, +3 for "..."; every growth attempted in order, each success stored at
  once, the capacity raised only when all grew, fresh blocks of a failed growth released);
  `SalGrowBufferPair` is its two-buffer case (same calls, order, sizes); `SetSize` writes only after
  the check (no size shown, retried at the next update). Traps: a Bash here-doc collapsed the
  backslashes of a fix-log replacement again (use the editor); a test that writes past blocks after
  a size regression turns it into a Debug CRT heap dialog that hangs `saltests` (review SHOULD) -
  `_msize` is checked first. Limits: proven by the `saltests` seam (feature 293's fake heap, every
  subset of five and of two calls failing) and a reading proof that `gui.cpp` passes the same buffer
  list - the seam does not run `CStaticText` itself; not on the running program. From backlog item
  `a-dialog-status-text-and-the-panel-size-field-crash-when`. No probe; saltests 26,304 / 0 (negative
  controls 77 / 95 / 18 / 70 failed, the review's old-pair-rule control 122); one refute-first review
  (no MUST, two SHOULD fixed).
- 296-regedt-link-target-tree: the Registry Editor's Copy / Move (F5 / F6, drag and drop, Quick
  Rename) of a key into a target whose tree holds a registry link (`REG_OPTION_CREATE_LINK`, makeable
  without elevation under HKCU) pointing into the source wrote through the link into the source - a
  Move then deleted what was written there (upstream; review of 294) - measured: the subkey's value
  lost without a box (also through `\HKEY_USERS\<SID>`, a link to a link, a link two levels above the
  source with the path back, a link at the second level, the HKCR view); Copy wrote into the source; a
  dangling link made the copy create keys inside the source (a top-level one an endless self-copy) -
  now the recursion (`CopyOrMoveKey`, `fs5.cpp`; wrapper + `CopyOrMoveKeyRec` carrying the operation's
  source) checks each target key before creating it: opened as a link (`REG_OPTION_OPEN_LINK`, value
  `SymbolicLinkValue` of type `REG_LINK`); a link whose target is in the source, or holds it with 294's
  chain back (`SafeRegKeyIdsReachSource`, 294's loop now shared), is refused with the existing "Can't
  move/copy a key to itself." naming the full source key (OK skips, Cancel stops); a dangling link and
  every other error get the open-error box (`ERROR_CANT_RESOLVE_FILENAME`; fails closed); other links
  are followed as before. Traps: `RegCreateKeyEx` through a dangling link creates its target; only
  the last element is opened as a link; `RegDeleteKey` / a recursive delete on a link's name deletes
  the key it points at (probe cleanup uses `REG_OPTION_OPEN_LINK` + `NtDeleteKey`; the snapshot never
  follows links); `HKCU\Software\Classes` is itself a link (to `<SID>_Classes`) and HKCR passes
  `REG_OPTION_OPEN_LINK` through; a parameter named `top` clashed with the recursion's stack index.
  Limits: decided per level, so what was copied above a refused key stays (a Move keeps its source);
  the box has no Skip All and does not name the link; a dangling link elsewhere, formerly created
  through, is refused too; the "other error" path is not driven; Delete / Move of a key holding a
  link deletes the linked key (Inbox `registry-editor-delete-or-move-deletes-a-linked-key`). From
  backlog item `registry-editor-move-through-a-link-in-the-target-tree`. Probe `link296_probe.ps1`
  14 / 15 FAIL -> 29 / 0, after the review 47 / 0 (English and Czech; negative controls: the chain
  branch off 2 FAIL, the check off 10 FAIL); 292's probe 33 / 0, 294's 24 / 0; saltests 26,304 / 0;
  one refute-first review (no MUST; SHOULD HKCR measured + row, its five scratch rows moved into the
  probe).
- 297-regedt-delete-link: the Registry Editor's Delete (F8) of a key holding a registry link
  (`REG_OPTION_CREATE_LINK`, makeable unelevated under HKCU), or of the link itself, deleted the key
  the link points at - a key never selected - and left the link ("Unable to delete a registry key.
  (5)" for its parent); Move (F6, drag and drop) and Quick Rename first copied the linked key as a
  plain key, then deleted it (upstream; found by 296) - now `DeleteKey` (`fs3.cpp`) removes a link as
  the link itself (`REG_OPTION_OPEN_LINK` + `DELETE`, re-checked on that handle, `NtDeleteKey` by
  `GetProcAddress`), a dangling one too, nothing enumerated through it; a Move's recursion
  (`CopyOrMoveKeyRec`, `fs5.cpp`) refuses a link source key before anything of it is read or written
  with the existing `IDS_REMOVESOURCE` box + `ERROR_NOT_SUPPORTED` (Retry / Skip / Skip All / Cancel;
  Skip keeps it and its parents); Copy unchanged. A link is told by identity, not by value: opened
  as a link (`KEY_ENUMERATE_SUB_KEYS`) vs. by name, another key or none = a link (292's
  `AddOpenedRegKeyId` / `SalRegKeyIdsAnySame`; `RegKeyIsLink`, also 296's target check). Traps: the
  first version read `SymbolicLinkValue` - a PLAIN key can hold that value with type `REG_LINK`
  (then undeletable / refused), a link without its value passed as plain, and `KEY_QUERY_VALUE` on
  every walked key broke Delete of a key whose child denies reading values (review SHOULD 1 / 2); the
  kernel's link flag (`KeyFlagsInformation` & 2) needs `KEY_QUERY_VALUE` too; `RegDeleteKeyW` of a
  key still holding a link subkey fails with (5); the error box's name field is read back through
  the code page in a probe (287's trap); a Bash here-doc collapsed `'\Top\'` again (use the editor).
  Limits: decided per level, so siblings moved before a refused link stay moved; the box does not
  say "link"; a selected dangling link itself is still refused by Delete's pre-check (delete its
  parent); Copy / Find through a link to an ancestor loop until the name limit (Inbox
  `registry-editor-copy-or-find-through-a-link-to-an-ancestor`). From backlog item
  `registry-editor-delete-or-move-deletes-a-linked-key`. Probe `link297_probe.ps1` 16 / 14 FAIL ->
  30 / 0, after the review 40 / 0 (English and Czech; negative controls: both link tests off 14 FAIL,
  the identity test always "no link" 15 FAIL; the review's rows on the first version: 4 FAIL); 296's probe 47 / 0, 294's 24 / 0, 292's 33 / 0;
  saltests 26,304 / 0; one refute-first review (no MUST; SHOULD 1 / 2 fixed with rows FAKEDEL,
  FAKEMOVE, ACLDEL, NOVALDEL, DELHKCRPLAIN).
- 298-mask-group-long-mask: a mask group holding one mask longer than 259 bytes overran the stack
  while it was prepared (`CMaskGroup::PrepareMasks` cut each mask into `char maskBuf[MAX_PATH]` and
  normalized it into `char buf[MAX_PATH]` without a bound) - reachable at every start through a plug-in's
  `ThumbnailMasks` registry value (read with 1001 bytes, prepared in `CPlugins::Load`: RTC "Stack memory
  corruption" at 300 bytes, a wild allocation at 1000), also a tab filter, criteria `NAMEMASKS`, plug-in
  groups and the viewer masks passed in directly (no bound at all) - now the two buffers are one heap block
  of 2 x (`strlen(group text)` + 1) bytes (freed by a local guard on every return; out of memory = FALSE,
  `errorPos` 0) and every mask is prepared whole. The cut / trim / `PrepareMask` steps moved byte for byte
  into the header `src/common/salmaskgroup.h` (`SalMaskGroupCutMask`, `SalMaskGroupTrimMask`,
  `SalPrepareMaskU8`; bytes compared unsigned = the core's `/J`); neither writes more than its input + 1, so
  the group text's length is enough; `::PrepareMask` (plug-in export) unchanged in contract. Traps: a probe's
  local `$started` hid the library's `$Started` (PowerShell names are case-insensitive); the random saltests
  rows do not see a length cut (their masks are short) - the fixed long rows do. Limits: a group stored in
  `CMaskGroup` is still cut at 1000 bytes by `SetMasksString` (plug-in contract); the Filter dialog's backup
  cut at `MAX_PATH` (Inbox `filter-dialog-cuts-a-long-panel-filter-to-259-bytes-after-a`). From backlog item
  `mask-group-prepare-unbounded-mask-copy`. Probe `mask298_probe.ps1` 4 / 4 FAIL -> 8 / 0; saltests 26,443 / 0
  (negative control: a cut at 259 bytes, 72 FAIL); one refute-first review (no MUST, no SHOULD; its own
  negative controls: an undersized heap block failed every probe row, a one-byte overrun 37 saltests FAIL).
- 299-unpack-dialog-text-fits: the Unpack dialog (Alt+F9, every unpacker - the ZIP plug-in too, not
  only external ones) read its target path and "Unpack files" mask into the caller's 260-byte
  buffers cut at a whole character (`EditLine`) - a 262-byte path (CJK, also ASCII: the path combo
  box has no limit) unpacked into the cut folder, a 260-byte mask `R;*.kp` unpacked a.k; with
  "Delete archive after unpacking" the archive was deleted although a.kp, the file the typed mask
  named, was never unpacked (measured) - now `CUnpackDialog::Validate` measures the path, then the
  mask whole (`DlgItemTextFitsU8`, MAX_PATH) and refuses ("The path specified is too long.", no new
  string); the dialog stays, nothing created or deleted. Limits: the dialog's default target (the
  other panel's path) and a plug-in's unpack mask are still cut by `lstrcpyn` before the dialog
  opens, and offered cut (Inbox `unpack-dialog-offers-a-long-target-panel-path-cut-and`, review). From
  backlog item `unpack-with-an-external-unpacker-cuts-a-long-target-path-and`. Probe
  `unpack299_probe.ps1` 4 FAIL / 12 -> 12 / 0 (negative control: the before build); 204's `f9-zip`
  2 / 0; saltests 26,443 / 0; one refute-first review (no MUST; its SHOULD - the cut default - to
  the Inbox).
- 300-volume-label-wide: Drive Information wrote a typed volume label through `SetVolumeLabel`,
  the code-page `A` call in the core (no `UNICODE`), with the UTF-8 label and volume path - `Zálohy`
  arrived as `ZĂˇlohy` on code page 1250 - and the encoding checker's `ANSI_NAME_API` list lacked the
  call. Now `CDriveInfo::Validate` converts both with `SalU8ToWAlloc` and calls `SetVolumeLabelW`; a
  failed conversion writes nothing and reports through the existing "Unable to change drive label."
  (`ERROR_NO_UNICODE_TRANSLATION` / `ERROR_NOT_ENOUGH_MEMORY`); `SetVolumeLabel` is in the list (the
  rule `ansi-api-on-utf8-path` stays report-only: it shows a returning call, `--strict` does not
  fail on it). Trap: the incremental Debug link kept `SetVolumeLabelA` in the import table after the
  last reference was gone - read the import check from a clean link (`build.cmd rebuild`). Limit:
  the label field is a code-page edit (069 note) - letters outside the code page become `?` (Inbox
  `drive-information-turns-a-volume-label-outside-the-code-page`); the real write is a person step
  (no elevation, no removable drive in the run). From backlog item
  `volume-label-written-through-ansi-api`. Import table `SetVolumeLabelA` -> only `SetVolumeLabelW`;
  checker report 40 -> 39 with negative control `checker_negative_control.py` PASS; probe
  `vol300_probe.ps1` 6 / 0 before and after (the error path, not the defect); saltests 26,443 / 0;
  one refute-first review (no MUST; S1 wording fixed, N4 to the Inbox).
- 301-subst-target-whole: a subst drive whose target folder's UTF-8 form passes 259 bytes (e.g. 80+
  CJK letters - `subst.exe` takes it) was resolved through the code-page `QueryDosDevice`
  fallback of `MyQueryDosDevice` - `?` for every letter outside the code page, spliced by
  `ResolveSubsts` into paths: F8 on a junction of such a drive asked to delete a "directory" (the
  link not recognised), Drive Information's type line was empty, Copy UNC Path / the Change Drive
  menu / the bug report used the `?` text; `GetSubstInformation` also cut with `lstrcpyn`. Now the
  device text is read whole (MAX_PATH stack buffer, then a heap buffer growing on
  `ERROR_INSUFFICIENT_BUFFER` - `DefineDosDeviceW` takes 359+ units) without any code-page call,
  and parsed by header-only `salsubst.h` (`SalSubstTargetToPathU8`: `\??\X:` / `\??\UNC\` forms,
  the size measured first, refused - never cut - when the caller's buffer is too small;
  `SAL_SUBST_TEXT_U8_MAX` = 3 * MAX_PATH + 1 holds every `subst.exe` target). `GetSubstInformation`
  gained `BOOL* tooLong`; `ResolveSubsts` (plug-in ABI unchanged) returns FALSE and leaves the
  path as it is for a refused target - Windows resolves `Z:\...` itself; Drive Information and the
  remote-drive menu text hold every `subst.exe` target, Copy UNC Path reports 101's "too long".
  **Trap (review 1, MUST)**: the refusal made the volume checks fail open - the `?` path had the
  right drive root, the unresolved `Z:\x` has no volume (`GetVolumeNameForVolumeMountPoint` fails
  up to the subst root), so a move inside the drive became copy + delete and Undelete's
  same-partition warning would be skipped; fixed with `GetSubstPathVolume` (the whole wide target +
  the rest, `GetVolumePathNameW` + `GetVolumeNameForVolumeMountPointW`, `\\?\` when long) as the
  fallback of `PathsAreOnTheSameVolume`, `HasTheSameRootPathAndVolume`,
  `GetResolvedPathMountPointAndGUID` - **only for a path `ResolveSubsts` cannot resolve and never
  after a walk that ended on a share** (review 2: `GetVolumePathNameW` does not follow a symbolic
  link to UNC - a short subst holding such a link showed the local volume). This also fixed the
  volume of targets over MAX_PATH units (0.1.10: LONG VOL / MOVE FAIL). Traps: `small` is a macro
  (`rpcndr.h`); Git Bash `sed -i` drops CRLF; Bash heredocs collapse `\\` (the probe got BEL / FF
  bytes). Left: Copy UNC Path needs the clipboard (person step
  `check-copy-full-path-as-unc-on-a-subst-drive-with-a-long-non`); Undelete's warning fails open for
  any other unreadable volume (Inbox `undelete-skips-its-same-partition-warning-when-the-target`).
  From backlog item `a-subst-drive-whose-target-is-long-or-outside-the-code-page`. Probe
  `subst_probe.ps1` 7 / 2 (first 9 rows) -> 18 / 0; installed 0.1.10 14 / 4, negative control
  (`GetSubstPathVolume` off) 14 / 4; `review2_unc_probe.ps1` 4 / 0; import `QueryDosDeviceA` gone;
  saltests 26,559 / 0 (rule negative control 4 failed); two refute-first reviews (1: M1 fixed, S1
  rows added, S2 documented; 2: no MUST, S1 fixed).
- 303-ftp-upload-case-only: an FTP upload of `B.txt` into a folder holding `b.txt` on a server
  with Unix-style paths went without the overwrite question - on a Windows-backed server
  (FileZilla Server and others store on a case-insensitive file system) its `b.txt` was replaced
  (measured with 215's `ftpmini.py` on NTFS; also `čaj.txt` over `Čaj.txt`; the decision came from
  the panel-seeded listing, `STOR` before any `LIST`) - now a listed file or link that is the same
  name case ignored (092's rule, header-only `salftpupname.h`, `SalFtpFindCaseOnlyName`) counts as
  existing when the exact lookup misses, on every path type: the question or the configured answer;
  the found copy's size is unknown (never a resume offset of another file); the file auto-rename
  skips such names. `GetListing(.., caseOnlyCounts)`: TRUE at the three file-upload callers, FALSE
  at the two folder ones (path identity, folder create / join unchanged). Trap (review, SHOULD): a
  case-only *folder* twin made "cannot create file" block the upload on a case-sensitive server
  (`BUILD` beside `build/`) - folders do not count; the probe makes a server folder case-sensitive
  with `fsutil file setCaseSensitiveInfo`. PowerShell 5.1: `$PSScriptRoot` is empty in a parameter
  default. Limits: on a case-sensitive server a case-only file twin asks once too many and a
  configured skip / auto-rename / resume applies to it; auto-rename and resume by reading only
  (person step `ftp-303-on-real-servers-an-upload-of-b-txt-beside-b-txt-asks`). From backlog item
  `ftp-an-upload-to-a-case-insensitive-server-with-unix-paths`. Probe `ftp303_probe.ps1` 5 / 3 ->
  12 / 0 (reviewer's negative control: the start check off -> 5 / 3); 288 20 / 0, 224 16 / 0;
  saltests 26,577 / 0 (negative controls: no match 7 failed, ASCII fold 2 failed); one
  refute-first review (no MUST; SHOULD 1 fixed, NOTEs recorded).
- 304-plugin-picker-shortcut-cut: the plug-ins' folder picker (`SplBrowseForFolderU8`, PictView /
  UnCAB / Undelete) followed a picked network location (folder shortcut) whose target has 260+
  units to a CUT path - measured: on a volume without 8.3 names `IShellLinkW::GetPath` answers
  NOERROR with exactly 259 units (`\\?\D:\...` cut mid-name) whatever the buffer (a 32,768-unit
  buffer alone does not help); with 8.3 names it answers the short form (whole) - now an answer
  of 259+ units is followed only when the link's item list (`GetIDList` +
  `SHGetNameFromIDList(SIGDN_FILESYSPATH)`) proves it whole (equal, or the answer begins the
  longer name - then that name, plain form), otherwise refused with the existing "too long"
  message (`splfiledlg.h` `WholeFolderShortcutTargetW` pure, `LinkTargetWholeW` the link part,
  `ResolveNetHoodFolderW(path, &refused)`). Traps: `IShellLinkW::SetPath` refuses 260+ units and
  `SHParseDisplayName` of a long path gives the 8.3 form - a test link needs an item list built
  folder by folder; the cut shows only on a volume without 8.3 names (the build folder here, not
  `%TEMP%`); the shell rebuilds an item list for a link saved without one, so the refusal is
  driven by a fake `IShellLinkW`. Left: the core's `SalShellLinkGetPathU8` takes the same cut
  answer (Inbox `a-shortcut-whose-target-path-has-260-or-more-characters-is`); the real dialog
  (person step `check-the-plug-in-folder-picker-with-a-long-target-network`). From backlog item
  `plug-in-folder-picker-may-cut-a-folder-shortcut-target-of`. Measurement `probe/measure3.cpp`
  on D: 4 of 4 cut -> 0 of 4; saltests 26,701 / 0 (negative controls: answer taken as it is 18
  failed, refusal flag off 3 failed); one refute-first review (no MUST; SHOULD 1-2 fixed, NOTEs
  recorded).
- 305-core-shortcut-target-cut: a shortcut (`.lnk`) whose target has 260 or more characters on a
  volume without 8.3 names was followed to a cut path - Enter and Go to Shortcut Target showed an
  error or, with the cut on a backslash, silently opened the target's parent folder; a drop onto
  the shortcut and Browse on such a network location took the cut path too - now the core's one
  reader (`salshelllink.h` `SalShellLinkGetPathU8`) returns the whole target, proven by the link's
  item list (`SalShellLinkWholeTargetW`, the core twin of 304's rule; plain form), or refuses with
  `ERROR_FILENAME_EXCED_RANGE`, which `SalFolderShortcutTargetU8` (loaded-link part
  `SalFolderShortcutLinkTargetU8`) passes on as feature 286's "too long". Traps: after
  `IShellLink::Resolve` (both panel callers resolve) the cut is 259 PLAIN units (`E:\...`), before
  it `\\?\` + 255 - a "cut on a backslash" fixture needs a 259-character parent; `SLGP_RAWPATH` is
  refused from 259 units without the item list (environment strings), also a whole 259; a whole
  UNC answer of exactly 259 units (mapped drive) is refused - fail closed; the probe fixture lives
  in the build folder (no 8.3 names), not `%TEMP%`. Left: the Network plug-in's own `target.lnk`
  read (Inbox `network-plug-in-follows-a-network-shortcut-to-a-cut-target`); drop and Browse in the
  real UI (person step `check-a-drop-onto-a-long-target-shortcut-and-browse-on-a`). From backlog
  item `a-shortcut-whose-target-path-has-260-or-more-characters-is`. Probe `lnk305_probe.ps1`
  PASS 6 / FAIL 4 -> PASS 10 / FAIL 0; `measure_core.cpp` on D: 4 of 4 cut -> 0 of 4; saltests
  27,046 / 0 (negative controls: rule returning the answer 84 failed, raw-path refusal off 13,
  pass-through off 3); one refute-first review (no MUST; SHOULD 1 fixed, SHOULD 2 accepted, NOTEs
  recorded).
- 306-tar-pax-headers: TAR archives written by Python's `tarfile`, GNU tar `--format=posix` or
  Windows `tar.exe` listed and extracted the ustar fallback of long or non-ASCII names - a 302-byte
  path ended in a folder cut at 100 bytes, CJK names (100 `?`) failed with "(123) invalid name",
  twins collided, a PAX `size` (8 GiB+) was ignored and the data read as a header, PAX / global
  times ignored - because `ReadTarHeader` skipped `x` / `g` headers - now their records are parsed
  (`src/common/salpaxheader.h`, header-only, saltests): `path`, `size`, `mtime` (100 ns), the
  member's own values over the global ones (reset at the first header of every pass), an empty
  value cancels; a malformed or 1 MiB+ header refuses the archive (`IDS_TARERR_HEADER`), a bad mtime
  is ignored. A PAX name the listing cannot hold is refused alone (`SalPaxNameFitsListingU8`: a
  component over 255 UTF-16 units, a folder part or folder name over `MAX_PATH - 5` bytes counting
  the .deb's `control\` / `data\` prefix) with the system's "(206)" text and the path, once per
  listing / whole-archive unpack. Traps: measured first - a GNU long name with a 300-letter component
  crashes the core on opening ("Stack memory corruption" under `CommonRefresh`; the same with the
  PAX refusal disabled), so the refusal is required; `AddFile` / `AddDir` failing ends the WHOLE
  listing (review 1 MUST - deep PAX paths made archives unopenable that 0.1.10 opened); the .deb
  prefix (review 2); `ShowMessageBox` is a UTF-8 sink (`LoadStrU8`); trap 123 twice in Bash
  here-documents; a probe variable `$rows` replaced the library's `$Rows`. Limits: only the first
  refused member is named; an archive cut right after an extended header no longer opens; links and
  GNU sparse files unchanged; Inbox `opening-a-tar-whose-member-name-has-a-300-letter-component`
  (the GNU crash and the GNU deep-path listing failure). From backlog item
  `tar-plug-in-ignores-pax-extended-headers`. Probe `pax306_probe.ps1` 13 / 9 -> 28 / 0 (negative
  controls: PAX branch off 12 / 8, refusal off - crash, listing checks off 5 / 3); 252, 273, 275
  probes unchanged; saltests 27,152 / 0; two refute-first reviews (review 1 one MUST + one SHOULD,
  fixed; review 2 one SHOULD and two NOTEs fixed).
- 308-pax-deep-unpack: unpacking a whole PAX tar (Alt+F9) silently left out every member whose folder
  path was longer than 255 bytes (a deep source tree, `node_modules`) and still succeeded, so "Delete
  archive after unpacking" deleted the archive with them; a member with a name over 255 characters let
  it be deleted too - now the listing's bound applies only while the panel listing is built
  (`SalPaxNameUsableU8`, `salpaxheader.h`; `CArchive::Listing`), every extraction (Unpack, Copy of a
  folder, one file) takes every member a file system takes, and a member it was asked for that no file
  system takes is named ("(206)") and fails the operation after the rest is extracted - the core then
  keeps the archive. Traps: 306's probe row PAX-DEB had encoded the omission (Copy of `data` now brings
  the deep member - expectation updated); only the first refused member is named; a symlink with a
  too-long name fails the unpack too (safe side); paths over ~32,767 characters reach the core's
  Retry / Skip box (Skip = success, the user's choice). GNU long names: the same rule is owed by
  branch 307 (logged on its item); hard / symbolic links are still dropped silently - Inbox
  `tar-unpack-drops-hard-links-and-deletes-archive`. From backlog item
  `whole-archive-unpack-of-a-pax-tar-skips-deep-members-and-may`. Probe `unp308_probe.ps1` 5 / 5 ->
  12 / 0 (negative controls: listing bound in extraction + result ignored 7 / 5, report removed 4 / 2);
  306 probe 28 / 0, 252 / 273 / 275 unchanged; saltests 27,170 / 0; one refute-first review (two
  SHOULDs fixed, five NOTEs).

- 309-tar-link-members: unpacking a tar (Alt+F9, or Copy of a folder from the opened archive) left out
  every hard-link member (GNU tar / Python store a file's second name as a link to the first) and every
  symbolic link without a word and still succeeded, so "Delete archive after unpacking" deleted the
  archive with them - now a hard link whose target this operation wrote is extracted as a copy of it
  (`WriteOutLinkCopy`: through `SafeFileCreate`, the source opened read / share-read only, an existing
  destination that is the source by identity - `salsamefile.h` - is not written), and every other link
  asked for (symbolic, target not written / outside the selection / skipped / with a `..` component) is
  named once per operation ("(2)" / "(50)" system text + `name -> link name`) and fails the operation
  after the rest is extracted - the core keeps the archive. Link names: PAX `linkpath`
  (`salpaxheader.h`) > GNU 'K' long link name (was read and discarded) > ustar `linkname`, decoded and
  normalized like member names (the loop moved unchanged into `saltarlink.h`, `SalTarNormalizeNameU8`;
  `SalTarLinkDecide`). Traps: the legacy normalization resolves `..` wrongly (`sub/../a.txt` becomes
  `s` + `a.txt`) - review 1 showed a link silently copying the wrong file, so link names with `..` are
  never matched (member names keep the rule - Inbox `tar-member-name-with-dotdot-extracted-into-wrong-folder`);
  a Bash here-document collapsed the test escapes (123). Limits: symbolic links are never created, so a
  whole Unpack of a Linux tarball / `.deb` with symlinks now ends as failed (files extracted the same);
  link members are still not listed - copying the files shown in a folder leaves hard links out (Inbox
  `tar-copy-of-listed-files-leaves-hard-links-out`); cpio links unchanged (Inbox
  `cpio-unpack-drops-links-and-may-delete-archive`); no progress / Cancel during one copy. From backlog
  item `tar-unpack-drops-hard-links-and-deletes-archive`. Probe `link309_probe.ps1` 8 / 6 -> 16 / 0
  (negative controls: refusal ignored + copy disabled 7 / 7, identity check removed - the share-read
  guard still kept a.txt); 308 probe 12 / 0, 306 probe 28 / 0; saltests 27,211 / 0; one refute-first
  review (one SHOULD fixed, two to Inbox / CHANGELOG, six NOTEs).
- 310-cpio-link-members: unpacking a cpio or an rpm (Alt+F9, Copy from the opened archive, F3) wrote the
  names of a hard-linked file that the newc / crc format stores with size 0 (GNU cpio, rpm, libarchive put
  the data with the last name) as empty files, and skipped symbolic links without a word - both ended as
  successful, so "Delete archive after unpacking" deleted the archive - now `ReadNewASCIIHeader` reads
  `c_ino`, `c_nlink` and the device (silently: a non-hex field leaves the member ungrouped, never refuses
  the archive), an extraction groups the names of one file by (device, inode) and acts by
  `SalCpioLinkDecide` (`src/common/salcpiolink.h`, header-only, saltests): a name stored with size 0
  waits for the data, is copied from the written file (309's `WriteOutLinkCopy`, identity check), gets
  the data when the data member itself is not asked for, or - the data passed unwritten (not asked, Skip)
  - is reported ("(2)", `name -> data name`) and fails the operation; a file no name carried data for is
  written empty at the trailer. A cpio symlink (any cpio format) gets `SYMTYPE` and its target read from
  its data (1..4096 bytes, counted for the padding) so 309's code reports it ("(50)"). `UnpackOneFile`
  reads on to the data member. Traps: `UnpackOneFile`'s target name lives in the header the next
  `ReadArchiveHeader` frees (copied first); `TxtToLong` would have refused archives with odd fields the
  reader never needed; a Bash here-document would have collapsed the rpm fixture's escapes (123 - the
  merge script was written with the editor). Limits: the data stored with an EARLIER name and only a
  later name asked (copy of that name, F3) is reported, not shown; the listing still shows size 0 for
  such names and no symlinks; symlinks never created (a whole Unpack of an rpm with symlinks ends as
  failed); odc / binary unchanged (they repeat the data). From backlog item
  `cpio-unpack-drops-links-and-may-delete-archive`. Probe `cpio310_probe.ps1` 13 / 7 -> 52 / 0 (26 rows
  with review 1's rpm, padding, case-twin, Skip / Yes and data-first rows; negative control grouping +
  symlink type off 17 / 9; review's control empty-name pass + padding off failed its rows); 309 probe
  16 / 0, 308 12 / 0, 306 28 / 0; saltests 27,237 / 0; one refute-first review (no MUST, two SHOULDs
  fixed - spec wording and probe rows -, five NOTEs).
- 311-find-containing-cut: the Find dialog's Containing text (200 UTF-16 units, read into 201 bytes) was
  cut at a whole character when its UTF-8 form was longer - 67 CJK letters searched as 66 and found files
  without the typed text (`cut.txt` holding only the 66 letters), in plain, regular-expression and hex
  mode; Find wrote the cut text back into the field and its history, Options > Add Current / Manage /
  Ignore did the same, a stored option without Containing left the field cut; the viewer's own Find
  (`FIND_TEXT_LEN`) searched a cut text too, and viewing a found file copied a cut Containing into the
  viewer's Find (`UpdateInternalViewerData`, core `CTransferInfo::EditLine` cuts) - now
  `CFindDialog::Validate` and the three Options commands refuse after 291's Named check
  (`DlgItemTextFitsU8`, "The path specified is too long.", no new string), `LoadControls` keeps the
  field's whole text as 291 keeps Named (also counted for expanding the dialog), the copy into the viewer
  is skipped when the text does not fit (the viewer keeps its text), and `CFindSetDialog` got a
  `Validate` with the same refusal. Traps: F3 on `.txt` opens the Code Viewer plug-in - the viewer rows
  use Alt+F3 and assert the window class; a Bash here-document collapsed the probe's backslashes (123 -
  rewritten with the editor). Limits: the viewer's Find pre-fills a selection through an ANSI
  `WM_SETTEXT`, so a long non-ASCII selection is now refused (it was searched as mojibake before) and
  hex mode's `DoHexValidation` turns quoted letters outside the code page into `?` (Inbox,
  `review:311`); the message says "path" for search text (291's precedent). From backlog item
  `find-cuts-a-long-containing-text-and-writes-the-cut-text`. Probe `grep311_probe.ps1` 9 FAIL / 13 ->
  26 / 0 (13 rows; negative control Validate checks off 5 FAIL; review's control every guard off failed
  its rows); 291's probe 34 / 0, 251's 42 / 0; saltests 27,237 / 0; one refute-first review (no MUST,
  two SHOULDs to the Inbox, a `view-copy-keep` row added).
- 313-quick-search-diacritics: quick search in the new mode (244) ignored case but not accents -
  `zlut` did not find the folder `žluťoučký`, `cesky` stuck at `c` and never reached `Český.txt`,
  `žlut` did not find `zlutý` - now the keys of `salquickfilter.h` drop the nonspacing marks of the
  Latin/Greek/Cyrillic diacritic blocks (U+0300-036F, 1AB0-1AFF, 1DC0-1DFF, 20D0-20FF, FE20-FE2F;
  enclosing marks such as the keycap and the negation stroke U+0338 stay) after NFD + lower case, in names and typed text alike,
  and fold `ł ø đ ß ẞ æ œ ı` (and capitals) to `l o d ss ss ae oe i`. A mark-only character has an
  empty key (cache marker `SALQF_KEY_EMPTY`, `CharKey` -1 = no room), a mask segment of marks only is
  not stored; `Starts` = 2 marks a later unit of a folded letter, where a match may end
  (`KeyEndOffset` reports the whole letter); Left/Backspace of the new mode remove a letter with its
  ignored marks, and a text of ignored marks only ends the search (`SalQFCutLastLetter`,
  `SalQFOnlyIgnoredMarks`); Right after a text ending inside a folded letter goes on with the
  matched part of the name. Traps: the refusal of a keystroke that leaves no match means
  every partial text must match - "a match covers a folded letter whole" made `strasse` stick at
  `stra` (review 1; the first probe row could not tell the builds apart, a distractor `Strand.txt`
  can); dropping marks moves the match end behind them, so Left removing one code point removed only
  the invisible mark and stuck (review 1); with the end moved behind a folded letter, Right appended
  the next character to `stras` -> `strase` and was refused (review 2); U+0338 is a Mn of the block
  but negates symbols (`≠` -> `=`), so it stays; a plain `build.cmd` does not relink saltests after a
  header-only change - touch `saltests.cpp` for a negative control; PowerShell variable names ignore
  case (`$exp` vs `[hashtable]$Exp`). Limits: marks of other scripts (Japanese voiced mark, Hebrew
  points, Indic signs) still count; `ð þ ħ` not folded; Cyrillic `й`/`и` and similar fold (the
  maintainer's symmetric decision); the option-off 0.1.10 rule is unchanged (accents count); M3
  compares the 229 folded pairs with 0.1.10 only as a superset. From backlog item
  `quick-search-ignores-diacritics`. Probe `qs313_probe.ps1` before: D01/D03 show the defect -> after
  32 rows / 0 FAIL (D12-D15 added by review 1, D16 by review 2; D12 measured on the baseline
  {Strand, Straße} -> {Straße}; negative control Right fallback off D16 FAIL); option off identical;
  244 probe 45 / 0 in both modes, identical to its records;
  Release A/B against the baseline build: no measurable change; saltests 27,401 / 0 (55 folding
  cases; negative controls 24 and 7 failed checks); two refute-first reviews (round 1: a MUST and
  two SHOULDs fixed; round 2: no MUST, a SHOULD fixed, the dot tolerance after a typed mark
  recorded). Person step `quick-search-ignoring-accents-check-with-a-real-keyboard`.
- 315-unpack-default-whole: the Unpack dialog (Alt+F9) filled its target with the other panel's
  path cut to 259 bytes (`lstrcpyn`, possibly inside a UTF-8 letter - a CJK cut showed as garbage);
  the cut fitted, so 299's `Validate` accepted it and one Enter (with "Use the other panel for
  unpacking") unpacked into a new folder named after the cut component; with "Use the archive name
  as a subfolder" a path + name that did not fit was offered bare (files straight into the other
  panel's folder); an empty target became the archive panel's path cut the same way (measured: a
  new cut folder). Now `salunpackdefault.h`: a default is offered whole or left out (the entry stays
  empty, as for a non-disk panel), a subfolder that does not fit leaves the path out and offers the
  archive's name alone (a subfolder next to the archive), a plug-in's unpack mask whole or `*.*`, and
  the empty target is refused ("The path specified is too long.", the dialog again) when the archive
  folder - or, with the subfolder setting, the archive's name alone - does not fit. Limits: with "Use
  the other panel" on and a long other panel the one entry is the empty one - Enter unpacks next to
  the archive (the item's choice; overwrite questions still asked); the plug-in mask is not driven
  (no plug-in of the tree passes one); a leading space of the archive name is lost in the subfolder
  (Inbox `unpack-into-a-subfolder-named-after-an-archive-whose-name`, review). Trap: PowerShell's
  `@($a + 'x', $b + 'y')` - the comma binds before `+`. From backlog item
  `unpack-dialog-offers-a-long-target-panel-path-cut-and`. Probe `unpack315_probe.ps1` 6 FAIL / 9 ->
  11 / 0 (negative control: the build of main); 299's probe 12 / 0; saltests 27,440 / 0 (negative
  controls 8 and 1 failed); one refute-first review (no MUST; SHOULD 1 - a subfolder name too long
  alone unpacked without it - fixed, SHOULD 2 accepted as the item's choice, a NOTE to the Inbox).
- 316-unpack-subdir-space: with "Use the archive name as a subfolder" the Unpack dialog (Alt+F9)
  offered ` ssss` for an archive ` ssss.zip`, but OK unpacked into `ssss` - another folder, an
  existing `ssss` merged into (also when ` ssss` existed; a typed ` typed` the same): `SalGetFullName`
  drops the leading spaces of a relative name unless `allowRelPathWithSpaces`. Now `CFilesWindow::Unpack`
  passes TRUE (as `SalParsePath` for Copy/Move): an existing ` ssss` is unpacked into, a new one is
  refused by the existing create rule (`CheckAndCreateDirectory`, `manualCrDir`: "Error Creating
  Directory", invalid name, the dialog again) - the refusal the absolute entry `<other panel>\ ssss`
  already got. Limits: the dialog's own offer is refused (edit the entry); the Pack dialog has the
  same trimming (Inbox `pack-with-a-relative-archive-name-that-starts-with-a-space`, not measured).
  Trap: `' ..'` (archive `' ...zip'`) trimmed to `..` meant the parent folder (review, read) - now refused. From
  backlog item `unpack-into-a-subfolder-named-after-an-archive-whose-name`. Probe
  `unpack316_probe.ps1` 6 FAIL / 12 -> 18 / 0 (negative control: the build of main); 315's probe
  22 / 0; saltests 27,440 / 0; one refute-first review (no MUST, no SHOULD; its scratch rows with
  dots and tabs all refused, nothing written).
- 317-pack-name-space: the Pack dialog (Alt+F5) offered ` report.zip` for an item ` report`, but OK
  packed into `report.zip` - another archive; an existing `report.zip` got the "add or overwrite?"
  question and was changed by Add / Overwrite (a typed ` typed.zip` the same): `SalGetFullName`
  drops the leading spaces of a relative name. Now `CFilesWindow::Pack` passes
  `allowRelPathWithSpaces = TRUE` (as 316 for Unpack): ` report.zip` is created or, existing, asked
  about and added to / overwritten; `report.zip` is untouched. Trap: kept as typed, ` ..` / ` .` are
  not resolved to a folder - the ZIP plug-in opens archives through `\\?\` and created files
  literally named ` ..` / ` .` (planning expected Win32 trimming; measured otherwise) - so a last
  part of spaces and dots only is refused through the existing error path (`IDS_PATHISINVALID`,
  `SalPackNameIsOnlyDotsAndSpaces`, `src/common/salpackname.h`, also for absolute names). Limits:
  `   ` packs into `   .zip`; ` ..\x.zip` and a leading tab now fail in the packer (nothing written);
  names ending in a dot / space or device names are still written literally (Inbox
  `pack-archive-name-trailing-dot-or-space`). From backlog item
  `pack-with-a-relative-archive-name-that-starts-with-a-space`. Probe `pack317_probe.ps1` 11 FAIL /
  17 -> 28 / 0 (negative control: `main`'s Pack code); 316's probe 18 / 0, 241's 8 / 0; saltests
  27,456 / 0; one refute-first review (no MUST; SHOULD - the Inbox item - fixed; 13 scratch names
  with dots, tabs and slashes: nothing written).
- 318-pack-name-trailing-dot: the Pack dialog (Alt+F5) created an archive whose name ended in a dot
  or a space (`report.`, `report.zip `, also absolute) literally - the ZIP plug-in writes through
  `\\?\`, so Windows did not trim it - and Explorer / plain paths could not open or delete it; device
  names (`CON.zip`, `con` -> `con.zip`, `NUL .zip`, `COM1.zip`, `lpt9.tar.zip`) were created too.
  Now a last part that ends in `.` / ` ` or is a reserved device name (CON, PRN, AUX, NUL, COM0-9,
  LPT0-9, COM/LPT + superscript 1-3, before the first dot, trailing spaces ignored, any case) is
  refused through 317's path (`IDS_PATHISINVALID`, the dialog again) - `SalPackNameIsNotKeptAsTyped`
  in `src/common/salpackname.h` replaces 317's `SalPackNameIsOnlyDotsAndSpaces` (a subset); the last
  part starts after `\` or `/`. Traps: on Windows 11 a device name with an extension is an ordinary
  file (measured: plain paths open `CON.zip`) - refused because the item names it; the first fix also
  blocked adding to an existing `aux.zip` / literal `report.` (review) - now refused only when
  `FileExists` (through `\\?\`, no trimming: `report` never stands for `report.`) finds no file of
  that name. Limits: a folder part is not checked (the ZIP plug-in refuses `CON\a.zip` itself); a
  colon writes the archive into an alternate data stream (Inbox
  `pack-writes-the-archive-into-a-hidden-data-stream-when-its`). From backlog item
  `pack-archive-name-trailing-dot-or-space`. Probe `pack318_probe.ps1` 12 FAIL / 30 -> 52 / 0
  (control of the review rows on the first fix: 4 FAIL); 317's probe 28 / 0; saltests 27,508 / 0
  (negative control: the device part disabled -> 18 failed); one refute-first review (no MUST; SHOULD
  existing archives and NOTE `/` fixed).
- 319-pack-name-colon: an archive name typed in the Pack dialog (Alt+F5) with a colon in it
  (`report:zip`, `rep:x.zip`, also absolute) created an empty file `report` / `rep` and wrote the
  archive into its NTFS alternate data stream (`report:zip.zip`) - invisible to Explorer and the
  panel; with an existing `report` the stream was attached to it, and Add into an existing stream
  archive failed ("Archive was not changed.") yet changed the stream and left a `Sal*.tmp`. Now a
  last part holding `:` is refused - `SalPackNameHasStreamColon` in `src/common/salpackname.h` (a
  drive prefix `X:` skipped, the last part after `\` or `/`), checked with 318's rule after
  `SalGetFullName` through `IDS_PATHISINVALID`, the dialog again - **unconditionally** (not gated by
  `FileExists` like 318's: a stream is never a file the panel shows). Traps: 318's probe snapshot
  (`Directory.GetFiles`) cannot see a stream - 319's lists streams (`FindFirstStreamW`) and hashes
  them through `CreateFileW`; a Bash heredoc collapsed `'\\'` in the new rule (build failed, fixed
  with the editor); `Copy-Item` restoring the negative-control header kept its old time stamp, so
  MSBuild did not recompile (that probe run became the probe's negative control). Limits: a colon in
  a folder part (`sub:x\a.zip`) is left to the packer, which refuses it; the ZIP plug-in's false
  "Archive was not changed." is Inbox `zip-says-the-archive-was-not-changed-after-a-failed-replace`.
  From backlog item `pack-writes-the-archive-into-a-hidden-data-stream-when-its`. Probe
  `pack319_probe.ps1` 6 FAIL / 18 -> 42 / 0 (with the review's 9 rows; negative-control binary 6 FAIL);
  318's probe 52 / 0; saltests 27,540 / 0 (negative control: the rule off -> 18 failed); one
  refute-first review (no MUST, no SHOULD; its call-site negative control failed 4 of 5 rows; its rows
  adopted).
- 320-zip-failed-replace: the ZIP plug-in (default "create temporary backup of zip") put a changed
  archive in place by deleting it and renaming its `Sal*.tmp` over it. With the archive open in another
  program without delete sharing, adding files to it or deleting members from it said "Cannot replace
  original archive with temporary working file. Archive was not changed." (true) but left the
  `Sal*.tmp` in the folder; with the temporary file held instead (an antivirus on the new file) or an
  archive in a data stream (319), the delete succeeded, the rename failed, and the archive was GONE
  under the same "not changed" message. Now both sites (`PackNormal`, `DeleteFromArchive`) call
  `CZipPack::ReplaceArchiveWithTemp` -> `SalReplaceWithTempW` (105): one ReplaceFileW step; kept ->
  the temporary file deleted and the message true; archive vanished -> the temporary file kept and
  named (`IDS_ERRCREATE`, no new string). Traps: ReplaceFileW copies the target's named streams
  (Zone.Identifier) into the new file, which moves its last-write time - "set zip file time to the
  newest file time" is applied again after the replace (measured; saltests prints it, does not pin
  it); PowerShell passes `$null` as "" to a P/Invoke string (use `[NullString]::Value`). Limits: an
  archive behind a file symbolic link now fails safe (1464) instead of the link becoming a plain file
  (Inbox `zip-cannot-update-an-archive-reached-through-a-symbolic-link`); the "only copy" case does not
  say so (Inbox `zip-does-not-say-the-temporary-file-is-the-only-copy`); a held temporary file cannot
  be deleted and may remain. From backlog item `zip-says-the-archive-was-not-changed-after-a-failed-replace`.
  Probe `zipreplace_probe.ps1` 2 FAIL / 10 -> 12 / 0 (add-locked, del-locked); saltests 27,558 / 0
  (`TestSafeReplace320`); review 1 killed without a report (its probe left the registry changed -
  person step `restore-registry-after-killed-probe-320`); review 2 refute-first: no MUST, 2 SHOULD
  (-> Inbox), NOTE 4 fixed.
- 314-mdview-page-width: the Markdown Viewer kept every document in a 46rem column (about 736 px,
  80-90 characters a line) - a wider window only added margins, wide tables and code scrolled
  inside the column, zoom scaled both - now View > Page Width (after Color Scheme) offers Normal
  46rem (the default, the page of before byte for byte apart from two added CSS rules), Wide
  64rem, Wider 90rem, Full Window (no limit, the padding stays), radio-checked, applied at once
  (also in View Source) and stored as `PageWidth` 0-3 beside `ZoomPercent` (unknown -> Normal).
  The width is per window; a choice also sets the stored level, even when it is the window's
  own (review 1: two windows). Traps: a rebuild opens the page at the top (scripts off, no scroll
  API in the shared host - a scheme change does the same; Inbox item); PrintWindow
  (PW_RENDERFULLCONTENT) does capture the WebView2 page on the hidden desktop - the probe measures
  the text column (681 / 968 / 1385 / 2228 px in a 2284 px client); a wrong-typed value shows the
  core's "Unexpected value type." box; the 081 `mdview_probe.ps1` fails its first view on the
  hidden desktop on HEAD as well (Inbox). From backlog item `mdview-page-width-levels`. Probe
  `pw314_probe` 5/5 FAIL before -> 16/0; harness 38 -> 53/0 (negative controls fail); one
  refute-first review (no MUST; S1 fixed). Blocked only for the `.slt` refresh; finished in a
  maintainer session after merging `main`: 5 strings x 8 languages, 288 DeepL characters, 11 pins
  (meaning and gender of the width levels; Zoom Out was "Zoom In" in de and ro).
- 312-tabs-browser-keys: panel tabs had only Chrome's keys with Shift added, a closed tab was lost
  and the tab settings were one Appearance checkbox - now Configuration > Tabs (after Appearance)
  holds *Show tabs in panels*, an opt-in *Browser-like tab shortcuts* (Ctrl+T / Ctrl+W /
  Ctrl+PgDn / PgUp for tabs, Ctrl+Shift+T Reopen, Ctrl+Shift+W Restore Selection, Ctrl+Shift+G Go
  to Shortcut; panel and command line; classic keys unchanged by default) and a list that follows
  the option; Reopen Closed Tab (10 per panel, memory only, the `CPanelTab` object itself with its
  history, emptied by tabs off and Clear History); Tabs in Options > Show and the toolbar menu.
  One pure key table in `saltabs.*` drives dispatch, labels (`LoadStrTabKeys`) and the page. Traps:
  the command line never ran the Ctrl+letter handler (classic Ctrl+T/W do nothing there - kept);
  `IsSalHotKey` also clears plug-in keys at load (`IsSalHotKeyKeptAtLoad` keeps Ctrl+Shift+G);
  closed tabs' histories hold plug-in FS pointers (`ClearPluginFSFromHistory` walks them); the
  page order is the remembered page index (`SalCfgPageIndexFrom311` when the new value is absent).
  From backlog item `panel-tabs-chrome-shortcuts-and-reopen-closed-tab`. Probe `tabs312_probe`
  33 PASS (new feature, classic rows as control); saltests +106; review 1 no MUST, 2 SHOULD fixed.
  Blocked only for the `.slt` refresh; finished in a maintainer session after merging `main`
  (review of the merge with 313's quick-search keys: no MUST): 10 entries x 8 languages, 1,832
  DeepL characters, 24 pins ("Tabs" was the Tab key in de / fr / hu / sk; cs "karty", hu
  "lap"; menu accelerators checked by script - the core's menus are built from strings); probe
  after the merge 33/0.
- 321-tar-long-component: opening a TAR whose GNU long name has a component of 300 CJK letters
  closed the program ("Stack memory corruption" under `CommonRefresh`), and a GNU name deeper than
  the panel listing made the whole archive unopenable - now GNU long names get exactly the PAX
  rule of 306 / 308 (`NameFromGnu`; `SalPaxNameUsableU8(..., Listing)`: the listing bound only
  while listing, the over-255-unit component in every pass, an extraction asked for a refused
  member reports it and fails); the core refuses an entry with no folder part (`path == NULL`:
  archive roots, every FS plug-in) of 780+ bytes (`sallistingname.h`, `AddFile` / `AddDir`), and
  the simple-icons extension copies in `fileswn3.cpp` are bounded. A top-level folder name is no
  longer byte-bounded while listing (0.1.10 behaviour; PAX too). Traps: the first run (307) put
  the listing bound into every pass - review 2 measured deep members lost in Unpack and the
  archive deleted; carried over onto 308-310 (the GNU branch writes through `char** longName`),
  the `saltests.cpp` merge lost a closing brace. Limits: such a folder over 255 bytes cannot be
  entered (as 0.1.10); a cpio / rpm root name of 780+ bytes refuses the whole archive (Inbox); the
  "(206)" text also names members only too deep for the listing (306 / 308). From backlog item
  `opening-a-tar-whose-member-name-has-a-300-letter-component`. Probe `tar321_probe` 12/8 ->
  20/0, `unp321_probe` (308's in GNU format) 9/3 -> 12/0; 306 30/0 (GNU-TOOLONG now in its
  default run; PAX-255DIR and 308's COPY-DEEP expect the listed folder's member), 308 12/0, 309
  16/0, 310 52/0; negative controls (listing rule in every pass; GNU flag off; + core bound off)
  fail as expected; saltests 27698; one refute-first review (no MUST / SHOULD).
- 322-uniso-hfs-btree-joliet: the ISO plug-in's HFS+ catalog walk took the node size, the first
  leaf node, the links, record counts and record offsets from the image and read wherever they
  pointed (a link back never ended); the listing read keys and records past their node; a Joliet
  file name of mostly CJK letters lost its end (`.txt`, or broke inside a letter into mojibake) -
  now the walk (`src/common/salhfscatalog.h`) uses a node only inside the loaded catalog and once,
  record tables and offsets only inside their node, and refuses a damaged catalog with a new
  message (quietly in a hybrid, as before); a record whose key / name / data does not fit is
  skipped; Joliet names are copied whole. Traps: the first saltests data spilled past its own
  512-byte node (the helper now checks); an `ER` partition map image must be cut at its
  `Apple_HFS` partition to reach the HFS+ reader alone. Limits: the item's fuzzing pass was not
  done (no mutated images; Inbox, who person); found on the way (Inbox): xorriso's Rock Ridge
  (no `RR` entry) is not recognised, a valid xorriso hybrid shows the Xbox reader's "Cannot read
  sector #00000020.". From backlog item `uniso-hfs-btree-trust-and-joliet-cut`. Probe
  `iso322_probe` 11/3 (14 rows) -> 18/0 (RR-LONG, HFS-MANY added; Joliet CJK 12 / 40, HFS+ alone, a 103-leaf catalog, Rock Ridge,
  plain, hybrid); 223's probe ISO-F5 PASS (RR-LONG NOT DRIVEN without Docker); saltests 27776;
  one refute-first review (no MUST; SHOULD taken: the many-leaf row; mutants of each bound fail).
- 323-ftp-upload-cache-args: while an FTP upload was open, a file Quick-Renamed in the FTP panel
  to `b.txt` was replaced by an uploaded `b.txt` without the overwrite question, and a folder made
  by F7 with an absolute path outside the panel folder made the upload send `MKD` again (550) - the
  panel reported Create Directory / Quick Rename to the upload listing cache with host and user
  swapped, so `FindServer` dropped them. Now the four calls (`ctrlcon5.cpp`) pass `(user, host,
  port)`; a Quick Rename or Send FTP Command invalidates every cached listing of the server (what a
  rename reaches is not resolved); `ReportCreateDirs` records only the last named component of a
  created path as new and empty - an earlier one its cached parent listing does not show (a dot
  folder a plain `LIST` hides, `docs` beside `Docs`) invalidates that listing (`salftpmkdirreport.h`,
  `ReportCreateDirComponent`; empty components skipped). Traps: the stopped first run (302,
  carried over) was rejected twice - the argument fix made the cache's old reactions reachable and
  each opened a data-loss path (review 1: an F7 folder cached as empty stayed trusted after a
  rename into it; review 2: `MKD .cfg/new` cached the existing `.cfg` as empty); reading said the
  panel's refresh masks the rename case - the probe showed the upload's `STOR` before the panel's
  `LIST`. Limits: the cache is keyed by the host as typed (`localhost` / `127.0.0.1`, Inbox);
  Send FTP Command and "result unknown" reports by reading (person step). From backlog item
  `ftp-panel-mkdir-rename-skip-upload-listing-cache`. Probe `ftp302_probe` (first 12 rows) on `main`
  10/2 (MKD-ABS, REN-UP), on 302's state 10/2 (MKD-HID, MKD-CASE) -> 12/0, final 16/0 (+ MKD-HIDABS, MKD-UPHID
  from the review; a mutant of the absolute branch fails MKD-HIDABS); 288 20/0; saltests 27793;
  one refute-first review (no MUST; SHOULD taken: the absolute-path row).
- 324-undelete-unknown-volume: Undelete restored into a folder of the very volume being recovered
  without its same-partition warning when the core could not read the target's volume name - a
  mount folder named outside ASCII (the core asks the code-page `GetVolumeNameForVolumeMountPoint`
  with the UTF-8 path: error 2, measured on a junction `Zálohy` to the volume root) or a junction to
  a volume-GUID folder; `PathsAreOnTheSameVolume` answers "different" (estimation) when one volume
  name is unreadable, and View's temporary-folder check failed open the same way. Now
  `UndPathsMayShareVolume` (fs2.cpp) keeps the core's "same" and its certain "different", and
  re-decides an unsure "different" by the volume serials of both paths' nearest existing folders
  (`src/common/salsamevolume.h` on 103's identity: wide, `\\?\` form, any length, steps up only on
  not-found); an unreadable serial = the same volume. The core and the plug-in contract are
  unchanged, no string. Traps: "estimation = same" alone (the item's hint) would warn on every
  share - the core is always unsure there; review 1: fixture junctions pointing back to the temp
  volume could not tell a read that opens the link itself (mutant passed) - a junction to a second
  volume's root added. Limits: a serial-0 volume, an unreachable share or an unopenable source root
  now warn when the core is unsure; the elevated GUI restore is a person step
  (`check-the-undelete-same-partition-warning-for-a-target-in-an`); the core's code-page call is
  Inbox `the-core-reads-volume-names-with-the-code-page-api-on-utf-8`. From backlog item
  `undelete-skips-its-same-partition-warning-when-the-target`. saltests `TestSameVolume324` (55
  checks run; 27848 / 0): negative controls - the core's answer alone 6 failed, a link-itself read
  2 failed; one refute-first review (no MUST; SHOULD taken: the cross-volume row).
- 325-tar-listed-hard-links: copying the files shown in a folder of a TAR archive (Select All + Copy
  inside it) left out every hard-linked second name without a word - link members were never listed,
  so no panel operation asked for them (309 handled only links that were asked for) - now a hard link
  (type '1', not refused, not a folder) is listed as a file with the size of the data member it stands
  for, and an extraction asked for one whose target it neither wrote nor was asked for DEFERS it: after
  the pass the archive is opened again (`ReopenStream`: same file / offset / size - gzip, bzip2, .deb
  sub-archives) and one further pass writes the data under the first link the user lets be written
  (the overwrite question asked for each link of a group before the data is read), the others copied
  by 309's identity-safe `WriteOutLinkCopy`; F3 / UnpackOneFile resolves the link and re-reads for that
  member. Links resolve as tar extracts them (`CSalTarLinkResolver`, `saltarlink.h`, O(1) per member):
  the LATEST earlier definition of the name (an archive updated by `tar -u` / `tar -r` stores it twice),
  a link redefines its own name, other members clear it, the further pass picks that occurrence
  (ordinal); a deferred target wins over data written earlier under the name (`SalTarLinkDecideAsked`);
  a later asked member of a deferred link's name - also one differing only in case
  (`SalNameOrderCompareCI`) - supersedes it. A link with no earlier data member is reported (309's
  "(2) name -> link") and fails the operation, so Delete archive keeps it. Traps: review 1 MUST - the
  first rule took the FIRST member of a name: on a real `tar -u` archive Unpack with a mask + Delete
  archive wrote stale data and deleted the archive (also quadratic chains, Skip dropping the other
  names); review 2 (three agents stopped mid-probe, each leaving the registry changed - restored from
  their backups, hashes identical; a fourth reviewed without GUI probes) - a name redefined as a link
  after its data was written, a case twin not superseding, the "Unknown block signature" box repeated
  per pass, one pass per skipped link; trap 123 three times (a here-document made NUL bytes of `'\0'`
  and tabs of probe paths; `sed -i` dropped CRLF). Limits: symbolic links stay unlisted; FIFO /
  device members still skipped silently (Inbox `tar-unpack-skips-fifo-and-device-members-without-a-word`);
  a link to a member refused only by the listing's depth bound is listed with size 0; with a name listed
  twice F3 shows the first member's data; a name the operation writes twice asks the overwrite question
  (as on main). From backlog item `tar-copy-of-listed-files-leaves-hard-links-out`. Probe
  `link325_probe.ps1` 11 / 7 -> 32 / 0 (negative controls: second pass + one-file re-read off 12 / 6;
  pre-review-1 code fails UNP-UPD-DEL / COPY-UPD / COPY-SKIP; pre-review-2 code fails UNP-RELINK-DEL /
  UNP-CASE-DEL and COPY-BADSIG); 306 30 / 0, 308 12 / 0, 309 16 / 0, 310 52 / 0, 321 20 / 0 + 12 / 0
  unchanged; saltests 27,884 / 0; refute-first reviews: review 1 (one MUST + three SHOULD, fixed), review 2
  (partial results: two MUST-level defects fixed; final report no MUST, two SHOULD fixed, five NOTEs).
- 326-uniso-rrip-without-rr: an ISO image made on Linux with xorriso (Rock Ridge 1.12, no `RR`
  entry) listed and extracted its files under the upper-case ISO 9660 names - `top.txt` as `TOP.TXT`,
  a 200-letter name as 31 letters; the plug-in read Rock Ridge only when a record started with `RR` -
  now a volume whose root `.` record carries the SUSP `SP` entry is read as Rock Ridge
  (`src/common/salsusp.h`, LEN_SKP honoured), `RR` records as before; a Rock Ridge name keeps a `;`
  (it was cut there as the ISO version suffix) and is made safe for Windows after its UTF-8
  conversion (`..\x` -> `.._x`, `12:30.txt` -> `12_30.txt`, `con.txt` -> `_con.txt`, trailing dot ->
  `_`; feature 087's rule per component, `CISO9660::MakeListedName`); a volume whose Rock Ridge names
  the panel listing would refuse (a folder part over its bound) is listed as before 326, decided by a
  fit check pass with the core's rule (`sallistingname.h`); names that differ only in case are listed
  case-sensitively as TAR / 7-Zip since 252 (`uniso.cpp` `ListArchive`). Traps: review 1's MUST - the
  uncleaned names wrote `..\escape.txt` two levels above the target and `12:30.txt` into a stream;
  a deep Rock Ridge tree ended the listing with "Error" and lost a folder (a re-list after `Clear` was
  rejected: it would wipe a hybrid's other file systems); cleaning the raw bytes changed Shift-JIS
  letters (review 2); three review launches looked stopped while they waited on their own probes;
  clang-format reformats unrelated lines of `saltests.cpp` - format `--lines` only; Git Bash turns a
  `/mnt/c` argument to wsl into a `C:` folder in the repository. Limits: Rock Ridge + Joliet images
  still list Joliet; a too-deep Rock Ridge tree gets ISO 9660 names as a whole; CD-XA's `SP` not
  looked for; Joliet / ISO 9660 names still uncleaned and a refused entry still clears the listing of
  `RR` images (Inbox); the Shift-JIS order owed to a person. From backlog item
  `iso-plug-in-rock-ridge-names-of-xorriso-images-are-not-read`. Probe `iso326_probe` 13 / 5 -> 28 / 0
  (rows added after review 1 measured 24 / 4 before their fix; LEGACY = `rr.iso` patched to an `RR`
  first entry without `SP`); `twins326_probe` (252's probe with an ISO kind) 5 / 3 -> 8 / 0; 322's probe
  18 / 0; saltests 27,937 / 0 (mutants of each rule fail); refute-first reviews: review 1 (one MUST,
  fixed; N2 led to DEEP), review 2 (partial results: the case twins, fixed; final report no MUST, one
  SHOULD fixed, three NOTEs).
- 327-uniso-safe-names: the ISO plug-in took the names a disc image stores as they were - also from
  Joliet, plain ISO 9660, UDF, HFS+ and Xbox directories and the volume label folders of hybrids
  (`ISO (...)`, `UDF (...)`, `HFS (...)`): `12:30.txt` became a file `12` with the data in an NTFS
  stream, `con...` a device name, `x.` a file with its dot, a `/` or `..\` name was lost with "Error
  Creating File", and a label `v\..\..\w` made the whole volume be written next to the target folder -
  now every such name is made safe by feature 087's rule for one name (`SalArcCleanItemName`,
  `src/common/salarcname.h` N3 - the rule of 326's `SalSuspCleanRockRidgeName`, which now shares it)
  before it is listed and before it joins the descent path (`iso9660.cpp` `MakeListedName` / Joliet
  folders, `udf.cpp` `ScanDir`, `hfs.cpp` after `FixIllegalFSChars`, `xdvdfs.cpp` `ScanDir`,
  `udfiso.cpp` labels), and again where each reader joins the file name to the target
  (`AppendSafeName`, five `UnpackFile`s); a device name whose `_` prefix does not fit gets `_` as its
  first letter (never cut). Traps: review 1's partial work - an image without version numbers
  (`mkisofs -N`, xorriso `omit_version`) stores `README.`, whose separator dot the rule turned into
  `README_`: `SalIsoRemoveVersion` (salsusp.h) now drops the version and one separator dot first (also
  `A.B.;1` -> `A.B`; a Joliet `x.` and `x` now both list as `x`); IMAPI2 refuses such names - every probe
  image is crafted (byte patches of placeholders of the same length, a hand-built Xbox image, HFS+
  keeps Linux names, `12:30` stored as `12/30`); the probe must answer Skip in "Error Creating File" or
  most names are never tried; the second cleaning at extraction masks a missing listing-site cleaning
  for all but `\` names (review 2's negative control); two review launches ended with their sessions,
  one leaving a registry backup to restore. Limits: folder names are cleaned at listing only;
  `a:b` / `a_b` collide (overwrite question); the HFS label still overwrites a session prefix
  (pre-existing); the HFS+ skip leak and the hybrid's "Cannot read sector #00000020" stay (Inbox). From
  backlog item `iso-plug-in-joliet-and-iso-9660-names-are-not-made-safe`. Probe `iso327_probe` 19 / 39
  -> 77 / 0 (sets JOLIET, UDF, ULABEL, XBOX, PLAIN, NOVER, HFS, VOL, HLABEL; label sites removed ->
  68 / 9); 326's probe 28 / 0, 322's 18 / 0; saltests 27,937 -> 27,986 / 0 (mutants of each part fail);
  refute-first reviews: review 1 (partial results: the version-less separator, fixed), review 2 (no
  MUST, one SHOULD - label coverage - fixed, five NOTEs).
- 328-uniso-refused-entry: an ISO image with an entry deeper than the panel listing takes (a folder
  part over MAX_PATH - 5 bytes - genisoimage `-R` / `-J` trees, `RR` images without `SP`) opened with a
  bare "Error": the plug-in cleared what it had listed, descended into no later folder (`zlast\z.txt`
  lost too), and Unpack with "Delete archive after unpacking" deleted the image after extracting two
  of four files; xorriso images listed the whole volume under ISO 9660 names (326) - now such an
  entry is left out alone (`AddFileDir` asks the listing's rule first: listed / left out / failed),
  named once per listing with the system's "(206)" text and its whole in-image path (up to 10,
  `CSalListingLeftOut`, `src/common/salisonamefit.h`; a heap text as TAR 321), and a whole unpack of
  such a listing fails (the image is kept; an out-of-memory entry marks it too). The fit check runs
  for every non-Joliet volume; when it fails, each Rock Ridge folder whose name is longer than its
  ISO 9660 one is decided by count walks (`PickDirName` / `CountUnder`: Rock Ridge when its subtree
  fits whole or lists no fewer entries with ISO 9660 names below - never fewer entries than 326's
  whole-volume listing, proven on 400 random trees in saltests), a file keeps its Rock Ridge name
  whenever the listing takes it. Each walk meets a directory once (`Visited`; count walks undo theirs).
  Traps: review 1 (partial work of a stopped reviewer) - main's "Error" had ended the walk of a crafted
  folder cycle by accident, the new code hung 150 s+ (LOOP rows; a Joliet loop of 60-letter names did
  not fail without the fix - the depth bound ends it); review 2 (stopped, its stress images) - a copy of
  the visited set per count walk was quadratic, count walks for names not longer than the ISO ones
  walked deep chains per level; review 3's MUST - a reach rule (in-image path below MAX_PATH, added
  after the core's Copy box "Name ... with full path is too long" skipped deep.txt) renamed listed
  Rock Ridge files to 8.3 names: reverted, that box counts from the panel's folder and is skippable;
  a probe row's `$b` button handle shadowed the script's `$B` (PowerShell names ignore case); empty
  Bash here-documents to `python -` start a REPL that floods the output (twice). Limits: genisoimage's
  deep tree keeps `d` under its Rock Ridge name on a tie, so a Copy from the root asks about deep.txt
  (Unpack extracts it); a Joliet folder over the copy bound asks the same; UDF / Xbox / HFS+ / audio and
  read errors keep their old handling (Inbox `iso-plug-in-udf-xbox-and-hfs-entries-the-listing-refuses`,
  `iso-plug-in-unpack-deletes-image-with-unreadable-folder`); the report shows at every listing. From
  backlog item `iso-plug-in-an-entry-the-listing-refuses-ends-the-listing`. Probe `iso328_probe` 0 / 6
  RUN rows -> 20 / 0 (G/X/L-COPY, J-COPY, J-UNP-DEL, G-UNP-DEL, LONG-G/X, LOOP-RR/J; negative controls:
  decision off + unpack not failing 7 / 5, no visited set LOOP 0 / 2, review 2's build LONG 8.3 names);
  326 28 / 0, 326 twins 8 / 0, 327 77 / 0, 322 18 / 0; saltests 27,986 -> 28,018 / 0 (a mutant of the
  folder rule fails 6); refute-first reviews: 1 and 2 stopped (partial work used), 3 (one MUST, fixed),
  4 (no MUST, two SHOULD: out-of-memory marking taken, spec US3 corrected; read errors to Inbox).
- 329-uniso-other-readers-refused: the ISO plug-in's other readers still answered an entry the panel
  listing refuses (a folder part over MAX_PATH - 5 bytes) the old way after 328 - UDF and Xbox: "Error",
  the rest of the folder dropped and no later folder of the walk descended (`zlast\z.txt` lost); HFS+:
  "This disk image contains a too long path", every later catalog record dropped; audio tracks (NRG
  CD-Text name of 256+ bytes): the listing cleared; all three image kinds deleted by Unpack with "Delete
  archive after unpacking" - now each reader asks the listing's rule first (`sallistingname.h`, as the
  core's `AddFile` / `AddDir`), records a refused entry in 328's `CISOImage::ListingLeftOut` (one
  "(206)" report per listing, a whole unpack fails, the image is kept) and goes on: UDF / XDVDFS
  `AddFileDir` return 328's listed / left out / failed and only a listed folder is descended; HFS+
  keeps the catalog IDs of left-out folders (`CSalLeftOutIds::Under`, `src/common/salisonamefit.h`) so
  their contents are skipped - a plain "continue" would have listed them at the HFS+ root (the parent
  lookup falls back to `rootPath`); out of memory and a core refusal after the rule mark the listing
  incomplete; the refused name is no longer allocated (the old path leaked it: ~135 Debug-heap "Detected
  memory leaks!" boxes per U / X row before). Traps: a Python here-document turned `a\b` in a C++
  comment into a backspace byte (fixed from a script file); the audio box wraps a 253-letter name and
  the probe's window-text helper joins the lines with a space (the first after run failed A-OPEN on its
  own match). Limits: an HFS+ folder whose ID is lower than its parent's lists its contents at the root
  (old; Inbox `iso-plug-in-an-hfs-folder-whose-id-is-lower-than-its-parent`); entries skipped as damaged
  (UDF `MapICB`, HFS+ odd records, 322's skips) do not mark the listing (Inbox
  `iso-plug-in-udf-and-hfs-entries-skipped-as-damaged-let`); an NRG label of 257+ bytes overruns
  `CAudio::ListDirectory`'s `char[MAX_PATH]` (Inbox `iso-plug-in-an-nrg-audio-track-label-of-257-bytes-overruns-a`);
  `IDS_ERR_TOO_LONG_PATH` stays unused in the module. From backlog item
  `iso-plug-in-udf-xbox-and-hfs-entries-the-listing-refuses`. Probe `iso329_probe` 0 / 7 RUN rows -> 7 / 7
  (U/X/H-COPY, U/X/H-UNP-DEL, A-OPEN; seeds genisoimage `-udf`, xorriso `-hfsplus`, crafted XDVDFS and NRG
  by `img329.py`); 328 20 / 0, 327 77 / 0, 322 18 / 0; saltests -> 28,266 / 0 (a mutant of `Under` fails
  2); refute-first review 1: no MUST, two SHOULD fixed (the HFS+ subtree decision as a tested rule, the
  probe tree two levels below a left-out folder), reviewer's negative control 0 / 7 and HFS+ mutation FAIL.
- 330-iso-unreadable-folder: a disc image one of whose folders the ISO plug-in could not read ("Error
  reading directory structure ... Incomplete content of ISO image") was deleted by Unpack with "Delete
  archive after unpacking" after a partial unpack - the walk descends no later folder after the error
  and the listing was not marked; also silent cases (an ISO 9660 folder of length 0, a UDF folder
  whose file entry cannot be read) and a UDF part that does not open at all - now 328's
  `CISOImage::ListingLeftOut` is marked: ISO 9660, UDF and Xbox `ListDirectory` mark a walk result
  other than `ERR_OK` (every failure reaches the top: a nested `ERR_TERMINATE` stays `ERR_CONTINUE`;
  a directory met again returns `ERR_OK`, not marked), UDF also its early returns (File Set
  Descriptor, root ICB) and a folder whose `MapICB` fails; `CUDFISO` is told the parts the track type
  declares and marks one that does not open - a UDF part only with an anchor at sector 256 (review
  3: `DetectTrackFS` finds "NSR02" in file data, a valid ISO holding a UDF image would never unpack
  whole). Messages unchanged, no UI string. Traps: the first reviewer stopped mid-probe and left
  `%TEMP%\tc330_backup.reg` - restored first; its partial images found three UDF cases the
  "Error reading directory structure" sites missed (second approach: the walk result); a row's `$box`
  was the parameter `$Box` (PowerShell names ignore case, as in 328). Limits: later folders are still
  not descended after a read error (Inbox `iso-plug-in-after-a-folder-that-cannot-be-read-no-later`);
  an HFS+ part that does not open and a multi-session track that does not open still let Unpack delete
  the image (Inbox `iso-plug-in-an-hfs-part-of-a-hybrid-that-does-not-open-is`,
  `iso-plug-in-unpack-with-delete-archive-deletes-a-multi`); a UDF part with a destroyed anchor is not
  marked; a silent case keeps the image without a message. A UDF file whose entry cannot be read is now
  marked too (part of Inbox `iso-plug-in-udf-and-hfs-entries-skipped-as-damaged-let`, its HFS+ part
  open). From backlog item `iso-plug-in-unpack-deletes-image-with-unreadable-folder`. Probe
  `iso330_probe` (seeds genisoimage `-R` / `-udf` by `mkimg330.sh`, damaged copies and Xbox images by
  `img330.py`) on main 20 / 10 (all 10 damaged rows: image deleted) -> 30 / 0 (15 RUN rows, controls
  RD/UD/UDH/XD/NEST-OK still deleted); 322 18 / 0, 327 77 / 0, 328 20 / 0, 329 14 / 0; saltests 28,266 / 0;
  refute-first reviews: 1 stopped (partial work: three UDF MUST-level cases, fixed), 2 (one MUST: a UDF
  part that does not open - fixed; SHOULD multi-session and NOTE HFS+ to Inbox), 3 (no MUST; SHOULD: a
  valid nested image marked - the anchor condition, negative control NEST-OK FAIL at 7caf4ae7).
- 331-nrg-label-bounds: opening an NRG (Nero) image whose CD-Text gives an audio track a label of 257+
  bytes overran a stack buffer of the ISO plug-in (`CAudio::ListDirectory` formatted `NN label` into
  `char[MAX_PATH]`); its CD-Text reader sized its buffer as `Size + 1 + tracks` in 32-bit arithmetic
  (a size near 4 GiB wrapped to a few bytes the read then filled), read past chunks that are not whole
  18-byte packs and put its terminators past the buffer for small chunks; the DAOX reader wrote through
  `GetTrack(number - 1)` for track numbers from the image (0 = NULL; `GetTrack` also took index == count)
  - now the name is built whole on the heap and 329's listing rule lists it or leaves it out and names it
  in the "(206)" report; a CD-Text chunk is read only when it lies within the image (one buffer of its
  size, the text gathered in place by pack, labels split by length); a DAOX entry applies only to
  tracks 1..count; `GetTrack` returns NULL at the count (`src/common/salnrgcdtext.h`). Traps: uniso
  includes `src/common` headers as `../../common/...` (the first build failed); real CDTX chunks are
  whole packs (4 header + 12 text + 2 CRC bytes - review 1), so the old loop overread only odd sizes; a
  CDTX past the image's end makes the image not open as NRG ("Unknown file format"), as a truncated
  chunk list did before. Limits: CUEX's size underflow and SINF session counts unchecked (Inbox
  `iso-plug-in-an-nrg-cuex-chunk-under-16-bytes-makes-a-huge`,
  `iso-plug-in-an-nrg-session-count-above-the-image-s-tracks`); audio names neither UTF-8 nor cleaned
  (Inbox `iso-plug-in-nrg-audio-track-names-are-listed-without`). From backlog item
  `iso-plug-in-an-nrg-audio-track-label-of-257-bytes-overruns-a`. saltests 28,266 -> 28,304 / 0
  (`TestNrgCdText331`; mutants of the gather bound, the track range and a cut name fail 2 each); 329's
  A-OPEN 2 / 0; refute-first review 1: no MUST - the reviewer's crafted images (300-byte label, CDTX of
  22 bytes and 0xFFFFFFFF, DAOX tracks 0 and count + 1) crash the old plug-in 6 / 8 and the fixed one
  0 / 8; three SHOULD (the record, US2's wording, names to Inbox) taken.
- 332-uniso-hfs-skipped-records: a disc image with an HFS+ part one of whose catalog records the ISO
  plug-in skipped as damaged (its key or name past its node, a name over 255 units, a folder / file
  record shorter than its structure, a name starting with U+0000) or of a type it does not handle (the
  HFS+ listing ended there) was deleted by Unpack with "Delete archive after unpacking" after extracting
  what was listed - the skipped file lost - now `SalHfsCatalogRecordClass` (`src/common/salhfscatalog.h`)
  says what each record is: listed (folder / file), not an entry (thread records, the root folder used
  as the volume label, TN1150's root folder "<4 x U+0000>HFS+ Private Data"), damaged (skipped, 328's
  `ListingLeftOut` marked - a whole unpack fails, the image is kept) or of a type not handled (marked,
  the listing still ends there; inside a folder left out by 329 skipped with it, as before). No message
  added (as 330's silent cases). The item's UDF part (a file whose entry cannot be read) was already
  fixed by 330 - measured, kept as probe row U-FILE. Traps: review 1's MUST - the first rule exempted
  every U+0000-first name as metadata, a damaged `side.txt` whose first unit was zeroed was still lost
  (row H-NUL; now only the exact folder in the root); the HFS+ structs are members of `CHFS` (a
  file-scope `static_assert` did not compile); Bash here-documents collapsed `\0` / `\r` in a Python
  edit twice (NUL bytes in `img332.py`, a line break in `research.md` - fixed from a script file / by
  bytes); review 2's first agent stopped mid-probe and left `%TEMP%\tc332_backup.reg` - restored first.
  Limits: a catalog that 322's walk refuses still drops the HFS+ part silently (Inbox
  `iso-plug-in-an-hfs-part-of-a-hybrid-that-does-not-open-is`); the children of a damaged folder record
  are listed at the HFS+ root; a U+0000 inside a name lists it cut (Inbox
  `iso-plug-in-an-hfs-name-with-u-0000-inside-is-listed-cut-at`); hard links extract empty, their data as
  `iNode<n>` at the HFS+ root (Inbox `iso-plug-in-hfs-hard-links-extract-as-empty-files-their-data`); no
  Mac-made image tried (person step `check-feature-332-with-a-mac-made-hfs-disc-image`). From backlog
  item `iso-plug-in-udf-and-hfs-entries-skipped-as-damaged-let`. Probe `iso332_probe` (seeds xorriso
  `-hfsplus` with `side.txt` hidden from ISO 9660, genisoimage `-udf` by `mkimg332.sh`; damaged copies by
  `img332.py`) on main 10 / 4 (H-TYPE / KEY / LONG / SHORT: image deleted) -> 16 / 0 (H-NUL added: FAIL on
  the review-1 build); 322 18 / 0, 328 20 / 0, 329 14 / 0, 330 30 / 0; saltests 28,304 -> 28,345 / 0
  (`TestHfsRecordClass332`; mutants: threads damaged fail 3, no root check for the metadata folder fails
  1); refute-first reviews: 1 (one MUST fixed, NOTE 4 fixed, SHOULD to the existing Inbox item), 2 (a
  stopped agent's partial work + a fresh one: no MUST - main build 15 / 7 on its 22 rows, a differential
  test of 20,000,000 random records against main's loop 0 mismatches).
- 333-uniso-hfs-part-missing: a hybrid disc image (ISO 9660 / UDF + HFS+) whose HFS+ part the ISO plug-in
  could not open (volume header of another version, catalog refused by 322's walk, empty or past the end
  of the image, a damaged Apple partition map entry) lost that part without a mark - Unpack with "Delete
  archive after unpacking" extracted the other parts and deleted the image (files only in the HFS+ part
  lost) - now `CHFS::Open` records whether the volume header declares an HFS+ volume
  (`SalHfsVolumeHeaderDeclaresHfsPlus`, `src/common/salhfscatalog.h`: "H+", or an HFS wrapper "BD" whose
  `drEmbedSigWord` is "H+") and `CUDFISO::Open` turns a declared part that does not open into 330's
  `PartMissing` (listing marked, a whole unpack fails, the image is kept); when the partition map's walk
  fails before the volume header (review 1: a damaged entry the reader does not need, an entry count),
  `CHFS::DeclaredBehindDamagedMap` looks for an intact `Apple_HFS` entry (`SalHfsApmEntryIsHfs`) whose
  volume header declares HFS+. Quiet open kept, no message, no UI string. Trap (measured first): an
  Apple partition map ("ER") and an `Apple_HFS` partition do not declare HFS+ - Ubuntu / Debian install
  images (xorriso `-isohybrid-apm-hfsplus`) carry both and hold the FAT EFI image there; marking every
  HFS part that fails would have made every such image's whole unpack fail (probe rows APM-EFI,
  APM-EFI-CNT; a mutant that declares every header fails them and H-NOSIG). libisofs refuses an APM
  unless the MBR template starts with `33 ED` + 30 NOPs (`mkimg333.sh` writes one); a Bash here-document
  again collapsed backslashes of a probe edit (nothing written - an assert stopped it). Limits: a
  destroyed signature, a damaged block 0 or an HFS start past the end is not marked (as 330's destroyed
  UDF anchor); the last `Apple_HFS` entry is the one read; APFS / original HFS / HFSX parts are never
  listed and not marked (decision, Inbox `iso-plug-in-apfs-original-hfs-and-hfsx-parts-of-a-hybrid-are`);
  the APM install image shows "Cannot read sector #00000200." (Inbox
  `iso-plug-in-an-ubuntu-style-install-image-with-an-apple`). From backlog item
  `iso-plug-in-an-hfs-part-of-a-hybrid-that-does-not-open-is`. Probe `iso333_probe` (seeds xorriso
  `-hfsplus` and an APM install layout by `mkimg333.sh`, damaged copies by `img333.py`) on main 9 / 5
  (H-VER / CAT / SIZE / EXT: image deleted) -> 20 / 0 (H-APMSIG / H-APMCNT / APM-EFI-CNT added by review
  1); 322 18 / 0, 329 14 / 0, 330 30 / 0, 332 16 / 0; saltests 28,345 -> 28,372 / 0
  (`TestHfsVolumeDeclared333`; the always-declared mutant fails 10); refute-first reviews: 1 (no MUST;
  SHOULD the damaged map - fixed; reviewer's negative control 10 / 4), 2 (no MUST, no SHOULD; 21
  adversarial map rows, negative control at the pre-fix commit fails the three kept rows).
- 334-uniso-session-missing: a disc image with a track table (NRG, CCD/IMG) one of whose tracks the ISO
  plug-in could not open was deleted by Unpack with "Delete archive after unpacking" after extracting
  the rest - a session that does not open (the multi-session box, listing not marked), a track past the
  end of the image (taken as raw data that lists nothing, silent), the last data track of one session
  (silent fallback to the other tracks); review 1 and 2 added audio tracks (never extracted - `ExtractAllItems`
  ignores `UNPACK_AUDIO_UNSUP` - and not even shown by a single-session listing of a data + audio disc),
  unknown tracks (NRG mode byte 0x10), tracks no session count covers and the other data tracks of a
  one-session image - now `SalIsoTrackMarksListing` (`src/common/salisotrack.h`) decides per track from
  its kind, `Track::OutsideImage` (set in `Open` for an fsData track whose sector 16 is not in the file,
  `SalIsoTrackSectorOutside`: a negative start is outside) and what `ListImage` did with it (not tried /
  not opened / listing failed / listed / left out); a marked listing makes a whole unpack fail (328's
  `ListingLeftOut`), the image is kept. Box, listing and messages unchanged, no UI string. Audio CDs,
  CD-Extra and mixed-mode images are now kept after a whole unpack. Traps: the item's suggested probe
  image (a track past the end) does not fail to open - it becomes fsData and lists nothing (measured
  first); the first spec answer "an audio track always opens, so audio discs stay as today" kept their
  loss (review 1's MUST); clang-format of VS 2022 reflowed all of `saltests.cpp` and three unrelated
  comments (reverted, `--lines`); a Bash here-document turned `\a` of a probe edit into a BEL byte (a
  control-byte grep found it). Limits: a data track inside the image whose file system is destroyed is
  still raw data that lists nothing (Video CD tracks look the same; Inbox
  `iso-plug-in-a-data-track-in-which-no-file-system-is-found`); a multi-session image with "Session NN"
  off lists its last data track only (by design); a kept image gets no explanation (Inbox
  `iso-plug-in-a-whole-unpack-of-an-image-with-audio-or-left`); `Track::Track()` leaves `FSType`
  uninitialised for CCD data tracks (Inbox `iso-plug-in-a-track-of-a-ccd-or-nrg-image-may-keep-an`); no
  real Nero / CCD image tried (person step `check-feature-334-with-real-nrg-and-ccd-disc-images`). From
  backlog item `iso-plug-in-unpack-with-delete-archive-deletes-a-multi`. Probe `iso334_probe` (seeds two
  genisoimage sessions by `mkimg334.sh`, NRG images by `img334.py`) on main 7 / 3 (M-TERM, M-PAST, S-TERM:
  image deleted) -> 24 / 0 (12 RUN rows; S-PAST, S-RAW, S-MIXED, M-MIXED, M-UNK, M-EXTRA, A-CD added by
  review 1, S-OK kept since review 2); mutants: no outside clause fails M-PAST, audio / unknown never
  marking fails S-MIXED / M-MIXED / M-UNK / M-EXTRA / A-CD; 322 18 / 0, 329 14 / 0, 330 30 / 0, 333 20 / 0;
  saltests 28,372 -> 28,425 / 0 (`TestIsoTrackMarks334`); refute-first reviews: 1 (one MUST - audio of a
  mixed-mode disc - and two SHOULD, fixed), 2 (no MUST; SHOULD a one-session image's other data track -
  fixed).
- 335-uniso-raw-track-lost: a disc image with a track table (NRG, CCD/IMG) one of whose data tracks shows no
  file system the ISO plug-in knows (its volume descriptors destroyed, the track within the image) was
  taken as a raw data track that lists nothing (as a Video CD's MPEG track) and not marked - Unpack with
  "Delete archive after unpacking" extracted the other sessions and deleted the image - now `CISOImage::Open`
  sets `Track::RawLost` (334's `OutsideImage`, renamed) for such a track unless it is a Mode 2 Form 2 stream:
  `SalIsoForm2SectorsToCheck` (`src/common/salisotrack.h`) gives sectors 16..31 within the track and the
  file (none when sector 16 is not in the track), and each must pass `SalIsoSectorIsForm2` (2352+: sync,
  mode byte 2; 2336: no sync; a valid CD-ROM XA subheader - equal copies, channel < 32, at most one of
  data / audio / video - with the Form 2 bit); 334's `SalIsoTrackMarksListing` marks it in every listing
  path. No UI string. Traps: three reviewers stopped mid-probe without a report (the registry restored from
  `%TEMP%\tc335_backup.reg` twice), their partial work found three holes in turn - a 2336-byte sector
  overwritten with 0xFF / text (review 1), UTF-16 text starting with spaces forms a valid subheader
  (review 2: the 16-sector window), a 10-sector damaged track before a stream read the stream's sectors
  (review 3: sector 16 inside the track); clang-format with an empty `--lines` list reformatted all of
  `saltests.cpp` (restored from HEAD); a Bash here-document again collapsed a probe edit's backslashes
  (an assert stopped it); the maintainer started the installed program during the last probe (registry
  state saved for them). Limits: a fill forming valid Form 2 subheaders in all of sectors 16..31 passes; a
  Video CD stream with a zero-filled sector near its start keeps the image; a Form 2 track no listed file
  covers is still deleted (Inbox `iso-plug-in-a-form-2-track-that-no-listed-file-covers-is`); Video CD
  MPEG files may extract cut to 2048 bytes a sector (Inbox
  `iso-plug-in-video-cd-mpeg-files-in-form-2-sectors-may`); NRG ETNF modes 0x05 / 0x06, ETN2 ends and
  multi-session CCD splits are read wrongly (Inbox `iso-plug-in-nrg-etnf-etn2-and-multi-session-ccd-track-tables`);
  no physical-disc dump tried (person step `check-feature-335-with-real-nrg-and-clonecd-dumps-of-video`).
  From backlog item `iso-plug-in-a-data-track-in-which-no-file-system-is-found`. Probe `iso335_probe`
  (seeds 334's `mkimg334.sh`, NRG images by `img335.py`, CloneCD by `ccd335.py`) on main 10 / 4 -> 32 / 0
  (16 RUN rows; reviews added M-FF-F1, M-TXT-F1, C-VCD, C-NOFS-M1, C-NOFS-F1, M-U16-F1, M-U16S-F1,
  C-VCDREAL, S-SHORT, each failing on the build before its fix); reviewer 3's real vcdimager VCD / SVCD
  (CCD, NRG) still deleted; 322 18 / 0, 329 14 / 0, 330 30 / 0, 333 20 / 0, 334 23 / 1 (S-RAW kept - the
  intended change); saltests 28,425 -> 28,565 / 0 (`TestIsoSectorForm2_335`; mutants always / never Form 2
  fail 9 / 7, no track-end clamp 6, one sector 12); refute-first reviews: 1-3 stopped (partial work, one
  MUST-level hole each, fixed), 4 (no MUST; SHOULD the window as a tested rule - fixed; SHOULD a Form 2
  track no file covers - Inbox).
- 336-uniso-form2-uncovered: a disc image (NRG, CCD/IMG) with a Mode 2 Form 2 stream track (335: no file
  system, sectors 16..31 Form 2 - a Video CD's MPEG track) that no listed file refers to (a stream in a
  session of its own, a Video CD whose directory lost its AVSEQnn entries) listed nothing and was not
  marked - Unpack with "Delete archive after unpacking" deleted the image with the stream - now
  `CISOImage::ListImage` = `ListTracks` + `MarkUncoveredStreams`: when a track is `Track::Form2Stream`
  (set in `Open` to `!outside && form2`), the listed tree is walked without recursion and each ISO 9660
  file of more than zero bytes covers the track its start extent maps to by the unpack's own rule
  (`SalIsoTrackOfExtent`, which `GetTrackFromExtent` now calls; `SalIsoNoteFileStart` in
  `src/common/salisotrack.h`); an uncovered stream marks `ListingLeftOut` (`SalIsoStreamTrackMarksListing`)
  - a whole unpack fails, the image is kept. No UI string. Traps: the installed program ran at the start
  (probes refused until it exited); HFS+ / UDF `CFilePos::Extent` is not a disc address (only ISO 9660
  entries cover - review 1) and the unpack keeps the track in a BYTE (no track above 255 covers -
  review 2); a covered real Video CD's video files still extract cut to 2048 of 2324 bytes a sector and
  the image is deleted (review 1 measured 61,272 bytes lost on a vcdimager VCD - the cut is Inbox
  `iso-plug-in-video-cd-mpeg-files-in-form-2-sectors-may`, the interim choice decision
  `keep-video-cd-images-after-a-whole-unpack-until-their-video`); a Bash here-document again lost a
  fix-up's backslashes, and a clang-format call from PowerShell reformatted all of `saltests.cpp`
  (restored from HEAD). Limits: a file that starts in a stream covers it however little it holds (Inbox
  `iso-plug-in-a-file-covering-part-of-a-form-2-stream-lets-the`); 335's synthetic C-VCD / C-VCDREAL keep
  the image now (no file covers them). From backlog item
  `iso-plug-in-a-form-2-track-that-no-listed-file-covers-is`. Probe `iso336_probe` (335's rows + covered /
  uncovered stream images by `mkimg336.sh` / `img336.py`) with the mark disabled 36 / 6 -> 44 / 0, with
  "Session NN" folders off 6 / 0 (review 2's negative control on main fails MF-FORM2); real vcdimager VCD /
  SVCD (335 reviewer 3's `rev335c_probe`) 10 / 0; 322 18 / 0, 329 14 / 0, 330 30 / 0, 333 20 / 0, 334 23 / 1
  (S-RAW, 335's intended change); saltests 28,565 -> 28,602 / 0 (`TestIsoStreamCovered_336`; mutants
  coverage ignored / empty files cover fail 3 / 2); refute-first reviews: 1 (MUST the pre-existing Video
  CD cut - out of scope, decision item; SHOULD content check, NOTE ISO 9660 only - fixed), 2 (no MUST;
  NOTEs fixed or Inbox).
- 337-uniso-form2-partial: a disc image (NRG, CCD/IMG) whose Video CD-like Form 2 stream track a listed
  file starts in but covers only in part (a damaged or crafted `AVSEQ01.DAT` record shorter than its
  stream) was deleted by Unpack with "Delete archive after unpacking" with the rest of the stream - 336
  counted any file starting in the stream as covering it - now the stream counts as covered only when every
  sector no listed file extracts whole is an empty Form 2 sector (2324 zero bytes, read whole) and there are
  at most 300 of them (`SAL_ISO_STREAM_GAP_SECTORS`; more mark without reading); otherwise the listing is
  marked incomplete and the image kept. Measured on the real vcdimager VCD / SVCD images of 335's reviewer
  3: each `AVSEQnn` file starts at INDEX 01 and leaves 150 empty sectors (the next pregap / the post-gap) -
  a count tolerance could not separate that from 336's synthetic streams (64 data sectors, files of 1 or 8),
  the content can. Rules in `salisotrack.h` (`SalIsoFileStartTrack`, `SalIsoStreamTrackSectors`,
  `SalIsoFileSectorSpan` floor(size / 2048) - review 1: the unpack writes only size % 2048 bytes of the
  last sector -, span merge / uncovered / next gap, Form 2 payload offset / emptiness, `SalIsoStreamGapsMark`);
  the track's sectors include a part-stored last sector (review 1: its short read marks) and fail closed on
  a wrong track-table end - extended to the next track's start, the last track to the image's data end
  (`CISOImage::ImageDataEnd`: an NRG image's chunk offset from `ReadNRGRoot`, review 2). Traps: 336's
  "covered" probe rows covered 8 of 64 data sectors - they keep the image now (verdicts changed on
  purpose); `rev335c_probe.ps1` needs `-Lib` (without it PowerShell waited for input on the hidden desktop -
  probes since run `-NonInteractive`); two reviewer agents ended with the session without a report (the
  run's turn ended) - review 2 ran in the foreground. Limits: the 2048-byte cut of Video CD files (decision
  `keep-video-cd-images-after-a-whole-unpack-until-their-video`) is unchanged; a skipped file still lets a
  whole unpack succeed (Inbox `iso-plug-in-a-whole-unpack-counts-a-skipped-file-as-success`); other
  authoring tools' non-zero gap filling keeps the image (fails closed). From backlog item
  `iso-plug-in-a-file-covering-part-of-a-form-2-stream-lets-the`. Probe `iso337_probe` (336's and 335's rows
  + partial / full / gap / tail / byte / truncated / middle-gap / overlap / two-stream / too-small-last-end
  images by `img337.py`) with the gap check disabled 15 / 5, the review rows on the earlier code 6 / 2 and
  12 / 2 -> 74 / 0, folders off 8 / 0; real vcdimager VCD / SVCD 10 / 0; 334 23 / 1 (S-RAW, 335's intended
  change); saltests 28,602 -> 28,693 / 0 (`TestIsoStreamPartial_337`; mutant gaps' content ignored fails 5);
  refute-first reviews: 1 (MUST partial last sector counted, SHOULD part-stored sector dropped - fixed), 2
  (no MUST; SHOULD too-small last end - fixed; its rows added; skip-on-error -> Inbox).
- 338-uniso-skip-fails-unpack: a whole Unpack (Alt+F9) of a disc image counted as successful unless the user
  cancelled - a file skipped after a read error (Skip, Skip all), a file that could not be created or whose
  overwrite question was answered Skip, a folder that could not be created, and a damaged directory listing
  two files of one name (the core's `AddFile` keeps both; the second was written over the first) - and
  "Delete archive after unpacking" deleted the image with the only copy of what was not extracted; after Skip
  all (or an overwrite answered All, which sets bits of the same `silent` mask) later read errors showed no box
  and the readers returned `UNPACK_OK` for the deleted part file - now each reader ends with
  `SalIsoFileUnpackResult(ret, bFileComplete)` (iso9660 / rawfs / udf / xdvdfs / hfs; HFS+ also: extents
  ending before the size, a listed non-file record), `ExtractAllItems` keeps a `CSalIsoWholeUnpackTally`
  (any result but OK, a folder `UnpackDir` did not create, Cancel) and remembers the files it wrote by the
  file system's identity (`CSalIsoWrittenFiles`: both `salsamefile.h` keys in an `unordered_set`; an existing
  target that is one of them, written over, sets `WroteOverOwn`; a written file without a usable id, an
  identity not read or no memory fail closed), and `UnpackWholeArchive` succeeds only by
  `SalIsoWholeUnpackSucceeded` (`src/common/salisounpack.h`). Boxes and texts unchanged, no UI string; Copy
  (F5) unchanged. Traps: R-SKIPALL could not prove the readers' silent path (its first file is a Skip) - row
  R-SILENT (overwrite All, then a silent read error) does, and fails with that rule alone mutated; O-YES never
  asks the written set (the set is empty at top.txt) - review 1's REUNPACK is the real identity control; Bash
  here-documents again collapsed backslashes (a Python docstring, a fix-log line - fixed with the editor).
  Limits: no message says why the image was kept; an 8.3 short-name clash or a folder outside the mask that
  cannot be created keeps the image (fails closed); only the ISO 9660 reader is driven by the probe; HFS+
  compressed / resource-fork-only files still extract empty and count as done (Inbox
  `iso-plug-in-an-hfs-file-whose-data-is-compressed-or-only-in`), multi-extent files over 4 GiB extract
  wrong (Inbox `iso-plug-in-an-iso-9660-file-over-4-gib-stored-in-several`), Cancel in "Error Creating
  Directory" does not stop the unpack (Inbox `iso-plug-in-cancel-in-the-error-creating-directory-box-does`),
  a UDF file whose track does not open stays partly written (Inbox
  `iso-plug-in-a-udf-file-whose-track-does-not-open-is-left`). From backlog item
  `iso-plug-in-a-whole-unpack-counts-a-skipped-file-as-success`. Probe `iso338_probe` (plain ISO 9660 seed by
  `mkimg338.sh`, damaged copies by `img338.py`) on main 10 / 6 -> 24 / 0 (12 RUN rows; R-SILENT and review
  1's REUNPACK / HARDLINK / TWINS-ALL added; negative controls: both rules mutated 10 / 6, readers' rule alone
  R-SILENT FAIL, reviewer's main build 15 / 9); 330 30 / 0, 337 74 / 0; saltests 28,693 -> 28,740 / 0
  (`TestIsoWholeUnpack_338`; the two rules mutated fail 5); refute-first review 1: no MUST, two SHOULD (to
  Inbox), NOTEs (header comment corrected, rows ported, two pre-existing defects to Inbox).
- 339-uniso-hfs-fork-content: an HFS+ file of a disc image whose content is not in its data fork - HFS+
  compressed (macOS decmpfs: the data in the resource fork or in an attribute, the data fork empty) or only in
  its resource fork (a custom icon "Icon\r", classic Mac files) - was written by the ISO plug-in as an empty file
  counted as extracted whole; Unpack with "Delete archive after unpacking" then deleted the image with the
  file's only content - now `SalHfsFileContentKind` (`src/common/salhfscatalog.h`) reads the file record:
  `UF_COMPRESSED` (0x20, BSD owner flags, byte 41) when the file mode's type bits are not 0 (TN1150:
  uninitialised BSD information, Mac OS 9) -> compressed; else an empty data fork beside a non-empty resource
  fork -> resource fork only; `CHFS::UnpackFile` refuses such a file before it creates anything: an "Error"
  box (`DialogError`, Skip / Skip all / Cancel) with one of two new texts (1062, 1063; silent after Skip all
  or another "All" of the operation), `UNPACK_ERROR` / `UNPACK_CANCEL` - 338's tally fails the whole unpack,
  the image is kept. No decompression (several methods, the attribute B-tree is not loaded). Traps: the
  error dialog's file-name field is a `CStaticText` whose text the probe cannot read (the first after-run
  failed only on the box regex - matched by caption and message now); a PowerShell mutant writer added a
  second BOM (the mutants did not build - fixed the writer); a Bash here-document again collapsed a probe
  edit's backslashes (an assert stopped it, edited with the editor). Limits: a file with a resource fork
  beside a non-empty data fork still extracts its data fork only and the image is deleted (decision
  `iso-plug-in-an-hfs-file-with-data-and-a-resource-fork-loses`); the listed size stays the data fork's;
  the flag with file mode 0 and both forks empty (crafted only) extracts empty; no Mac-made image tried
  (person step `check-feature-339-with-a-mac-made-hfs-image-holding`). From backlog item
  `iso-plug-in-an-hfs-file-whose-data-is-compressed-or-only-in`. Probe `iso339_probe` (seed 332's
  `mkimg332.sh`, crafted records by `img339.py`) on main 12 / 6 -> 20 / 0 (10 RUN rows; H-EXIST added by
  analyze); reviewer's negative control (uniso.spl of the commit before the fix) 12 / 8; 332 16 / 0, 333
  20 / 0; saltests 28,740 -> 28,761 / 0 (`TestHfsFileContent339`; mutants flag never read 5, mode check
  dropped 3, resource rule dropped 4, byte 40 6, low size half 1); translations 2 texts x 8 languages
  (DeepL 1,936 characters, pins cs / sk / de / es for the module's "will not be extracted"); refute-first
  review 1: no MUST, SHOULD the Mac person step (created), NOTEs accepted.
- 340-nrg-session-count: an NRG (Nero) image of two or more sessions listed with "Session NN" folders (the
  default) took each session's track count from its SINF chunk unchecked: counts above the tracks left
  walked `CISOImage::ListTracks` past the track table (Debug "Index is out of range (index = 2, Count =
  2)", Release a read past the array), and a count of 2^31+ stored in `TDirectArray<int>` became negative
  (index -1, or the next session's track silently skipped) - now `SalIsoSessionTracks`
  (`src/common/salisotrack.h`) gives a session at most the tracks left from where the previous one ended,
  the count read unsigned and compared in 64 bits; a count that does not fit marks the listing incomplete
  (328's `ListingLeftOut`: a whole unpack fails, the image is kept), no box, no UI string. Traps: the item
  named `ListImage` - the loop had moved to `ListTracks` (334); a Python edit of the header wrote LF
  endings (restored to CRLF before the build); 335's probe now gives 28 / 4 - its four Form 2 stream rows
  changed on purpose by 336, not by this feature (all 334 / 335 images' counts fit). Limits: the View (F3)
  information `CISOImage::DumpInfo` reads `Session[Session.Count]` when the counts add up to fewer tracks
  (Inbox `iso-plug-in-the-image-information-of-an-nrg-image-reads-past`); Release not driven; no real
  Nero image with damaged counts. From backlog item
  `iso-plug-in-an-nrg-session-count-above-the-image-s-tracks`. Probe `iso340_probe` (334's `mkimg334.sh`
  seeds, `img340.py` NRG images with chosen SINF counts) 5 / 9 -> 14 / 0; mutants: no bound -> saltests
  18 failed, never marking -> saltests 16 failed and the probe's five damaged rows delete the image; 334
  23 / 1, 335 28 / 4 (recorded intended changes); saltests 28,761 -> 28,807 / 0
  (`TestIsoSessionTracks_340`); refute-first review 1: no MUST / SHOULD - its build of
  the code before the fix gives 5 / 9 on the probe; NOTEs on `readSINF` / `readETN2` chunk sizes to Inbox
  `iso-plug-in-nrg-sinf-and-etn2-chunks-are-read-without-regard`.
- 341-ftp-upload-cache-alias: an FTP upload to a server opened under one name (`localhost`) did not
  learn of changes made under another name of it (`127.0.0.1`, a name and its address): the upload
  listing cache is keyed by the host as typed (`FindServer`, `StrICmp`), so a Quick Rename `a.txt` ->
  `b.txt` in a panel at 127.0.0.1 let upload 2 to localhost `STOR b.txt` without the overwrite
  question (measured, data loss; also a store through one name then an upload through the other).
  Now every change report (`ReportCreateDirs` / `Rename` / `Delete` / `StoreFile` /
  `FileUploaded` / `UnknownChange`) calls `CUploadListingCache::InvalidateOtherNamesOfServer`
  (`operats9.cpp`): every entry of the same user and port under another host invalidates all its
  listings, and the change is stamped (`StampChange`, `ChangeStamps`, bound 1,000 names, low
  memory or the bound -> `ChangeStampsLost`, fails closed); `AddOrUpdateListing` refuses a panel
  listing that started before a stamp of another host (`ChangedUnderOtherName`). Traps: the first
  design remembered addresses from the plug-in's own lookups and kept names with known disjoint
  addresses apart - review 1 showed one server answering on 127.0.0.1 and 127.0.0.2 (the client
  cannot tell; the item's *Expected* and 098 decide: maybe the same server); review 2 found the
  panel seed (`fs5.cpp`) bringing a stale listing back after the fan-out (the panel is refreshed
  only by its own host's notifications) -> the stamps. Three review-3 attempts were killed by
  `claude -p`'s 10-minute background-task ceiling (the loop's fix, 247 amended 2026-10-24); one
  left the product key changed (restored from its backup, hash identical). Limits: uploads under
  two names with the same user and port list again after each other's changes (also of two
  servers); another user / port of one server, the panel refresh and the opened-file lock under
  two names -> Inbox. From backlog item
  `ftp-an-upload-to-a-server-named-another-way-localhost-vs-127`. Probe `ftp341_probe.ps1` 4 / 2 on
  `main` -> 12 / 0 (mutants: fan-out off 4 rows FAIL, stamps off SEED-ALIAS FAIL); 323's
  `ftp302_probe.ps1` 16 / 0; review 3's in-flight STOR rows 4 / 0; three refute-first reviews
  (MUST 1, MUST 1, none).
- 342-backlog-agent-traces: the backlog loop's run output now follows the format of the
  reference project `2026_demo_ai_chatbot` (its feature 003): one folder per run (item or
  auto-triage) `.agent-traces/<YYYYMMDD-HHMMSS>-claude-<slug|triage>/` with `trace.jsonl`
  (claude's stream unchanged plus a `backlog_loop.attempt` separator line before every
  attempt), `stderr.log` (a header per attempt), `meta.json` (outcome, feature and branch from
  `RUNS.md`, the run's commits, every attempt with its ending; replaced atomically), and one line
  per ended run in `.agent-traces/index.jsonl`. Ignored by git, never deleted by the loop (the
  newest-100 pruning is gone); `bin/backlog-loop.sh status` shows the run's folder and the total
  size. Input for a future eval system. Format: `contracts/traces.md` (`tools/backlog/traces.py`).
  Two commands in `bin/`: `bin/backlog.sh` runs the backlog tool (`BL = bin/backlog.sh` in the
  skills; `python tools/backlog/backlog.py` is no longer documented) and `bin/backlog-loop.sh` is
  the loop. An old loop word typed into `bin/backlog.sh` is the tool's usage error (exit 2, nothing
  written; the maintainer chose no alias). The first `start` moved the 142 old run logs (95
  item runs, 47 triages, 547 MB) into the new layout once (copy, byte compare, rename from
  `.part`, then delete; marker `imported.json`); done on this repository and verified against a
  copy. Traps:
  - claude writes straight into the trace file (`Popen(stdout=file)`), so the separator is written
    through the same handle **before** `Popen`, and the verdict's offsets are taken after it; the
    verdict never reads the separator.
  - `system/init` repeats at every turn of one claude process (after a wakeup or a task
    notification): the old logs do not show where an attempt began, so imported runs say
    `attempts: null`, not a count.
  - A run's commits are those after `base` (HEAD at its start) whose subject starts with `[NNN]` or
    `backlog: <slug> ` (triage: `backlog: auto-triage`); with time windows, two triages seconds
    apart took each other's commit.
  - A pending `run.json` in phase `failed` / `lost` moves with the old logs (it is only ever
    dropped); skipping it, as the plan said, would have stranded the 341 run's log for good.
  - Measured and not taken over from the reference: a lost session is already in claude's stderr
    (2.1.310 writes it to stderr and `result.errors`), the one real usage limit carried
    `resetsAt` in its rate event, and a silence timeout would kill reviewers that legitimately
    wait up to 2 hours. Not taken over either: Codex, `.cmd` twins, a read-only reviewer agent,
    a `Backlog-Item:` trailer.
- 343-semver-settings-root: the configuration root is version-free - `HKCU\Software\Tandem
  Commander\Settings` (was `…\0.1`, named after the version line, which made `release.py` refuse
  any MINOR step: `line-change`) - and releases follow SemVer (rule once in `backlog/RELEASE.md`
  *Version numbering*; `release.py` warns `version-step` / `patch-kind`; work collects under
  `## [Unreleased]`; constitution 4.1.0). `MigrateConfigurationRoot` (`mainwnd2.cpp`) runs first in
  `WinMainBody`, under `LoadSaveToRegistryMutex`: decision `salcfgmigrate.h` (tri-state probes - an
  unreadable key is never absent; `scmaUseNew` / `Migrate` / `Fresh` / `UseLegacy`); raw
  `RegCopyTreeW` into `Settings.migrating.63A7CD13` (+ the old backup into
  `Settings.backup.migrating.63A7CD13`), recursive compare, then leftovers removed and
  `RegRenameKey` - all or nothing; the parent key records `Moved To Settings` (a later deleted
  `Settings` is a reset, never refilled). The old key is only read and never deleted (maintainer:
  keep it as the user's backup, option A). A failed move / unreadable old root / a running
  fallback session: the session runs on `0.1` (`SalamanderConfigurationRoots[0]` re-pointed,
  mutex `Global\TandemCommanderLegacyCfgSession_<SID>` held, taken under the registry mutex),
  `IDS_CFGMIGRATE_FAILED` once the main window is free (not when another session already runs on
  0.1). Import of a 0.1.x `.reg` maps its key lines
  (`SalRegMapLegacyRoot`, `Parse(..., legacyRoot)`, heap buffer). Crash report names dotted
  (`TC0.2.0X64-…`). Traps:
  - The upstream upgrade chain (`FindLatestConfiguration` with a second root) would have shown a
    dialog and loaded the old key through load/save (lossy) and can delete configurations - not
    used; the root list stays one entry.
  - Review 1 (MUST): `RegOpenKeyEx` failing for any reason was "absent" - with `0.1` present the
    clean-up `SHDeleteKeyW`'d the user's `Settings`; also an unreadable `0.1` was abandoned, a second
    start moved under a fallback session, a deleted `Settings` was refilled. All reproduced on the
    pre-fix build (negative control) - rows DENY-NEW, RESET, SESSION.
  - Probes: the shared `fix_probe_lib.ps1` backs up the parent key (covers both roots); its
    `Set-Config` gates on `Settings\Configuration`, so on a machine that has not moved yet it set
    nothing and the program moved the maintainer's Czech configuration - `Backup-Reg` now copies
    `0.1` to `Settings` after the backup (restored with it). 272 literal / variable `\0.1` forms in
    122 older probe scripts switched; stand-alone probes 079-177 with their own backup do not copy.
  - Comparing the moved tree while the program runs sees the new build's own writes
    (`Plugins.ver Version`): Debug seam `exit-after-move` (`TC_CFGMIGRATE_FAIL_AT`, also `copy`,
    `compare`, `rename`, `kill-after-copy`).
  - A row run alone on an empty registry meets 245's import offer and End-Row answers Yes: the
    wizard wrote a backup into `%APPDATA%\Tandem Commander\Settings backups` (deleted again).
  - Every probe that names the key copies `0.1` to `Settings` after its own backup (stand-alone
    079-177 too; 079 / 084 fixtures that want a fresh configuration delete `0.1` with `Settings`).
  - `release.py` took older features cited as references in `[Unreleased]` ("(feature 125)") for
    the release's range: `release_features` keeps those above the previous release's newest one.
  Going back to 0.1.x after the update is not supported (the maintainer); a 0.2.0 export does not
  import into 0.1.x. Nothing was left in the backlog (the maintainer: finish and close). Probe
  `cfgroot343_probe.ps1` 38 / 0 Debug, 14 / 0 Release (seam-free rows); pre-change build BASIC,
  IMP-LEGACY FAIL; pre-review-fix build RESET, DENY-NEW, SESSION FAIL; regressions 241, 263 and the
  older probes of the closing pass; saltests 28,953 / 0; `test_release.py` 46 / 0; two refute-first
  reviews (MUST 1 + SHOULD 3, then SHOULD 1 - all fixed).
- 344-backlog-web-app: a localhost web app `tools/backlog-app/` (Node 24 + TypeScript; Hono on
  `127.0.0.1`, React 19 / Vite 8 / Tailwind 4, zod schemas shared by both sides), started by
  `bin/start-backlog-app.sh`, steers development through the backlog: browse, filter (query
  language in the address), triage, reorder, edit, close, decide, bulk changes; watch the loop and
  the running item live, start / pause / resume / stop / hard-stop it, run one chosen item; run
  history with transcripts, feature records, release readiness (no publish action); Claude jobs
  that propose (draft, ask, placement check, verify) and write nothing until accepted. It changes
  nothing by itself: `bin/backlog.sh` with texts on stdin (`--input-json -`), `bin/backlog-loop.sh`
  for the loop (its own console window, never hosted). Changes go to a change tray (undo newest,
  commit `backlog(app): ...` of `backlog/` paths, auto-committed before a loop start / resume);
  the edit lock `.git/tandem-backlog-edit.lock` holds the loop's next run, and the write gate keeps
  the app read-only while a run holds the run lock, the loop runs unpaused or stopped answering,
  HEAD is not `main`, or a merge is open. Tool additions: `backlog.py` `board` / `show` / `check` /
  `legend --json`, `--ref main`, `--input-json`, `--json` results with written files, `reorder`,
  `body`, `step`, `decide`, `reply`, `set --position`; `loop.py` `kill`, `start --new-window` /
  `--item`, edit-lock precheck, `loop.log`, `last.json`. Security: Host allow-list, Origin /
  Sec-Fetch-Site, per-start token through a single-use start code, CSP, manifest-only static files,
  the state folder `.git/tandem-backlog-app/` restricted to the user. Traps:
  - Reading a file the loop replaces atomically (`loop.json`, `meta.json`, the lock) in a tight
    loop makes its `os.replace` fail (WinError 5, measured): the app reads only append-only
    `trace.jsonl` of a live run (open-read-close), `meta.json` only of a run with an index line
    (the loop appends it after the final `meta.json`), and the loop's files only through
    `loop.py status --json`.
  - During a run the board is read from `main`'s git objects (`--ref main`): the working tree is
    on the run's branch and its backlog files are being written.
  - A gate check after taking the edit lock must use a loop state polled after the lock
    (`LoopMonitor.fresh`), and a change must answer only once the read model shows it
    (`ReadModel.fresh`) - otherwise an undo followed by a reorder was refused as changed underneath.
  - Inside `.git` the state folder inherits the repository's ACL (on a data drive: every signed-in
    user may modify): restricted with `icacls` at every start; without it the launcher secret is off.
  - `start --new-window` makes the loop a child of the waiting command: `taskkill /T` at the app's
    shutdown would kill it (`keepDescendants`).
  - TypeDoc's `notDocumented` validation reported nothing for an undocumented export (negative
    control): the documentation gate is ESLint `jsdoc` + `tsdoc`.
  - Node 24 type stripping forbids TypeScript parameter properties (`erasableSyntaxOnly`).
  Evidence: 278 unit / API tests, 26 Playwright tests on Edge (real tools, real loop, fake
  claude, hidden window), 22 / 22 mutations caught, soak of 20 runs undisturbed, live trace lines within 1.5 s over 20 minutes (SC-004 asks for
  2 hours - stopped early), task progress within 3 s,
  508 items filtered in 3-23 ms, first start 17.8 s / later 1.0 s; Q1 on a clone of the real
  repository equal to `list --json`. One refute-first review (3 MUST, 4 SHOULD, 6 NOTE - fixed;
  one note to the Inbox: `run-lock-update-release-no-retry`). Owed to a person:
  `backlog-app-morning-on-real-repo` (SC-002 and one visible `--new-window` start).
- 345-ftp-upload-cache-user-port: an FTP upload running as another user of a server (`ftp://v@...`
  next to a panel as `u`, two accounts sharing folders) or through another port of it (21 and a
  forwarded 2121) still trusted its cached listing after a change made in the panel: a Quick
  Rename `a.txt` -> `b.txt` let the next upload `STOR b.txt` without the overwrite question, and an
  upload into the panel trusted the panel's listing taken before a file was stored as the other
  user / port (measured on `main`: 5 rows, data loss). 341 had taken only another host name with
  the same user and port as maybe the same server. Now every other connection (host, user or port
  differs) is maybe the same server: `CUploadListingCache::InvalidateOtherNamesOfServer`
  (`operats9.cpp`) invalidates every entry except the reporting connection's own, and
  `ChangedUnderOtherName` refuses a panel listing started before a change stamped under any other
  connection; "own" is one helper, `SameIdentity` (the old `FindServer` rule: host `StrICmp`, user
  exact with `anonymous` = no user, port). Traps: the item's middle way (only the same host name
  with another user or port) would keep losing data with another user at another name of the same
  server (row ALL-REN), because 341 already treats any other name as maybe the same server.
  Limits: uploads under two connections - also to unrelated servers - list again after each
  other's changes, and an in-progress listing of a large folder is restarted for as long as the
  other upload keeps storing files (a stall while it runs, never a lost question; review 1 by
  reading) -> Inbox decision `ftp-two-uploads-under-different-connections-can-stall-each`. From
  backlog item `ftp-upload-cache-other-user-or-port-of-one-server`. Probe `ftp345_probe.ps1`
  11 / 5 on `main` -> 16 / 0 (review 1's partial mutants: each half reverted fails its own rows);
  341's `ftp341_probe.ps1` 12 / 0, 323's `ftp302_probe.ps1` 16 / 0; one refute-first review
  (MUST 0, SHOULD 1 - documented, NOTE 3).
- 346-shift-f6-inplace-rename: keyboard users could rename only through the Rename dialog (F2) -
  the in-place edit over the name (Quick Rename window) opened only on a slow click; Shift+F6 did
  nothing. Now Shift+F6 in a panel and Files > *Rename in Place* (`CM_QUICKRENAMEINPLACE`) open it
  on the focused item: the revived upstream `QuickRenameOnIndex` (caret into view, the cell's label
  rectangle from `CFilesBox::GetIndex`, then the unchanged `QuickRenameBegin`) - same selection,
  same refusals, same plug-in FS stages as the click; nothing on `..`, in archives or an FS without
  `FS_SERVICE_QUICKRENAME`. The key is checked in `OnSysKeyDown` after the plug-in hot keys
  (`salrenamekey.h`); `IsSalHotKey` reserves Shift+F6, `IsSalHotKeyKeptAtLoad` keeps an old binding.
  Traps: `CPlugins::QueryHotKey` upper-cases the virtual key through the character table, so an
  F-key is looked up as a letter (F6 = U): a plug-in binding of Shift+F6 never ran, and Ctrl+Shift+F6
  sent past the accelerator opens Undelete (Ctrl+Shift+U) -> Inbox
  `plug-in-hot-keys-on-f-keys-never-run-f-keys-run-commands`; a probe's `$r` shadows its `$R`
  (PowerShell names are case-insensitive, callees see the caller's variables). New context-help
  alias in `help/src/salamand.hhp` (review). From backlog item
  `shift-f6-renames-the-focused-item-in-place-without-the`. Probe `rip346_probe` 6 FAIL "no edit"
  on `main` -> 13 / 0; saltests +20; one refute-first review (MUST 0, SHOULD 1 fixed, NOTE 5).
  Owed to a person: `check-shift-f6-rename-in-place-with-a-real-keyboard-and-an`.
- 347-ftp-lock-two-names: two FTP uploads of one server file under two names of the server
  (`localhost` and `127.0.0.1`, same user and port) stored it at the same time: the opened-file lock
  (`FTPOpenedFiles`) told servers apart by the typed host, so both STOR ran, both operations ended
  "(100 %)" and the first upload's file was replaced without a question (measured on `main`). Now
  `CFTPOpenedFile::IsSameFile` (`operats9.cpp`) no longer compares the host: the same user, port,
  path and name under any host name are maybe the same file (341's rule - addresses prove nothing);
  the second access is refused as before ("Target File Is Locked By Another Operation", Retry).
  Cost: two different servers with the same user, port, folder and file name refuse each other's
  conflicting access while one runs (the refused item needs a manual Retry; two reads still run
  together). Traps: with the file already on the server the listing cache asks the overwrite
  question first and the lock is never reached - the probe's server (`ftpmini_hold.py`) holds a
  STOR before creating the file; the first verdict passed even if upload 2 never ran (review).
  Limits: another user or port of one server still stores one file twice at once (measured, row
  OTHER-USER) -> Inbox `ftp-two-uploads-as-another-user-or-port-of-one-server-can`; the existence
  check runs before the lock (by reading) -> Inbox
  `ftp-an-upload-that-ends-between-another-upload-s-existence`. From backlog item
  `ftp-opened-file-lock-two-names-of-one-server`. Probe `ftp347_probe.ps1` 5 / 1 on `main` -> 6 / 0
  (reviewer's negative control: the old `ftp.spl` alone fails ALIAS-LOCK); 341's 12 / 0, 345's
  16 / 0; one refute-first review (MUST 0, SHOULD 2 done, NOTE 3).
- 348-ftp-lock-user-port: two FTP uploads of one server file as two users of the server (`ftp://v@...`
  next to a panel as `u`, two accounts sharing a folder) or through two of its ports (a forwarded
  port) stored it at the same time: the opened-file lock (`FTPOpenedFiles`) still told connections
  apart by user and port after 347 dropped the host, so both STOR ran and the first upload's file
  was replaced without a question (measured on `main`: rows OTHER-USER, OTHER-PORT, ALL-OTHER).
  Now `CFTPOpenedFile::IsSameFile` (`operats9.cpp`) compares only the server path
  (`FTPIsTheSameServerPath`) and the name (the server type's case rule) - every other connection is
  maybe the same server (345's rule for the upload listing cache); the second conflicting access is
  refused as before ("Target File Is Locked By Another Operation", Retry). Cost: a conflicting
  access to a file of the same server path and name on any other connection - also an unrelated
  server or account (`/index.html`, chrooted accounts) - is refused while the first one runs (the
  refused item needs a manual Retry; two reads still run together). Traps: a forwarded port needs
  one test server listening on two ports with one log (`ftpmini_hold2.py`), two server processes
  would give two logs with two clocks. Limits: a shared folder seen at two different absolute
  paths (per-account chroot, a server symbolic link) is still two files to the lock - no client
  rule can see it (review). From backlog item
  `ftp-two-uploads-as-another-user-or-port-of-one-server-can`. Probe `ftp348_probe.ps1` 7 / 3 on
  `main` -> 10 / 0; 341's 12 / 0, 345's 16 / 0, 347's 6 / 0 (its OTHER-USER facts now 1 STOR,
  0 overlapping, 'UP1'); one refute-first review (MUST 0, SHOULD 2 done,
  NOTE 3; its negative control: the old `ftp.spl` alone fails the three rows).
- 349-uniso-hfs-folder-order: a disc image whose HFS+ part holds a folder made first and moved (on a
  Mac) into a newer folder listed that folder's contents at the root of `HFS (...)` and Copy / Unpack
  wrote them there - the catalog is sorted by parent ID, the moved folder keeps its lower ID, so its
  contents come before its own record and the reader put a record whose folder it had not listed yet
  at the root; the contents of a folder 329 then left out were already listed at the root too (measured:
  `a.txt`, `sub/s.txt`, `b.txt`, `k.txt`, `kd/kd.txt` at the root; a damaged loop of parents misplaced
  files and the image was deleted). Now `CHFS::ListDirectory` collects the folder records first and,
  before it takes a record, takes the folders above it not taken yet, outermost first
  (`CSalHfsFolderOrder`, `src/common/salisonamefit.h`; the old loop body is `CHFS::ListRecord`,
  unchanged) - every entry lands in its folder, a left-out folder's subtree stays out; a loop of parents
  leaves its folders out with their subtrees and marks the listing incomplete (a whole unpack fails, the
  image is kept), no message. Traps: review 1's SHOULD - a damaged folder record carrying the root's
  reserved ID 2 (the root itself is not in the table when it is the volume label) was taken before every
  root record and swallowed the whole volume (image deleted); reserved IDs below 16 (TN1150) are not kept
  now, the class compares host-order IDs (`FromM32`); Bash here-documents collapsed backslashes twice
  (nothing written - asserts / a syntax error stopped them); xorriso's catalog had two leaf nodes and an
  index node, so `img349.py` re-lays all leaf records and rewrites the index keys. Limits: a parent that
  is no listed folder record (the root used as the label, metadata folders, damaged records, unknown
  IDs) still puts the record at the HFS+ root; no Mac-made image tried (person step
  `check-feature-349-with-a-mac-made-hfs-image-holding-a-moved`). From backlog item
  `iso-plug-in-an-hfs-folder-whose-id-is-lower-than-its-parent`. Probe `iso349_probe` (seed `mkimg349.sh`
  xorriso `-hfsplus`, copies by `img349.py`) on `main` 5 / 3 -> 10 / 0 (H-STRAY added by review 1);
  322 18 / 0, 329 14 / 0, 332 16 / 0, 333 20 / 0, 339 20 / 0; saltests 29,182 / 0
  (`TestHfsFolderOrder349`; mutants: no walk 17 failed, no loop guard 17, reserved rule removed 6);
  one refute-first review (MUST 0, SHOULD 1 fixed, NOTE 4; its negative control: uniso.spl before the
  fix 5 / 3).
- 350-nrg-cuex-bounds: opening an NRG (Nero) image whose CUEX chunk claimed fewer than 16 bytes, or more
  than the image held, made the ISO plug-in build one audio track from every 16 bytes up to the end of
  the file ((Size - 16) / 16 underflowed to 268 million in 32 bits; reads unchecked) - measured: a 96 MiB
  chunk after an 8-byte CUEX grew the program to 1036 MB, froze its window for 50 s and the image did
  not open; a CUEX chunk a few bytes longer than its entries shifted the next chunk header and the image
  did not open. Now `readCUEX` reads a chunk only when it lies within the image, takes only the whole
  16-byte units its size holds (`SalNrgCuexEntryCount`), never a track from a short read, continues
  right after the chunk, and skips a chunk larger than any disc's CUEX (2 + 99 x 100 records of 8
  bytes, `SalNrgCuexSizePlausible`) or one that would take the image past what all CUEX chunks of a
  disc give (4,950 + 99 tracks, `SalNrgCuexTotalPlausible`; `src/common/salnrgcdtext.h`). Traps: Nero's
  CUEX is 8-byte index records (lead-in, per track index 0 and 1..99, lead-out; one chunk a session -
  libmirage), which the reader pairs into 16-byte units - review 1's suggested 99-entry cap refused real
  discs with index points (2 tracks of index 1..99 = 100 units; review 2's MUST), and a per-chunk bound
  still let 1,270 chunks of the largest size build a track per 16 bytes (review 3: 1563 MB, 178 s);
  Bash here-documents turned `\b` into a backspace in the fix-log. Limits: the pairing gives extra
  tracks and wrong extent offsets with index points and opens odd-record chunks main refused (Inbox
  `iso-plug-in-nrg-cuex-index-records-are-paired-into-wrong`); the ETNF reader allocates the size its
  chunk claims (Inbox `iso-plug-in-an-nrg-etnf-chunk-claiming-a-huge-size`); a damaged image that uses
  up the track budget has its later genuine CUEX chunks skipped; crafted images only (real Nero layout
  per libmirage). From backlog item `iso-plug-in-an-nrg-cuex-chunk-under-16-bytes-makes-a-huge`. Probe
  `nrg350_probe` (images by `img350.py`) on `main` 5 / 3 (4 rows) -> 20 / 0 (10 rows; N-ZERO, N-SHORTNZ,
  N-INSIDE, N-IDX2, N-IDX20, N-MANY added by the reviews); 329's A-OPEN 2 / 0; saltests 29,182 -> 29,214
  / 0 (`TestNrgCuex350`; mutants: underflow 5 failed, remainder 5, 99-unit bound 3, loose total 3; no
  seek: probe N-ODD fails); four refute-first reviews (MUST 0 / 1 / 0 / 0 - the 99-unit bound; SHOULD
  1 / 1 / 1 / 0 all taken; the reviewers' negative controls: old `nrg.cpp` fails N-SHORT / N-PAST /
  N-ODD, 3b697c6d's fails N-MANY).
- 351-uniso-track-defaults: a CloneCD disc image (`.img` + `.ccd`) of a data disc often did not open in
  the Release build ("Unknown file format or not a valid ISO image", nothing extracted) - at random:
  the ISO plug-in's track record left its file-system type, mode, sector sizes, start, end and extent
  offset as the heap held them, and the CloneCD reader gave a type only to an audio track, so a Mode 1
  / Mode 2 data track was detected only when the heap's value happened to be neither "unknown" (often
  0 in Release) nor "audio"; a Nero CUEX track that no DAOX entry describes kept every field the heap
  held (detected at garbage bounds, or listed as audio of garbage size) - now `CISOImage::Track::Track()`
  gives every field a value (`fsUnknown`, `mNone`, zero sizes / bounds / extent), and the CloneCD
  reader maps `MODE=` by `SalIsoCcdTrackKind` (`src/common/salisotrack.h`: 0 audio, 1 / 2 data - typed
  `fsISO9660`, which `Open` detects and replaces, as the Nero reader's data tracks - anything else
  unknown); an undescribed Nero track stays unknown with zero bounds, never detected nor listed, and
  marks the listing (334). Traps: the Debug heap's 0xCD fill hid it (Debug passed every row, the item
  said "would show only in Release (not verified)" - measured: the 0.2.0 Release build failed 7 of 9
  CloneCD rows, main's plug-in in Release 6 / 9 and 3 / 9 in the reviewer's run); the "after" Release
  measurement built only `uniso.vcxproj` (Release x64, `OPENSAL_BUILD_DIR` under `%TEMP%`) into a copy of
  the 0.2.0 tree, so the measured tree stayed as it was; once the constructor gives `fsUnknown`, the
  defect is deterministic in Debug (mutant). Limits: a data NRG whose CUEX index points are paired into
  extra tracks (350's limit) now always marks its listing (the image kept - fail-safe); a `.ccd` entry's
  session number indexes the reader's arrays unchecked (heap corruption, an image deleted after a silent
  overrun) and unparsed rows still leave stack values (Inbox
  `iso-plug-in-a-clonecd-session-number-from-the-ccd-writes`); crafted images only. From backlog item
  `iso-plug-in-a-track-of-a-ccd-or-nrg-image-may-keep-an`. Probe `iso351_probe` (images by `img351.py` from
  334's `mkimg334.sh` seeds) on the 0.2.0 Release tree 23 / 7 (`-Repeat 3`), main's plug-in in Release
  24 / 6 -> the fix 30 / 0 in Release, 10 / 0 in Debug; Debug mutant without the CloneCD data type
  7 / 3; 334 23 / 1, 335 28 / 4 (Debug and Release), 350 20 / 0 as recorded; saltests 29,214 -> 29,226 / 0
  (`TestIsoCcdTrackKind_351`; a rule mutant fails 7); refute-first review 1: no MUST - its own Release
  builds fix 30 / 0, main 27 / 3, Release mutant 21 / 9; SHOULD the `.ccd` session index (pre-existing)
  -> Inbox; NOTEs taken.
- 352-uniso-ccd-session-bounds: a damaged or crafted CloneCD `.ccd` made the ISO plug-in write or read
  outside its tables - an `[Entry n]` naming session 0 wrote before the per-session tables (Debug: CRT
  heap corruption), session 200 far past them (silent; a whole Unpack then deleted the image), session
  257 became 1 through a byte; `[Session n]` sections and `INDEX 1 = 0` splits that disagree read past
  the split list (two sections, one split: "Index is out of range") or past the tables (one section, two
  splits); a row whose value did not parse (`MODE=x`, `MODE=` - a NULL into `sscanf`) or a row given
  twice while another was missing still counted, leaving stack values. Now the row values are read by
  `SalIsoCcdReadInt` (as `sscanf` read a valid value; no number or outside 32 bits fails) and each
  needed row must appear once and parse (`CSalIsoCcdFields`), every entry's session is checked against
  the sections before anything is built (`SalIsoCcdSessionIndex`, `int`), the sector-format loop runs
  over the splits and a split takes offsets only from an existing section (`SalIsoCcdSplitSection`,
  else 0) (`src/common/salisotrack.h`); a refused `.ccd` keeps the "Bad format of .CCD file" box and
  the plain detection, and marks the listing incomplete (`CCD::Refused`) - a whole unpack keeps the
  image; sections and splits that disagree open within bounds with the listing marked
  (`SalIsoCcdLayoutTrusted`); a missing `.ccd` is unchanged. No UI string. Traps: R-ABS and R-SPLIT were
  kept by 334's and 338's rules as well, so no row proved the layout mark until review 1's R-TWOSEC
  (two sections, one track holding the image); a Bash here-document turned `\n` of `"$s\noccd.img"` into
  a newline in the probe (fixed with the editor); the probe's first missing-`.ccd` condition expected
  one box, the plug-in shows it once per open. Limits: every real multi-session dump (absolute
  `INDEX 1`) is now kept by a whole unpack without a message (note added to
  `iso-plug-in-nrg-etnf-etn2-and-multi-session-ccd-track-tables`); a split without a section gets offset
  0, so R-SPLIT extracts nothing (main's Debug extracted session 1 only by a garbage offset); an image
  whose `.ccd` is missing still lists one session and can be deleted (Inbox
  `iso-plug-in-a-clonecd-image-without-its-ccd-lists-one`); crafted images only (person step
  `check-feature-352-with-real-clonecd-dumps-one-and-two`). From backlog item
  `iso-plug-in-a-clonecd-session-number-from-the-ccd-writes`. Probe `iso352_probe` (images by
  `img352.py` from 334's `mkimg334.sh` seeds) on main 8 / 10 (18 rows) -> 22 / 0 (22 rows; C-NOCCD
  after analyze, R-TWOSEC after review 1); mutant without the layout mark fails R-TWOSEC; 351 10 / 0,
  334 23 / 1 as recorded; saltests 29,226 -> 29,286 / 0 (`TestIsoCcdBounds_352`; mutant without the
  upper session bound fails 4); refute-first review 1: no MUST - its negative control main's uniso.spl
  10 / 10, mutant without both marks 15 / 5; SHOULD (no row proved the layout mark) taken; NOTEs taken
  or recorded.
- 353-uniso-noccd-sessions: a CloneCD disc image (`.img`) whose `.ccd` was missing (lost, renamed, not
  copied) was detected by the ISO plug-in as a plain image that lists only the volume at its sector 16 -
  the first session of a multi-session dump - and Unpack with "Delete archive after unpacking" deleted
  it with the later sessions' files, after the "Missing .CCD file" box - now, when the `.ccd` cannot be
  opened (`CCD::Missing` -> `CISOImage::CcdMissing`) and the file starts with the CD sync pattern (a raw
  dump, `rawStart` taken right after `DetectSectorType`), `Open`'s plain branch reads the primary volume
  descriptor at the opened layout's sector 16 (`SalIsoPvdVolumeSectors`: type 1, `CD001`, both copies of
  the size equal, block size 2048) and marks `ListingLeftOut` incomplete (`SalIsoNoCcdRestMarks`,
  `src/common/salisotrack.h`) when the file holds more than 16 whole sectors past that volume (room for a
  later volume's sector 16, `SAL_ISO_LATER_VOLUME_SECTOR`), ends within it, or the size cannot be read -
  a whole unpack fails, the image is kept; a 2048-byte `.img` and a raw image within 16 sectors of its
  volume unchanged. No UI string. Traps: the first rule trusted a descriptor claiming more than the file
  (review 1's SHOULD: a size of 400 over a 352-sector two-session file deleted the image - now the size is
  not trusted); no row pinned the raw start until C-COOKED17 (review 1); a Python fix-up's `\n` in a probe
  line became a newline again (fixed with the editor). Limits: every raw single-session dump with more
  than 16 sectors past its volume (post-gap, run-out + padding, data + audio tracks) is now kept without
  a message beyond the box; the sessions themselves are still not read (only the first is listed); a
  cooked (2048-byte) multi-session `.img` / `.iso` still lists one session and is deleted (Inbox
  `iso-plug-in-a-cooked-multi-session-image-lists-one-session`); crafted images only (person step
  `check-feature-353-with-real-clonecd-dumps-whose-ccd-is`). From backlog item
  `iso-plug-in-a-clonecd-image-without-its-ccd-lists-one`. Probe `iso353_probe` (images by `img353.py`
  from 334's `mkimg334.sh` seeds) on main 10 / 2 (R-NOCCD2, R-REST17 deleted) -> 16 / 0 (R-BIGPVD,
  C-COOKED17 added by review 1; R-BIGPVD fails on the build before its fix); mutant never marking 10 / 2;
  352 22 / 0, 351 10 / 0; saltests 29,286 -> 29,325 / 0 (`TestIsoNoCcdRest_353`; the mutant fails 8);
  refute-first review 1: no MUST - its negative control (uniso.spl before the fix) deleted R-NOCCD2 and a
  Mode 2 XA two-session image; SHOULD (a size claiming more than the file) fixed; NOTEs fixed or recorded.
- 354-uniso-cooked-sessions: a disc image of 2048-byte sectors (a "cooked" `.iso` or `.img`, for example a
  `dd` copy of a multi-session disc) holding a second session past the first was listed by the ISO
  plug-in's plain detection as the volume at its sector 16 only, and Unpack with "Delete archive after
  unpacking" deleted it with the later session's files - now, when `CISOImage::Open`'s plain branch opened
  the file through `CheckForISO` at the cooked layout (`cookedIso`: no sync at sector 0, 2048 bytes from
  offset 0) and sector 16 is an ISO 9660 primary descriptor, `SalIsoCookedRestDecision`
  (`src/common/salisotrack.h`) keeps the listing for a rest of at most 16 whole sectors past the volume
  (353's `SAL_ISO_LATER_VOLUME_SECTOR`), marks `ListingLeftOut` incomplete when the size cannot be read,
  the file ends within the volume or the rest is longer than 512 sectors (`SAL_ISO_ZERO_REST_SECTORS`,
  1 MiB), and otherwise has the rest read (64 KiB pieces) and marked unless it is zero bytes only
  (`SalIsoBytesAllZero`) - a whole unpack fails, the image is kept. No UI string, no window. Traps: the
  item's rule as written (more than 16 sectors marks) would have kept every xorriso-native image (measured:
  168 zero sectors outside the volume) - the item's *Notes* asked for that measurement first, so a rest of
  zero bytes only is not marked; `mkisofs`-style tools count their padding inside the volume (rest 0); no
  real `.iso` on the machine; a Python rewrite of a CRLF header nearly wrote it LF (stopped before writing,
  edited with the editor instead). Limits: images with an appended partition (Ubuntu ISOs since 20.10, by
  the xorriso measurement) and images whose listing is another file system with data past the ISO volume
  are now kept without a message; a UDF-only cooked image is unchanged (Inbox
  `iso-plug-in-a-udf-only-cooked-image-with-more-past-its`); a raw multi-session image not named `.img`
  is still deleted (review 1, Inbox `iso-plug-in-a-raw-multi-session-image-not-named-img-lists`); the
  sessions are still not read; crafted images only (person step
  `check-feature-354-with-real-cooked-disc-images-multi-session`). From backlog item
  `iso-plug-in-a-cooked-multi-session-image-lists-one-session`. Probe `iso354_probe` (334's seeds,
  `img354.py`, `mkxorriso354.sh`) on main 20 / 8 (R-TWOISO, R-TWOIMG and six other keep rows deleted) ->
  28 / 0; mutants: never marking 20 / 8, rest never zero 24 / 4 (the four zero-padding rows); regressions
  353 16 / 0, 352 22 / 0, 334 23 / 1 (S-RAW, as since 335), 328 20 / 0, 329 14 / 0, 330 30 / 0, 332 16 / 0,
  333 20 / 0, 338 24 / 0, 339 20 / 0, 349 10 / 0; saltests 29,325 -> 29,363 / 0 (`TestIsoCookedRest_354`;
  the never-marking mutant fails 19); refute-first review 1: no MUST - its negative control (uniso.spl of
  HEAD~1) deleted R-TWOISO / R-REST17 / R-XESP, its own image with an 11,400-sector gap between sessions
  kept; SHOULD (raw images not named `.img`) -> Inbox; NOTEs recorded.
- 355-uniso-raw-sessions: a raw disc image (2352-byte sectors with the CD sync pattern - a `.bin` without its
  `.cue`, an Alcohol 120% `.mdf`, a raw dump named `.iso`) holding a second session past the first was
  listed by the ISO plug-in's plain detection as the volume at its sector 16 only, and Unpack with "Delete
  archive after unpacking" deleted it with the later session's files (353 covered only an `.img` whose
  `.ccd` is missing, 354 only cooked images) - now, when `CISOImage::Open`'s plain branch opened a file with
  a raw start (`rawStart`) and 353's block does not apply (`!CcdMissing`), `SalIsoRawRestDecision`
  (`src/common/salisotrack.h`) keeps the listing for at most 16 whole sectors past the volume (at the opened
  layout), marks `ListingLeftOut` incomplete when no ISO 9660 descriptor gives the size, the file ends within
  the volume or more than 512 sectors lie past it, and otherwise has the 2048 user-data bytes of every sector
  past the volume read (`SAL_ISO_RAW_REST_READ`) and marks unless all are zero - a whole unpack fails, the
  image is kept. No UI string, no window. Traps: a raw sector's sync, header and EDC are never zero, so 354's
  byte check of the whole rest could not be reused - the user data is checked (a later session's descriptor
  lies inside the 2048 bytes also when it is Mode 2 XA under a Mode 1 layout); no real `.bin` / `.mdf` on the
  machine (the item's *Notes* asked for its tail first - reasoned: a post-gap is zero user data, a run-out
  zero bytes). Limits: 353's `.img` rule still keeps zero tails (left unchanged - its decided row); raw
  HFS-only / UDF-only images and data + audio `.bin`s without their `.cue` are now kept without a message;
  images opened through the ECDC and other non-sync plain checks still lose a later session (review 1, Inbox
  `iso-plug-in-a-multi-session-image-opened-through-another`); a crafted descriptor claiming a size close
  to the file still hides a later session (as 353 / 354); the sessions are still not read; crafted images
  only (person step `check-feature-355-with-real-raw-bin-and-mdf-disc-images-one`). From backlog item
  `iso-plug-in-a-raw-multi-session-image-not-named-img-lists`. Probe `iso355_probe` (334's seeds,
  `img355.py`) on main 30 / 10 (the 10 R rows - two sessions as `.iso` / `.bin` / `.mdf`, XA, a size of
  400, a short file, 17 non-zero sectors, 513 zero sectors, a late non-zero byte, an audio tail - deleted)
  -> 40 / 0; mutants: never marking 30 / 10 (saltests 26 failed), zero check never passing 38 / 2
  (C-ZERO150, C-ZERO512); regressions 354 28 / 0, 353 16 / 0, 352 22 / 0, 334 23 / 1 (S-RAW, as since 335);
  saltests 29,363 -> 29,402 / 0 (`TestIsoRawRest_355`); refute-first review 1: no MUST - its negative
  control (uniso.spl of main) 30 / 10, its own 2448-byte `.mdf`, XA post-gap and gap rows behaved; SHOULD
  (ECDC and other layouts) -> Inbox; NOTEs recorded.
- 356-uniso-udf-rest: a UDF-only disc image of 2048-byte sectors (sector 16 holds `BEA01`, no ISO 9660
  descriptor - as Windows' IMAPI2FS, mkudffs and Blu-ray authoring write them) whose file held a second
  volume or other data past its UDF volume was listed from that volume only, and Unpack with "Delete
  archive after unpacking" deleted it with the data the listing did not cover (354's rule needed the ISO
  9660 size and kept every UDF-only listing) - now `CISOImage::UdfRestMarks` (`isoimage.cpp`, called from
  354's `cookedIso` block when `iso9660` is false) reads the anchor at sector 256, at most 64 sectors of the
  main descriptor sequence (partitions, a virtual partition map) and the file's last whole sector, and
  `SalIsoUdfRestDecision` (`src/common/salisotrack.h`) keeps the listing when the file ends with the
  volume's own closing anchor (the same four sequence extents as the anchor at 256, `SalIsoUdfClosesFile`)
  or, for a VAT volume, its VAT; marks a VAT volume that does not end so, an unreadable anchor at 256 or
  no partition descriptor; else applies 354's rule to the descriptors' end (anchor 256, both sequences,
  partitions), a rest sector counting as empty when it is zero bytes or the volume's own anchor
  (`SalIsoUdfRestSectorEmpty`). No UI string, no window. Traps: the descriptors alone mark every plain
  image (IMAPI2FS fills its whole rest with the volume's anchors, mkudffs puts sparing tables and closing
  anchors past the reserve sequence, a VAT volume's partition claims the whole medium) - the item's
  *Notes* asked for that measurement first; the anchor 256 sectors before the end (ECMA-167's N-256) let
  data appended after an IMAPI2FS volume pass as closed (review 1 MUST, removed); a VAT volume not closed by
  its VAT took the claimed medium size as its end (review 2, marked now); the Windows probe was refused
  while the maintainer's installed program ran (retried after it closed, never stopped). Limits: a plain
  image followed by enough zero sectors that its rest past the descriptors exceeds 512, a sparable volume followed by data, and UDF
  images of 512-byte blocks are now kept; up to 16 sectors past the volume are still not read (354); a
  crafted copy of the volume's anchor at the end still hides what lies before it; IMAPI2FS UDF 2.50 images
  do not list at all (older, Inbox `iso-plug-in-a-udf-2-50-image-written-by-windows-imapi2fs`); a VAT image
  with data past it crashes the UDF reader (older, Inbox
  `iso-plug-in-a-udf-image-with-a-vat-and-data-past-it-crashes`); no real Blu-ray or packet-written dump on
  the machine (person step `check-feature-356-with-real-udf-only-disc-images-blu-ray-dvd`). From backlog
  item `iso-plug-in-a-udf-only-cooked-image-with-more-past-its`. Probe `iso356_probe` (IMAPI2FS seeds by
  `imapiudf356.ps1`, `img356.py`, mkudffs by `mkudf356.sh`; rule mirror `rule356.py`) with main's
  `uniso.spl` 43 / 13 (R-TWO, R-TWOIMG, R-TWOABS, R-JOINISO, R-DATA100, R-MKDVD256, R-MKHD256, R-REST17,
  R-ZERO300, R-ZERO513, R-ZEROLATE, R-SHORT, R-NOANCHOR deleted) -> 56 / 0; mutant never marking 39 / 9 of
  the first 48 rows (saltests 12 failed); regressions 354 28 / 0, 355 40 / 0; saltests 29,402 -> 29,488 / 0
  (`TestIsoUdfRest_356`); refute-first review 1: MUST (N-256 anchor) fixed, SHOULDs fixed; review 2: no
  MUST, SHOULD (VAT end) fixed, SHOULD (VAT reader crash, on main too) -> Inbox; NOTEs recorded.
- 357-uniso-other-layouts: a disc image the ISO plug-in's plain detection opened through a layout other than
  "raw with the CD sync pattern at offset 0" (355) or "cooked from offset 0" (354) - Easy CD Creator (2352-byte
  sectors, sync and header zeroed), the NRG offset, 2336-byte Mode 2, NCD, PDI, CIF, WinOnCD C2D (cooked and Mode
  2), Roxio, CIF 2332 - and holding a second session past the listed volume was deleted by Unpack with "Delete
  archive after unpacking" with the later session's files - now `CISOImage::Open`'s plain branch records which
  check opened the file (`plainLayout`, `SAL_ISO_PLAIN_*`) and 355's block runs when
  `SalIsoPlainRawRuleApplies` (`src/common/salisotrack.h`) says so: a raw start as before (unless the `.ccd` is
  missing, 353), and without one for those eight checks; 355's rule and block body unchanged (the user data at
  the opened layout, at most 512 sectors, zero = kept). Xbox, HFS, APFS (no CD sessions; 355's rule would mark
  every Xbox image - no ISO 9660 size) and ISO from offset 0 (354) unchanged. No UI string, no window. Traps:
  the item's *Notes* asked to measure which layouts can carry a later session - a builder `img357.py` mirrors the
  detection's order and refuses an image an earlier check would open otherwise; a Roxio image shorter than
  0x7F53E bytes never opens (`CheckForC2D` returns before its Roxio check - older, nothing extracted or deleted);
  `rawStart` is only sync + mode byte 1 / 2, so the header's first "MDF is always a raw start" was wrong (review
  1 NOTE, comment fixed). Limits: a real image of those formats ending with more than 16 sectors of non-zero
  vendor data is now kept without a message; a UDF-only volume at the NRG offset is always marked; the sessions
  are still not read; crafted images only (person step
  `check-feature-357-with-real-ecdc-cif-c2d-ncd-and-pdi-disc`). From backlog item
  `iso-plug-in-a-multi-session-image-opened-through-another`. Probe `iso357_probe` (334's seeds, `img357.py`,
  ten layouts) on main 44 / 16 (every R-<layout>-TWO and the ECDC / NRG REST17, ZERO513, SHORT rows deleted) ->
  60 / 0; regressions 353 16 / 0, 354 28 / 0, 355 40 / 0, 356 56 / 0; saltests 29,488 -> 29,553 / 0
  (`TestIsoPlainLayouts_357`; the never-applies mutant fails 16); refute-first review 1: no MUST, no SHOULD - its
  negative control (uniso.spl of HEAD~1) 14 / 6 with its own CIF / 2336 / ECDC-.img rows; NOTEs recorded, one
  comment fixed.
- 358-uniso-udf-vat-missing: a UDF disc image of a sequentially written medium (a virtual allocation table, VAT -
  mkudffs `--media-type=cdr` / `dvdr` / `bdr`, packet-written CD-R / DVD-R dumps) whose file held more than the
  volume (data or zero sectors past it) closed Tandem Commander with an access violation after the box "Missing
  virtual allocation table." - on Enter and on Unpack (Alt+F9) - now the volume does not open: `CUDF::
  ReadSupportingTables` fails when the VAT search ends without a VAT (also a terminating error), as an unreadable
  VAT sector already did, so the track counts as not opened (334's mark; a one-volume image does not open, a whole
  unpack fails and keeps the image); `LogSector` translates only through `SalIsoUdfVatTranslates` (a table read and
  `block < entries` - `<=` read one past the table), a VAT 2.00 count only through `SalIsoUdfVat200Entries` (a
  header longer than the file or a file longer than the table held is not a VAT; `src/common/salisoudfvat.h`); the
  entry count starts at 0. A UDF + ISO 9660 hybrid whose UDF part has a VAT that is missing or unreadable marks its
  listing (`CUDF::VatMissing` -> `CUDFISO::PartMissing`), also without 330's anchor at 256 (review 1: the part was
  dropped unmarked and "Delete archive after unpacking" deleted the image - measured by review 2). No UI string.
  Traps: the committed probe first covered only VAT 2.00 in extended entries - the UDF 1.50 path crashed too
  (review 1); "a hybrid cannot be built here" was wrong (review 2 built it in Python - the ISO volume size must
  cover the file or 354's rule hides the difference); a Bash here-document collapsed a PowerShell path's
  backslashes again (nothing written - an assert stopped it). Limits: an image whose VAT is in the file but not
  in its last sectors (a padded dump) does not open (Inbox `iso-plug-in-a-udf-image-with-data-past-its-vat-does-not-open`);
  the VAT reader still copies allocation descriptors without a bound - reproduced heap corruption (Inbox
  `iso-plug-in-a-damaged-udf-vat-entry-writes-past-its-buffer`); the VAT search may loop on a file cut just after
  the partition start (Inbox `iso-plug-in-a-cut-udf-vat-image-may-hang-the-listing`); the viewer's info no longer
  shows such a volume. From backlog item `iso-plug-in-a-udf-image-with-a-vat-and-data-past-it-crashes`. Probe
  `iso358_probe` (mkudffs by 356's `mkudf356.sh` + `mkvat358.sh`, `vatimg.py`, `hyb358.py`) on main 14 / 8 ->
  52 / 0; negative controls: main's `uniso.spl` 7 / 7 on review 1's rows, the build before the hybrid change R-HND100
  deleted; regression 356 56 / 0; saltests 29,553 -> 29,578 / 0 (`TestIsoUdfVat_358`; the `<=` mutant fails 4);
  refute-first reviews: 1 (no MUST; SHOULDs taken - rows, the hybrid mark), 2 (no MUST; SHOULD taken - hybrid rows;
  a possible hang to Inbox).
- 359-uniso-udf-vat-cut: a UDF disc image of a sequentially written medium (a virtual allocation table, VAT) cut
  short could make Tandem Commander stop answering for ever while the ISO plug-in looked for the VAT (Enter,
  Unpack) - now the search falls back to the track's last sectors at most once and never with a wrapped sector
  number: `SalIsoUdfVatFallback` (`src/common/salisoudfvat.h`) decides in track sectors (the failed read's track
  sector is the reader's 32-bit `PD.Start + vatLoc`, the partition's start in the track `PD.Start -
  ExtentOffset`), a track that holds no partition sector shows "Error reading virtual allocation table" at once,
  otherwise the old condition (more than 7 sectors past the track's end) without the wrap. Traps: the item's
  trigger (a 2048-byte image ending under 7 sectors after the partition start) did not hang - `continue` in the
  do-while re-tests the wrapped window and ends; the hang needs a failed read at a fallback position below 7,
  measured with a raw 2352-byte Mode 1 dump (its sectors are counted in 2048 bytes, so the window lies past the
  file); the first version compared the track's count with the absolute `PD.Start` and took a later session's
  fallback away (review 1). Limits: a raw dump of a whole VAT volume still does not open (Inbox
  `iso-plug-in-a-raw-2352-byte-sector-dump-of-a-udf-vat-disc`); the first window around the claimed end is
  unchanged (bounded). From backlog item `iso-plug-in-a-cut-udf-vat-image-may-hang-the-listing`. Probe
  `iso359_probe` (mk_cdr by 356's `mkudf356.sh`, cut / raw by `rawimg359.py`) 9 / 5 (L-RAWCUT, R-RAWCUT hung) ->
  14 / 0; regression 358 52 / 0; saltests 29,578 -> 29,613 / 0 (`TestIsoUdfVat_359`, a model of the search loop;
  mutants: old 32-bit arithmetic 20 failed, no extent offset 3, no 32-bit mask 1); refute-first reviews: 1 (no
  MUST; SHOULD taken - track sectors), 2 (no MUST; SHOULD taken - the mask pinned, a claim corrected).
- 360-uniso-udf-vat-bound: a damaged or crafted UDF disc image of a sequentially written medium (a virtual
  allocation table, VAT) whose VAT file entry claimed more table bytes than the file's length, a descriptor area
  longer than its sector, a reserved descriptor type or a length over 4 GB made the ISO plug-in write past its
  table buffer while the image was listed or unpacked (the Debug build: "HEAP CORRUPTION DETECTED", run-time check
  failures, a bug report; Release: memory corrupted silently) - now such an entry is not taken as a VAT: the
  volume does not open ("Missing virtual allocation table.", feature 358) and a whole unpack keeps the image.
  Rules in `src/common/salisoudfvat.h` (`SalIsoUdfVatTableLength`, `DescArea`, `DescSize`, `DescFits`,
  `CopyFits`; 64-bit, no wrap) used by `CUDF::ReadVAT` / `ReadAllocDesc`. Traps: the reserved types 4 - 7 left
  the descriptor uninitialised and returned 0 - the walk never advanced while `ReadBlock` wrote (found by the
  measurement, not named by the item); an L_EA of 0xFFFFFF00 wrapped the area's 32-bit offset to the sector's
  start and failed silently; every mkudffs image embeds the table, so the extent path needed review 1's
  `vatext360.py`. Limits: descriptors covering less than the length are taken as before (the table's tail is heap
  content - Inbox `iso-plug-in-a-udf-vat-whose-descriptors-cover-less-than-its`); a last extent rounded up to a
  whole block is refused, not clamped; the general file-entry reader `CUDF::ReadFileEntry` has the same defect
  class and hangs on a reserved type (Inbox `iso-plug-in-a-damaged-udf-file-entry-hangs-the-listing-or`). From
  backlog item `iso-plug-in-a-damaged-udf-vat-entry-writes-past-its-buffer`. Probe `iso360_probe` (mkudffs images
  changed by `vat360.py`, `vatext360.py`) 9 RUN rows failing -> 50 / 0 (25 rows + END rows); regressions 358 52 / 0,
  359 14 / 0; saltests 29,613 -> 29,661 / 0 (`TestIsoUdfVat_360`, a grid model of the walk; mutants: copy bound
  dropped 5 failed, area bound dropped 5 failed); refute-first review 1 (no MUST; negative control with the old
  `uniso.spl` 8 FAIL; SHOULD taken - extent rows; SHOULD to Inbox - `ReadFileEntry`).
- 361-uniso-udf-entry-bound: a damaged or crafted UDF disc image whose folder or file entry declared a reserved
  allocation-descriptor type (4 - 7) made Tandem Commander stop answering while it was listed (Enter) or unpacked -
  the ISO plug-in's general file-entry reader `CUDF::ReadFileEntry(data, bEFE, part, icbTag, ad, maxAds)` never
  advanced its walk; an entry whose L_EA / L_AD put the descriptor area past its 2048-byte sector made it read past
  the buffer (L_EA 0x10000000: an access violation and a bug report) - now `SalIsoUdfEntryDescs`
  (`src/common/salisoudfentry.h`, on 360's `SalIsoUdfVatDescArea` / `DescSize`; 64-bit, no wrap) decides the area,
  the descriptor size and the refusal (reserved type also with L_AD 0, area outside the sector, a cut descriptor)
  before the walk, which then always ends inside the sector; the reader returns `UDF_FE_REFUSED` and each caller
  takes its existing unreadable-entry path: the root "Bad root ICB", a sub-folder listed empty with the listing
  incomplete (330), a file at unpack "File ... cannot be extracted. Mismatch between file size and ICB blocks."
  (no new string), the metadata partition no extents. A whole unpack with "Delete archive after unpacking" keeps
  the image. Traps: a manual seed test's `Set-Content -NoNewline <path> 'F250'` bound its arguments the other way
  round and left a file `F250` in the root, committed (review 1 MUST); a saltests check named a 32-bit wrap that
  did not wrap, so a 32-bit-area mutant passed (review 1; three wrapping checks added); a Bash here-document turned
  `\r` in a backlog path into a carriage return (fixed with a byte replace). Limits: an L_AD that is not a whole
  number of descriptors, or past the sector when the caller would stop early, is refused where the old reader read
  it (360's rule); the metadata-partition caller is reached by no probe (mkudffs here refuses UDF 2.50, the IMAPI2FS
  2.50 image fails before - Inbox `iso-plug-in-a-udf-2-50-image-written-by-windows-imapi2fs`); a folder entry with
  L_AD 0 is still listed empty unmarked (Inbox `iso-plug-in-a-udf-folder-entry-without-descriptors-is-listed`); a
  file identifier's L_IU / L_FI read past `ScanDir`'s buffer (Inbox
  `iso-plug-in-a-udf-file-identifier-with-a-long-implementation`). From backlog item
  `iso-plug-in-a-damaged-udf-file-entry-hangs-the-listing-or`. Probe `iso361_probe` (mk_cdr by 356's
  `mkudf356.sh`, ud.iso by 330's `mkimg330.sh`, IMAPI2FS 2.50 by 356's `imapiudf356.ps1`, changed by `img361.py`)
  11 / 13 (L/R-ROOT5, L/R-FOLD5, R-FILE5 hung; L/R-FOLDLEA access violation) -> 24 / 0; regressions 330 30 / 0,
  360 50 / 0; saltests 29,661 -> 29,700 / 0 (`TestIsoUdfEntry_361`, a grid with the old 32-bit walk beside the new:
  same descriptors for every taken entry, every looping or overreading entry refused; mutants: reserved type taken
  11 failed, no sector bound 10, 32-bit area 3); refute-first reviews: 1 (MUST stray file - removed; NOTE wrap check
  taken), 2 (no MUST; SHOULD L_AD 0 folder and NOTE identifier bound -> Inbox).
- 362-uniso-udf-folder-no-descs: a damaged UDF disc image whose folder's file entry describes no folder data - no
  allocation descriptors (L_AD 0, also an embedded entry), a first extent of length 0 or one too short for the
  parent's identifier - was listed by the ISO plug-in as an empty folder without a mark (the root: an empty UDF
  part), and Unpack with "Delete archive after unpacking" deleted the image after a partial unpack - now
  `SalIsoUdfFolderEntryWalkable(stored, firstLen)` (`src/common/salisoudfentry.h`; the reader's result and the
  first descriptor's length, at least `SAL_ISO_UDF_MIN_FID` = 38 bytes - a folder always holds its parent's
  identifier, 40 bytes in every image of genisoimage, mkudffs, IMAPI2FS and pycdlib measured) decides in the folder
  reader `CUDF::MapICB(CAD, CICBTag*, CAD*)` (its only callers: the root in `ListDirectory`, sub-folders in
  `ScanDir`), which returns 0 and so takes 330's unreadable-folder path: the root "Bad root ICB", a sub-folder
  listed empty with the listing incomplete; the image is kept. Traps: the item named L_AD 0 only - reviews 1 and
  2 measured the same loss with a first extent of 0 and of 20 bytes (taken here; the first clarification "unchanged"
  was the run's own answer); clang-format of VS 2022 reflowed ~2,000 unrelated lines of `saltests.cpp` and comment
  alignment in `udf.cpp` (undone, only the feature's hunks kept); a Bash here-document collapsed the probe's
  backslashes (edited with the editor). Limits: a folder in more than one extent, or with one extent shorter than
  its Information Length, is still read short and the image deleted (Inbox
  `iso-plug-in-a-udf-folder-stored-in-more-than-one-extent-is`); deleted folder identifiers (`UDF_DELETED`) are
  still listed (not measured). From backlog item `iso-plug-in-a-udf-folder-entry-without-descriptors-is-listed`.
  Probe `iso362_probe` (ud.iso by 330's `mkimg330.sh`, mk_cdr by 356's `mkudf356.sh`, ue.iso with a real empty
  folder by `mkimg362.sh`, changed by `img362.py`) 15 / 7 -> 22 / 0, with the review rows 34 / 0 (each review's rows
  3 FAIL on the build before); regressions 330 30 / 0, 361 24 / 0, 356 56 / 0; saltests 29,700 -> 29,720 / 0
  (`TestIsoUdfFolderEntry_362`; negative controls 3 and 5 failed); refute-first reviews: 1 (no MUST; SHOULD length
  0 taken, SHOULD multi-extent folder -> Inbox), 2 (no MUST; SHOULD 20-byte extent taken), 3 (no MUST / SHOULD;
  NOTE Information Length added to the Inbox item, comment updated).
- 363-uniso-udf-fid-bound: a damaged or crafted UDF disc image one of whose folders held a file identifier whose
  implementation-use length (L_IU, 16 bits) or name length put its name past the two sectors the ISO plug-in's folder
  walk holds - `CUDF::ReadFileIdentifier` decoded the name at 38 + L_IU without a bound (L_IU 0xFFFF: 64 KB past a stack
  buffer, no crash measured), the empty name was listed as `_` (folder `a` as `_`, `top.txt` as an empty `_`), the walk
  went on unmarked and a whole Unpack with "Delete archive after unpacking" deleted the image - now
  `SalIsoUdfFidLength(held, pos, lFI, lIU, len)` (`src/common/salisoudfentry.h`; the padded length - the step to the
  next identifier - must lie in the held bytes, computed by subtracting from what is left, no wrap) decides before the
  name is read; `ReadFileIdentifier` returns 0 and `ScanDir` takes its existing invalid-tag path: the box "Invalid UDF
  Tag ID.", the folder's walk ends, the listing is incomplete (330), the image is kept (no new string). A valid
  identifier (at most one block, read at most one sector into the two) is never refused. Traps: a Bash here-document
  collapsed the backslashes of a probe edit script (written with the editor); the before-probe ran from a temporary
  folder on `main` with `-Specs` so the spec folder was not made before specify. Limits: an identifier longer than one
  block that still fits the buffer is read (invalid by UDF, nothing past the buffer); deleted identifiers and
  multi-extent folders unchanged (other Inbox items). From backlog item
  `iso-plug-in-a-udf-file-identifier-with-a-long-implementation`. Probe `iso363_probe` (ud.iso by 330's `mkimg330.sh`
  changed by `img363.py`; big.iso by `mkbig363.sh`) 12 / 8 -> 20 / 0, with the review rows 24 / 0; regressions 330
  30 / 0, 361 24 / 0, 362 34 / 0; saltests 29,720 -> 29,748 / 0 (`TestIsoUdfFid_363`; negative control no bound 18
  failed, the reviewer's mutants 4 - 6 each); refute-first review 1 (no MUST; SHOULD a valid multi-sector folder row -
  taken, the same PASS on the old build; NOTE a check tightened).
- 364-uniso-udf-folder-extents: a UDF disc image one of whose folders is stored in more than one extent (fragmented
  rewritable or packet-written media) was read by the ISO plug-in only up to the folder's first extent - its later
  entries were not listed, nothing was marked, and a whole Unpack with "Delete archive after unpacking" deleted the
  image after a partial unpack (a contiguous split root: 28 of 80 files); a folder whose one extent was shorter than
  its Information Length, or whose later descriptor was not recorded (type 1) or continued elsewhere (type 3), was
  read short the same way - now `CUDF::MapICB(CAD, CICBTag*, CUDFFolder*)` reads up to 32 descriptors (as a file's),
  `SalIsoUdfFolderExtents` (`src/common/salisoudfentry.h`) walks the leading recorded extents and says whether their
  bytes cover the Information Length, `CUDF::ScanDir` fills its two-block window through the extents
  (`CUDF::ReadFolderWindow`, `SalIsoUdfFolderSector`: one two-block read inside an extent - the old reads for a
  one-extent folder - two one-block reads across a boundary, so an identifier crossing it is read whole), and the
  root / every sub-folder read short marks the listing incomplete (feature 330, no window) - its readable part is
  listed, a whole unpack keeps the image. No UI string. Traps: a Bash here-document holding a Python edit script
  failed to parse (written with the editor); genisoimage leaves no two free sectors past the partition, so the
  probe's moved extent uses one zero sector between the files' data. Limits: descriptors continued in an allocation
  extent (type 3) are not followed (marked); a folder whose first descriptor is not a recorded extent now takes 362's
  unreadable-folder path; a later recorded extent past a smaller Information Length is walked (fails closed); the
  walk translates only each extent's first block - wrong for VAT partitions, predates the feature (Inbox
  `iso-plug-in-a-udf-folder-of-several-blocks-in-a-vat`). From backlog item
  `iso-plug-in-a-udf-folder-stored-in-more-than-one-extent-is`. Probe `iso364_probe` (big364.iso by `mkimg364.sh`,
  ud.iso by 330's `mkimg330.sh`, changed by `img364.py`) 20 / 8 -> 28 / 0; regressions 330 30 / 0, 356 56 / 0,
  358 52 / 0, 361 24 / 0, 362 34 / 0, 363 24 / 0; saltests 29,748 -> 29,791 / 0 (`TestIsoUdfFolderExtents_364`);
  refute-first review 1 (no MUST / SHOULD; negative control with three mutations 22 / 6, each caught by its own rows;
  NOTE wording taken, NOTE VAT mapping -> Inbox).
- 365-nrg-ccd-track-tables: a Nero disc image (`.nrg`) burnt track-at-once lost a session, or wrote a file with
  another file's content - its ETNF table's raw tracks (modes 0x05 / 0x06, 2352 bytes a sector) were read as
  2336 / 2048-byte sectors (the size came from bit 0 of the mode byte), and an ETN2 table gave only its first
  entry a track, as Mode 1 / 2048 from disc sector 0 with its end at its length, so in a two-session image
  both tracks started at extent 0 and `Session 01/a.txt` was read from session 2's bytes ("Error reading
  directory structure", the image kept by 330 / 335's marks); a CloneCD image whose `[TRACK n]` `INDEX 1`
  counts from the disc start was one session (352's mark kept it). Now `SalNrgEtnSectorSize` follows Nero's
  verified modes (0x00 / 0x02 2048, 0x03 2336, 0x05 / 0x06 / 0x07 2352; others as before), `readETN2` makes a
  track of every whole 32-byte entry (mode, sector size, end = start + length, extent = the first-sector
  field relative to the image's first ETN2 track - `SalNrgEtnExtent`; a chunk outside the image or of more
  than 99 entries is skipped) (`src/common/salnrgcdtext.h`), and `ReadSessionCCD` lays CloneCD tracks out by
  the table of contents - a track's session and extent from its ADR-1 entry, its end at the next track or
  the session's lead-out, the sessions one after another in the `.img` (`SalIsoCcdTocLayout`,
  `src/common/salisotrack.h`); a table it cannot follow keeps the `INDEX 1 = 0` split; a negative sector
  count is 0 and marks the listing in both paths (`SalIsoCcdSectorCount`, it wrapped as a DWORD). Traps:
  the item's premise "a real multi-session CloneCD image has absolute INDEX 1" is doubtful - libmirage,
  psx-spx and DiscImageCreator issue 121 say INDEX counts from the session and the 11400 sectors between
  sessions are not in the `.img`, which `main` already read correctly (control C-CCDREL measured first);
  the item's mode note had 0x10 / 0x11 swapped; review 1's SHOULD - the ETN2 first-sector field (libmirage
  never reads it) made a one-session image with a field of 150 unopenable, now relative to the first
  track; while writing the tests, fewer `[TRACK n]` sections than track points ran the last to the lead-out
  (now not followed); a PowerShell `Select-Object -First` cut the first build short and a direct MSBuild of
  saltests without `OPENSAL_BUILD_DIR` built into `src/vcxproj` (the old exe ran - removed, re-run); Bash
  here-documents again collapsed backslashes in two scripts (written with the editor). Limits: Nero v1
  ("NERO" footer) images are never read through their table (Inbox
  `iso-plug-in-an-nrg-image-of-nero-v1-nero-footer-is-opened`); modes 0x0F / 0x10 / 0x11 keep their old
  type / size (Inbox `iso-plug-in-nrg-tracks-of-the-subchannel-modes-0x0f-0x10`); a stored pregap before a
  later CloneCD session's first track (INDEX 0 / INDEX 1, which libmirage reads) is not read - the session
  stays unlisted and the image kept; crafted images only (person step
  `check-feature-365-with-real-nero-tao-and-clonecd-multi`). From backlog item
  `iso-plug-in-nrg-etnf-etn2-and-multi-session-ccd-track-tables`. Probe `iso365_probe` (seeds `mkimg365.sh`,
  images `img365.py`) 12 / 6 -> 22 / 0 (R-ETN2ONE150 / R-ETN2150 added by review 1); regressions 352 21 / 1
  (R-ABS now extracts both sessions and deletes the image - the item's note; R-TWOSEC still kept), 351 10 / 0,
  334 23 / 1, 335 28 / 4, 353 16 / 0 as recorded; saltests 29,791 -> 29,893 / 0 (`TestNrgEtn365`,
  `TestIsoCcdToc365`; seven mutants fail 1 to 9 checks each); refute-first review 1 (no MUST; negative control
  main's `uniso.spl` 12 / 6; SHOULD the ETN2 extent field and the libmirage wording - fixed; NOTEs taken or
  logged).
- 366-uniso-form2-files: a Video CD / SVCD disc image (NRG, CCD/IMG, a raw .bin) extracted its video files
  (`MPEGAV/AVSEQnn.DAT`, `MPEG2/AVSEQnn.MPG`, stored in Mode 2 Form 2 sectors of 2324 user bytes) cut to 2048
  bytes a sector without a message - 276 bytes of every MPEG pack lost (61,272 bytes of a vcdimager VCD's
  AVSEQ01) - and "Delete archive after unpacking" then deleted the image with the full stream - now a file whose
  ISO 9660 record carries a CD-XA attribute Form 2 (not Form 1, not a folder), on a track that stores the Form 2
  user data where the plug-in reads user data (2352 / 2448 with header 24, 2336 with 8) and whose first sector is
  a Form 2 sector (335's `SalIsoSectorIsForm2`), is listed with sectors x 2324 bytes and read 2324 bytes a sector
  by both readers (`CISO9660::UnpackFile`, `CRawFS::UnpackFile` through `CISOImage::ReadForm2Block`); 337's
  coverage counts its sectors by 2324 (`SalIsoFileSectorSpan`'s new bytes-a-sector argument - by 2048 it would
  count 13 % too many and let a partly read stream delete the image). Rules `SalIsoXaAttributes`,
  `SalIsoXaIsForm2File`, `SalIsoTrackStoresForm2`, `SalIsoForm2FileSize` in `src/common/salisotrack.h`. Measured
  first on 335 reviewer 3's real vcdimager 2.0.1 output (kept in WSL `~/rev335c`): the extracted file was exactly
  the 2048-byte read, the source MPEG lay whole only in the 2324-byte payloads; the SVCD file now equals its
  source byte for byte, the VCD file holds it whole between the disc's zero margins. Traps: the real VCD's two
  video files are byte-identical (review 1 - rows with an altered AVSEQ02 added); the probe's read-error row first
  answered Cancel (Skip is id 173), which cancelled the rest of the unpack. Limits: a file in Form 2 sectors
  without an XA Form 2 attribute (no XA record, mixed 0x3D55, Form 1 first sector) still extracts cut and the
  image is deleted, as before (Inbox `iso-plug-in-a-video-file-in-form-2-sectors-without-an-xa`, the decision
  `keep-video-cd-images-after-a-whole-unpack-until-their-video` now covers only those); a cooked `.iso` of a Video
  CD holds only 2048 bytes a sector (unchanged); no physical-disc dump tried (person step
  `check-feature-366-with-a-real-video-cd-dump-the-extracted`). From backlog item
  `iso-plug-in-video-cd-mpeg-files-in-form-2-sectors-may`. Probe `iso366_probe` (images `img366.py`) with main's
  `uniso.spl` 11 / 9 -> 20 / 0, 24 / 0 with review 1's rows; regressions 337 74 / 0 (with 336's and 335's rows),
  365 22 / 0, 334 23 / 1 (S-RAW, 335's intended change); saltests 29,893 -> 29,942 / 0 (`TestIsoXaForm2_366`;
  five mutants fail 2 to 4 checks each); refute-first review 1 (no MUST; SHOULD files without the attribute ->
  Inbox; NOTE identical video files - rows added).
- 367-uniso-form2-unmarked: a Video CD-like disc image whose video file is stored in Form 2 sectors but lacks
  feature 366's mark - no CD-XA record (a plain directory pointing into the stream), mixed attributes 0x3D55
  (Form 1 + Form 2, as interleaved game streams) or a Form 1 first sector - still extracted the file cut to 2048
  of each sector's 2324 bytes without a message, and "Delete archive after unpacking" deleted the image with the
  full stream - now such a file (on a track that stores Form 2 data; starting in a Form 2 stream track, or with
  the XA Form 2 bit, or with a Form 2 first sector) is examined at listing: the subheader of each of its sectors
  decides (`SalIsoSectorForm`: Form 2 / Form 1 / unknown, 335's validity checks; `SalIsoSectorIsForm2` keeps its
  meaning) - all Form 2: listed and read as a 366 Form 2 file; mixed: listed with the per-sector sum (2324 a Form 2
  sector, 2048 any other, a last non-Form-2 sector's remaining record bytes) and read sector by sector by both
  readers (`CISOImage::ReadMixedBlock`); none: as before. Feature 337's coverage counts only the leading run of
  sectors read whole (`CFilePos::WholeSectors`) - it stops at an unknown sector and at a Form 1 sector whose EDC
  does not check unless its last 276 bytes are empty (review 1: a sector relabelled Form 1 with video in those
  bytes let the image go; `SalIsoCdEdc`, the ECMA-130 CRC, checked on all 300 Form 1 sectors of each real
  vcdimager disc). Rules `SalIsoFileNeedsSectorScan`, `SalIsoSectorScan*`, `SalIsoForm1SectorWhole` in
  `src/common/salisotrack.h`. The read-whole variant of the item was taken (every case is decidable at listing),
  so the decision `keep-video-cd-images-after-a-whole-unpack-until-their-video` is answered by its option C.
  Traps: 337's synthetic stream files (no XA record) are exactly such files - its probe now sees 2324-byte
  content in 20 rows and S-VCDBYTE's file is read whole (its image deleted, nothing left) - a variant
  `iso337_r367_probe.ps1` with 2324-byte expectations proves them; `-Only a,b,c` under `powershell -File` is one
  string (a mutant run ran nothing); `OPENSAL_BUILD_DIR` needs a trailing backslash; a Python byte move left a
  doubled blank line (clang-format). Limits: a file outside a stream track with a Form 1 first sector and no Form 2
  bit is not examined; in a plain Unpack a damaged-subheader sector is still read 2048 bytes without a message
  (only the image's deletion is guarded); every examined file is read whole at each listing (Inbox
  `iso-plug-in-listing-a-disc-image-reads-every-sector-of`). From backlog item
  `iso-plug-in-a-video-file-in-form-2-sectors-without-an-xa`. Probe `iso367_probe` (images `img367.py` from the real
  vcdimager output; 366's rows kept) with main's `uniso.spl` 27 / 9 -> 36 / 0, 40 / 0 with review 1's rows;
  regressions 337 with 367's expectations 74 / 0 (folders off 8 / 0), 365 22 / 0, 334 23 / 1 (S-RAW, 335's intended
  change); saltests 29,916 (main 56a44fba, same machine) -> 29,999 / 0 (`TestIsoSectorScan_367`; eleven mutants fail 1 to 5 checks each);
  refute-first review 1 (no MUST; SHOULD the Form 1 subheader trusted alone - fixed; NOTE listing cost -> Inbox).
- 368-uniso-multi-extent: an ISO 9660 file stored in several extents (ISO 9660 level 3: one directory record per
  extent, the multi-extent bit 0x80 on all but the last - always so for a file of 4 GiB or more; xorriso writes
  extents of 4 GiB - 2 KiB) was listed by the ISO plug-in as one file per record of the same name, and an unpack
  wrote them one over the other - only the last part left (a 4 GiB + 3000 byte file extracted as 5048 bytes, F5
  copied one part), "Confirm File Overwrite" boxes, the image kept since 338 - now the ISO 9660 walk holds the
  consecutive records of one raw identifier (ISO 9660 or Joliet bytes) until the last and lists them as one file
  named by the first record (its Rock Ridge name too, also when only the first record carries NM) with the summed
  64-bit size; `CFilePos::Extents` keeps the extents and `CISO9660::UnpackFile` reads them in record order, each
  its data length. A chain without its last record (another identifier, a folder, the directory's end), or one the
  reader cannot read (`CISOImage::ChainReadable`: an extent outside the first extent's track, before its first disc
  address, past 32-bit sector numbers, or a track storing Mode 2 Form 2 data - 366 / 367 / 336 / 337 untouched) is
  left out with the existing "Error reading directory structure" box and the listing marked incomplete (a whole
  Unpack fails, the image kept) - set directly, not through the walk's `ERR_CONTINUE`, which would stop descending
  into later folders. Rules in `src/common/salisoextent.h`. Traps: genisoimage refuses a file of 4 GiB or more (the
  real image needs xorriso, fetched without root into `~/tc-xorriso`); `new (std::nothrow)` does not compile in the
  plug-in (its debug `new` macro) - malloc / free; the real xorriso image stores its extents contiguously, so only
  the synthetic out-of-order images prove reading in record order. Limits: the broken-chain box says "directory
  structure" and does not name the file; a chain on a raw Mode 2 image (CD-ROM XA .bin) is left out; a section's
  extended attribute record and interleave are ignored (as for single-extent files); View (F3), Unpack of a selection
  and a chain refused by `ChainReadable` have no GUI row (the same reader; saltests). From backlog item
  `iso-plug-in-an-iso-9660-file-over-4-gib-stored-in-several`. Probe `iso368_probe` (images `img368.py`, the
  4 GiB image `mkimg368.sh`) main 10 / 10 -> 20 / 0, 26 / 0 with review 1's rows (U-SPLIT, U-ZEROMID, U-ODDMID);
  regressions 338 24 / 0, 367 40 / 0, 337 with 367's expectations 74 / 0; saltests 29,999 -> 30,063 / 0
  (`TestIsoMultiExtent_368`; a mutated rule fails 11); refute-first review 1: no MUST / SHOULD (negative control: a
  reader that only sums sizes fails U-PLAIN, U-ODDMID, C-PLAIN), NOTEs recorded.
- 369-nrg-sinf-chunk-size: a Nero disc image (`.nrg`) whose session chunk (SINF) was not 4 bytes - 8, 2 or 0
  bytes, damaged or written by another tool - lost a session: the ISO plug-in always read 4 bytes and took the
  next chunk header from wherever that left the file position, so the rest of the chunk table was misread and an
  unpack gave only `Session 01/a.txt` with an "Unknown track type." box (session 2's file not extracted; the
  image kept by earlier marks) - now a SINF chunk gives its count only when it is exactly 4 bytes, within the
  image and read whole (`SalNrgSinfUsable`, `src/common/salnrgcdtext.h`); any other gives no count and marks the
  listing incomplete (a whole unpack fails, the image kept, no box, no UI string), and `ReadNRGRoot` reads every
  next chunk header at the end its header declares, whatever the reader took (so a DAOX chunk longer than its
  entries no longer shifts the table either - review 1's R-DAOXTRAIL). The item's ETN2 half was already done by
  365 (whole entries, never past its buffer). Traps: the Edit tool rewrote `nrg.cpp` with LF endings (restored to
  CRLF by a byte replace); the spec first cited libmirage for the 4-byte SINF - libmirage never reads SINF
  (review 1, corrected); mutant C (no loop seek) passes S-SINF8 by chance (its 8 body bytes parse as an empty
  unknown chunk). Limits: a refused SINF chunk leaves fewer sessions - three of the probe's images now give only
  the last track's `b.txt`, silently (before `a.txt` and a box); a SINF chunk whose size runs past the image ends
  the table and the plain-image fallback keeps the NRG tracks already read (review 1's R-SINFHUGE: only `a.txt`,
  image kept; before both sessions by accident, image deleted - Inbox
  `iso-plug-in-a-failed-nrg-table-read-leaves-its-tracks-for`); a DAOX chunk still applies entries read past its
  end (Inbox `iso-plug-in-an-nrg-daox-chunk-applies-track-entries-read`); crafted images only, Release not driven.
  From backlog item `iso-plug-in-nrg-sinf-and-etn2-chunks-are-read-without-regard`. Probe `iso369_probe` (seeds
  334's `mkimg334.sh`, images `img369.py`) 6 / 4 -> 10 / 0; mutants: every SINF size accepted -> saltests 5
  failed, no mark -> S-SINF0 deletes the image (9 / 1), no loop seek -> S-SINF2 misread (9 / 1); regressions 340
  14 / 0, 350 20 / 0, 365 22 / 0; saltests 30,063 -> 30,078 / 0 (`TestNrgSinf369`); refute-first review 1: no
  MUST (its own pre-fix build gives 6 / 4), SHOULD (oversized SINF -> fallback) recorded with an Inbox item,
  NOTEs recorded.
- 370-nrg-info-sessions: the ISO plug-in's image information (F3 on a disc image) of an NRG image whose
  session counts cover fewer tracks than the image holds (one SINF chunk short, none at all, or 334's
  `multi_extra`) read the session table past its end - Debug stopped on the array's range check, Release
  printed an arbitrary count - and a count of 2^31 or more printed -1 and hid the later sessions; a count
  of 0 put the next session's tracks under it - now `CISOImage::DumpInfo` walks the sessions by 340's
  `SalIsoSessionTracks` (unsigned, at most the tracks left), prints each session with the tracks it gets,
  and lists the tracks no session covers under a new line "Tracks not in any session" (`IDS_INFO_NO_SESSION`
  1157, translated; cs/sk/hu/ro pinned to the module's terms). Limits: every declared session is printed,
  also empty ones (a crafted image with many SINF chunks gives a long text); the saltests rows
  (`TestIsoSessionDump_370`) copy the loop, the probe is the proof. From backlog item
  `iso-plug-in-the-image-information-of-an-nrg-image-reads-past`. Probe `iso370_probe` (F3 by command 742,
  the dump read from the disk cache's `iso_dump.txt`; images `img370.py` + 334's `img334.py multi_extra`)
  6 / 10 -> 16 / 0; regression 340 14 / 0; saltests 30,091 / 0; refute-first review 1: no MUST / SHOULD,
  its own pre-fix build 6 / 10, three NOTEs recorded.
- 371-backlog-app-live-editing: the backlog app (344) was read-only whenever the loop lived and for
  the whole of a run (hours), and *In progress* showed 0 during a run (the board is read from
  `main`, where the running item is still an open row) - now the backlog can be changed at any time
  but the two short moments a run itself is on `main`: while a loop lives a change is committed on
  `main` at once; while a run holds the run lock on its branch the backlog tool runs in the app's
  sparse detached side worktree of `main` (`.git/tandem-backlog-app/main-worktree/`), the change is
  committed there and `main` moves by compare-and-swap (`git update-ref` with the expected old
  value), the primary working tree is never touched, the running item is frozen (its own and
  indirect changes refused, the hidden row put back into reorders), and the run merges `main` at
  its end by the recipe of step 9. The loop holds the app's edit lock while a run starts (until the
  run lock names a branch) and while it returns (`bin/backlog-loop.sh returning`, called by the
  skill at step 9); the gate shows `run-starting` / `run-on-main` then and opens again by itself.
  The running item is overlaid into *In progress* with its feature number, "next up" leaves it out
  (`backlog.py next --except`); a typed position and *Move to the top* on the item page and in the
  tables (a reorder); a conversation with Claude about one item in a window of its own (one
  `claude -p` process in bidirectional stream-json mode, the file tools only, transcripts in the
  state folder, a budget setting). Traps:
  - Moving `main` while the primary tree has `main` checked out leaves that tree with a staged
    reversal of the change (measured by the first side-worktree test): the swap happens only when
    the primary HEAD is a branch, checked under the edit lock; the loop's holds close the windows.
  - The revisions a page holds during a run are blob hashes (LF); the maintainer's repository checks
    out CRLF (`core.autocrlf true`, `text=auto`), so the side worktree's files would never match
    (review MUST): the worktree is configured `--worktree core.autocrlf false`, `core.eol lf`
    (possible because `sparse-checkout` enables `extensions.worktreeConfig`); the fixtures, whose
    blobs are CRLF, pass the same way. A sparse pattern `specs/*/spec.md` missed feature folders
    without that file (`feature-missing` findings): the folders are created empty from the tree.
  - A read-only git allow-list is not read-only: `git log --output=<file> --format=<text>` writes
    any file (review MUST) - the conversation has Read, Grep and Glob only.
  - The loop tests play the app from the test's own process: the loop recognises its hold by the
    lock's exact text, not by pid. A waiting loop holds the lock for a second at every precheck: the
    gate ignores that hold (the queue waits for it), else the banner flickered.
  - Two fixtures wrote a run lock dated 2026-10-30, stale after 24 hours: dates are computed.
  Evidence: test_loop 113 / 113 (4 new), test_backlog 112 / 112, vitest 329 / 329 (new: gate 15, side
  worktree 6, channels 8, overlay 4, chat 9; the soak opt-in), Playwright 34 / 34 on Edge (new: live edit during a
  `branch-hang` run with the merge recipe, positions, the chat window), soak 20 branch runs x 3 changes 60 / 60 and 200 changes against 20 branch runs 200 / 200 (0 lost, 0 runs on a dirty
  tree), every page of
  the app browsed on a copy of this repository (24 pages, 0 console errors, writes 2 / 2); one
  refute-first review (2 MUST, 4 SHOULD, 5 NOTE - fixed or recorded). Owed to a person:
  `backlog-app-live-edit-real-run` (the first real run with a change made during it).
- 372-wsl-activation-freeze: every switch back to the program with a WSL folder
  (`\\wsl.localhost\Ubuntu`) in a panel froze it ~400 ms with the busy cursor - now the window
  answers at once. The cause was not the listing (1-12 ms on 9P) but `ChangePathToDisk`'s
  `Sleep(400)` + second listing on every refresh of a monitored folder whose change notification
  failed (9P has none) - it ran on the UI thread 200 ms after each activation; and a stopped
  distribution (~2 s first answer) blocked the synchronous `CheckPath` of `CFilesWindow::Activate`.
  Both now ask a per-panel worker (`StartBkgndPathCheck`, the check-path thread's own test moved
  into `SalTestPathAccessible`) and act on its posted answer only while the panel still shows the
  folder (rule `src/common/salbkgndcheck.h`): activation of a network folder -> the same refreshes
  as before; 400 ms after such a refresh -> refresh again only when the folder is gone (no
  re-listing, no loop). A hung worker (dead redirector) is abandoned after 10 s or when the panel
  shows another folder (generation number; review 1). Limits: the ~150 ms idle clipboard check
  that every activation pays, also locally, remains (Inbox
  `every-activation-of-the-program-blocks-it-150-ms-in-the-idle`); the ESC "go to a fixed drive"
  escape of the synchronous check is gone for network folders; a folder that exists but cannot be
  listed is no longer left by the verification. Trap: a negative-control copy built under `%TEMP%`
  (MSB8029) kept stale objects - rebuild it. From backlog item
  `switching-back-to-tandem-commander-freezes-it-briefly-while`. Probe `act372_probe.ps1` WSL late
  waits 392-411 ms -> <= 5.1 ms (16 PASS, 4 NOT DRIVEN: cursor); saltests 30120 / 0; two
  refute-first reviews (0 MUST; hung-worker negative control `probe/review2`). Owed to a person:
  `check-by-hand-switching-back-with-a-wsl-folder-in-a-panel-no`.
- 373-wsl-share-list: `\\wsl.localhost`, `\\wsl.localhost\`, `\\wsl$` in Change Directory and the
  way up from `\\wsl.localhost\<distro>` (284) ended in "(53) The network path was not found"
  instead of the share list of 125 - now they offer the WSL distributions. WSL is no SMB server:
  `NetShareEnum` answers 53 (sometimes 1707 when asked again), and 53 skipped the second way
  (`WNetOpenEnumW`, the network providers), which WSL's Plan 9 provider answers at once. Now 53
  with no share asks the providers too (rules `SalUncShareListAsksProviders`,
  `SalUncProviderListError`, `SalUncServerNotFoundErr` in `saluncserver.h`); 51 / 1231 / 1232 keep
  the old route; both ways failing -> the familiar 53. **Trap: keep the order** - asked right after
  `NetShareEnum` failed, the providers answer a missing server 1203 within milliseconds (Windows
  knows the name then); asked first they wait their own full timeout (21 s for an address that
  never answers) - so no second timeout today, a cold provider question would cost one. Limits:
  measured with the WebClient (WebDAV) service stopped; a provider returning deeper remote names
  (`\\server\a\b`) would be offered by the last part (125's code, unmeasured). From backlog item
  `wsl-localhost-offers-no-share-list`. Probe `wslshares_probe.ps1` (real route, no seam): negative
  W1/W3/W4 FAIL -> 14 / 14 PASS, times to the 53 box unchanged (1.3 s, 21 s); saltests 30120 ->
  30155; one refute-first review (no MUST / SHOULD; NOTE 2's older half -> Inbox
  `share-list-a-list-a-server-never-finishes-more-data-without`).
- 374-wsl-drive-item: the Change Drive menu (Alt+F1 / Alt+F2) and the drive bar had no way to the WSL
  Linux file systems (Explorer's *Linux* node) - the user had to type `\\wsl.localhost\<distro>` -
  now the menu lists `Linux - <distribution>` per installed distribution (after the cloud storages,
  before Network, the Tux icon of `System32\wsl.exe`, the current one checked when the panel is on
  it) and the drive bar holds one WSL button (a drop-down with several distributions), both opening
  `\\wsl.localhost\<name>` through `ChangePathToDisk`; a new option *Linux Distributions (WSL)* on
  the Change Drive page (`Change Drive Show WSL`, default on) hides them. The distributions come
  from `HKCU\...\CurrentVersion\Lxss` only (`State` absent or 1) - building the list never starts
  WSL (probe NO-VM), the WSL part costs ~0.9 ms. Pure rules `src/common/salwsl.h` (usable name -
  no `\ / : * ? " < > |`, control characters, a trailing `.` / space that Windows would strip;
  the path refused when it does not fit; path-on-distro for `\\wsl.localhost\` and `\\wsl$\`;
  `&` doubled; a 24-bit fingerprint folded into the cloud storages mask so that the bars are rebuilt
  when the set changes). **Traps**: new `CDriveTypeEnum` values go at the end (289's probe relies on
  the numbers); the configuration may already show the drive bar - `CM_TOGGLEDRIVEBAR` then hides
  it; a one-element array returned from a PowerShell function unrolls; the drive bar can be rebuilt
  inside its own drop-down's `Track` - the drop-down reads its own copy of the list (review 1).
  Limits: not on the Altap / Open Salamander settings import (rule 245 FR-016; Inbox decision
  `should-the-settings-import-carry-the-new-wsl-option-of-the`); a distribution added later reaches
  the bar at the next Alt+F1 or drive change, as the cloud storages do. From backlog item
  `change-drive-menu-and-drive-bar-have-no-wsl-item-for-the`. Probe `wsl374_probe.ps1` (seams
  `TC_PROBE_DRIVES_DUMP` + new `TC_PROBE_WSL_LXSS`, negative control = `main` built in a worktree)
  2 PASS / 11 FAIL -> 13 / 0; saltests 30155 -> 30227; one refute-first review (no MUST / SHOULD,
  NOTEs 1-3 fixed); person step `check-by-hand-the-wsl-items-of-the-change-drive-menu-and-the`.
- 375-idle-clipboard-check: switching back to the program blocked it ~140 ms on every activation,
  also with local folders, while another program kept the clipboard open - now it answers at once.
  The idle clipboard check that every activation requests (`CMainWindow_RefreshCommandStates`) ran
  `IsTextOnClipboard`, which retried `OpenClipboard` 10 x `Sleep(10)` (~155 ms) and then gave up;
  it now tries once (`IsTextOnClipboard(noWait, &busy)`) and a busy clipboard is looked at again
  every 500 ms, at most 10 times (pure rule `src/common/salclipcheck.h`, main-window timer
  `IDT_CLIPCHECKRETRY` 956); a menu showing the paste commands (main menu, archive and panel
  context menus) looks again at once while the last check found the clipboard busy
  (`RequestIdleClipCheckIfBusy`, review 1). *Restore Selection* keeps the waiting form. Results
  are as before for a readable clipboard and for a busy one (all FALSE). **Traps**: the block is
  not a hidden-desktop effect - the queries cost < 1.1 ms on both desktops; feature 372's
  "every activation" was measured while the workstation was locked (no process can open the
  clipboard then: pre-fix build 125-143 ms under that state, the same range); a clipboard holder
  that opens with a NULL window did not block other openers - the probe helper uses a window; a
  PowerShell local `$holder` shadowed the parameter `$Holder` (names are case-insensitive).
  Limits: only the text query reports busy (a hold released between `OleGetClipboard` and
  `OpenClipboard` leaves *Paste* of files off until the next trigger, as before); for holds
  shorter than ~150 ms the states are off for up to 500 ms. From backlog item
  `every-activation-of-the-program-blocks-it-150-ms-in-the-idle`. Probe `act375_probe.ps1`
  (rows FREE / HELD, helper `clip_hold.ps1`) HELD 15+140..142 ms FAIL -> <= 2.9 ms PASS; saltests
  30227 -> 30237; one refute-first review (no MUST; SHOULD 1 and NOTE 4 fixed, its cdb count
  proved the later looks); person step
  `check-by-hand-the-paste-commands-after-switching-back-with-a`.
- 376-qs-enter-no-flash: opening a folder found by quick search (Enter, double click, Ctrl+PageDown)
  showed the whole unfiltered parent folder before the new folder - now the panel goes from the
  tinted filtered view straight to the new listing. Not intermittent as reported: `EndQuickSearch`
  -> `QFEndView(TRUE)` -> `RefreshListBox` ends with `PaintAllItems`, a synchronous drawing (not a
  stray paint message), every time before `ChangePathToDisk` reads; it is seen when the read takes
  longer than a screen refresh. `RefreshListBox(..., paint = FALSE)` lays out only (item count,
  top index, offset; no scroll bars, no boundary correction - it draws - no header, no items);
  `EndQuickSearch(TRUE)` uses it and sets `QFPaintDeferred`; a scope guard in `Execute` calls
  `QFFinishDeferredPaint()` on every return (draws the parent if nothing drew since, then
  `QFUpdateIndication`). The full listing is still back before the path change (rule 244).
  **Traps**: clang-format on `fileswnd.h` reflows unrelated old lines - revert those hunks; the
  failure rows (DENY access-denied, GONE deleted folder) are drawn by `Execute` /
  `ChangePathToDisk` themselves, not by the guard, and a removed `subst` drive goes to a rescue
  path - the guard-only routes (Esc or timeout on a slow network check, a plug-in FS that stays)
  are not driven (review 1). Limits: the remembered top index skips the boundary correction (the
  return applies it); other path changes during a search still draw first (Inbox
  `leaving-a-folder-by-other-ways-during-quick-search-briefly`). From backlog item
  `opening-a-folder-found-by-quick-search-briefly-shows-the`. Probe `qs376_probe.ps1` (pixel
  sampling of the list box while a 30,000-file folder is read) FLASH 35-39 PARENT samples per
  round -> 0, NEW at ~306 ms unchanged; feature 244 probe 45/0; one refute-first review (no MUST,
  SHOULD 1 fix-log corrected); person step `check-by-hand-that-opening-a-folder-found-by-quick-search`.
- 377-uniso-udf-metadata-order: a UDF 2.50 disc image written by Windows' own image writer IMAPI2FS (a metadata
  partition, the revision of Blu-ray discs) did not list in the ISO plug-in - Enter and Unpack showed "Cannot read
  sector #00000000." and "Error reading directory structure at sector #FF567539. Incomplete content of ISO image.",
  no file could be extracted (the image was kept) - now it lists and unpacks like the UDF 2.01 image of the same
  files: `CUDF::ReadPartitionMap` only records the metadata file's location (`CPartitionMap::MetadataFileLocation`,
  `HasMetadataFile`), and `CUDF::ReadSupportingTables` reads the metadata file entry after the whole main
  descriptor sequence (the same read, box and 361 refusal as before). IMAPI2FS writes the logical volume
  descriptor (sector 34) before the partition descriptor (35); the entry was read from `PD.Start + 0` while
  `PD` was not read yet (uninitialised - the read failed). No UI string. Traps: a PD-first copy of the same image
  (`img377.py swap`) lists on main too - the control that proved the order is the cause; keying the moved read on
  `Type == mapMetadata` alone would have started a read for an unknown map whose unset `Type` reads 3 in Release
  (review 1, flag added); a Bash here-document collapsed a probe edit's backslashes again (nothing written).
  Limits: Enter is driven only by 361's `L-IMAPI250` (Enter on a 2.50 image: no window now; the listed names are
  not checked - the same `Open` / `ListDirectory` path as Unpack); the metadata mirror file is still
  unused; a folder of several blocks in a metadata partition is still read physically after its first block
  (Inbox `iso-plug-in-a-udf-folder-of-several-blocks-in-a-vat`); the LVD's partition map count is unbounded
  (older, Inbox `iso-plug-in-a-crafted-udf-partition-map-count-reads-past-the`); no real Blu-ray image. 356's
  probe row `N-U250` is now `C-U250` (extracted, deleted); 361's `L-META5` now reaches the metadata caller. From
  backlog item `iso-plug-in-a-udf-2-50-image-written-by-windows-imapi2fs`. Probe `iso377_probe` (IMAPI2FS seeds by
  356's `imapiudf356.ps1`, `img377.py swap` / `metafar`) 10 / 2 (C-U250, C-U250SUB) -> 12 / 0; regressions 356
  56 / 0, 358 52 / 0, 361 24 / 0; saltests 30,237 / 0 (no new rule); refute-first review 1 (no MUST; negative
  control with main's `uniso.spl` 10 / 2; SHOULD unset map type fixed; NOTE map count -> Inbox).
- 378-uniso-udf-partition-maps: a damaged or crafted UDF disc image whose logical volume descriptor declared more
  partition maps than its sector or map table held (or a map of length 0) was opened as if valid - the ISO
  plug-in walked the maps by the declared count and each map's own length, past its 2048-byte sector buffer on
  the stack (other bytes taken as partition maps) and, with a length of 0, recorded one map per declared map
  (up to 2^32) - now the maps are read only inside the sector and the declared table, and a count, map length
  or table that does not fit refuses the UDF volume before any map is recorded ("Error reading directory
  structure at sector #..." with the descriptor's sector, `quiet` honoured): a UDF-only track does not open, an
  ISO 9660 + UDF image lists its ISO 9660 part with the listing marked, a whole unpack with "Delete archive
  after unpacking" keeps the image. Rule `src/common/salisoudfmaps.h` (`SalIsoUdfLvdMapsFit`: the area
  [440, min(held, 440 + MT_L)), each map's header, length >= 2 and >= the bytes read from its type - type 1: 6,
  type 2: 44 - and end inside it; count 0 and a table longer than the sector whose maps fit are read as before);
  `CUDF::ReadLVD` returns BOOL, `CUDF::MapsRefused` is read by `CUDFISO::Open` like 358's `VatMissing`. No UI
  string. Traps: the read past the buffer never crashed in the GUI (the stack bytes past the sector gave maps
  that were taken) - the probe tells the builds apart by acceptance, the rule's saltests by a guard page;
  review 1: an ISO 9660 + UDF image **without the UDF anchor at 256** was not marked (330's sign of a UDF part is
  the anchor) and a whole unpack deleted it after extracting the ISO part - the flag fixed it; review 2: the
  mark is set without `HasUDF` (ISO 9660 + HFS / APFS tracks also open a UDF part; not probed). The maintainer's
  Tandem Commander was running at the start: the before run used a frozen copy of the HEAD build
  (`%TEMP%\tcudfmaps_before`). Limits: compatibility measured with IMAPI2FS images only (stricter than Linux for a
  count past the maps in the table); the first bad descriptor refuses the volume (no reserve sequence, older);
  an unknown map type still leaves its translation undefined (Inbox
  `iso-plug-in-an-unknown-udf-partition-map-type-leaves-its`); a well-formed IMAPI2FS ISO 9660 + UDF image is kept
  by a whole unpack (rest rule, older, Inbox `iso-plug-in-an-iso-9660-udf-image-written-by-windows-is-kept`). From
  backlog item `iso-plug-in-a-crafted-udf-partition-map-count-reads-past-the`. Probe `iso378_probe` (IMAPI2FS
  seeds, `img378.py` count / len0 / table / run / many / noanchor) 11 / 7 -> 22 / 0 (frozen HEAD build on all 22
  rows: 15 / 7); regressions 356 56 / 0, 358 52 / 0, 361 24 / 0, 377 12 / 0; saltests 30,275 / 0 (+38; mutants of
  the table bound and of the header bound fail - the latter by an access violation at the guard page);
  refute-first reviews: review 1 (MUST no-anchor hybrid deleted, fixed; SHOULD guard-page test and helper name,
  fixed), review 2 (no MUST / SHOULD; NOTE HFS / APFS hybrids fixed, NOTE unset map type -> Inbox).
- 379-plugin-encoding-verdicts: the 78 findings of `check_encoding.py --plugins` (feature 239) had
  never been read - real encoding defects in the plug-ins hid among false positives. Now every site
  has a verdict (`specs/379-plugin-encoding-verdicts/verdicts.md`, 82 rows: 239's 78 + 4 new Code Viewer
  table-name probes from 262): 64 false positives carry `// encoding-check: allow <rule> - <reason>`
  (comment lines only), 17 real defects stay reported, each with an Inbox item, 1 fixed (the FTP
  listing probe, by 269). Continued the stopped 255 (carry-over `git apply -3`, 1086 commits behind,
  one conflict at the fixed FTP site); its open points re-judged as latent real defects: CheckVer's
  filter list (UTF-8 module names in an ANSI list box) and the TAR / UnCAB / UnMIME archive-name probes
  (the vendored 7-Zip converter writes an unpaired surrogate as 3-byte WTF-8 on Windows; UnCAB then
  fails the whole cabinet). Traps: a wrapper or macro hides the sink - review 1 found `OLE2T` =
  `OLE2A` (Automation without `_UNICODE`) feeding `CreateWindowExA` captions and registry value names
  behind a "shown only" marker, review 2 the `_bstr_t` narrowing next to it; the scan reads `.cpp`
  only. Found on the way: the core registry facade deletes values and opens keys with the A API
  (`registry-wide-deletevalue-and-key-names`), the Registry Editor returns a cut full key path as
  success (`regedt-full-path-cut-reported-as-success`). Limits: the archive-name and CheckVer defects
  are shown by reading only; `plugin-encoding-scan-strict-in-build` still lacks the new TAR / UnCAB
  items in `depends-on` (logged on it; an agent may not change it). From backlog item
  `check-encoding-plugin-findings`. Scan 81 -> 17 (= the real rows); markers stripped in a copy -> 81
  = baseline; a planted `SetWindowText(h, fileName)` reported; refute-first reviews: review 1 (MUST
  Automation `OLE2A` rows, fixed; SHOULD core registry facade -> Inbox, UnCAB item understated,
  fixed), review 2 (no MUST; SHOULD `_bstr_t` layer added to the item, Registry Editor cut path ->
  Inbox).
- 380-regedt-full-path-cut: in a Registry Editor key, a path typed relative to it (Change Directory,
  command line `cd`) whose full path is over 259 bytes of UTF-8 sent the panel, without a word, to the
  path cut at 259 bytes - another existing key when one had that name (measured), or a cut inside a
  character ("Unable to open ...\uFFFD"). `GetFullFSPath` tested the `DWORD` result of `WStrToU8` with
  `>= 0` (always true) and `WideCharToMultiByte(CP_UTF8)` fills the buffer before failing (error 122).
  Now the plug-in refuses it ("too long path name", `success = FALSE`, the panel stays, Change Directory
  re-opens), also for a failed conversion of the typed path; the focus names after Quick Rename and a
  rename by Move are empty instead of cut (the rename itself stays done, as New key already did); Find's
  *Focus* checks both conversions. Traps: an unsigned result compared `>= 0`; `Error()` appends the last
  error's text - clear it. Limits: the core's buffer is `MAX_PATH`, so every relative path under a key
  deeper than 259 bytes is refused (Inbox `relative-path-under-a-deep-plug-in-file-system-path-is`); the
  core cuts the focus name of `ChangePathToPluginFS` (Inbox
  `changing-to-a-plug-in-path-cuts-the-name-to-focus-at-259`); the rename and Find guards are proven by
  reading. From backlog item `regedt-full-path-cut-reported-as-success`. Probe `regpath380_probe`
  (SHORT / EXACT 259 bytes / LONG / CJK) 6 / 2 -> 8 / 0 (reviewer's own negative control with the old
  `regedt.spl`: 6 / 2); refute-first review: no MUST / SHOULD; NOTEs last-error text and Find message
  parent fixed, core focus-name cut -> Inbox.
- 381-uncab-wtf8-name: a cabinet whose entry was flagged UTF-8 and named with an unpaired surrogate (the
  3-byte WTF-8 form a Windows packer writes for a name NTFS allows) could not be opened or unpacked at
  all - not even its other files - and without any message: UnCAB's strict UTF-8 test refused the name,
  the notify callback returned -1 and `FDICopy` ended as a user abort, which `FDIError` shows silently.
  Now such a name is listed and extracted byte for byte under its exact name; a flagged name that is not
  even WTF-8 is still refused; unflagged and next-cabinet names stay code page. The rule is the
  header-only `src/plugins/uncab/cabname.h` (`CabNameReadAs`) on a new plug-in helper `SplIsWtf8`
  (`splunicode.h`, the feature 089 decoder). Traps: the item claimed an "FDI error" window - measured,
  there is none; `SplIsWtf8` also reads a pair written as two 3-byte sequences (CESU-8 style) as that
  pair, as the core's `SalU8ToW` does (review NOTE). Limits: a refused name still fails the cabinet
  silently (Inbox `uncab-a-cabinet-whose-entry-name-is-refused-fails-without`); continued entries of a
  multi-cabinet set (now also WTF-8 when guessed) are proven by unit checks and reading only; which real
  CAB writers produce such names is not measured. From backlog item `uncab-wtf8-flagged-name-refused`.
  Fixture `probe/cab381.py` (stored MS-CAB writer, accepted by `expand.exe`); probe `cab381_probe`
  14 / 4 -> 18 / 0; saltests `TestCabName381` exhaustive over all 1-3 byte strings against the core,
  negative control (strict rule) 10 failed; plug-in scan 17 -> 16; refute-first review: no MUST /
  SHOULD (reviewer's negative control with the old `uncab.spl`: 14 / 4), NOTE CESU-8 comment and vector
  fixed.
- 382-arc-case-twins-path: a folder of a TAR or 7z archive opened by a path typed in another case
  (`t.tar\DOCS` for `Docs` - command line, Change Directory, hot path) opened the archive's ROOT,
  silently, when any other folder held case twins (`X\a.txt`, `X\A.txt`: the whole listing is
  case-sensitive since 252) - a following Select All + F5 copied the whole root. Now
  `ChangePathToArchive` resolves the typed path in a case-sensitive listing before its shortening
  loop (`SalArcPathResolveCase`, `src/common/salarcpathspell.h`, saltests; core accessor
  `CSalamanderDirectory::ResolvePathCase`): each leading component exactly first (first match, as
  `GetFiles`), else by the ONLY folder equal ignoring case - accepted by the legacy fold `StrICmpEx`
  (what 273 opens without twins), counted by `StrICmpEx` or `SalNameCompareOrdinalCI` and by the
  folder's FILES (a file `DOCS` beside the folder `Docs` keeps `DOCS` focused - review SHOULD); the
  rest stays as typed for the loop; before the "same path" check. Traps: the listing's comparison
  rule (`SalDirStrCmp`, its consumers) is untouched - only the typed path is lenient; a Bash
  here-document wrote a form feed and a tab into the probe (123's trap - fixed with a script file);
  the legacy fold takes `Ú` / `Ê` (C3 9A / C3 8A, cp1250) as equal, so typed `\Ú` opens `Ê` -
  as a twin-free archive already does since 273. Limits: two twins equal to the typed name (`Docs` /
  `DOCS`, typed `docs`) still open the root silently (Inbox
  `a-path-typed-into-an-archive-that-matches-two-case-twins`); covers every case-sensitive listing
  (Unix-made ZIP, UnISO - not probed); the panel already inside the archive is proven by reading. From
  backlog item `a-path-typed-in-another-case-into-an-archive-with-case-twins`. Probe
  `arctwins382_probe.ps1` 14 / 6 -> 24 / 0 (FILEX row added by the review); negative control (the
  loose step disabled) saltests 12 failed, probe 14 / 6; 273's probe 12 / 0, 252's 16 / 0; one
  refute-first review (no MUST; SHOULD file twin fixed, SHOULD ambiguous case -> Inbox).
- 383-arc-typed-target-case: Copy (F5) / Move (F6) from disk with the target typed as a folder
  inside an archive in another case than the archive spells it (`x.7z\DOCS\` for `Docs`, also
  `\dOCS\sUB\`, `\DOCS\New\`, with case twins elsewhere) packed into a new folder `DOCS` beside
  `Docs` (7z and ZIP alike - ZIP has no case rule of its own) - now `FilesAction` (`src/fileswn8.cpp`,
  `RespellTypedArchiveRoot383`) re-spells a copy of the typed root before `PackCompress` with 382's
  `ResolvePathCase` over the archive's listing (a panel's listing of the same archive when its date
  and size are unchanged, else `PackList`, released as 153 does) and lays it over the typed root with
  `SalArcPathApplyResolved` (`src/common/salarcpathspell.h`, saltests): a component only when the
  file system's rule (`SalNameEqualOrdinalCI`) takes it as the same name, the missing tail as typed.
  Traps: the listing's byte fold takes different letters as equal (`Č` C4 8C == `Ĝ` C4 9C under
  cp1250 / cp1252) - the first version packed typed `Č\` into `Ĝ` and replaced its member after an
  overwrite question (review MUST); a Python replacement from a Bash here-document wrote the C
  escapes of saltests as bytes and LF line ends (restored, redone with the editor); `CSalamanderDirectory`
  needs `zip.h`. Limits: a non-ASCII case pair (`Č` typed, `č` in the archive) still packs beside it
  (Inbox `typed-archive-target-non-ascii-case-makes-a-twin`); the panel route still opens `Ĝ` for a
  typed `Č` (Inbox `archive-path-typed-opens-another-letter-equal-by-byte-fold`); one extra listing
  per Copy / Move into an archive no panel shows unchanged (also a plain F5 into an archive panel
  whose archive changed); a cancelled listing packs with the typed spelling. From backlog item
  `copying-into-an-archive-folder-typed-in-another-case-packs`. Probe `arctarget383_probe.ps1`
  22 / 10 -> 44 / 0 (rows PANEL and FOLD / FOLDOW added); negative controls: the call disabled 24 / 12,
  only the own listing disabled 34 / 10 (PANEL passes alone), the same-name test disabled saltests
  6 failed and FOLD rows 4 / 4; 273's probe 12 / 0, 382's 24 / 0; two refute-first reviews (1: MUST
  fold fixed, SHOULD branch control done; 2: no MUST / SHOULD, a comment corrected).
- 384-ftp-joined-column: a file on a code-page (legacy) FTP server whose name a listing rule builds
  from several parts (IBM z/VM CMS lists `NAME TYPE`; the rule joins name, `.` and type with
  `add_string_to_column`) was shown and addressed under another name when both parts had letters
  outside ASCII - the column's value, already decoded to UTF-8, was joined with the next part's raw
  bytes and decoded again, so the first part was read in the code page twice (`nameč.extč` ->
  `nameÄŤ.extč`; DELE / RETR / rename reached no file) - now the parser keeps, thread-locally for
  the line being parsed, the listing bytes each name / text column was assigned from
  (`CFTPLineRawColumns`, `parser2.cpp`; reset with `emptyCol` per line and rule attempt; a cut of
  white space cuts the bytes too, `assign(<col>, <col>)` copies them), and the join decodes the
  listed bytes once - main's decode with the listed head instead of its UTF-8, so right wherever
  main was right. Only a column whose bytes are unknown (re-assigned by `cut_end_of_string`; no
  built-in rule joins after that) falls back to decoding the parts one by one
  (`FTPListingJoinFieldU8`, which remembers the joined value as a code-page name of the server for
  a "mixed" server; pure rules `SalFtpJoinBuild` / `SalFtpJoinPartHandling` /
  `SalFtpJoinedFieldIsCodePageName` in `salftpsrvenc.h`, saltests). Traps: the first version never
  decoded the head again - a code-page head whose bytes happen to be valid UTF-8 (cp1250 `zĂ©` = C3
  A9 = UTF-8 `zé`) became another file's name and F8 deleted that file (review 1 MUST); rebuilding
  the head's bytes from the server's code-page name set fails on the same case (the other file
  registers `zé`); ftpmini needs a z/VM SYST reply or a UNIX rule takes the listing; a "mixed" server
  is made with ftpmini by a cp1250 name whose bytes are valid UTF-8; End focuses another item once
  names sort right (A-breve sorts with "a") - rows position by Home + Down; clang-format of whole
  `saltests.cpp` / `ftputils.*` reformats hundreds of unrelated lines. Limits: a non-ASCII literal
  in a rule joined to a code-page head is decoded in the code page (as before); `assign(<name>,
  <column>)` still decodes a decoded text with name evidence (Inbox
  `ftp-a-listing-rule-assigning-one-column-to-another-decodes`); no real z/VM server. From backlog
  item `ftp-listing-rule-joins-utf8-with-raw-bytes`. Probe `ftp384_probe.ps1` (ftpmini with a z/VM
  listing form, LISTFMT `zvm`) 6 / 2 -> 16 / 0 (MIX-HEADCP / MIX-BOTH / MIX-TAILCP and REG-COINC
  added by review 1; main fails MIX-HEADCP, the first version fails REG-COINC); 288 20 / 0, 269
  14 / 0, 224 16 / 0; saltests 30,496 / 0; two refute-first reviews (1: MUST fixed by the byte
  provenance, SHOULD mixed rows added; 2: no MUST, SHOULD cut keeps the bytes fixed).
- 385-ftp-path-name-rule: on an FTP server of a case-insensitive path type (Windows, NetWare, OS/2,
  VMS, MVS, IBM z/VM, Tandem, AS/400) "the same server folder" was decided by the code-page byte fold
  over UTF-8 bytes: on code page 1250 the folders `Č` and `Ĝ` were one folder and `Č` / `č` two. An
  upload into `/Ĝ` while another upload into `/Č` was open took `/Č`'s cached listing and stored
  over the existing `x.txt` without the overwrite question - **data loss**, measured (the item
  assumed none) - and the cache missed its own folder spelled in another case. Now
  `FTPIsPrefixOfServerPath` calls the header-only `salftpsrvpath.h` (`SalFtpServerPathIsPrefix`):
  the paths are walked separator by separator and name by name, each name by the 092 rule
  (`SalNameOrderEqualCI`); byte counts are never compared across the two paths (case pairs differ
  in UTF-8 length, U+0250 / U+2C6F); the trailing-separator, root, `[000000` and VMS escape rules
  are the old ones; Unix / unknown types stay byte-exact. All 22 callers unchanged (upload listing
  cache, opened-file lock, listing cache and its invalidation, panel path / history, Create
  Directory, change notification, the explore's cycle check - which still detects every real
  cycle, `CExploredPaths` stays the byte-exact backstop). Traps: PowerShell variable names ignore
  case (`$Ccaron` / `$ccaron` were one variable - the first probe run compared `č` with `Ĝ` and
  passed); 323's ftpmini answers SYST as UNIX - the copy takes `FTPMINI_SYST`; `-OutFile` must not
  be the `-Log` file of `run_on_hidden_desktop.ps1`. Limits: whether a VMS / AS/400 server joins
  `Č` / `č` is unknown (the 092 rule is assumed, review SHOULD); the regression probes 215 / 224 /
  233 / 277 use a UNIX-type server and do not reach the changed kinds; the opened-file lock not
  driven in the GUI (saltests); the upload cache's `FindPath` slot bug is older (Inbox
  `ftp-upload-listing-cache-lookup-remembers-a-slot-number`). From backlog item
  `ftp-server-path-compare-code-page-fold`. Probe `ftp385_probe.ps1` (Windows-type ftpmini) 5 / 1
  -> 6 / 0; 215 12 / 0, 224 16 / 0, 233 3 / 3 as recorded, 277 10 / 0; `TestFtpServerPath385`
  (exhaustive ASCII equivalence with a copy of the old rule, 0 differences over 1.2 M - 4.9 M pairs
  per kind; 38 non-ASCII rows, the old rule fails the 22 marked ones); saltests 30,586 / 0; one
  refute-first review (no MUST; SHOULDs recorded, NOTEs: one Inbox item, header formatted).
- 386-mydocs-path-whole: the Documents drive (drive bar button, Alt+F1/F2 *Documents*, Ctrl+;)
  opened another folder when the Documents path needs more than 259 bytes of UTF-8:
  `GetMyDocumentsOrDesktopPath` (`shellib.cpp`) copied it into the caller's `MAX_PATH` buffer with
  `lstrcpyn` - the folder named like its 259-byte prefix (90 CJK letters, measured) - and its own
  520-byte buffer made a path of more than 519 bytes fall to the **Desktop** even for long-path callers
  (measured by review 1: 200 letters). Now the header-only `salmydocs.h`
  (`SalDocumentsOrDesktopToU8`) decides: the whole path or refused (a Documents path that does not
  fit is not replaced by the Desktop); the helper reads both folders wide; the drive, Ctrl+; and the
  wide File Open / Save fallbacks hold `SAL_MAX_PATH_UTF8`; the rescue path keeps `MAX_PATH` and
  takes its drive-root fallback (settings page / plug-in value `MAX_PATH`, Inbox
  `rescue-path-goes-to-the-windows-drive-root-when-documents`). Traps: the program copies its
  environment through the code page at start (`CEnvVariables`, `salamdr7.cpp`) - a CJK value of a
  variable passed by the launcher arrives as `?` (Inbox
  `environment-variables-passed-to-the-program-arrive-as`), so the Debug seam
  `TC_PROBE_MYDOCS_FILE` names a UTF-8 file; the drive bar's Documents index is in the dump's `ALL`
  lines, not its `ITEM` lines; a drive letter that does not exist never reaches the rescue path - a
  subst drive whose folder denies listing does. Limits: a Documents path of 260+ units still gives
  the Desktop (Inbox `a-documents-folder-of-260-or-more-characters-opens-the`); Ctrl+; not driven
  (person step `confirm-ctrl-opens-a-long-documents-folder-whole-on-a-real`). From backlog item
  `my-documents-drive-opens-a-cut-path-when-documents-needs`. Probe `mydocs386_probe` 2 / 3 -> 5 / 0
  (LONG prefix -> whole, LONG200 Desktop -> whole, RESCUE-LONG prefix -> drive root); saltests
  30,699 / 0 (`TestDocumentsPath386`, the old copy rule as negative control); one refute-first
  review (no MUST; SHOULD 1, 2 = the RESCUE and LONG200 rows, added; NOTE 1 -> Inbox).
- 387-regedt-view-text-cp: Registry Editor View (F3) of a text value (REG_SZ / REG_EXPAND_SZ /
  REG_MULTI_SZ), on a multi-byte ANSI code page (UTF-8 65001, 932 / 936 / 949 / 950), converted the
  text into a space of one byte per UTF-16 unit and wrote that many bytes: a non-ASCII text did not
  fit, the conversion failed and the viewer showed the partial bytes, a stale heap byte and a NUL
  (`a€` -> `a`, garbage; `čččč bar` without ` bar`) - now `SalRegViewExportBytes`
  (`src/common/salregfind.h`, on 278's `SalRegFindTextToCodePage`) decides what `ExportValueData`
  writes: the whole converted copy and its count, or the data as stored (another type, the switch
  off, a text that cannot be converted - never a partial result); a short write of the temporary
  file is now an error (it was `WriteFile(...) || written != size`). Traps: on code page 1250 old
  and new write the same bytes, so the GUI case is a person step
  (`registry-editor-view-confirm-f3-shows-a-whole-non-ascii-text`; review 1 notes an
  `activeCodePage=UTF-8` manifest on a copy of the exe could drive it, not tried); the first
  saltests run after a header-only change can use an exe not yet relinked - check its time stamp.
  Limits: the `RegOpenKeyExW` failure of `ExportValueData` still goes on with an unset handle
  (Inbox `registry-editor-view-a-key-that-cannot-be-opened-is-still`). From backlog item
  `registry-editor-view-of-a-text-value-cut-text-and-a-stray`. saltests 30,699 -> 30,724 / 0
  (`TestRegViewTextToCodePage387`; mutations: old sizing 5 failed, converted length dropped 4
  failed); one refute-first review (no MUST; SHOULD 1 = the decision moved into the tested rule,
  SHOULD 2 = the premise rows relabelled; NOTE 1 dead guard removed).
- 388-renamer-subdir-links: the Batch Renamer's "Include subdirectories" walked into every
  junction and directory symbolic link - the files of the link's TARGET (outside the selection)
  were offered and renamed, a link back up listed the same files once per level until the "too
  long path name" box dropped the listing, and a selected junction listed its target's files. Now
  a directory link is never walked: it is listed as an item of its own (its name matched against
  the mask as a selected folder's, renamed as a link), below the selection and when selected, as
  the core's 213 does. The decision is `SalListedDirIsLink` (`salreparse.h`, built on 197's rule):
  the tag the listing already returns (`dwReserved0`), fail closed (no tag / unreadable / a name
  surrogate = a link), a cloud / OneDrive / dedup / WOF folder still walked; a selected folder is
  looked up once only when the panel shows the reparse bit. Traps: feature 282 (its 1024-level
  depth guard) was never merged - on `main` a loop ended at 260 bytes; `AgreeMasks(name, NULL)`
  takes the extension from the name (a junction `j.txt` matches `*.txt`); a probe in full-path
  mode must switch back (`CMD_FILENAMES` 607) before a plain new name. Limits: whether NESTED links
  should rather be skipped silently (plain subfolders are never listed; a profile's hidden
  compatibility junctions are listed by `*.*`) is the maintainer's decision
  (`renamer-subdirectories-list-nested-folder-links-as-items-or`). From backlog item
  `renamer-include-subdirectories-descends-into-junctions-and`. Probe `ren_link_probe.ps1` 8 / 6
  -> 14 / 0 (209's 8 / 0); saltests 30,724 -> 30,740 / 0 (`TestListedDirIsLink388`, negative
  control 7 of 16 failed); one refute-first review (no MUST; SHOULD 2 mask wording fixed, SHOULD 1
  to the decision item).
- 389-compare-icon-fits: the User Menu's "names to compare" dialog and the Change Icon dialog read
  a typed path into 260 bytes cut at a whole character - a compare name of 87+ CJK letters started
  the command with another name (the probe's tail letter lost); Change Icon reloaded its icons from
  a code-page form of a longer name ("Cannot find the file ...???.exe"), put SHELL32.DLL into the
  field and stored it - now `CCompareArgsDlg::Validate` measures both names first and
  `CChangeIconDialog` refuses in a new `Validate` and at the top of `LoadIcons`
  (`DlgItemTextFitsU8`, "The path specified is too long.", no new string; the list keeps its icons,
  the field its text). Traps: the OK click moves the focus first, so EN_KILLFOCUS reloads (and used
  the code-page name) before `Validate` runs - `Validate` alone left the defect (negative control);
  the User Menu page stores `<name>,<index>` and the configuration loader reads that value into
  MAX_PATH, so a 258 / 259-byte name was accepted and lost at the next start (review 1, MUST) - the
  icon name's limit is `MAX_PATH - strlen(",<index>")`. Limits: a click on Cancel / Browse after a
  refused reload is lost (Esc works, as with the old box); the dead code-page fallback in
  `LoadIcons` stays. From backlog item `user-menu-compare-names-and-the-change-icon-file-are-cut-to`.
  Probe `fit389_probe.ps1` 4 FAIL / 6 -> 18 / 0 (negative controls: `Validate` only - chi-file
  FAIL; before the review-1 fix - chi-store259 FAIL); 291's 34 / 0, 251's 38 / 4 (its Viewers rows
  open the page index shifted by 312's Tabs page - 4 / 0 with page 20; Inbox); saltests 30,740 / 0;
  two refute-first reviews (one MUST fixed; the second without MUST, the spec's limit restated).
- 390-regedt-hkcr-move-user: the Registry Editor's Move (F6, drag and drop) of a key that
  `HKEY_CLASSES_ROOT` shows only from the machine's half into `\HKEY_CURRENT_USER\Software\Classes\`
  (or `\HKEY_USERS\<SID>_Classes\`) copied it into the user's half and then deleted "the source"
  through HKCR - which by then reached that new copy: no box, the copy gone again, the machine key
  unchanged, success reported (upstream; review of 292) - now `CopyOrMoveKeyRec` (`fs5.cpp`) notes,
  for a Move whose source root is HKCR and before anything of the key is opened or written, which
  halves hold it (`GetHkcrHalves`: `HKLM` / `HKCU` `Software\Classes\<path>`, not found = not held,
  any other error = the existing open-error box, fails closed), and at the end deletes the one half
  that held it by its real path (`SafeDeleteHkcrHalf`, the existing "Unable to remove the original
  registry key." box naming `HKEY_LOCAL_MACHINE\Software\Classes\...`); a key held by both halves
  keeps the delete through HKCR. Pure rule `SalRegHkcrDeleteHalf` / `SalRegJoinClassesPath`
  (`src/common/salregkeyid.h`; the joined path refused when too long, never cut). Without elevation
  the Move now ends with that box after the copy (an honest copy, the machine key unchanged);
  elevated it is a real Move (owed to a person). Traps: a new subkey created through
  `\HKEY_CLASSES_ROOT\` goes to the machine's half (access denied without elevation, Windows
  behaviour) - the first control row typed such a target and failed on main too; the probe only
  reads a real machine-only extension key (`.386`) and removes its user copy after each row, and
  never runs elevated. Limits: a key held by both halves when moved is deleted through HKCR as
  before (its machine half stays); the open-error path of reading the halves is not driven. From
  backlog item `registry-editor-move-from-hkcr-to-user-classes-does-nothing`. Probe
  `hkcr390_probe.ps1` 5 FAIL / 10 -> 10 / 0 (English and Czech); 292's 33 / 0, 294's 24 / 0, 296's
  47 / 0, 297's 40 / 0; saltests 30,740 -> 30,755 / 0; one refute-first review (no MUST; SHOULD
  person step recorded; NOTE 1 fixed - a half whose key denies listing counts as holding it, the
  reviewer's "open with no access right" is refused by Windows, caught by the probe; NOTE 2 to the
  Inbox `registry-editor-hkcr-move-both-halves-leaves-machine-half`).
- 391-regedt-link-loop: the Registry Editor's Copy (F5, drag and drop) of a key whose tree holds a
  registry link (`REG_OPTION_CREATE_LINK`, makeable unelevated under HKCU) to the copied key, to a key
  above it, or a cycle of links, walked the same tree again and again - measured: a chain 27-28 keys
  deep (38-55 keys) written into the target, ended not by the name limit but by Windows refusing to
  follow more links (error 87); Find listed the same key 10-28 times and ended with that error box
  (upstream; found by 297) - now each walk (`CopyOrMoveKeyRec` in `fs5.cpp`, `CFindThread::ScanKeyAux`
  in `finddlg.cpp`) keeps the identities (292's internal key names, `NtQueryKey` on the already opened
  handle) of the keys it is inside (`CRegWalkChain`, `CRegWalkLevel` pops on every return; the starting
  key with all its identities - roots, both HKCR halves - best effort); a subkey whose opened identity
  is one of them or a key above one (`SalRegKeyIdLeadsBack`, `src/common/salregkeyid.h`) is not
  followed: Copy refuses it before writing anything with 296's existing "Can't copy a key to itself."
  box naming it (OK skips, Cancel stops), Find skips it silently (its contents are already being
  searched). Copy also keeps the target keys it is writing now (one per level) and refuses a source key
  that is one of them or holds one - a link to the target's parent copied the copy 28 deep (review 1
  SHOULD). Links elsewhere, also to other keys of the target, are followed as before; no new string.
  Traps: some keys (`HKLM\...\CurrentVersion\Perflib\009`, `\CurrentLanguage`, the other languages)
  open as predefined pseudo-handles (`HKEY_PERFORMANCE_TEXT` / `_NLSTEXT`) with no identity - the first
  version turned them into a "(6) The handle is invalid" box in every Find over HKLM (review 1 MUST;
  `SalRegIsPseudoKeyHandle`, neither checked nor added); "the source key lies in the target" refused
  294's allowed merge into the key above the parent (caught by 294's probe) and, narrowed, still links
  into the target that never looped (review 2 SHOULD) - only "holds a key being written" is a loop; an
  identity buffer in the recursion's frame added 2.6 KB a level (now `noinline` helpers); 257's way to
  open Find (plug-in hot key Ctrl+Shift+G) is the program's *Go to Shortcut* when the opt-in
  browser-like tab shortcuts (312) are on - the probe uses Ctrl+Shift+J; a Bash here-document collapsed
  doubled backslashes in saltests strings and a probe `'\'` again; a rebuild while probes ran failed
  with LNK1168. Limits: the box has no Skip All (296's); Move reaches the check only after 297's link
  refusal; a walk whose start has no readable identity catches a loop one level later; a key reached
  through a link whose real name is 1280 units or longer gets the open-error box (fails closed); an
  HKCR target whose new subkeys land in the other half is not caught (Windows stops it with error 87 as
  before). From backlog item `registry-editor-copy-or-find-through-a-link-to-an-ancestor`. Probe
  `loop391_probe.ps1` 8 PASS / 11 FAIL -> 28 / 0 (English and Czech; negative controls: the leads-back
  test off 11 FAIL, the pseudo-handle and target checks off 3 FAIL); 292's 33 / 0, 294's 24 / 0, 296's
  47 / 0, 297's 40 / 0, 390's 10 / 0; saltests 30,755 -> 30,798 / 0; two refute-first reviews (review
  1: one MUST, one SHOULD fixed; review 2: no MUST, one SHOULD fixed, stack NOTE fixed).
- 392-filter-dialog-backup: a Change Filter edit refused for a syntax error ("File mask is
  syntactically incorrect.", then Cancel) changed the panel's filter - a tab's filter over 259 bytes
  came back cut to its first 259 bytes (`CFilterDialog::Validate` restored it from a `char[MAX_PATH]`
  backup), and at any length the panel then listed by the *refused* text's masks (the failed
  `PrepareMasks` of the typed text left its partly prepared masks in the panel's group; the restore
  changed only the text) until the filter was prepared again - now the typed text is checked in a
  local `CMaskGroup` with the panel filter's mode and the panel's group is never written by
  `Validate` (an accepted text is stored by `Transfer` as before). Traps: opening Change Filter
  prepares the panel's filter anew (`Transfer` on data-to-window), so a probe that reads the listing
  after reopening the dialog sees no stale filtering - read it right after the cancel; the title of a
  text file in the viewer is `... [Plain Text] - Code Viewer`. Limits: a panel filter over 259 bytes
  still cannot be switched off or kept unchanged by OK (270's too-long refusal; Inbox
  `filter-dialog-cannot-switch-off-a-panel-filter-longer-than`); the error selection is a byte index
  (Inbox `mask-syntax-error-selects-the-wrong-characters-in-a-non`). From backlog item
  `filter-dialog-cuts-a-long-panel-filter-to-259-bytes-after-a`. Probe `flt392_probe.ps1` 6 PASS /
  2 FAIL -> 8 / 0 (old code rebuilt at fc9b8691 as the negative control); 270's filter rows 6 / 0;
  saltests 30,798 / 0; one refute-first review (no MUST, two SHOULDs fixed: the listing check, the
  records).
- 393-cpio-long-name: a cpio archive or an rpm package with a member name the panel listing cannot
  hold (a 300-letter name at the root, a folder part deeper than 255 bytes, a 300-byte folder name
  inside a folder) refused to open as a whole ("Internal error: file data structure corrupted.") -
  now cpio names (newc, crc, odc, binary - and the rpm payload) get exactly the rule of PAX / GNU
  names (306 / 308 / 321, `SalPaxNameUsableU8` in `ReadArchiveHeader`): while listing, the member is
  left out with the "(206)" text and its path once; an extraction takes every name a file system
  takes and fails (archive kept) when asked for one it does not. Traps: a cpio folder carries no
  trailing slash - `IsDir` comes from the mode only after the refusal, so the check takes the mode
  (negative control: the nested-folder row failed the whole listing again); a refused name that
  carries a hard-linked file's data (newc) was `Ignored` and dropped from its group - the other name
  was written EMPTY - so it stays in the group as not asked (`IsCpioGroupMember`, `DoUnpackArchive`).
  Limits: with the data on a refused FIRST name the other names are reported, not extracted (310's
  rule; Inbox `a-cpio-name-stored-after-its-data-on-a-refused-name-is`); a 778-letter name (321's
  CPIO-778) and a cpio symlink with such a name are now named by "(206)" at opening; a data carrier
  whose name normalizes to empty is still dropped (pre-existing; Inbox
  `a-cpio-hard-link-whose-data-name-normalizes-to-empty-is`). From backlog item
  `a-cpio-or-rpm-archive-with-a-member-name-the-panel-cannot`. Probe `cpio393_probe.ps1` 14 / 8 ->
  28 / 0 (14 RUN rows, newc / odc / rpm; negative control mode + group off 19 / 3); 306 30 / 0, 308
  12 / 0, 309 16 / 0, 310 52 / 0, 321 20 / 0 and 12 / 0; saltests 30,798 / 0; one refute-first
  review (no MUST; SHOULD fixed - spec narrowed, data-first and symlink rows -, two Inbox items).
- 394-cpio-empty-name-link: in a newc / crc cpio (or an rpm) whose hard-linked file stores its data
  with a name that normalizes to nothing (`.`, `./`, an empty name), an extraction (Alt+F9, Copy,
  F3) wrote the file's other names EMPTY and reported success, so "Delete archive after unpacking"
  deleted the archive with the only copy - now such a member (`NameEmpty`, set in
  `ReadArchiveHeader`'s "skip invalid names" branch with the time and attributes the normal path
  converts) stays in its group as not asked (`SalCpioKeepsGroupMember`, `salcpiolink.h`, saltests -
  393's rule for a refused name, now one pure rule), is never asked (`found = FALSE`: the `*.*`
  mask matches the raw `.` - without it the plug-in tries to write the target folder as a file,
  review's negative control), and its data goes to the waiting names; the data-first layout is
  reported ("(2)", `a.txt -> .`) and fails (310's rule); `WriteOutData` checks the crc sum also
  when an `Ignored` carrier's data is written (393's refused carrier had the same gap). Traps: the
  early return skipped the time conversion - the written file got the current time (negative
  control); a Bash here-document collapsed the probe's backslashes (123 - fixed with the editor).
  Limits: a file whose only name normalizes to nothing (nlink 1, or an orphan group) is still
  dropped silently (pre-existing; Inbox `unpack-silently-drops-a-cpio-file-whose-only-name-normalizes`);
  the report names the raw member (`a.txt -> .`). From backlog item
  `a-cpio-hard-link-whose-data-name-normalizes-to-empty-is`. Probe `cpioempty_probe.ps1` 11 / 9 ->
  22 / 0 (11 RUN rows: newc `.` / `./` / empty, crc, crc bad sum, rpm, data-first, folder `.`
  control, Copy x2, F3; negative control time + crc off 15 / 7); 306 30 / 0, 308 12 / 0, 309
  16 / 0, 310 52 / 0, 321 20 / 0 and 12 / 0, 393 28 / 0; saltests 30,813 / 0; one refute-first
  review (no MUST; SHOULD S1 -> Inbox, N3 fixed).
- 395-cpio-solo-empty-name: a whole Unpack (Alt+F9) of a cpio (newc, crc, odc, binary - also an
  rpm) or a tar archive holding a regular file whose data is stored only under a name that
  normalizes to nothing (`.`, `./`, an empty name - a single name, or a newc / crc hard-link group
  whose other names are absent) skipped it without a word and reported success, so "Delete archive
  after unpacking" deleted the archive with the only copy - now such a member, matched by the mask
  under its raw name, is reported with the system's "(123)" text and the name in quotes (once per
  operation) and the operation fails after the rest is extracted (archive kept): at once for a
  single name (`NameEmptyRegular`, set in `ReadArchiveHeader`'s "skip invalid names" branch: cpio
  by its mode, tar by its type), at the end of the archive for a group whose data passed unwritten
  (`SalEmptyNameDataDecide` / `SalEmptyNamePendingCleared`, `salcpiolink.h`, saltests; a later
  member that writes the data or reports its loss - 394's "(2)" - settles it, no second box). The
  `.` folder, size-0 members, links, a mask that does not match, and Copy / F3 (the member is never
  listed) stay as before. Traps: odc / binary repeat a hard-linked file's data with every name - the
  first version reported `.` + `a.txt` although `a.txt` got the data (review 1); now their readers
  fill device / inode / link count (`SalCpioRepeatsLinkedData`, the binary c_dev / c_ino from the
  pre-read block before the rewind) and another asked name with data settles it; tar has no
  grouping - measured the same silent loss, so it got the rule (the item's Notes). Limits: two odc /
  binary files colliding on a truncated (device, inode) count as one (review 2 NOTE 1); a declined
  overwrite of the data's other name counts as the user's choice; the byte-swapped binary format is
  never detected at all (pre-existing) and a binary member in the last 512 bytes is "not
  recognised" (pre-existing; Inbox `a-binary-cpio-member-in-the-last-512-bytes-of-the-archive-is`);
  a .deb may show the box once per part. From backlog item
  `unpack-silently-drops-a-cpio-file-whose-only-name-normalizes`. Probe `cpiosolo_probe.ps1` 22 / 10
  -> 46 / 0 (23 RUN rows - 13 reported: newc `.` / `./` / empty, crc, odc, binary, rpm, tar, the
  newc / crc / odc / binary orphans, data-first with the mask `?`; 10 silent: size 0, folders, 394's
  waiting name, mask `*.txt`, Copy, odc / binary links; negative control both report sites off
  23 / 9 on the first 16 rows); 306 30 / 0, 308 12 / 0, 309 16 / 0, 310 52 / 0, 321 20 / 0 and 12 / 0, 393 28 / 0,
  394 22 / 0; saltests 30,839 / 0; two refute-first reviews (no MUST; S1 fixed, NOTEs recorded).
- 396-tar-dotdot-name: a TAR (also GNU long name, PAX path, cpio, rpm, deb) member whose name drops
  its FIRST folder with `..` was listed and extracted into an invented folder named after that
  folder's first letter - `sub/../a.txt` became `s\a.txt`, `q/../../f.txt` `q\f.txt` - and a whole
  Unpack asked to overwrite (and with Yes replaced) an unrelated member `s/a.txt` - now `..` removes
  the whole previous component and never climbs above the archive root (`SalTarNormalizeNameU8`,
  `saltarlink.h`: step back over the trailing `\`, walk back to the previous one; nothing on an
  empty output - `../../empty` stays `empty`). Every name without `..` keeps its result (saltests
  brute force over 19,531 names against the legacy loop and a reference resolver; the reviewer
  compared 33 million). Traps: the first reference forgot that `a/.` keeps the trailing separator
  (the caller's folder mark); a probe variable `$root` hid the library's `$Root` (PowerShell names
  are case-insensitive). Limits: a resolved name can now meet another member's name (`a.txt` +
  `sub/../a.txt`) - the existing Overwrite question, as with `./a.txt` + `a.txt`; a regular file
  named `z/..` resolves to nothing and takes 395's "(123)" report (before: a file `z`); 309's link
  rule kept (a link name with `..` is reported, never matched); a regular file named `x/y/..` still
  fails with a misleading WriteFile message (pre-existing, Inbox
  `unpack-of-a-tar-file-member-whose-name-ends-in-a-folder-mark`). From backlog item
  `tar-member-name-with-dotdot-extracted-into-wrong-folder`. Probe `dotdot_probe.ps1` 7 / 5 ->
  12 / 0 (6 RUN rows: ustar mix, collision with `s/a.txt`, GNU, PAX, 309's link, Copy of the
  listing); 306 30 / 0, 308 12 / 0, 309 16 / 0, 395 46 / 0; saltests 30,858 / 0 (negative control on
  the legacy rule: 12 failed); one refute-first review (no MUST, no SHOULD; NOTE 3 -> Inbox).
- 397-hex-find-quoted: with Hex ticked, Find's Containing field and the viewer's Find field turned
  quoted letters outside the code page into `?` at the first typed key (`"中文" 41` became
  `"??" 41`) and searched for `?` bytes - Find found files holding `?????A`, the viewer said "Cannot
  find" - because `DoHexValidation` read and wrote the field through code-page `WM_GETTEXT` /
  `WM_SETTEXT` - now the tidying (leading / double spaces, a space between every two hex digits and
  around quotes, the caret) is the pure `SalHexFieldTidyW` (`src/common/salhexfield.h`) on the
  field's UTF-16 text and caret (`SendMessageW` `CB_GETEDITSEL` / `CB_SETEDITSEL`); the whole text is
  read into a heap buffer, spaces are inserted only up to the field's 200-unit limit as before, a
  read that does not match the measured length leaves the field alone, the hex grouping never splits
  a surrogate pair; the UTF-8 length is refused at OK by 311's check (about 67 quoted CJK letters).
  Traps: `small` is a macro of `rpcndr.h` (a saltests variable); `WM_SETTEXT` does not run the
  validation - the probe types by `WM_CHAR` to the combo box's edit. Limits: a real keyboard / IME
  not driven (person step); the "not hex" refusal still selects by a UTF-8 byte offset (Inbox
  `hex-mode-not-hex-check-selects-the-wrong-characters-after`). From backlog item
  `hex-mode-in-find-turns-quoted-letters-outside-the-code-page`. Probe `hex397_probe.ps1` 5 / 3 ->
  8 / 0 (4 RUN rows: Find typed, grouping kept, typed inside quotes, viewer); 311's 26 / 0; saltests
  282,166 / 0 (brute force against the old loop on every ASCII text up to 6 characters; negative
  controls 2 and 1 failed); one refute-first review (no MUST, no SHOULD; NOTEs 1-2 fixed, NOTE 4 ->
  person step; its control on the installed 0.2.0 5 / 3).
- 398-viewer-find-seed: with text selected in the internal viewer, Find pre-filled its field with the
  selection's raw bytes through an ANSI `WM_SETTEXT` - a UTF-8 `café` showed as `cafĂ©` (code page
  1250) and was "not found", and since 311 a long UTF-8 selection (199 `a` + `é…`, 70 CJK letters,
  an emoji near the end) was refused at OK with "The path specified is too long." although nothing
  was typed - now the selection is decoded by the viewer's content encoding (UTF-8; UTF-16 by its
  byte order; otherwise the ANSI code page the viewer draws it in, after its conversion table; a
  code page that is UTF-8, ACP 65001, as UTF-8) and set as wide text, shortened at a whole character
  to the field's 200 UTF-16 units and the 200 UTF-8 bytes OK accepts (the pure
  `SalFindSeedDecodeW`, `src/common/salfindseed.h`; `GetFindText` takes a buffer size and reads 402
  bytes); an incomplete character is left out at the read limit and shown as U+FFFD at the end of the
  selection, as the viewer draws it; hex mode unchanged. Traps: `ViewerIsValidUTF8` accepts a
  sequence cut by the end of a sample that is the whole file, so `caf` + byte E9 is shown as UTF-8
  (Inbox `viewer-shows-a-short-code-page-file-ending-in-a-non-ascii`; the probe's first code-page
  fixture was such a file); a Bash here-document collapsed a test patch's backslashes (123 - written
  as a file). Limits: the viewer's search compares the field's UTF-8 bytes with the file's bytes, so a
  non-ASCII word in content shown in a code page is still not found (Inbox
  `viewer-find-does-not-find-non-ascii-text-in-a-file-shown-in`); UTF-16 content is decoded by the
  rule but not reachable (the viewer does not detect UTF-16 into a wide mode). From backlog item
  `viewer-find-pre-fills-a-non-ascii-selection-as-code-page`. Probe `seed398_probe.ps1` 8 / 4 ->
  14 / 0 (7 rows); 397's 8 / 0, 311's 26 / 0; saltests 282,230 / 0 (negative controls 28 and 2
  failed); one refute-first review (no MUST; SHOULD 1 code page 65001 fixed, SHOULD 2 -> Inbox).
- 399-zip-symlink-archive: since 320 the ZIP plug-in (default "create temporary backup of zip")
  could not add files to or delete members from an archive whose name is a file symbolic link
  (`a.zip` -> `real\a.zip`, absolute or relative target): the temporary file was made next to the
  link and ReplaceFileW onto the link fails (1464), so the user got "Cannot replace original archive
  with temporary working file. Archive was not changed." (true; before 320 the link became a plain
  file and the real archive stayed old) - now `CZipPack::CreateTempFile` resolves the name once with
  the archive open: a name that is itself a name-surrogate reparse point and not a folder (the pure
  `SalReplaceFollowsName`) is replaced at the opened file's final path (`SalReplaceTargetOfLinkW`,
  `\\?\` removed by `SalFinalPathPlainW`, `src/common/salsafereplace.h`), the `Sal*.tmp` is made in
  the real archive's folder (its volume), the real archive's attributes are kept (read through the
  `\\?\` form), messages still name the link; the link stays the same link. A plain file, a hard
  link, a cloud placeholder and a folder reached through a junction keep their own name (the
  junction case already worked - measured); an unresolvable link or a target longer than the
  plug-in's buffers fails safe as before. Traps: a Bash here-document collapsed the backslashes of
  a backlog item and the fix-log (123 - repaired with the editor); clang-format re-flows unrelated
  old parts of `saltests.cpp` - format only the new code. Limits: Pack's Overwrite into a link name
  and a cancelled pack into an empty archive through a link still act on the link (Inbox
  `pack-overwrite-into-an-archive-reached-through-a-symbolic`). From backlog item
  `zip-cannot-update-an-archive-reached-through-a-symbolic-link`. Probe `zipsymlink_probe.ps1`
  14 / 4 -> 18 / 0 (9 rows: add / delete through an absolute and a relative link, a junction, a
  plain archive, a held real archive); 320's 12 / 0; saltests 282,271 / 0 (`TestSafeReplace399`,
  the replace onto the link's name as its negative control: 1464, kept); one refute-first review
  (no MUST, no SHOULD; NOTE 1 long-path attribute read fixed, NOTE 2 -> Inbox; hidden attribute,
  link chains, another volume, SUBST and UNC targets checked).
- 400-uniso-walk-after-unreadable: after one folder of a disc image that the ISO plug-in could not
  read (its directory past the end of the image, a record failing the safety checks, an invalid UDF
  tag, an ISO 9660 folder of length 0), the ISO 9660, UDF and Xbox walks descended no later folder -
  every later folder was listed empty and its readable files could not be viewed or extracted (330
  only marked the listing) - now a walk descends every listed folder unless out of memory stopped it
  (`SalIsoWalkDescends`), a failure below is kept on the way up (`SalIsoWalkAfterChild` - the old
  code assigned the child's result) so the listing stays marked incomplete and a whole unpack keeps the
  image, and a walk shows its error box once (`SalIsoWalkBoxQuiet`; quiet fit / count walks never use
  it up), all in `src/common/salisowalk.h`. The UDF and Xbox walks got 328's visited set (UDF by the
  folder's file entry, Xbox by start sector and size): a folder met again is listed empty and marks the
  listing incomplete. Traps: my two-damaged-folder images first pointed both folders at one far sector
  (a "met again", not a second failure); a probe switch `$Kept` was the script's `$kept` (PowerShell
  names ignore case, as 328 / 330); a Bash here-document turned `\xff` into a literal byte in
  img400.py (123); review 1's MUST - the Xbox key by sector alone listed a larger folder at the same
  sector empty and Unpack deleted the image (`xd_share.iso`, a regression against main) - key by sector
  and size; review 2's SHOULD - two folders naming one directory lost the second path and the image was
  deleted (main listed both) - a folder met again now marks the listing (fail closed), so crafted loops
  and hard-linked folders keep the image. Limits: a damaged directory's own later records are still not
  walked; out of memory still stops later descents; the ISO 9660 walk keeps 328's key by block alone
  (Inbox `iso-plug-in-an-iso-9660-folder-met-again-with-a-larger`); a pre-existing Xbox name over-read
  (Inbox `iso-plug-in-an-xbox-entry-name-can-be-read-past-the-end-of`); saltests' total depends on the
  volume the exe runs from (304 / 305). From backlog item
  `iso-plug-in-after-a-folder-that-cannot-be-read-no-later`. Probe `iso400_probe` (330's rows + RD-TWO,
  XD-TWO, XD-LOOP, XD-LOOP2, UD-LOOP, XD-SHARE, XD-MANY, XD-HLINK, UD-HLINK) before 28 / 12 (XD-LOOP2:
  no answer) -> 48 / 0; negative control (no visited sets, every box shown) 5 / 7 (67 boxes, a hang);
  328 20 / 0, 329 14 / 0, 327 77 / 0; saltests 282,271 -> 282,309 / 0 (`TestIsoWalk400`; mutants of the
  three rules fail 6 / 5 / 3); refute-first reviews: 1 (one MUST, fixed; SHOULD -> Inbox), 2 (no MUST;
  SHOULD fixed; NOTE -> Inbox).
- 401-uniso-share-length: a disc image in which two ISO 9660 folder records point to one directory with
  different lengths (crafted or damaged) listed the second folder empty - no box, the listing not marked,
  and a whole Unpack with "Delete archive after unpacking" deleted the image although the files of the
  longer part were never extracted - now a folder is recognised as met before by its start block and
  its data length together (`SalIsoFolderVisitKey`, `src/common/salisowalk.h`; the listing walk, 328's
  fit walk and count walks; the Xbox walk of 400 takes the same function, same value), so each folder is
  walked for its own length and a loop still ends (one walk per distinct pair). Traps: the item's
  premise was only reasoned - measured first on plain ISO 9660 images written from scratch
  (`img401.py`, no WSL); the mutant of the key rule (start alone) fails 11 saltests, but saltests model
  the walk - the plug-in's use of the key is proven by the probe only. Limits: the bound is the number
  of folder records, so a crafted image of N records naming one directory with N lengths lists N copies
  (review 1: N = 2,000, 19.4 s / 525 MB; Inbox `iso-plug-in-a-crafted-image-of-folders-naming-one-directory`);
  a folder length of 2 GiB or more shows the core's memory box (pre-existing, now also through a block
  met before; Inbox `iso-plug-in-an-iso-9660-folder-length-of-2-gib-or-more-shows`); one block with one
  length met again keeps 328's rule - listed empty, not marked (UDF / Xbox mark it since 400; Inbox
  `iso-plug-in-an-iso-9660-folder-met-again-is-listed-empty-and`); a longer length past the end of the
  image now fails closed (one box, image kept). From backlog item
  `iso-plug-in-an-iso-9660-folder-met-again-with-a-larger`. Probe `iso401_probe` (IS-SHARE, IS-SHARE2,
  IS-LOOP, IS-HLINK, IS-MANY) 6 / 4 -> 10 / 0; 328 20 / 0, 400 48 / 0; saltests 282,309 -> 282,328 / 0
  (`TestIsoWalk401`); refute-first review 1: no MUST (its negative control: main's uniso.spl fails the
  four rows), SHOULD x2 -> bound documented + Inbox, NOTE x4 recorded.
- 402-uniso-xbox-name-bound: an Xbox (XDVDFS) disc image one of whose folders ended inside its last entry's
  name (damaged or crafted) made the ISO plug-in's folder walk copy the name from past the folder's buffer -
  the listed and extracted name carried bytes of the heap (`zz` + the Debug heap's 0xFD guard bytes), no
  box, the listing not marked, and a whole Unpack with "Delete archive after unpacking" deleted the image -
  now `SalIsoXboxEntryFits(size, offset, len, next)` (`src/common/salisoxboxentry.h`, 64-bit, no wrap)
  decides before the name is read: a name that does not lie whole in the folder's data is a damaged
  record - the walk's one box ("Error reading directory structure", no new string), that folder's walk
  ends there with its earlier entries listed (in the root too - the image opens, ERR_CONTINUE), the
  listing is marked incomplete and the image kept; the next entry's offset comes from the rule too (the
  old 32-bit rounding wrapped to 0 for a folder near 4 GiB). A name ending exactly at the folder's end is
  listed as before. Traps: uniso includes `src/common` headers by `../../common/` (C1083 first); a Bash
  here-document turned `\\0` into a NUL byte in a backlog item's text (123). Limits: a name with a NUL inside
  is still cut at the NUL (Inbox `iso-plug-in-an-xbox-entry-name-with-a-nul-byte-inside-is`); a folder
  claiming up to 4 GiB is still allocated before its read fails (Inbox
  `iso-plug-in-an-xbox-folder-entry-claiming-a-huge-size`); the silent end on 0xFF padding that misses a
  sector end is unchanged. From backlog item `iso-plug-in-an-xbox-entry-name-can-be-read-past-the-end-of`.
  Probe `iso402_probe` (images by `img402.py`, no WSL: XD-NAME, XD-OVER1, XD-MAX, XD-SUB, control XD-EDGE)
  6 / 4 -> 10 / 0; negative controls (the name bound off: saltests 17 failed, probe 6 / 4; review 1's - the
  listing mark off: probe 6 / 4); 400 48 / 0, 401 10 / 0; saltests 282,328 -> 282,383 / 0
  (`TestIsoXboxEntry402`); refute-first review 1: no MUST, no SHOULD, NOTE x5 (two -> Inbox).
- 403-uniso-dir-length: an ISO 9660 (also Joliet, also the ISO 9660 part of a UDF hybrid) folder record whose
  data length is 2 GiB or more (damaged or crafted) made the ISO plug-in's folder walk allocate a negative
  `int` size - the core's "Insufficient memory to allocate 18446744073709549568 bytes" box; Abort ended the
  program and Ignore did too (the allocation then throws a C++ exception nothing catches: a bug report,
  "forcing Tandem Commander to close") - now the length is a `DWORD` decided before anything is allocated:
  `SalIsoDirLengthReadable` (1 .. `SAL_ISO_DIR_MAX_LENGTH` = 256 MiB), for a folder longer than one sector
  its last sector read first (`SalIsoDirLastBlock`, 64-bit, no wrap; 1 byte through `ReadBlock`), and the
  buffers the walk holds at once - a folder's while the folders below it are walked, count walks included -
  within the limit together (`SalIsoDirTake` / `SalIsoDirGive`, `CISO9660::DirBytesHeld`, review 1); any of
  them failing is a folder that cannot be read (330 / 400): the walk's one "Error reading directory
  structure" box, the listing marked incomplete, later folders walked, a whole Unpack keeps the image. No new
  string. Traps: the item said only Abort ends the program - measured, Ignore too; keeping the length a
  `DWORD` through the record loop would underflow `offset < size - 0x21` for a folder under 0x21 bytes
  (read past the buffer) - `int` after the check; the first last-sector rule compared a sum that wraps for a
  small block and a huge length - compared with the room left; the budget lives in the reader, not in
  `Walk` (a count walk swaps `Walk` while the listing walk holds its buffers). Limits: a folder below the
  root gets at most the limit less its ancestors' buffers (review 2: a readable 256 MiB subfolder is
  refused); a length within the limit inside the image is still allocated whole; the past-the-end check
  before the allocation is proven by saltests only; many sibling folders under the limit are each read
  (time, Inbox `iso-plug-in-a-crafted-image-of-folders-naming-one-directory`); the Xbox and NRG readers'
  own large allocations are Inbox items; the plug-in's `new ... == NULL` checks are dead under the core's
  allocator (Ignore throws). From backlog item `iso-plug-in-an-iso-9660-folder-length-of-2-gib-or-more-shows`.
  Probe `iso403_probe` (images by `img403.py`, no WSL, sparse 128 / 256 MiB images: IS-NEG, IS-NEG2 = 401
  review's `isoneg`, IS-MIN, IS-HUGE, IS-PAST, IS-DEEP, IS-OVER, control IS-EDGE) before 6 / 6 (12 rows) ->
  16 / 0; negative controls (mutants of the rules: saltests 15 failed; the budget off: saltests 6 failed,
  IS-DEEP FAIL - no box, the image deleted); 328 20 / 0, 400 48 / 0, 401 10 / 0, 402 10 / 0; saltests
  282,383 -> 282,433 / 0 (`TestIsoDirLength403`); refute-first reviews: 1 (no MUST; SHOULD nested folders -
  the budget; NOTE probe rows added), 2 (no MUST; SHOULD a full-limit subfolder - the spec reworded, checks
  added; NOTEs accepted).
- 404-panel-tabs-rounded-look: the panel tab strip looked like Windows 95 (raised 3D boxes, 1-px aliased
  glyphs, cramped text, no icons), a press on a tab's X closed it at once, a drag showed only an insert mark
  and a tab could not go to the other panel - now the strip is variant F of the maintainer's 2026-11-06
  mockups (29 px at 96 DPI; a rounded active tab with outward feet in the caption colours, plain inactive
  titles, a hover pill, separators, anti-aliased X and + with hover circles; nanosvg rasterizes each shape
  into a DIB, the coverage becomes premultiplied BGRA for `AlphaBlend`; text stays GDI), every tab shows the
  icon of its location kind (drive / UNC root, folder, archive, plug-in FS - from the panel while the tab is
  shown, else from the text, never a call on the location), a drag moves the tab live (neighbours slide with
  a 150-ms ease-out, glide on release or cancel; Esc read in the drag timer; no glide with animation effects
  off), the X closes on release over it, and the context menu has *Move to Other Panel* (opened there first,
  then removed here, not kept for Reopen; refused or fallen back -> undone) and *New Tab as Other Panel*
  (`CM_LEFT/RIGHT_MOVETABTOOTHER` 2885/2886, `..._NEWTABASOTHER` 2887/2888, strings 14192/14193). Pure
  rules in `saltabs.*` (`SalTabMix` rounds half to even like the mockup's C#, strip colours, metrics, drag
  slot / position, ease, menu enabling, `SalTabLocationKind`, `SalTabLocationsSame`). Traps: nanosvg writes
  R,G,B,A and leaves the alpha premultiplied (a white fill makes the order irrelevant); its round cap of
  radius 0.6 is a near-triangle and GDI+ samples tips asymmetrically - the + uses butt caps 0.25 px past the
  ends; on the hidden desktop `GetCursorPos` fails and `TrackMouseEvent` posts `WM_MOUSELEAVE` at once (the
  strip keeps the hover when there is no cursor to judge by - a probe seam); PowerShell `$S` and `$s` are one
  variable; `SwitchToTab` returns TRUE on a fallback and rewrites the location (a moved tab would vanish -
  review 1); a drag must never run without `MK_LBUTTON` (a dialog of the switch takes the button-up). Limits:
  an archive tab never shown since start shows the folder icon; a refused leave is not drivable (no shipped
  plug-in refuses); Esc also reaches the focused window; the classic look is not kept. From backlog item
  `panel-tabs-rounded-windows-11-look-with-icons-and-roomier`. Probe `tabs404_probe` (captures compared with
  the 10 evidence images: a pixel may differ only on an edge, by at most 64) before 4 PASS / 17 FAIL -> 29 /
  0 / 1 NOT DRIVEN (look 10/10, 0 failing pixels; MIDDRAG, DRAG, cancel, close on release, Move / New as
  Other Panel through posted commands and the real context menu, FALLBACK); `tabs312_probe` 33 / 0; saltests
  282,433 -> 282,518 / 0 (`TestTabStrip404`); translations 2 x 8 languages, 328 DeepL characters, 16 pins
  (fr / hu / es "switch to" for "move", de 'Registerkarte'); refute-first reviews: 1 (no MUST; 3 SHOULD
  fixed: the fallback loss, a drag without the button, probe rows), 2 (no MUST, no SHOULD; NOTEs fixed).
- 405-tab-switch-dialog-drag: a click on another panel tab whose switch showed a question (the FTP plug-in
  asking what to do with the connection - GitHub issue #22 - or any error box of the switch) left the strip
  waiting for a tab drag with the mouse captured: the button-up had gone to the box, so a later press and
  move dragged the switched tab and the next click was swallowed - now the strip arms a drag after the
  switch only when the left button is still held (`SalTabArmDragAfterSwitch` in `saltabs.*`: FALSE only for
  "down at the press, up after the switch", read with `GetKeyState`), and a gesture still pending at a new
  press is cancelled first. Traps: `GetKeyState` alone breaks posted-message probes (404 review 2) - a press
  that never recorded a button-down arms as before; the probe drives the button state by
  `AttachThreadInput` + `SetKeyboardState` and the switch's box by a tab whose folder was deleted; a dragged
  tab clamped at the strip's left end lands in slot 1, not 0; PowerShell `git show | Set-Content` mangles a
  source and `Copy-Item` keeps an old timestamp (the incremental build skips it). Limits: a button held
  through a box answered by keyboard still drags (it is held from press to release); the press that
  arrives through a stale capture is consumed; the real FTP question with a real mouse is a release-checklist
  line. From backlog item `problem-s-prepinanim-zalozek`. Probe `tabs405_probe` before 3 PASS / 2 FAIL ->
  7 / 0 / 1 NOT DRIVEN (RELEASED, NOBUTTON, HELD, STALE); `tabs404_probe` 29 / 0 / 1 unchanged; saltests
  282,518 -> 282,524 / 0 (`TestTabStrip405`); refute-first review 1: no MUST, 2 SHOULD fixed (a probe row
  for the pending-gesture cancel, results regenerated on the final build), NOTEs fixed (comment, manual).
- 406-regedt-hkcr-both-halves: the Registry Editor's Move (F6, drag and drop) of a key that
  `HKEY_CLASSES_ROOT` shows from both halves (it exists in `HKLM\Software\Classes` and in
  `HKCU\Software\Classes`) copied the merged contents and then deleted the source through HKCR, which
  removes only the user's half (measured: `RegDeleteKeyW(HKCR, ...)` returns 0 each time, the machine's
  half intact) - no box, the machine's half still shown, success reported, even without elevation
  (upstream; NOTE 2 of 390's review) - now 390's `SalRegHkcrDeleteHalf` returns `SAL_HKCR_DELETE_BOTH`
  (appended) for two halves and `CopyOrMoveKeyRec` (`fs5.cpp`) deletes the machine's half first, then
  the user's, each by its real path, errors in the existing "Unable to remove the original registry key."
  box; without elevation the Move now ends with that box naming `HKEY_LOCAL_MACHINE\Software\Classes\...`
  (access denied) and nothing of the source deleted. The merged view shows a user's value instead of a
  machine value of the same name (measured), so the copy does not hold it: before the machine's half is
  deleted `HkcrMachineHalfCopied` compares every machine value with the user's of the same name
  (`SalRegValueSame` in `src/common/salregkeyid.h`: type, size, bytes) and the class names (a non-empty
  machine class must equal the user's exactly); a hidden value refuses that half with
  `ERROR_NOT_SUPPORTED` in the same box (297's precedent). 297's link test opens a source through HKCR,
  which for two halves reaches only the user's: the machine's half is tested as a link too, before
  anything is copied (`SafeHkcrMachineHalfNoLink`, refused the same way) - Windows ships links there
  (`Wow6432Node\AppID`, `PROTOCOLS`, `TypeLib`; with a user's `Wow6432Node\TypeLib` an elevated Move of
  `HKCR\Wow6432Node` would have deleted the 64-bit TypeLib registrations - review 2 / 3). Read errors
  fail closed. Traps: the item said measuring needed elevation - the partial Move reproduces unelevated
  with a user's half made for a machine-only key, and a stock link makes the link row drivable unelevated
  too; the check's buffers must start doubled and grow, as the copy's (the reported maximum may be half
  the size - review 1); a Bash here-document fed to Python wrote a backspace, a tab and a CR into the
  fix-log (123's trap again - review 1); the maintainer's instances on the real desktop held
  `regedt.spl` and blocked the probes until closed. Limits: the elevated Move (both halves really
  removed) is a release-checklist line; a non-empty machine class and Quick Rename of such a key are by
  reading; the check compares the halves at the delete, not the copy; a link on a higher element of the
  machine path is followed as before 406 (the same physical key the panel shows). From backlog item
  `registry-editor-hkcr-move-both-halves-leaves-machine-half`. Probe `hkcr406_probe.ps1` 6 / 7 FAIL ->
  26 / 0 (English and Czech; review negative controls: the value check forced to "copied" fails
  BOTHSHADOW, the link test off fails BOTHLINK); 390's 10 / 0, 292's 33 / 0, 294's 24 / 0, 296's 47 / 0,
  297's 40 / 0; saltests 282,524 -> 282,544 / 0 (`TestRegHkcrBoth406`; negative control 5 failed);
  three refute-first reviews (no MUST; 4 SHOULD fixed - fix-log control characters, growing value
  buffers, the machine half's link test, its unelevated probe row).
- 407-find-sort-toggle: Find's result list (Ctrl+F) sorted every request ascending and remembered
  nothing - a second click on the same column header (or View > Date, Ctrl+F5) "did nothing"; no
  header showed the sorted column; folders always came first, so a date sort began with the folders
  and the oldest file followed the last folder (GitHub #23: "starts at 2015") - now the list
  remembers the column and the direction (`src/common/salfindsort.h`): the same column again
  reverses, another column starts ascending, every route alike (header, View menu, Ctrl+F3..F6;
  Hide duplicate names sorts by path ascending, never toggles); folders stay first in both
  directions with each group reversed (the panel's rule, the tie-break columns reversed too);
  duplicate mode keeps its allowed columns and reverses its whole key (groups stay together); the
  header shows HDF_SORTUP / HDF_SORTDOWN; a new search, or new results arriving after a sort, drop
  the arrow. The Registry Editor's Find window had the same defect - fixed the same way, keys kept
  before values where its own order grouped them (all columns but Path). Traps: the dark theme's
  header items are painted by the program (044 / 049) with CDRF_SKIPDEFAULT, so the arrow bits
  painted nothing there - one painter `ThemePaintDarkHeaderItem` (`themes.cpp`) now draws Windows'
  light-theme chevron in the label colour (`salsortarrow.h`); probes that read only the format
  bits cannot see that - `find_sort_probe.ps1` hashes the painted header (PrintWindow) in both
  themes; a refused Intersect / Subtract (an invalid regular expression) emptied the result list
  (upstream) - now `RestoreDataFromRefine` gives the results back; the Registry Editor's Data
  column takes the rest of the width (probe narrows it); 257's probe hot key Ctrl+Shift+G no longer
  reached the plug-in (moved to J, as 391's). Limits: no panel options (*newer on top*, *folders by
  name*) in Find; sorting during a running search by reading only; a refused refine loses the
  selection. From backlog item `nefunkcni-prepinani-razeni-vysledku-hledani`. Probe
  `find_sort_probe.ps1` 6 FAIL -> 22 / 0 (pix-dark, refused, dup rows with recorded before / negative
  controls), `regedt_sort_probe.ps1` 6 FAIL -> 12 / 0 light and dark; 311's 26 / 0, 257's 0 -> 9
  driven; saltests 282,544 -> 282,613 / 0 (`TestFindSort407`; negative control 7 failed); three
  refute-first reviews (review 2: 1 MUST - the dark-theme arrow - fixed; 2 SHOULD and NOTEs fixed).
- 408-mdview-code-copy: the Markdown Viewer had no way to copy a code block but selecting it by
  mouse (GitHub #20) - now every fenced or indented block has a *Copy* control in its top-right
  corner (shown on hover of the block or on Tab focus, theme variables only), and a click or Enter
  puts the block's source on the clipboard as Unicode: the code as the Markdown wrote it, tabs
  kept also in a line's indentation (md4c writes indentation as spaces from a string of its own;
  the generator takes it back from the document, a straddling tab gives its share as spaces), CR
  LF line breaks, no last line break, no NUL (md4c repeats a NUL; the page shows none). Script-free
  under the 021 lockdown: the control is a link to `https://mdcopy.invalid/<token>-<serial>/<n>`,
  which the shared host cancels and hands to the viewer as a user-initiated link (085's
  `OnActivateLink`, no host change); the token (16 bytes of `SalGenRandom` per window) and the
  per-render serial make a document's own or a replaced page's copy address do nothing; a host of
  its own so that no relative link (`tc-copy-notes.md`) is taken for one. A native tooltip of the
  viewer window at its bottom right confirms every copy for 2.5 s with *Copied* and up to three
  non-blank copied lines plus a line `…` (controls, bidi and blank-looking characters shown as
  spaces), kept on the monitor's work area. Traps: a document's raw CSS can restyle the genuine
  control (stretched invisibly over the page, its block hidden) so that any click copies - an
  in-page notice could be hidden too and a fragment jump to it took the keyboard focus (review 1);
  the native notice makes every copy visible, the trade-off itself is the maintainer's (decision
  item `markdown-viewer-copy-control-may-a-document-make-a-click`); a control that ignores clicks
  until hovered swallows a first click or tap (measured, reverted); posted mouse moves produce no
  hover on the hidden desktop at all (an ordinary link does not hover either - the probe's control);
  a probe's clicks into a viewer are lost after a second viewer window or a message box took the
  activation; past the 40 MB output cap a skipped code block was emitted again with the previous
  block's text (before 408 too) - fixed. Limits: a document's own CSS selectors such as `li > pre`
  no longer match (blocks are wrapped in `div.tc-code`); the notice is not dark-themed. Debug seam
  `TC_MDVIEW_PROBE_COPY_LOG` (the copied text, the notice text, links handed to the shell; absent
  from Release). From backlog item `drobna-uprava-markdown-preview`. Harness
  `tests/mdview_htmlgen_test` 53 -> 123 / 0 (negative controls: 9, 4, 1 and 1 rows fail); probe
  `copy408_probe.ps1` 19 PASS / 0 FAIL / 1 NOT DRIVEN (hover), feasibility `feas408_probe.ps1` 4 / 0
  on the HEAD build; four refute-first reviews (review 1: 2 MUST, review 2: 1 MUST - all fixed;
  review 3 no MUST, its SHOULDs fixed or a decision item; review 4: no MUST, its SHOULD - a half emoji in the notice - fixed).
- 409-mask-hints-clipped: the "mask hints" link under a mask field (Compare Directories - GitHub
  #11 - and ten more core dialogs, plus FTP Configuration > Defaults) was narrower than its
  translated text in most languages; being right-aligned, it lost letters (Czech showed
  "nápověda k mas") - now the 12 links are 84 du wide (Archive associations "extended mask hints"
  120) to the left with their right edge kept, and de / fr / es got shorter, ro corrected wordings
  (pinned, keyed by the English text - id 102 is shared in salamand). Traps: a `.slt`-only width
  does not survive - every merge re-derives geometry from the English template and `layout.widen()`
  grows a too-narrow control to the **right** from an estimate (4.05 du a character), which moved
  the right-aligned link past its field; the English width is therefore at least that estimate for
  every enabled language's text. A wider link takes the room `widen()` gives a label on the lines
  they share: Configuration > Recycle Bin "Hold SHIFT…" got new clips in fr/ro/es until it and the
  line below moved 2 du down (English: 3 px lower). `layout_check.py` (166) counted controls ~11%
  wider than on screen (float base unit 6.71 instead of Windows' integer 6, truncation instead of
  MulDiv) - fixed; its per-language counts at HEAD roughly doubled (the `translations-clipped-labels-*`
  items were told). A PrintWindow right after a dialog opened sometimes caught children unpainted:
  force `RedrawWindow` and check the picture's pixels. Limits: ru / uk (off) not refreshed. From
  backlog item `porovnani-adresaru`. Checker (corrected) hint rows in enabled languages 60 -> 0
  (+5 FTP rows -> 0), no new CLIP / CROSS row; room check 11 FAIL -> 0; probe
  `comparedirs_shot.ps1` FIT / INK FAIL on HEAD's Czech module -> PASS in cs / fr / en (reviews:
  ro / de / es); two refute-first reviews (review 1: no MUST, SHOULDs - the FTP link, the reply - fixed; review 2:
  no MUST, its SHOULD - item counts after the FTP fix - fixed).
- 410-ftp-alias-refresh: after an upload, rename or delete through one name of an FTP server
  (`localhost`), a panel showing the same folder through another name of it (`127.0.0.1`, same user
  and port) kept the old listing until Ctrl+R; a folder visited earlier under the panel's name was
  shown from the plug-in's listing cache, and a file viewed (F3) under it showed the old copy - all
  three keyed by the host as typed (measured: rows REFRESH-ALIAS, CACHE-ALIAS, VIEW-ALIAS FAIL). Now
  one rule `SalFtpRootMatchOf` (`src/common/salftproot.h`: same root / same user and port under
  another host / other) through `FTPRootPathMatch` (`ftputils.cpp`; `FTPHasTheSameRootPath` = the
  same root): `CPluginFSInterface::AcceptChangeOnPathNotification` (`fs3.cpp`) refreshes a panel of
  another host with the same path rule and timing - only while its connection is open (review 1: a
  closed one would ask "reconnect?" or log in again, maybe to another server; its listing is then
  only outdated) - and drops the notified path's viewed files under every other-host FS's own name
  (`ftp:` / `ftps:`, a name that does not fit is skipped); `CListingCache::AcceptChangeOnPathNotification`
  (`ctrlcon4.cpp`) no longer compares the host. Traps: an upload under the panel's own name takes
  the panel's connection over - the probe server `ftpmini_sess.py` numbers control connections (and
  closes one on a kick file); clearing `NextRefreshWontClearCache` for another host (first design)
  was redundant once the notification drops the caches itself (review 1's mutant passed); Git Bash
  `sed -i` on a mutant dropped the file's CRs. Limits: another user or port of a server is not
  refreshed (the item names the host; 345's wider rule covers only the upload cache); a panel at a
  parent folder is not refreshed; two unrelated servers with the same user, port and folder refresh
  each other's open panel (341's rule); a connection lent to the panel's own operation counts as
  closed; different server encodings of the two names defeat the match. From backlog item
  `ftp-panel-refresh-misses-change-under-another-name`. Probe `ftp410_probe.ps1` 11 / 3 on `main`
  (+ REFRESH-CLOSED FAIL on the review-1 build) -> 16 / 0 (mutants: the `fs3.cpp` half fails
  REFRESH-ALIAS and VIEW-ALIAS, the `ctrlcon4.cpp` half CACHE-ALIAS; reviewers' HEAD~1 plug-in fails
  REFRESH-ALIAS, CACHE-ALIAS, VIEW-ALIAS, REFRESH-CLOSED); 341's `ftp341_probe.ps1` 12 / 0;
  saltests +24; two refute-first reviews (review 1: MUST 0, SHOULD 1 fixed, NOTE 6; review 2: MUST 0,
  NOTE 4 - documented).
- 411-lock-retry-permission: `bin/backlog.sh lock update` and `lock release` failed with a Python
  traceback (WinError 5 on the replace, WinError 32 on the delete) whenever another process had the
  run lock open - the loop's status, the backlog app every 2 s, `lock status` - so a run could stop
  at its lock update or end with the lock still held (the app's write gate closed, the loop
  waiting for a person) - now every file operation of `cmd_lock` (create, read, replace, delete)
  retries a PermissionError 40 x 50 ms (`lock_retry`, the window of `write_json_atomic`, 342), and a
  persistent one is one `refused: the run lock <path> could not be <read|created|updated|released>:
  another process holds it open, or it is not writable (...); nothing changed` line, exit 1. Each
  retried update / release reads the lock again and acts only on the lock it checked (`refused: the
  lock changed while waiting`), also with `--force`; a lock gone between check and read is "no lock".
  The `/tandem-backlog-implement` skill (§0.8, steps 2, §11) knows the new refusals. Traps: the
  retry first widened check-then-act from microseconds to 2 s (review 1); on Windows 11 NTFS a
  deleted file vanishes at once even with a share-delete reader (POSIX semantics, measured), so
  acquire's retry is tested with a stubbed `os.open`; `Base.tearDown` removed the test folder before
  the cleanups ended the holder process (review 2). Limits: a force-release plus an acquire with the
  same fields in the same second looks unchanged; readers in `loop.py` already retried and are
  unchanged. From backlog item `run-lock-update-release-no-retry`. Probe `probe/repro_lock.py`:
  update / release with a 0.5 s holder exit 1 (traceback) -> exit 0 in 0.53 s; `LockHeldOpenTests`
  14 (12 of 13 fail on `main`'s `cmd_lock`; the S1 tests fail on the pre-review code); stress runs
  by both reviewers (83 and 24 acquisitions under constant readers, never two holders); suites 258
  OK; two refute-first reviews (MUST 0 each; review 1 SHOULD 2 / NOTE 4, review 2 SHOULD 2 / NOTE 4 -
  fixed or documented).
- 412-state-files-acl: every start of the backlog app (344) made its state folder
  `.git/tandem-backlog-app/` private with `icacls /inheritance:r /grant:r <SID>:(OI)(CI)F ... /T`,
  which left every file already in it with an empty protected ACL (`D:PAI`: nobody, the owner
  included, could read it) - so during a run every change the app made failed with
  `EPERM ... main-worktree` (the side worktree's `.git` unreadable, taken for missing, then a
  recursive delete refused) and the event log was no longer written - now the folder alone gets
  the owner + SYSTEM ACL and every entry inside is reset to inherit only from it (one
  `icacls <folder>\* /reset /T /Q`; folder by folder with `/L` when the folder holds a link or a
  folder cannot be listed), which also repairs the files earlier starts locked; the step runs
  before the services read the folder; `ensure()` refuses an unreadable worktree instead of
  deleting it. Traps: `(OI)(CI)` on a file grants nothing; `icacls /reset /T` follows a junction
  out of the folder, also with `/L` (the old call locked the owner out of a file outside it);
  `/L` matters for file symbolic links only; with `/C` icacls exits 0 although an entry failed
  (no `/C` on the deciding calls, a failed reset repeated with `/C` and reported); the
  `Notifications` constructor reads the event log's last id - a repair after `new Services()`
  restarts the ids at 1; Windows PowerShell started from pwsh 7 cannot load `Get-Acl` (drop
  `PSModulePath`). Limits: two starts at once can race the reset with the first instance's
  atomic writes (an EPERM rename, no corruption); the maintainer's tree is repaired at its next
  start (release checklist line). From backlog item `backlog-app-start-locks-existing-state-files`.
  Probe `probe/measure_after.ts`: three files locked by 344's call `D:PAI` (EPERM) -> inherited
  owner + SYSTEM, readable; 1.15 s on a 690-folder tree (344's call 1.07 s); `state-dir.test.ts`
  11 + one side-worktree case, each with a negative control; app tests 329 -> 342; four
  refute-first reviews (MUST 0 each; SHOULD 2 / 2 / 0 / 1 - fixed, the last one's flaky-cleanup
  attempt reverted and recorded as an Inbox item).
- 413-tab-drag-first-place: a panel tab could not be dragged to the first place - it stopped at the left
  end of the strip and landed second (left and right panel, also the first visible place of a strip
  with more tabs than fit), and in the Dark theme the tab strip looked lower than in the default one -
  now a tab dragged to the left end becomes the first (moving left, tab j gives way once the dragged
  left is at or below j widths - `SalTabDragSlot`, symmetric to moving right; only lefts equal to a
  multiple of the width change), and the inactive panel's active tab of the Dark theme is visible:
  `SalTabActiveFill` keeps the caption colour unless it is within 24 (largest channel) of the strip
  or the face, then lifts it toward the caption text by the smallest hundredth (2D2D2D -> 454545;
  none reaching 24 -> the best-separating step, the caption colour on a tie), and
  `SalTabActiveText` keeps the title's contrast on a lifted fill (AAAAAA -> B2B2B2, 4.52:1). Traps:
  "lower" was not a size - strip 29 px, directory line 23 px and the tab's rows 3-28 are equal in
  both themes at the maintainer's 96 DPI; the measured cause was the inactive panel's tab at 9 / 0
  from the strip / band (the default theme's weakest pair is 31); 405 recorded the left-end slot as
  "not a defect" - it was this one; a press activates the pressed tab (probe expectations); a C#
  ratio formatted with the session's decimal comma parsed as 452 in PowerShell (a false PASS);
  Bash here-documents again turned backslashes into tabs. Limits: the dark active panel and the
  dark rebar (69 vs 77 px, bands without borders) are unchanged (418 made it equal); the lifted tab no longer shares
  its directory line's colour; the `tabs404_probe` dark inactive baseline is the mockup with the
  active tab's box from this feature's capture (stability, not correctness); the look side by side
  and a real mouse drag are release-checklist lines. From backlog item
  `panel-tabs-drag-to-first-place-and-dark-strip-height`. Probe `tabs413_probe` before 11 PASS /
  7 FAIL -> 22 / 0 / 1 NOT DRIVEN; `tabs404_probe` 29 / 0 / 1 and `tabs405_probe` 7 / 0 / 1 (its HELD
  drag now lands in place 0); saltests 282,686 / 0 (`TestTabStrip413`, negative controls
  14 / 4 / 5); refute-first reviews: 1 (no MUST; SHOULD the title contrast - fixed), 2 (no MUST;
  SHOULD the halfway fallback, NOTEs one pole / stale comment / no title probe row - fixed), 3 (no
  MUST; SHOULD stale design documents - fixed).
- 414-triage-position: the backlog app's triage could move an Inbox item into *Next* only at the
  suggested place and into *Decisions* / *Person steps* only at the end - a chosen position took a
  second move - now a *Place at* chooser (key `m` focuses its position field) moves the item into
  the ordered section its type / who admit at a typed position in one `backlog.sh move
  --position`, its default the place `auto-triage` picks (`triagePosition`: the first row of lower
  severity, the end when none, after a row it depends on - the suggestion uses the same rule now;
  the app's old "below the last row of at least the severity" differed on the unsorted real
  *Next*); past the end is sent as the last place; refused text sends nothing; the sections the
  tool would refuse are disabled, and so are *Decisions* / *Person* for such an item (they were
  refused after the click). Traps: during a run the board hides the running item while `main`'s
  `BACKLOG.md` keeps its row, so every position the page sent (also Accept, the new-item form, the
  Move dialog, `set --position`, `decide @N` - since 371) landed one place too high: the server
  translates (`packages/server/src/backlog/positions.ts`) - the hidden row is `services.running()`,
  not the gate's frozen slug (an interrupted run's item stays visible), and the moved item is not
  counted (the tool's `place_row` removes it first); an AI proposal counted during a run (or during
  which a run started) is refused, not translated - the run's tree lacks every change landed on
  `main` since; a refused first auto-triage plan row must not switch the stale-view check off; a
  reviewer's `git worktree remove --force` followed `node_modules` junctions into this repository
  and deleted files (tracked ones restored, `npm ci` + build redone; later reviewers work in plain
  copies). Limits: an AI number is still advice - a board change between the check and Apply other
  than a run is not detected (older than 414); the default ignores a dependency on the running
  item. From backlog item `backlog-app-triage-position-on-move-from-inbox`. Tests: vitest 342 ->
  366 (shared: `triagePosition`, `readTriagePosition`, `aiPlacementBlock`; server:
  `positions.test.ts`, 4 route tests in `write-channels.test.ts`, 5 in `ai-jobs.test.ts`), Playwright
  `us3-order` 8 -> 12 (+ Q9 extended), `a11y` 3, `us1-live-edit` 1 - each new test with a negative
  control; six refute-first reviews (MUST 0 / 1 / 1 / 0 / 0 / 0 - fixed; SHOULD 2 / 0 / 1 / 2 / 2
  / 2 - fixed).
- 415-live-run-dashboard: the backlog app's *Live run* page showed a summary card and one line per
  `stream-json` event of the trace - a machine record; the cost appeared only at a `result` line (in
  the 414 run after about three hours), tokens never - now the live page and the page of an ended
  run are a dashboard a person reads: a progress head (percentage, elapsed, expected remaining and
  end from the phase, the tasks and the median of earlier closed runs, the flow's steps with their
  times), what happens now, live figures (the price at list prices between claude's reported
  totals, tokens, context, tool calls, subagents, files, commits, usage limits), tabs Story (the
  run told in sentences grouped by phase, coloured labels, outcomes, reads and edits collapsed,
  subagent work folded), Critical (open / resolved; planned failures - measurements, negative
  controls, mutants - are not critical), Decisions (the spec's clarifications, the agent's
  statements), Gallery (the run's screenshots, a full-screen viewer with swipe and keys),
  Architecture (the flow, the map of where the change happens, the plan's diagrams), Files,
  Documents, Raw trace; and the item conversation (371) beside it, every message carrying a fresh
  snapshot of the run (at most 8 000 characters, data). Pure folds in `packages/shared/src/runs/`
  (`run-story.ts`, `run-metrics.ts`, `pricing.ts`, `run-progress.ts`, `time-index.ts`,
  `command-parse.ts`); the server gives every event a time (anchors saved per run), serves the
  run's insight, documents and gallery images (by key, only from the run's own list, only inside
  the repository or `%TEMP%`; CSP `img-src blob:`). Traps: the output tokens of a streamed message
  are only its start count (estimate characters x calibration 2.7, measured); one message spans
  several lines (count it once by id); claude's lines carry no time (an app started mid-run put
  hours on one time); a command is a build / test / probe only by what it runs, never by its text,
  and the runs use both shells (`$o = .\build.cmd`, `cmd /c`, `foreach { }`, `& "…saltests.exe"`,
  `BL="python …backlog.py"; $BL block`, `'\''`, `"$env:TEMP\x\"`, heredocs, comments) - read by a
  quote-aware parser; a probe's "0 FAIL" is no failure; the phase markers of `RunState` (344) were
  matched in text, so a note saying "block" put a closing run on the stop path and `git merge-base`
  jumped to merge - now read from the programs (over the 264 real traces: blocked runs not shown
  stopped 4 -> 0, closed runs not done 57 -> 1). Limits: an estimate before claude's first total;
  planned failures are recognised by wording and by the phase (before implement and before any
  source changed); the fixes after the fifth review were merged by the maintainer's decision
  without a sixth review. From backlog item `backlog-app-live-run-human-dashboard`. Tests: vitest
  366 -> 508 (shared: story, figures, command reading with 42 adversarial commands, review cases;
  server: insight, times, snapshot, gate), Playwright `us7-live-dashboard` (the real loop with a
  fake claude replaying a recorded trace; SC-003 within 3 s; axe in both themes) and the full suite
  39/39; five refute-first reviews (MUST 1 / 0 / 1 / 3 / 1, SHOULD 5 / 5 / 4 / 7 / 4 - fixed, each
  with negative controls).
- 416-fluent-icon-set: **the toolbar, menu, drive-bar and `..` icons mixed four styles and faded in the
  Dark theme** (Visual-Studio SVGs, 16-colour raster glyphs for the whole Selection group and Shared
  Directories, Windows shell / imageres icons for the system folders and every drive) - now the
  default set is **Fluent 2** (95 icons + 95 hand-made Dark variants built on Microsoft Fluent UI
  System Icons 1.1.344, MIT; `src/res/iconsets/fluent/`, generator and pin in
  `tools/brand/fluent-icons/`), and **Configuration > Appearance > Toolbar icons** switches to
  **Classic** (pixel-identical to 0.2.0) with a preview strip per set, applied on OK without a
  restart (`ColorsChanged(TRUE, FALSE, TRUE)` from `RefreshAfterConfiguration`, also after a settings
  import). Stored as "Toolbar Icon Set" (REG_DWORD, read quietly; missing / unknown / wrong type =
  Fluent 2), read early with Theme Mode because the first image lists are built before `LoadConfig`.
  Fluent 2 also draws the 9 system-folder buttons, Shared Directories (the 0.2.0 row mix-up kept in
  Classic), the Change Drive slots, the drive types of `GetDriveIcon` (drive bar, Change Drive menu,
  directory line, tabs, Drive Information), Documents and Network, the `..` symbol (`UpDir` at the
  three icon sizes) and the drop-down chevron (GRAYTEXT when disabled); a missing set file falls back
  to the Classic icon of that site. Pure rules in `src/common/saliconset.h`; contract
  `specs/416-fluent-icon-set/contracts/icon-set-files.md` (extends 029's). **Traps:** the vendored
  nanosvg ignored an arc's sweep flag, so a circle written as two half arcs (as Fluent writes them)
  cancelled out and drew nothing (DriveCD 0 %, Properties 1 %, Help 4 % coverage) - fixed with
  upstream's sweep rule, which leaves every other arc unchanged (no Classic file has a path arc; the
  tab strip's quarter arcs measured equal); `RenderSVGImage` filled the cell before parsing, so an
  empty dark override blanked the button although 029's contract promised a fall-back - it now parses
  first and draws only an image with shapes; the rasterizer writes blue first (DIB order, calibrated in
  the test); legibility was measured as the contrast the strongest 5 % of a cell reach (a per-pixel
  3:1 count fails every anti-aliased 1-px stroke at 16 px): Fluent's worst icon beats Classic's on
  every theme x background (dark highlight 1.76 vs 1.10, dark bar 2.85 vs 1.78); the tree property
  dialog's OK is id 5, not IDOK (posting IDOK ends it without the pages' Transfer); a configuration
  imported at start-up (`-C`, `config.reg`) arrives after the early read, so `GraphicsIconSet` (the set
  the image lists were built with) is compared after `LoadConfig`; a stored number of a later version is
  kept (only a real change on the page writes); the merge can move an existing accelerator of the page
  (Dutch Font button) - read back the whole dialog, not only the new rows. Limits: menus, hot / pressed
  states and 125-200 % are not driven on the hidden desktop (offline rasterization at 20 / 24 / 32 px;
  release-checklist lines); plug-in icons stay. From backlog item
  `fluent-icon-set-with-switch-in-appearance`. Probe `iconset416_probe` 0 -> 39 PASS, 0 FAIL, 3 NOT
  DRIVEN (Classic = build of main 0 px, switch both ways without restart, imported set, empty overrides
  = no overrides while the build of main blanks 2137 px); saltests 285482 / 0; two refute-first reviews
  (MUST 0 / 0, SHOULD 2 / 0 - an imported configuration did not rebuild the set, a Dutch accelerator
  moved - fixed, NOTE 7 / 6).
- 417-fluent-plugin-icons: **with the Fluent 2 icon set the plug-ins kept their old 16 px bitmaps** (no Dark
  variant, blurred at 125-200 %, nine plug-ins with only the generic plug, CodeView = MdView = DemoView and
  FTP = SFTP alike), so the Plugins bar, the Plugins menu, the Plugins manager, Change Drive, the drive bars,
  the Disconnect dialog, the tabs and the directory line of a plug-in file system looked like another program -
  now Fluent 2 has a `plugins\` part (`src/res/iconsets/fluent/plugins/` + `dark/`, 31 plug-in ids + `_plugin` /
  `_pluginfs`, generated by `tools/brand/fluent-icons/gen_fluent_plugins.py` from 416's pinned package; the
  maintainer's design study, RegEdit drawn after the Windows Registry Editor in three rounds) and the core draws a
  shipped plug-in's set icon **at draw time** in front of today's code (`CreatePluginSetIcon` & co.,
  `salamdr1.cpp`): `CPlugins::CreateIconsList` (bar, menus, View With, manager), the "has an icon" tests of the
  menus, `AddItemsToChangeDrvMenu`, the plug-in FS tab, `UpdateDriveIcon`, the drive-list and Disconnect rows
  (`GetFSIcon` and `GetChangeDriveOrDisconnectItem`), the default plug-in / FS icons; a colour change sets
  `PluginsStatesChanged` and the idle path rebuilds the Plugins bar. A plug-in is a shipped one only as
  `<id>\<id>.spl` in the plug-ins folder with a known id (`SalIconSetPluginId`, `saliconset.h`); Folders and DemoPlug
  keep their directory-line icon (the shell icon of their current folder / root); Classic and every miss run
  today's code; the registry icon cache keeps the plug-ins' own icons; no ABI change. The Appearance group is
  "Icon style" (`&Icon style`, 8 languages, es pinned "Estilo de iconos"; the stored value keeps its name); the
  manual describes it. Found on the way: RegEdit's `GetFSIcon` never set `destroyIcon` (fixed). Traps: Bash
  here-documents turned `\b` / `\f` into control bytes and a Git Bash `sed -i` dropped CRs (both repaired
  byte-wise - write with the editor); the incremental `build.cmd` copies no runtime data (`full` does) - without
  the folder every plug-in kept today's icon (the fall-back); the open / detached FS items of Change Drive and
  Disconnect come from `GetChangeDriveOrDisconnectItem` (missed by the first enumeration); SFTP never hands its
  bitmap over (`IDI_PLUGIN` / `IDI_PLUGINFS` in Classic, kept); probe crops wider than the icon took in the path
  text and a list focus rectangle, a narrow icon dropped from the cell detector, and "differs from Classic" alone
  also passed on main (416's drive icons) - each found by a negative control on the build of main. Limits: the
  Plugins menu and View With, hot states and 125-200 % not driven (release checklist; rasterized at 16-32 px);
  the plug-ins' own windows, toolbars and menu-item icons unchanged. From backlog item
  `fluent-2-icons-for-the-plug-ins-appearance-group-renamed-to`. Probe `plugin417_probe` on main FLUENT / CHDRV
  rows FAIL (0 px) -> 39 PASS, 0 FAIL, 3 NOT DRIVEN (Classic = build of main 0 px incl. Alt+F1 and Disconnect,
  switch both ways and a theme switch without restart, cache equal, dark variants drawn, missing / empty file =
  today's icon); saltests 286943 / 0; three refute-first reviews (MUST 0 / 0 / 0, SHOULD 3 / 1 / 1 - fixed or
  done at closing, NOTE 5 / 5 / 4).
- 418-dark-rebar-borders: **in the Dark theme the panel tabs looked lower than in the default theme** - measured:
  the strip and the tabs were the same size in both themes; feature 028 had stripped the top rebar's
  `WS_BORDER | RBS_BANDBORDERS` in Dark (the classic rebar drew them light), so the Dark toolbar area had no frame
  and no lines between its rows, was 8 px shorter (69 vs 77) and the strip had no line above it; with grips shown
  (the default) Dark also hid the grips (028: light-only), so every band's contents started ~9 px further left and
  the toolbars could not be dragged at all - now the rebar keeps both styles and its grips in both themes;
  `ThemeUpdateRebarStyle` (`themes.cpp`) sets its colour scheme (`RB_SETCOLORSCHEME`) to the Dark palette's
  `COLOR_BTNHIGHLIGHT` / `COLOR_BTNSHADOW` (464646 / 1A1A1A) in Dark and `CLR_DEFAULT` in Default (frame and band
  borders drawn dark where Default has A0A0A0 / FFFFFF; a scheme change repaints the non-client frame), and
  `ThemeRebarCustomDraw` (`themes.cpp`, the rebar's `NM_CUSTOMDRAW` answered first in the main window's
  `WM_NOTIFY`) repaints the light middle comctl32 fills a grip with (`GetSysColor(COLOR_BTNFACE)`, not the scheme)
  with the band background at `CDDS_ITEMPOSTPAINT` (`rc` = the band's header, `dwItemSpec` = the band id -
  measured; the band is found by its id, never by its rectangle: a hidden band keeps its old one). Default: no item
  notifications, pixel-identical. Traps: `RB_GETBANDBORDERS` returns no value (a success test always failed); the
  program saves its bars on exit, so probe starts must begin from one exported configuration; a rebar does not
  wrap bands on a resize; the drive bars' bands are hidden during a drag (review 3 found the stripe there); the
  directory lines' free-space figure changes between two starts; PowerShell names are case-insensitive (`$d` /
  `$D`, `$lines` / the library's `$Lines`); a Git Bash `sed -i` stripped CRs and here-documents ate backslashes
  again (repaired byte-wise). Rejected on the way: grips hidden with their room kept (`ThemeDarkGripRoom`, review
  2: bands not draggable). Limits: 96 DPI only on the hidden desktop, a real-mouse drag and a High Contrast switch
  at run time are release-checklist lines. From backlog item
  `dark-theme-panel-tabs-look-lower-than-in-the-default-theme`. Probe `rebar418_probe` on main 12 FAIL (rows,
  styles, lines, grips, title, drag) -> 25 PASS, 0 FAIL, 0 NOT DRIVEN (Default = build of main 0 px, run-time
  switch = fresh start, extra bars, narrow window, drag in both themes); saltests 286948 / 0
  (`TestDarkRebarEtchedPair418`); three refute-first reviews (MUST 0 / 0 / 0, SHOULD 1 / 0 / 1 - a checklist line
  and the hidden-band match, fixed; the grips NOTE of review 1 and NOTE 1 of review 2 fixed here).
- 419-live-run-views: **the backlog app's *Live run* page was overcrowded and stacked scrollbars** - measured
  (`e2e/us8-live-layout.spec.ts`, the real loop replaying the 415 trace, every view at 1920x1200, 1280x800, 1024x700
  and 820x640): the frame's `main` scrolled on every view (57-982 px), the story and the transcript (`h-[68vh]` /
  `h-[60vh]`) added a second scrollbar inside it, and below 1280 px the chat column was a fixed overlay over the tabs
  (9 of 32 view/size cases unreachable) - now the page (live run and a run's page) is one column that fills `main`:
  the title with the run in one line (*Run in short*), one row of views - Overview (progress head, now, figures),
  Story, Critical, Decisions, Gallery, Architecture, Files, Documents, Raw trace, Chat (live item runs; full width,
  `forceMount` so a draft and a streaming answer survive, a dot "new answer" on its tab by `chatMark`) - and the
  chosen view below, which scrolls in one area of its own; the view is in the address (`?view=`, replace; unknown
  or unavailable -> Overview, corrected in the address); the chat log sets its own `scrollTop` (no `scrollIntoView`,
  which scrolls every ancestor); the story's search, filters and opened lines are kept across views; the dashboard
  is keyed by the run. Pure rules in `packages/web/src/features/live/run-views.ts` (the web project's first unit
  test). Traps: react-virtuoso's `followOutput` scrolls to its *estimate* of a new line - a taller line left the
  list 116 px short, past `atBottomThreshold`, and the live story stopped following for good; "follow" is now the
  reader's (stuck until the reader's own wheel / touch / key / scroll-bar press moves up; a press on a line is
  reading, not scrolling); a *function* `followOutput` counts as "follow" whatever it returns and, after each new
  prop (every render), pulls a growing list to its end (an opened line jumped 110 px) - pass a value; a margin on a
  virtual list row's root collapses out of the measured height (phase headings `mt-3`: the story stood 60 px short
  of its end, hidden by the 80 px slack) - use padding; the DECISION pill inside a decision box had 4.50:1 (axe
  reached it once the list showed its real end) - tints lowered (4.96); a test that only counts `overflow-y: auto`
  cannot see a fixed-height list or content cut off (review 1 proved `us8` blind) - measure the part that must fill
  and count `scrollIntoView` in the chat. Limits: an ended run's story position is not kept across views; below
  820x640 the page root scrolls rather than cut views off. From backlog item `backlog-app-live-run-switchable-views`.
  Probe `us8-live-layout` on cbf0cf1f 47 failures -> pass (40 view/size cases: page 0 px, at most one scroll area,
  none nested, views filled; mutation run: 68vh story, 60vh transcript and a `scrollIntoView` chat each fail);
  vitest 519 / 0 (+8 `run-views.test.ts`), Playwright full suite 40/40 (`us7` follows the views, axe on Overview,
  Story and Chat in both themes); two refute-first reviews (MUST 0 / 0, SHOULD 1 / 0, NOTE 5 / 3 - fixed).
- 420-auto-update-install: **the program updates itself** - since 123 it only told the user about a
  newer release and the user downloaded and ran the installer by hand. Now one setting on
  Configuration > General (*When a new version is found*: notify only / **download and offer
  installation** (default) / install automatically when the program closes) makes it download the
  release's installer, prove it, and offer *Install Now* / *Install When I Close*, or install it
  silently at the exit. **An update the exit did not start (crash, kill, sign-out, another instance)
  is completed at the next start**; one whose installer ran and did not install it is only offered.
  The maintainer's test mode **`--updatetest`** (also Release; new multi-word options take two
  dashes) repeats the whole update on the installed version.
  - **Download**: the GitHub API asset address built from the asset's validated number,
    `Accept: application/octet-stream`; redirects followed by the program itself, only to
    `release-assets.githubusercontent.com` / `objects.githubusercontent.com`, HTTPS, 3 hops; WinHTTP
    async on a worker (`src/updhttp.h`, shared with 123), `.part` + streaming SHA-256, exact size;
    nothing on a metered connection.
  - **Proof before offering, arming and every start**: the record's `digest`, `WinVerifyTrust`
    without network revocation, the signer's thumbprint in **`SalUpdSignerThumbprints`** (a list - a
    certificate renewal adds the new one a release ahead; `tools/check_update_pin.py` in `build.cmd`),
    the version resource (Inno pads ProductName / ProductVersion with spaces). The installer inherits
    a deny-write handle to its own file. A refused installer is deleted and not downloaded again.
  - **Install mode** from the uninstall entry whose `InstallLocation` is the program's folder (HKLM ->
    `/ALLUSERS`, HKCU -> `/CURRENTUSER`); no entry (portable copy, build tree) = notify only. *Install
    Now* and the start-up completion `/SILENT /CLOSEAPPLICATIONS /RESTARTAPPLICATIONS` (080's update
    close), the exit `/VERYSILENT /NORESTARTAPPLICATIONS` after `OleUninitialize`.
  - **The plan** (`Install *` values in 123's key): source user / automatic / **offered only** (an
    installer ran and did not install it - never honoured), `Install Launches` (cap 3 outside Install
    Now) and **`Install Confirmed`** - the count at the user's last word (Install When I Close, Yes to
    "install it when you close?", a start that failed before anything ran). **The exit never installs
    a plan whose installer ran since the user's last confirmation; the start offers it** - this one
    value replaced instance checks that kept failing across windows. Pure rules in
    `src/common/salupdinstall.h` (`SalUpdStartupArmDecision`, `SalUpdExitDecision`,
    `SalUpdArmAfterFailedNow`, `SalUpdStartupOfferReachable`, `SalUpdExitArmAvailable`).
  - **Traps**: an installer's close resets `UnattendedClose` before the end of the exit - the exit
    started a second installer (record the exit kind in `WM_DESTROY`); a second instance must not
    complete, offer away or delete the first one's plan; a failed *Install Now* must restore the plan
    from before the click (an offered update became a silent exit install); a message box inside a
    dialog command can replace the dialog (copy what is needed first); a file held by a scan is not
    "not ours"; DeepL turned the level items into commands in every language (pinned).
  - **Eight refute-first reviews + two UI/UX passes** (9 languages x 3 forms x light/dark); MUST
    findings in rounds 1, 3, 4 and 5, none in 6-8 (the run went on past stop-rules §3 #3 at the
    maintainer's explicit request to iterate until stable - recorded in the fix-log).
  - Stored: `Update Level`, `Install Version/Digest/Source/Test/Launches/Confirmed`, `Download
    Refused`; files in `%LOCALAPPDATA%\Tandem Commander\Updates`; `PRIVACY.md` updated.
  - Owed to a person (release checklist): the all-users update with a real UAC prompt (the restarted
    program not elevated), real mouse / keyboard / Narrator, the keyboard after the forced reshow, the
    next real release.
  From backlog item `automatic-update-background-download`. saltests -> 287,190 checks (group
  `TestAutoUpdate420`); probe `autoupd_probe.ps1` 104 PASS / 0 FAIL / 1 NOT DRIVEN (a person); `e2e_peruser.ps1` **7 PASS against the
  real GitHub** (published 0.1.9 installed per user, this build over it, the real 0.2.0 installer
  installs at the exit and completes at the next start after a kill, one installer start).
- 421-update-notice-levels: **the update level is chosen in the new-version window, Download & Install
  installs with one click, and the automatic level installs without a window** - 420 offered the
  level only on Configuration > General, the notify-only window only a browser *Download*, and the
  automatic level showed a window and installed only at the exit. Now the window has *When a new
  version is found* (stored at once; a step with the closed list settles for 1 s; enabled only for an
  installed copy with the check on), the notify-only form offers *Download & Install* (420's download
  and proof, also on a metered connection, progress in the hint, *Cancel Download*, then *Install
  Now*), a copy not installed by the installer says it cannot update itself, and the automatic level
  (*Install it automatically as soon as it is downloaded*) installs as *Install Now* as soon as
  `DecideCloseApp` agrees, the command line is empty, no Quick Rename, the last instance, no installer
  running and 30 s without input (not after a check the user asked for); once per session; 420's exit
  / next-start install stays the fall-back. The automatic form and its texts are gone.
  - **Trap: `SalamanderBusy` is TRUE while ANY message is dispatched** (a timer's too) - a
    `DecideCloseApp()` from a message handler always says busy (080 calls it only from the exempt
    `WM_QUERYENDSESSION`). Decisions that need the program idle run in the idle part of the main loop
    (`salamdr1.cpp`, after `CannotCloseSalMainWnd` is cleared), with busy set around what they start.
  - Pure rules `SalUpdDownloadInstallOffered`, `SalUpdNoticeLevelChange`, `SalUpdSilentInstallPlanned`,
    `SalUpdSilentInstallDecision`, `SalUpdDeclinedArmKept` (review M1: No after a failed silent install
    keeps the plan OFFERED with its count - dropped, the next check re-planned and re-ran the installer).
  - Review 2: *Cancel Download* on the classic form of a check the user asked for is "not now" also
    for the background download (`OnUpdateDownloadCancelled`); a notification in front is never closed
    under the user. Translations: DeepL scrambled `Download && &Install` in every language and 420's pin
    kept the old meaning of the level - all pinned (`_feature_421`).
  - Owed to a person (release checklist): real UAC accept / decline for both routes, the restart on the
    real desktop, the window in front at the end of the download, keyboard / Narrator, design in 8
    languages. No `## [Unreleased]` section in `CHANGELOG.md`: the entry is in the closing report.
  From backlog item `update-level-and-download-install-in-notification`. saltests -> 287,248 checks
  (group `TestUpdateNotice421`); probe `notice421_probe.ps1` silent-install rows FAIL before the idle
  move -> **57 PASS / 0 FAIL**; 420's probe with the busy seam 94 PASS, its 10 FAILs all on the removed
  automatic form; two refute-first reviews (MUST in 1, none in 2).
- 422-install-now-not-at-exit: **updates install right away with a restart, never when Tandem Commander
  closes** - with 421 the automatic level waited for 30 s without input (in practice the update was
  installed only at the exit), and 420 also installed at the exit (*Install When I Close*, the automatic
  fall-back, the question after a failed *Install Now*). Now, after the background check at start-up,
  the automatic level installs right away (close, progress window, start again) as soon as nothing can
  be lost (`DecideCloseApp`, no command-line text, no Quick Rename, no Find window, the last instance, no
  installer running); nothing installs at the exit (exit route, button, question and their strings
  removed); a plan not installed while running is completed at the next start. A check the user starts
  (Help, the About box, a level chosen in the notification) always shows the window with *Install Now*.
  - **The maintainer's lock-out trap**: an installer that closed the program and was cancelled (or a
    declined UAC prompt) must never be started again on its own. Held by 420's launch count (counted
    before the start, now verified by reading it back - otherwise the installer is not started) and
    `SalUpdArmAfterInstallerFailed` (review M1: a click on nothing planned left no plan, so the next
    check re-planned it silently - now kept OFFERED with its count). Probe group T: kill after the
    silent launch / after the start-up completion, three starts with and without a check -> nothing
    starts; T3 negative control (count reset by hand: it starts).
  - Traps: without the idle wait an open Find window was closed by the installer (review 2, now held);
    the probe's copy opened in whichever panel was active (two instances change the activation).
  - Owed to a person (release checklist): real UAC accept / decline and the restart, the trap on the real
    desktop, Help / About check, command line / Find. No `## [Unreleased]` in `CHANGELOG.md`: the entry
    is in the closing report.
  From backlog item `update-install-right-away-never-at-exit`. saltests -> 287,236 checks; probe
  `install422_probe.ps1` (derived from 421's) **61 PASS / 0 FAIL**; two refute-first reviews (MUST in
  1, none in 2).
- 423-square-panel-tabs: **panel tabs had only the rounded look of 404** (rounded top corners, outward
  feet into the directory line, a rounded hover pill) and the Light theme's inactive titles were washed
  out (545454 on DEDEDE, 5.63:1) - now **square tabs are the default** (the maintainer's mockup
  `specs/423-square-panel-tabs/evidence/flat_tabs.png`): the active tab is a plain box from the content
  band's top into the directory line, the hover the rounded pill's box with square corners (only the
  active tab joins the line); **Configuration > Appearance > Tab style** (directly below Icon style) switches to **Rounded**
  (404's look; its hover pill 1 px taller at the bottom, like the square hover - the maintainer's
  follow-up), applied on OK without a restart. Stored as "Panel Tab Style" (REG_DWORD 0 =
  Square, 1 = Rounded; missing / REG_SZ / unknown = Square, the number kept and written back, the page
  writes it only on a change - 416's rule); one paint branch in `CTabWindow::PaintTabBack`
  (`TabFillSolid`), positions unchanged (`TABSTRIP_LEFT` kept). Light inactive titles and the + mix the
  text 20 % toward the strip (2C2C2C, 10.38:1; `SALTAB_DIMTEXT_LIGHT`), Dark / High Contrast unchanged.
  Pure rules in `saltabs.*` (`SalTabStyleFromStored`), `TestTabStrip423`. **Traps:** the Configuration
  dialog is sized to its largest page (`CTreePropDialog`, all 299 x 231 DLU) and the Appearance page was
  full - the first layout narrowed the Panel Font field to make room and cut "%d pt. %s (default font)"
  in 7 of 8 languages (review 1); now Icon style moved up into the Thumbnails row and the bottom row
  holds Tab style + Thumbnails (on the way the Thumbnails labels, 19 / 22 DLU and clipped in 7 languages,
  got room); a full-height square hover in the inactive panel was 15 / 13 from the active tab's colour
  and read as a second active tab (review 2); the `tabs404_probe` LOOK rows had silently gone red since
  416 (the E:\ tab's Fluent drive icon vs the mockup) - 404 / 413 probes now set Rounded, 404 also the
  Classic set; a "same as before" pixel row must locate each capture's tab itself (the probes' window
  size is the stored one, which changed during the run). Translations: 3 new texts, pins for the corpus's
  tab words (cs 'karty', hu 'lap') and natural shape words (cs/sk 'Hranaté', de 'Eckig', fr 'Carrés'),
  fr '#pixels'. Owed to a person: the look with a real mouse, the page by keyboard, 125-200 % (release
  checklist). No `## [Unreleased]` in `CHANGELOG.md`: the entry is in the closing report. From backlog
  item `square-panel-tabs-as-the-new-default-rounded-tabs-kept-as-an`. saltests -> 287,255 checks; probe
  `tabs423_probe` **57 PASS / 0 FAIL / 2 NOT DRIVEN**; `tabs404` 29 / 0 / 1, `tabs413` 22 / 0 / 1,
  `tabs405` 7 / 0 / 1; two refute-first reviews (no MUST; SHOULDs fixed in both).
- 424-webview-dpi-awareness: the Code Viewer and the Markdown Viewer showed their page larger,
  shifted right and down and cut off at the right and bottom (GitHub #29). The program is system DPI
  aware, and WebView2 started its browser process in the same mode
  (`--embedded-browser-webview-dpi-awareness=1`). A system-aware process fixes its scaling at its
  **own** start, and the browser starts at the first F3 of a session, so a display-scaling change
  in between (Settings, docking, RDP) left the program and the browser in different coordinate spaces.
  Now both viewers and their browser are per-monitor v2 aware, while the core stays system aware.
  - WebView2 takes the browser's mode from the **calling thread's** context at
    `CreateCoreWebView2EnvironmentWithOptions` (experiment `probe/wv2dpi`: system `=1`, per-monitor
    `=2`, per-monitor only around the call `=2`). So `CTcWebHost::Create` and `CTcWebKeeper::Arm`
    (with its holder window) create theirs inside `CTcWebPerMonitorDpiScope`.
  - The viewer threads call `TcWebEnterPerMonitorDpiThread()` first. The core's rectangle is mapped
    through its monitor (`TcWebSystemRectToPerMonitor`, pure rule `src/common/saldpirect.h`
    `SalDpiMapRect`, `TestDpiRect424`). A stored placement is used as written by the viewer thread.
  - `WM_DPICHANGED` takes the suggested rectangle (`TcWebApplyDpiChanged`). The Code Viewer's status
    font and height follow the window's DPI (`CreateStatusFont`), and the dark-theme owner-drawn menus
    of both viewers have a font per DPI (a table under an SRW lock, never deleted while the module
    runs), `GetSystemMetricsForDpi` and `DarkMenuRemeasure`.
  - Architecture 11 has the rule; the contract is `contracts/webhost-dpi.md`.

  **Traps:**
  - Environments of the two modes on one data folder do not mix: the later one gets its environment,
    but its controller fails with `0x8007139F`, in both orders (review 1, measured). So while 0.3.0
    or older runs with its engine started, this version's viewers report the engine unavailable, and
    the other way round. That is a limit, named in the changelog text and the reply.
  - `WM_DPICHANGED` sent from another process is marshalled by Windows: the probe's rectangle must
    be in the sender's memory.
  - `GetMenuState` packs a popup's item count into the owner-draw bit. Use `GetMenuItemInfoW`.
  - A before build seeded from the new output kept the new plug-ins (MSBuild saw newer outputs).
    `OPENSAL_BUILD_DIR` needs a trailing backslash.

  **Limits:**
  - The symptom needs a scaling other than 100 % and is not driven here. The on-screen checks
    (scaling change, two monitors, dark menus, a placement saved by 0.3.0 on another monitor) are
    release-checklist lines.
  - No `## [Unreleased]` in `CHANGELOG.md`: the entry is in the closing report.

  From backlog item `remove-indentation-for-text-viewers`. Probe `dpi424_probe` before 3 PASS /
  4 FAIL (default and Dark) -> after **7 / 0** (both), geometry identical. Regression probes `pw314`
  16 / 0, `cvtab262` 16 / 0, `copy408` 19 / 0 / 1 NOT DRIVEN. saltests -> 287,267 checks; refute-first
  reviews: 1 (no MUST; S1 documented, S2 and S3 fixed), 2 (no MUST; its S1 - the re-measure did nothing - fixed), 3 (no MUST, no SHOULD).
- 425-desktop-drive-item: the drive menu's and drive bar's **Desktop** (Alt+F1 / Alt+F2, hot key `'`)
  was the Folders plug-in's virtual `fld:` view - the shell namespace's Desktop mixed with This PC,
  Libraries, Network, Control Panel - with the path line showing only `fld:`, and inside `fld:` a real
  folder (Documents, a drive, the user's folder) stayed virtual without the operations of a disk panel
  (GitHub #31). Now the core has its own **Desktop** item right after Documents (`drvtDesktop` = 21,
  appended; hot key `'`; Fluent 2 `OpenDesktop` / Classic imageres 183; drive bar icon-only, tooltip
  "Desktop", no context menu; check box *Desktop* on the Change Drive page, value `Change Drive Show
  Desktop`, default and absent = on): it opens `FOLDERID_Desktop` (`SHGetKnownFolderPath`,
  `KF_FLAG_DONT_VERIFY`, any length, whole or refused - `SalDesktopPathToU8`) through `ChangePathToDisk`
  after the program's check of a path (`SalCheckAndRestorePath`: reconnects a network drive, offers a
  share login, ESC, reports a missing path) and a refusal of a path that names a file
  (`SalDesktopPathIsNotFolder`): no path -> "The Desktop folder cannot be found.", too long ->
  `IDS_TOOLONGPATH`, the panel unchanged (never the parent `ChangePathToDisk` would fall back to). The plug-in's entry reads **Shell Folders** (hot key
  `-`), and its `ExecuteOnFS` opens a shell folder in the file system whose path is an existing
  directory as a disk path (`ChangePanelPathToDisk`; `SalShellFolderOpensAsDisk`, header-only
  `src/common/saldesktop.h`); virtual places, zip archives (a file path), folder shortcuts (`SFGAO_LINK`
  without a reparse point - a junction or directory symlink opens), the Recycle Bin and its items
  (`FOLDERID_RecycleBinFolder`, `SalPathHasRecycleBinPart`) and items without a path stay in `fld:`; the
  plug-in hands its drive-menu text over as UTF-8 (`SplLoadStrU8`). On the way: `SalCheckPath`'s
  path-not-found and canceled-check messages hold the whole path (were cut at ~360 / ~400 bytes). **Traps**: the plug-in's drive-menu text is stored (`FS Cmd Name`) and replaced
  only at the plug-in's next load - a new `plugins.ver` loads all once, the probe resets `Plugins.ver
  Version (x64)`; nothing of the FS or the file data is used after `ChangePanelPathToDisk` (it may close
  the FS); `small` is a Windows macro; a `goto` may not skip an initialized local; DeepL left "Shell
  Folders" English everywhere and quoted the English "Desktop" in the error (pinned). Limits: a readable
  path inside `fld:` left out (maintainer decision); an unreadable (access denied) Desktop is reported by
  the ordinary path change, as a typed path; on-screen checks (icons light / dark, Classic, a translated
  UI, the check box) are release-checklist lines. From backlog item
  `ikona-na-desktop-vede-kamsi-neznamo-kam`. Probe `desktop_probe` (seams `TC_PROBE_DRIVES_DUMP`, new
  `TC_PROBE_DESKTOP_FILE`, new plug-in `TC_PROBE_FLD_DUMP` that acts only on a picked item and never runs a
  file) main 2 PASS / 8 FAIL / 3 NOT DRIVEN -> 18 / 0 / 0; negative controls: the fld: fix disabled fails the
  three disk rows, the old message fails ERR-LONG; saltests 287,414 (`TestDesktopDrive425`); refute-first
  reviews: 1 (no MUST; Recycle Bin items, network Desktop, dead-key hot key fixed), 2 (no MUST; folder
  shortcuts, UTF-8 menu text, the cut message fixed), 3 (no MUST; junctions / symlinks open, the
  canceled-check message, `SplLoadStrU8`).
- 426-backlog-app-run-faults: while the loop ran an item, every change from the backlog app was refused
  ("git checkout in the side worktree failed" / "could not be brought to main" - 371 had never worked in
  this repository), a finished run hung until a person ended it, `status` then offered to continue the
  closed run, and the live run page fell back to "Specify" - now the side worktree lands every change
  (`sync()` lists only the folders of `specs/` with `ls-tree -d`, is made clean before the checkout,
  sparse pattern `/backlog/`), a refusal shows git's reason (`errorText`), the loop ends a finished run
  whose claude lingers after its last `result` (`FINISH_GRACE` 30 s; finished = journal row + lock no
  longer the run's), `status` names such a record finished, and the trace stream sends the whole trace
  (the catch-up shared its read position with the sent position and stopped after the first 1 MB page;
  the second event of a line was skipped) while the page never shows a phase earlier than the server's
  (`laterPhase`). **Traps**: the old sync made a *folder* of `specs/FEATURE-HISTORY.md` (git then clears
  its skip-worktree bit); `reset --hard` puts the file back by itself; a non-cone `backlog` pattern
  matches every folder of that name; `sparse-checkout reapply` keeps a stored pattern (use `set`); a
  pending `ScheduleWakeup` keeps `claude -p` alive after its final result and runs another turn
  (measured 122 s for 60 s), `ScheduleWakeup` `stop: true` cancels it - the implement skill now does
  that before its final message. From backlog item `backlog-app-and-loop-faults-during-a-run`. Tests:
  side worktree 2 FAIL on the old code -> 9/9; stream 908 of 3025 events -> 3025; `FinishedRunTests` 3
  of 5 FAIL -> 6/6; the 425 trace through the route 211 -> 1694 of 1694 events; `npm run check` 519 ->
  530, Python 258 -> 264; refute-first review 1: no MUST, no SHOULD (NOTE 3 test added).
- 427-dark-plugin-toolbars: in the Dark theme PictView's and File Comparator's toolbars kept their old
  16-colour glyphs (black outlines and navy arrows nearly invisible on the dark strip), File
  Comparator's toolbar strip, gaps, frames, scrollbars and its list of differences stayed light grey or
  white, PictView's status bar stayed light grey with black icons, and none of it followed a live theme
  switch (GitHub #25) - now both toolbars get the core's Dark adaptation of legacy glyphs (feature 028,
  `ThemeDarkAdaptBitmap`, moved to the header-only `src/common/themes_bitmap.h`) plus, for plug-ins
  only, a 3:1 lift of low-contrast saturated colours (`ThemeDarkAdaptBitmapLift`), File Comparator's
  chrome uses the theme's brushes and colours (rebar and band colours, the combo frame pens,
  `WM_CTLCOLORLISTBOX`, the rows under the auto-sized rebar, the static edges repainted in `WM_NCPAINT`,
  `ThemeApplyToDialog` for the combo and the scrollbars), PictView themes its status bar and image
  window and adapts the status icons (`ThemeDarkAdaptIcon`), and both windows rebuild all of it on
  `PLUGINEVENT_COLORSCHANGED` (PictView refills its image lists in place; File Comparator
  `RefreshThemeChrome`, `TB_REPLACEBITMAP`). The core's dark status-bar repaint now draws part icons at
  their own size and repaints a part changed by `SB_SETICON` / `SB_SETTEXT`. No plug-in interface
  change; a window opened in Default and never switched is unchanged. **Traps**: a `TB_ADDBITMAP` bitmap
  must keep the SYSTEM face colour as its background (the toolbar treats it as transparent - mapped to
  the Dark face the disabled glyphs became solid squares); a rebar band keeps the colours it was
  inserted with (`RBBIM_COLORS` per band); the core's catch-all theming touches a window only while it
  has a scrollbar style (PictView's image window has one only for large images); the 029 rule keeps
  saturated colours with a channel >= 120 (navy stays ~1.2:1 - hence the lift); a probe capture reads
  the window surface, so a queued repaint shows as a stale picture (`RDW_UPDATENOW` on the owning
  thread). Limits: the black checkbox labels of the report did not reproduce on Windows 10.0.26300 (all
  light) - Inbox item `dark-checkbox-labels-other-windows-builds`, the draft reply asks for the
  reporter's build; the toolbars keep the old pictures (no Fluent 2 artwork). From backlog item
  `tmavy-motiv`. Probe `dark427_probe` (hidden desktop, Dark and Default, live switches both ways on two
  different files): PictView neutral glyph px 696 -> 0, coloured below 1.6:1 218 -> 1, File Comparator
  glyphs 1346 -> 18, light chrome 109,871 -> 167, whole windows after a switch 0 px, Default 0 px
  against the before run; saltests 287,448; refute-first reviews 1-5 (M1-M5 and S1-S8 fixed; the run
  stopped after review 3 and was finished at the maintainer's request).
- 428-portable-build: **a portable edition** - Tandem Commander without installation, everything in
  its own folder. A build-time edition (`TC_PORTABLE`, MSBuild `TcEdition=portable`, output
  `<Config>_x64_portable`, every output root under `$(TcOutSuffix)`, `tools/check_outdir_suffix.py`):
  the configuration lives in a private registry hive (`RegLoadAppKeyW`) of a session folder
  `%TEMP%\TandemCommander-portable-<scope>` and is persisted as `settings\tandemcommander.reg`
  (+ `.bak`, temp + `SalReplaceWithTempW`, `$(PortableDir)` for paths inside the folder; `Default
  Directories` stays absolute - the move probe found it) by `src/portstore.*`; reglib maps
  `HKEY_CURRENT_USER` to it, configuration code uses `SalCfgBaseKey()` (33 sites,
  `tools/check_portable_regsites.py`); kernel objects scoped per copy (`PortableScopedName`,
  fcremote via `salportscope.h`). Files go to `settings\` (bug reports, import backups, export folder,
  PictView wallpaper and its backup), WebView2 data to the session folder (`TcWebSetUserDataFolder`,
  binding rule in architecture/11). Title `[portable]`, badge icon, About line + settings link
  (`CUpdateLink` - a plain `CHyperLink` leaves Enter to the default button), update check only with
  the portable ZIP and link-only (level list hidden), Import Configuration applied at the next lone
  start, password note, Explorer-integration message. Plug-in interface 109 (`IsPortableEdition`,
  `GetUserDataFolderW`, `GetInstanceScopeSuffix`). Package `make_portable_zip.py` (a released
  version's ZIP goes to the build folder), `build.cmd dist` (installer + ZIP, signed, refuses a
  released version / no certificate / another build folder), `release.py artifacts`. Traps: the store
  needed the configuration's load/save lock around dumps, the copy's start lock around unload and
  join, a read-only mark inside the shared hive, comparison with the FILE's bytes (not the last own
  write), retry of transient write failures and a reported stop after 60 s, ReplaceFileW's `~RF*.TMP`
  leftover; probe traps: a foreign process's `HFONT` does not select, posted clicks do not hit-test,
  the Explorer save dialog's name box is Edit 1001. Evidence: `specs/428-portable-build/probe/`
  (`run_all.ps1`: gate, notrace + negative control, scenarios with 20 kills cutting writes, import,
  identity in 8 languages, update, password note, SC-009 +6.5 % / +7.7 %), three refute-first
  reviews and three re-checks of the fixes (`fix-log.md`). Inbox: installer licence texts, bit
  reproducibility, plug-in registry guard, update level in an unpacked copy.
- 429-item-planning-chat: **planning an item before a run, and GitHub issues from the app** - the
  conversation of 371 only read, its transcript stayed in the state folder, and nothing the
  maintainer settled reached an autonomous run; the app had no control for the GitHub import
  (its route existed since 344) nor for the `assess-issue` job. Now the conversation plans the item:
  Claude (still Read / Grep / Glob only) proposes changes as ```` ```tc-proposal ```` JSON blocks
  (a section replaced or appended, header fields, a new Inbox item split off), the server takes
  them at turn end with what the item held when the message was sent, the page shows each as a
  card (diff, *Apply* / *Edit then apply* / *Dismiss*), applying runs `bin/backlog.sh` through the
  write queue (tray, undo, gate, frozen item; a replaced section that changed meanwhile is refused
  until forced), and the next message tells Claude the outcomes. Items get `## Decisions` (after
  *Expected*) - the maintainer's, **binding for every run** (`/tandem-backlog-implement` step 3.0,
  4.2 / 4.3 word for word, stop-rules §1 step 0 and §3 row 10; a run never edits them) - and
  `attachments/` (`attach` / `detach`: Windows-safe names, 10 MB / 25 MB / 100 files,
  `.gitattributes` `-text`). *Hold for planning* = block "being planned". *Import from GitHub*
  (`github-issues --json`, one decision rule with `import-github --label`, batch import, label
  preview) and *Assess the issue (AI)*. Maintainer decisions of the feature: transcript stays local,
  manual hold, 10 MB / 25 MB, proposals of sections + fields + new items, GitHub import in scope.
  Traps:
  - git's `* text=auto` with `core.autocrlf=true` rewrote text attachments: a 10 MB LF text became
    11 MB on checkout and broke every run's `check` (three reviewers found it) - attachments are
    `-text`.
  - Windows short names: `LONGFI~1.TXT` is another name of a long-named file on a drive with 8.3
    names (C:); the casefold check missed it and the write replaced the long file - `~digit` names
    and names the file system resolves to another file are refused.
  - The tray's undo restored the old spelling of a case-changed attachment and then deleted the new
    spelling - one file on Windows; deletions run first. `record()` compares spellings, not `Path`
    (which ignores case on Windows).
  - A section's text could slip a section in (`## X`, also indented, setext, a lone CR) or swallow
    the later ones (an unclosed fence) - refused by `body` and `new` outside code blocks, mirrored
    in the proposal schema.
  - `GitSource` read every blob of `backlog/` and the tray snapshot every file before each change:
    attachments are read on demand / only for the items a change names.
  - `git log -G` takes a basic regex (`[0-9]+` matched nothing); `-p` output depends on the user's
    `color.ui` (`--no-color`).
  - Two tabs applying one proposal wrote twice: one apply per proposal at a time, the page sends
    the item revision; a reset during an apply must not be written back.
  - An upload that waited for the item to load dropped a pasted screenshot silently.
  - `.gitattributes`: a later line wins - the attachments rule must stay the file's last
    (`*.cmd` / `*.bat eol=crlf` overrode it). A case-only rename of an attachment is one file on
    Windows and two to git: `replace` keeps the existing spelling.
  - A decision a run correctly does not follow (procedure, a push) must be marked so in the spec,
    or the review / analyze turn it into a needless stop.
  Evidence: test_backlog 193 / 193 (67 new), vitest 589 / 591 (2 skipped as before; 35 server +
  11 shared new), Playwright 43 / 43 (us9-planning 3 new; us4 updated), skill dry run on three
  fixture items (`probe/`); three rounds of independent testers (four agents, then two, then one;
  `fix-log.md`). Intermittent: the 371 vitest *commits at once while a loop lives* (2 of 13 full
  runs under load; the code is not touched here).
- 430-mdview-reload: the Markdown Viewer showed a file as it was when it was opened - no command read
  it again, so a file an AI agent keeps writing had to be closed and opened once more (GitHub #35),
  and every rebuild of the page (scheme, Follow System Theme, View Source, Remote Images, Page
  Width, a find term) showed the document from the top - now *View > Refresh* (F5) reads the file
  again, *View > Automatic Refresh* (and a checkbox in *Configuration*; one global setting
  `AutoRefresh`, off by default, applied at once to every window) watches the open file and reloads
  it 300 ms after the last change notification (3 retries 300 ms apart for a locked file, then one
  box; an unchanged text is not rebuilt), and every rebuild keeps the vertical offset (`scrollY`,
  clamped by the new page). The shared host got `CTcWebHost::ExecuteScript` (a host script runs on
  the locked-down page; document scripts stay off) and `OnNavigationCompleted(latest, success)`
  (contract `specs/430-mdview-reload/contracts/webhost-script.md`, architecture 11 §2.3); the pure
  rules (offset parse / format, the scroll-keep sequence, the reload wait, the same-document
  address) are `src/common/salviewrefresh.h` with saltests. The watch: an overlapped
  `ReadDirectoryChangesW` on the folder issued on the viewer thread, a thread-pool wait that only
  posts a message, names compared by `SalNameOrderEqualCI` (long and 8.3), released on a drive's
  query-remove.
  **Traps:**
  - "Which navigation completed" must go by the navigation's address, never by event order: the
    cancelled completion of a page a newer rebuild replaced can arrive before the newer
    `NavigationStarting` (review 1: 14 of 40 quick pairs lost the offset).
  - The host's `MoveFocus` at every completed navigation took the keyboard from the user's editor
    once reloads came without the user's action - now only while the viewer is the foreground
    window (review 2).
  - A one-line checkbox label was cut in every translation (64-95 characters against 56; the
    merge widens only up to the dialog edge) - a short label with a wrapping explanation.
  - Posted keys do not reach WebView2's AcceleratorKeyPressed on the hidden desktop (F9 control):
    F5 inside the page is a person's check. A Bash here-document collapsed `\t` / `\n` in new
    `.rc2` strings (123).
  Limits: while the watch runs, the folder's parent cannot be renamed (any folder watch); a save by
  renaming a temporary file over the open file can fail during the short read; a broken watch
  stops silently (F5 starts it again); the Code Viewer has no refresh. Found on the way: four
  existing mdview texts were informal in de/fr/nl/es - pinned formal. From backlog item
  `prohlizec-markdown-refresh`. Probe `reload430_probe` 5 / 16 FAIL (0.4.0 build) -> 26 PASS / 0 FAIL
  / 1 NOT DRIVEN (PAGEF5); LOADRACE 14 lost -> 0; regressions 262 16/0, 408 19/0/1, 424 7/0;
  saltests 287,684 / 0 (negative control 8 failed); two refute-first reviews (1 MUST fixed; review 2
  no MUST, its SHOULD fixed).
- 431-shift-f6-bottom-bar: the bottom toolbar (the F1-F12 bar) left F6 empty while Shift was held,
  so Rename in Place (Shift+F6, feature 346) was never advertised there (GitHub #24) - now the Shift
  layer's F6 reads *RenInPlace* (pinned short labels in the 8 languages, each <= 15 bytes), its
  tooltip is the Files menu text without the key, a click runs `CM_QUICKRENAMEINPLACE`, and it is
  greyed by `EnablerQuickRename` (`..`, archives, a file system without in-place rename). New
  bottom-bar-only `TBBE_QUICK_RENAME_INPLACE` 99 (appended; `TBBE_TERMINATOR` 100) with image
  `0xFFFF` like `TBBE_MENU`: `FillTII` refuses it, so it never reaches a top toolbar, and no Fluent 2
  file is needed (the bar draws key caps, the same in both icon sets). Shift+F2 not added (the
  maintainer's answer on the issue).
  **Traps:**
  - The bar's layer follows `GetKeyState` in the main loop's key messages *and* in its idle part,
    and only while `CaptionIsActive`: a hidden-desktop probe must keep Shift down in the attached
    key state for the whole step and send WM_NCACTIVATE; a click meant for Shift+F6 in a Normal
    layer is F6 Move (it moved a fixture file once) - the probe clicks only after proving the layer.
  - A button pressed by a posted WM_LBUTTONDOWN and released outside is not redrawn
    (`CToolBar` WM_LBUTTONUP) - `RedrawWindow` around each press to locate buttons by their redraw.
  - Columns are as wide as the widest label of all layers: F6 grows (+17 px English) and F7-F12
    move right in every layer.
  - The Shift row is pinned whole in `ui-overrides.json`: a later English change of any Shift label
    must edit those pins.
  Found on the way: `CBottomToolBar::InitDataResRow` cut an over-long label at 15 bytes - inside
  the `ó` of the shipped Spanish *Cargar selección* (Ctrl+Shift F6) - now at a whole character
  (`src/common/salbottombar.h`, `SalBottomBarLabelLen`, saltests); `CMainToolBar::FillTII` read
  `ToolBarButtons[-1]` for every separator (review 1) - guarded. Off languages (ru, uk) keep cuts
  and rows over the 180-byte buffer, noted only. From backlog item `prejmenovani-souboru`. Probe
  `btb431_probe` 3 FAIL (S-F6-TEXT, S-F6-ON, S-F6-CLICK) on `main` -> 11 PASS / 0 FAIL (English and
  Czech); saltests 287,720 / 0 (negative control 5 failed); two refute-first reviews (no MUST; the
  NOTE out-of-bounds read fixed).
- 432-viewer-find-state: the Code Viewer (F3 on text and source files) started every window with an
  empty search term - viewing a result of *Find Files* with *Containing* "test" needed the term typed
  again, a term searched in one window was gone in the next, and its Find dialog read at most 255
  UTF-16 units of a longer term and searched the cut text (GitHub #27) - now the program's one viewer
  find state (`GlobalFindDialog`) is shared with plug-in viewers through plug-in interface **110**
  (`GetViewerFindStateW` / `SetViewerFindStateW` appended to `CSalamanderGeneralAbstract`,
  `SALVIEWERFIND_*`, contract `contracts/plugin-api-110.md`): the Code Viewer reads it in `ViewFile`
  for each new window (the Find window's *Containing* with Case / Whole words when *Copy find text*
  is on, else the term searched last in either viewer, also after a restart through
  `VIEWER_FINDTEXT_REG`; a Hex or Regular expression state is not taken) and writes its term back
  after every search (Hex / Regular off, the direction kept, the term first in `ViewerHistory`); its
  term is a `std::wstring` of any length; the Find dialog opens with the term selected (explicit
  `EM_SETSEL`, also posted once). A term longer than the state's 200 UTF-8 bytes is searched in its
  window and refused by the write, never cut (`src/common/salviewerfind.h`, header-only, saltests).
  All core accesses of `GlobalFindDialog` and `ViewerHistory` (Find thread, built-in viewer threads,
  main thread, settings import, any plug-in thread) now hold `ViewerFindStateCS`, never across a
  message box (`HistoryComboBox` got a `historyCS` parameter held only around its history work).
  **Traps:**
  - Point 3 (the pre-filled term not selected) did not reproduce with a posted Ctrl+F: the dialog
    manager selects the first focused edit; the reporter's Ctrl+F comes through the WebView2 page's
    accelerator while the browser holds the focus - the selection is now explicit, a real-keyboard
    check is owed (release checklist).
  - A Code Viewer search does not move the caret shown in the status bar (the highlight is the
    page's): probe observables are the "Text not found." box and the Find dialog's text.
  - The maintainer's elevated instance was running: the probe's `-Portable` runs a copy of the
    portable build under `%TEMP%` with a settings file seeded from a registry export and only
    compares the registry before / after.
  - The built-in viewer wrote its whole find copy back only when its window closed: a window that
    never searched put back the term it had read (review 2). It now stores a term at its Find
    dialog's OK and writes nothing at the close.
  - The plug-ins' converters are `SplWToU8` / `SplU8ToW`: the header's two conversions compile only
    with `SAL_VIEWERFIND_CONVERTERS` (core, saltests).
  Found on the way: the 255-unit cut (fixed, LONGCV row); the unguarded cross-thread state and
  history (fixed). The Markdown Viewer keeps its per-window find. From backlog item
  `prohlizec-souboru-vylepseni-hledani`. Probe `cvfind432_probe` 8 FAIL on `main` (negative control of review 1: 6 PASS / 8 FAIL) -> 16
  PASS / 0 FAIL (portable copy, registry unchanged); saltests 287,754 / 0; two refute-first reviews
  (review 1: MUST PRIVACY.md not naming the Code Viewer's saved term - fixed, SHOULD an open built-in
  viewer's term not shared - fixed, row BOPEN; review 2: no MUST, SHOULD a closing built-in viewer
  wrote back a term it had only read - the close-time write dropped, row STALE, FAIL on the review-1
  build).
- 433-portables-file-ops: **nothing could be done with a phone in the Portable Devices panel** (GitHub #36:
  no copy, no delete, either direction; copying from a disk folder ended in an error box) - the upstream
  plug-in was a browser only (no FS service). Now Copy / Move device <-> disk folder, Delete, Create
  Directory and Rename work (`wpdobjects.*` WPD primitives, `wpdops.*` operations, `salwpdrules.h`).
  Data safety: a disk file is replaced through a temporary file (105); a device file is renamed aside, the
  new one committed, the old deleted only when the new one's size is confirmed and the two objects are
  apart (else rolled back / both kept); a moved source goes only after a confirmed copy; a device folder
  only when a fresh listing shows it empty; every source tree is listed before anything is written; an
  operation never replaces what it wrote (device ids; disk files by identity, 8.3 names included); a name
  Windows cannot hold is refused. **Trap:** Windows lists USB sticks as WPD devices (protocol MSC) - the
  same file through `pd:` and the drive letter; a move or replace on such a device never touches an
  existing target. **Trap:** new string ids between existing bundles renumber the `.slt` sections (084) -
  the ids go after the last bundle (19472+). The plug-in's `_WIN32_WINNT` raised 0x0501 -> 0x0601. A
  simulated device in the Debug build (`TC_WPD_FAKE_DEVICE`, seams `~failread` / `~failwrite` /
  `~shortread` / `~badsize` / `~norename` / `~nodelete` / `~failprops`, `TC_WPD_FAKE_PROTOCOL=MSC:`); the
  probe runs a copy of the portable edition (`-Portable`) while the maintainer's instance runs. Found:
  a device object whose properties cannot be read hangs the program (framework `ChangePath` never
  shortens an unlistable path) - Inbox, severity 7. Real-phone checks owed. From backlog item
  `portable-devices-file-operations`. Probe `wpd433_probe` (no device before) -> 89 PASS / 0 FAIL; five
  refute-first reviews, no MUST (SHOULDs fixed: cloud placeholders, the MSC same-file cases, incomplete
  transfers, nesting into itself, emptiness before a folder delete, written-file guard by identity).
- 434-portables-unlistable-hang: **a phone folder the device could not describe whole hung the program**
  (one object whose properties `GetValues` refuses - a transient error, a phone locking its storage):
  the core asks `ChangePath` to shorten a path `ListCurrentPath` failed for (`spl_fs.h` contract), the
  Portables framework (`CFxPluginFSInterface`, upstream) answered with the same path forever. Now the
  failed listing records (path, error); the next `ChangePath` takes the record and, for that same path,
  shows "Error Changing Directory" once and goes to the parent (the device list returns FALSE: the core
  leaves the file system); one level per pass, so the loop is bounded. Rule `SalWpdAfterFailedListing`
  (`salwpdrules.h`). Found on the way and fixed: a failed listing leaked its items and its data
  interface (the contract makes them the plug-in's to free - 132 Debug-CRT leak boxes at exit once it
  no longer hung); the probe's `-Portable` accepted a non-portable tree (exit 97 now) - **trap**: run
  with the normal Debug tree, the copy used and overwrote the installed edition's key (it happened in
  this run, no backup in that mode). Limits: a nested failure shows one box per level. Real-phone check
  owed. From backlog item `portables-a-device-object-whose-properties-cannot-be-read`. Probe
  `wpd433_probe` LIST-FAIL hang (WM_NULL False) -> rows LIST-FAIL / LIST-FAIL-REFRESH PASS, whole probe
  93 PASS / 0 FAIL (negative control with `main`'s framework: 4 FAIL); saltests 287,800 / 0; one
  refute-first review, no MUST / SHOULD (four extra rows PASS, its leak-fix negative control FAILs).
- 435-chat-in-app-frame: **the backlog app's item conversation opened in a frameless window with no way
  back, and its text ran across the whole screen** - *Chat about this item* and *Open the conversation*
  were `target="_blank"` links and `Layout()` rendered `/items/<slug>/chat` without the frame (371's
  FR-014); measured at 1920 px: no sidebar, a reply 1888 px wide, 295 characters per line. Now both are
  the router's `Link` (same window, Back returns to the item, a middle click / Ctrl+click is the
  browser's), the page sits in the frame (header, sidebar, palette, shortcuts, banners; its own `<main>`
  gone, the essentials a `region "The item"`), and the essentials, the transcript and the composer keep
  to one centred reading column `--reading-column: 32rem` (`index.css`; measured 66-77 characters per
  line, prose averages 6.3 px per character at 14 px - `ch` is the width of "0" and gives far more),
  also in the live dashboard's Chat view. Supersedes 371's FR-014. Traps:
  - In the column the essentials grow (decisions wrap): with a description open the transcript fell to
    24 px and the page scrolled again (419's rule) - the essentials take at most 40vh and scroll within
    themselves (replacing the description box's own 40vh scroll), the field grid is denser.
  - Table cells inherited `.prose-backlog`'s `overflow-wrap: anywhere` and broke every word letter by
    letter in the narrow column - cells now break between words and a wide table scrolls (every
    Markdown view).
  - A page of the app must give the title back when it unmounts (the chat's, and the GitHub import
    page's, stayed after leaving).
  - The composer's text became a local draft (`useDraft`, key `<slug>.chat`) once Back could leave the
    page - and the draft took four review rounds to be safe: a composer send empties the composer and
    the stored draft at once (`onMutate`, else a panel shown again before the answer offers the sent
    message for a duplicate, paid turn), the answer never touches the text (a follow-up typed
    meanwhile stays), a ready question leaves the draft alone, and a refused send is merged back,
    never dropped - into a shown composer, or, the panel gone, via `restoreDraft` (an event carrying
    the text that a shown `useDraft` merges, plus storage) with a toast that carries the message when
    the browser keeps no drafts. A mutation's callbacks run after its panel unmounted: state setters
    then do nothing.
  - A reviewer's scratch worktree with `node_modules` as a junction to the main tree's: `git worktree
    remove --force` followed it and deleted the main tree's `tools/backlog-app/packages` (restored by
    `git checkout` + `npm ci`) - unlink a junction with `rmdir` first, or use none.
  Limits: two tabs on one item merge a failed message with the other tab's draft; a message that
  comes back is trimmed. From backlog item `the-item-chat-opens-in-a-frameless-window-with-no-way-back`.
  New e2e `chat-frame.spec.ts` (6 tests: frame / Back / Ctrl+click; characters per line, centring,
  wide code and table, no sideways scroll; long essentials at 1366x768 and 1920x1080; drafts over
  navigation, during a send, after a refusal, without storage) 2 failed on 65ef94bc -> 6 passed, each
  fix with a negative control that fails; `us4-chat` same window, `us8-live-layout` the dashboard's
  column, `us7` the draft beside a ready question; Playwright 45 -> 49 passed, vitest 590 / 0; six
  refute-first reviews (MUST 1 / 0 / 0 / 0 / 0 / 0, SHOULD 1 / 1 / 1 / 2 / 1 / 0 - fixed).
- 437-chat-auto-apply: **every proposal of the item chat waited as a full card with a diff** - the
  maintainer planning an item (371, 429) had to press *Apply* on each card, and nothing changed
  until they did. Now an *Auto-apply* mode exists: a stored default in the settings (built-in off) and a
  switch per conversation next to the composer. With it on, the server applies a finished reply's
  valid proposals itself, in order, through the *Apply* path (write queue, tray with Undo, gate,
  frozen item, duplicate append, staleness, never forced). Each applied proposal shows as a collapsed
  line ("Auto-applied: Change a section - Decisions") that expands to the diff. A proposal that cannot
  be applied stays a card with "Not applied automatically: <reason>" (stale, refused, frozen, gate,
  reply not finished, mode switched during the reply, item unreadable at send, app stopped). Claude
  is told the mode (a `# Proposal mode` block at the first message and on change; `chat.md` describes
  both), and the outcomes say what was applied automatically. Traps:
  - Auto-applying *Decisions* collides with 429's rule (the maintainer's, binding every run). Eight
    review rounds narrowed it to the one safe form: a *Decisions* change is auto-applied only when
    it adds new top-level list entries after the kept text, line by line with its inner blank lines.
    A replacement that drops, rewords, reorders, comments out or fences a decision waits; so does a
    sub-point, a lazy line or an indented paragraph after the last decision, and a new entry straight
    after a paragraph. The item's log says `planning conversation, auto-applied:`. `CLAUDE.md`'s 429
    line names the exception.
  - `base: {}` (429's manual Apply) leaves a window between the stale check and the write: the
    automatic apply pins `base.item` to the revision of its one read, and a hand edit in the window
    refuses it.
  - No automatic apply without the item read at send (`seen` would be empty, the stale guard off);
    a dismissal is refused while an apply of the proposal runs (manual too - a named exception in
    FR-007); a failed chain leaves cards, never "Applying automatically…" forever.
  - A log line cut at 300 UTF-16 units split an emoji, and `backlog.py body` refused the lone
    surrogate: cut on code points (CLAUDE.md "cut at a whole character").
  - A controlled checkbox snaps back until the server answers: the switch keeps the clicked value
    locally until the request settles.
  - The main tree's `tools/backlog-app/node_modules` was emptied once during the run by an unknown
    process (as in 435): restored with `npm ci --prefer-offline`; reviewers' copies run their own
    `npm ci`, remove the `@backlog-app` junctions with `rmdir` first, and never use `git worktree
    remove --force`.
  Limits: a paragraph that ends in an indented line, or an unclosed HTML block, in the maintainer's own
  *Decisions* can still absorb Claude's new entry (undo in the tray); a new entry that narrows an
  earlier decision is applied (the prompt asks for the maintainer's own words). From backlog item
  `item-chat-an-auto-apply-mode-that-applies-claude-s-proposals`. Server tests: the planning block
  "auto-apply (feature 437)" (22 tests: default and switch, section / fields / new item in order with
  undo, stale, window, refused, frozen, gate, stopped, mode at send and end, restart, reset, FR-010
  wait, the Decisions rules, log cut); new e2e `us10-auto-apply.spec.ts`; vitest 590 -> 613, Playwright
  49 -> 50; every fix with a negative control that fails; eight refute-first reviews (MUST 2 / 1 / 0 /
  0 / 0 / 0 / 0 / 0, SHOULD 3 / 1 / 1 / 1 / 1 / 1 / 0 / 0 - fixed or recorded as limits).
- 438-live-run-narrative: **a run in the backlog app's live dashboard could only be followed in the
  trace's own vocabulary** - the Story view lists every step with label pills, outcome marks, tool
  calls and groups; nothing told the run the way a person would explain it. Now a **Narrative** view
  after Story tells the run as plain-language bubbles, oldest first, following the live end with the
  Story view's own rule (extracted verbatim into `use-follow-end.ts`; a finished run opens at its
  start): `narrate()` (`packages/shared/src/runs/run-narrative.ts`) folds the story entries into
  language-neutral beats - a phase start, a stretch of the same kind of work in a phase (routine
  reads, searches and to-do steps join it) - with marks per counted step and a tone (open failure,
  fixed, planned failure, stop, pause, problem); `tellBeat()` tells a beat in English or Czech (Czech
  plurals) without a tool name, path or command. Each bubble has an icon by kind and tone, its phase
  (a phase bubble a small stepper of the flow) and a marks graphic with a count line. The language is
  a control in the view, stored as `narrativeLanguage` in `settings.json` (unknown value -> English,
  other settings kept; changed only by a narrow `PATCH /api/settings`; `PUT` keeps it, so the settings
  page never undoes it). Each bubble is stamped with the language it was first shown in; the server
  keeps each run's stamps (`narrative/<run id>.json` in its state folder, `GET` / `POST
  /api/runs/<id>/narrative-stamps`, the first stamp wins), and the view reads them afresh each time
  it is shown, so a switch tells only what follows and a reload, the Runs page and a restart keep the
  languages. Continues 436 (branch `436-live-run-narrative`, stopped after three reviews against the
  first wording of decision 2, "never re-translated"; the maintainer relaxed it on 2026-12-01 -
  re-telling across tabs or in a narrow race is accepted); its work carried over three-way onto
  `main` (every file clean; 437's `chatAutoApply` shares `settings.json`). Traps:
  - Stamps in the page were lost on a reload, in the browser's storage they were one origin only
    (436 reviews 1 and 2): the server keeps them. A tab that read them once stamped bubbles another
    tab showed later (436 review 3): the view reads them afresh on every showing and tells only
    known bubbles until the read settles; a failed read shows *Try again* and tells nothing new.
  - A failed stamp send: repeated on every render of a live run (438 review 3), then a hold whose
    timer lived in the effect and was lost by a re-render, a hidden view or a cleanup while the send
    ran (review 4, MUST), then a wake sent to the view that had sent, gone meanwhile, and a wake
    `setState(Date.now())` equal to the current value (review 5). Now the hold is a time in the run's
    stamps (`performance.now()`), each effect sends or arms a timer for the time left, a failure wakes
    the views of the run shown at that moment (`onWake`), the wake is a counter; a 4xx refusal waits
    for a new bubble only. Component tests in jsdom wait outside `act()` - a long `act()` holds the
    timers' state updates until its end.
  - A reviewer removed its worktree with `git worktree remove --force`; its `node_modules`
    junctions pointed into the main tree and git deleted 211 tracked files there (restored with
    `git checkout HEAD -- tools/backlog-app/packages` and `npm ci`) - as in 437.
  - `StateDir.readJson` returns all defaults when one field fails: the new enum is `.catch("en")`.
  - A scratch note written while measuring, and a `CHANGELOG.md` edited in review, were told "It
    changed the code": the story marks an EDIT group that changed a source file that is not
    documentation (`StoryEntry.sourceEdit`, `isSourcePath` and not `isDocumentPath`); only that is
    an edit beat outside the document phases (over 277 traces: 100 groups became routine, keys
    stable). The Story's own measuring rule (`sourceChanged`) is unchanged (FR-011).
  - `apiCall` / `apiBlob` read `parsed?.error.code`: an error answer without the server's error
    object threw a `TypeError`, not an `ApiFailure` - now `?.error?.`.
  - Planned failures reach the story as `warn` with a note; a review's MUST is a critical message
    with outcome `info`: both are read for their meaning, not their outcome.
  - A finished run whose record still said `running` opened at its end: the run page re-reads such a
    run every 5 s.
  Limits: stamp files are never pruned (about 2 KB a run); a story over 6000 entries drops old
  routine entries and the affected bubbles get new keys (told in the current language); a finished
  run's bubbles are all stamped the first time its narrative is opened. From backlog item
  `live-run-a-narrative-view-that-tells-the-run-as-a-plain`. Tests: vitest 613 -> 680 (shared
  narrative rules, server settings + stamps, web stamps, views, a jsdom component test of the
  sends), Playwright 50 -> 55 (us7 Q3 and `438`, new `us7-narrative-stamps.spec.ts` with 4 tests,
  us8); a negative control that fails for every rule; nine refute-first reviews (436: MUST 2 / 1 /
  1; 438: MUST 0 / 0 / 0 / 1 / 0 / 0). us8 failed twice in nine runs at its 60 s overflow wait right
  after us7 and passed in every later run - not reproduced, recorded.
- 439-stalled-estimate: **the backlog app's live dashboard showed a remaining time that did not
  move** - run 20261130-175007 (feature 433) stood at 93 % and "7-8 min remaining" for more than 30
  minutes through four review rounds: `estimateProgress` (`packages/shared/src/runs/run-progress.ts`,
  415) capped a time-measured phase at 90 % of its share already at 90 % of its usual length, and the
  remaining time `elapsed / fraction - elapsed` then grew only with the elapsed time (measured: review
  at 1x-4x its share -> 93 %, 9.3 -> 12.7 min, basis "own pace"). Now the in-phase share reaches its
  cap exactly at the phase's usual length, and past it the estimate carries an `overrun` (phase,
  excess, the later phases' usual time): the head's *Remaining* reads "Review over by 28 min 48 s"
  (growing with the clock), *Expected end* "usually 7 min 12 s after Review ends" (the last phase
  "when Merge ends"), the summary line and the bar's spoken text name the excess, the basis reads
  "review over its usual time by 28 min - estimate exceeded; usually 7 min after it (median of 40
  closed runs)", and the item conversation's snapshot says "no remaining time estimated: <basis>".
  Within its usual length a time-measured phase never expects less than the rest of that length plus
  the later phases' usual time (no jump up at the overrun). Review rounds are not counted (the trace
  shows a round's start, not how many follow). Traps: every wording of the time after the phase was
  refuted in turn - "at least" / "not before" (review 2: it is the later phases' share of the
  *median*; on the last 40 real runs the real end came first in 43 % of selection overrun moments),
  "≈ HH:MM or later" (review 3), then "usually ≈ HH:MM" (review 4: now + 7 min at every moment, a
  clock time receding with the clock - the item's stall in another cell): during an overrun no clock
  time is shown; minutes in the basis are whole seconds rounded down as the dashboard reads them
  ("less than 1 min", hours "6 h 57 min"); a continuity test at exactly 90 % passed on the old code
  by a floating-point hair. Limits: the phase weights are unchanged (small-weight phases such as
  selection count as over after a few minutes; implement 0.38 looks too heavy - the floor jumps up at
  implement -> verify, closer to the real time left in all 32 real cases); the overall 0.99 cap still
  holds the end of merge for up to about 2.5 min; a usage-limit wait reads "over by". From backlog
  item `backlog-app-remaining-time-estimate-stalls-when-a-phase-runs`. Probe
  `specs/439-stalled-estimate/probe/measure.ts` review 3x: 93 %, "11.5 min remaining" -> "over its
  usual time by 28 min, usually 7 min after it"; vitest 681 -> 692 (shared 7 cases, server 1, web 3
  in a new jsdom component test), a negative control with `main`'s sources failing every new test;
  six refute-first reviews (MUST 0 / 0 / 0 / 0 / 0 / 0; SHOULD 1 / 1 / 1 / 1 / 0 / 0, all fixed).
- 440-clipboard-bitmap-pictview: **Ctrl+Shift+B (PictView's View Bitmap from Clipboard) opened an
  empty window** - feature 006's WIC engine left `PVLoadFromClipboard` a stub that always failed,
  and the viewer ignored the failure; 006 had also removed the viewer's Paste from the Edit menu,
  the context menu and the toolbar. Not a Windows 11 limitation (GitHub issue #37). Now the paste
  (`CRendererWindow::PasteFromClipboard`, `render1.cpp`) reads the clipboard's `CF_BITMAP`
  (Windows provides it from a `CF_DIB` / `CF_DIBV5` - Win+Shift+S, Print Screen, a browser's Copy
  image), opens a `CopyImage` of it through the capture / scan path `OpenFile(<Clipboard>, -1,
  hBmp)` and never changes the clipboard; a failure (clipboard busy - 5 tries 20 ms apart - or no
  bitmap any more) shows the existing "Could not open file <Clipboard>" message and keeps the
  image; the three Paste entries are back (existing strings and PictView's own toolbar strip, no
  `.slt` refresh). **Traps**: Ctrl+V / Shift+Insert reach `CMD_PASTE` from `ProgressProcedure`'s
  pump during a decode - pasting there closed the image being decoded (review 1): postponed as
  `CMD_RELOAD` is, `CMD_PASTE` on the pump's return list; the WIC engine takes a cancel only at
  `progress(0)` and `OnPaint` marks a canceled load as loaded, so a failed postponed paste must
  reload explicitly (`LoadCanceled`, reviews 3 / 4 - review 3's first guard never fired); a decode
  that finishes despite the cancel posts the photo's Exif turn behind the paste, which turned the
  pasted picture (review 5) - `PastePending` suppresses that turn and counts the load as canceled
  (not "skip when `Canceled`": Esc cancels without a follow-up and would leave a photo unturned).
  The hidden desktop cannot open the clipboard (`OpenClipboard` error 5; `IsClipboardFormatAvailable`
  answers) and a private window station refuses it too, so the success path is driven by a
  Debug-only seam `TC_PROBE_PASTE_BITMAP=WxH` (`contracts/probe-seam.md`, absent from Release by
  string search). Writing a backlog section through Windows Python's stdin garbles UTF-8 (review
  2): build the JSON from a UTF-8 file read, `ensure_ascii`, or use `{"append": ...}`. Limits: the
  picture is opaque; clipboard formats other than a bitmap are not offered (as in Open Salamander);
  a busy clipboard reads "The file cannot be opened.". From backlog item `ctrl-shift-b-to-pictview`.
  Probe `pv440_probe.ps1` paste row 4/1 FAIL before (silent) -> 27/0/1 after (seam rows; negative
  controls: Exif turn on the pasted picture, unturned photo after a failed paste); regressions
  `pv267_probe.ps1` 59/0/7, `pv120_probe.ps1` 20/0/2; six refute-first reviews (MUST 2 / 1 / 0 /
  0 / 1 / 0, SHOULD 0 / 0 / 1 / 1 / 1 / 0, all fixed); 2 release-checklist lines.
- 441-installer-licence-texts: **the installer shipped 7-Zip (LGPL 2.1) without the LGPL text that
  `doc\third_party.txt` says is included** - it installed no licence text at all (the GPL was only shown
  on the wizard page); feature 428 had fixed it for the portable ZIP only. Now `setup/tandemcommander.iss`
  installs the ZIP's set from the repository sources - `LICENSE` as `LICENSE.txt`, `doc\third_party.txt`,
  `doc\license\*.txt`, the LGPL text and 7-Zip's licence (`7za\DOC\copying.txt` / `License.txt` renamed) -
  and the uninstaller removes them; `make_portable_zip.licence_files()` is the one list of the ZIP, and
  `tools/check_licence_files.py` (run by `build.cmd`) fails the build when the installer's licence entries
  differ from it or are conditional (ISPP `#if`, Tasks / Components / Check / Languages / Excludes /
  versions, flags such as `uninsneveruninstall` / `sharedfile`, a file matched only by its 8.3 short name).
  `PRIVACY.md` *Installing and uninstalling* names the licence texts. **Traps**: the guard must read the
  script as ISPP does - a line continues only when the raw line ends in a blank (#1-#32) + backslash with a
  character before the blank (so a comment ending in `..\doc\` does not continue, two spaces + `\` does);
  continued lines lose their leading blanks; only LF / CR end a line (no `splitlines()`); `//` lines are
  comments (reviews 4-7, measured with `#expr SaveToFile` under `ISCC /O-`). A probe never installs with
  the real AppId (`UsePreviousAppDir` would update the maintainer's installation) and never runs
  `setup\build_setup.cmd` (it overwrites the published installer in `setup\output`). Limits: the notice
  still points at texts neither package ships (WebView2, md4c, Apache 2.0 - Inbox item). From backlog item
  `the-installer-ships-7-zip-without-the-lgpl-text-the-notices`. Probe `installer_licence_probe.ps1`
  (compiles a copy with its own AppId, installs per user into `%TEMP%`, uninstalls) 2 FAIL before (L1: 0
  of 9 installed, L2) -> 0 FAIL after, upgrade from the old script 0 FAIL, controls (old script, a kept
  file, a missing source) fail as they should; guard controls `check_negatives.py` 28 rows; eight
  refute-first reviews (MUST 0 in all; SHOULD 1 in review 4, fixed; every NOTE fixed or moved to the Inbox).
- 442-update-level-unpacked: **Configuration > General offered *Download it and offer installation* /
  *Install it automatically* in a copy the installer did not install** (the build tree, an unpacked or
  copied folder), where only notifying works - the page enabled the level list on the start-up check box
  alone. Now the list and its label are disabled there (the stored level stays shown and is never
  written), as the update notification has done since 421; both windows use one rule
  `SalUpdLevelChoiceEnabled(checkOn, eligible)` (`salupdinstall.h`, 4 saltests checks). No text was added
  (the notification already says why), so no `.slt` refresh; the portable edition still hides the list
  (428). Limit: the copies share one configuration, so the level is changed only from an installed copy.
  From backlog item `update-level-offered-in-unpacked-copy` (review:428). Probe `level442_probe.ps1`
  5 PASS / 2 FAIL (U1, U2) -> 7 PASS (reviewer's negative control on `main`: 2 FAIL); one refute-first
  review (MUST 0, SHOULD 0, 4 NOTEs recorded).
- 443-portable-regsites-plugins: **the portable registry-site check did not read the plug-ins** - a
  plug-in (or a `src/common` header) writing `HKEY_CURRENT_USER` directly would have passed the build
  and broken the portable edition's "nothing of its own in the registry". Now
  `tools/check_portable_regsites.py` scans `src/*.{c,cpp,h}`, `src/common/**` (not `dep/`), reglib
  `.cpp`/`.h` and every `.c/.cpp/.h` under `src/plugins` (on and off plug-ins), counts
  `HKEY_CURRENT_USER[_LOCAL_SETTINGS]` and `RegOpenCurrentUser`, takes a marker only as a comment that
  starts with `portable:`, fails on a missing scan folder, has `--root` and a unit test
  (`tools/test_check_portable_regsites.py`, 25 tests). 18 sites marked: 12 in plug-ins (PictView
  wallpaper and regedit's `LastKey` "on the user's request", reads, the Registry Editor's own edits,
  ZIP's self-extractor root names) and 6 in `src/shexreg.c` (not compiled / shell extension DLL only /
  not reached in TC_PORTABLE). Traps: a write usually goes through a handle opened earlier, so every
  use is a site, not only writes; `splitlines()` splits on form feeds (wrong line numbers); a C++14
  digit separator `1'000` opened a "character literal" that hid a site; extensions compared
  case-sensitively skipped `RESOURCE.H`; a Bash here-document collapsed `\\` in a session script (123).
  Fixed on the way in the Registry Editor: *Open Folder > Active Folder* wrote `LastKey` through an
  unchecked key handle and from an uninitialised path buffer (now `GetCurrentPathW` into a full-key
  buffer, written only when read and created); the stored `RecentFullPath` had no forced terminator
  and the FS constructor and `ChangePath` copied a key of up to ~532 characters into
  `CurrentKeyName[512]` (now refused with IDS_LONGNAME, never cut). Limits: separate programs
  (setup, salopen, shellext, translator, tserver) are not scanned; indirect writes (`SHRegSetUSValue`,
  HKCR's user half) stay with 428's registry snapshot probe. From backlog item
  `portable-regsites-check-skips-plugins` (review:428). Measurement: unmarked plug-in / header site
  `OK (33)` exit 0 -> exit 1 naming it (also through `build.cmd`); 51 sites, 1.1 s; tests vs main's
  check 17 failures, mutants caught; five refute-first reviews (MUST 0 in all; every SHOULD / NOTE
  fixed; two release-checklist lines).
- 444-plugin-fkey-hotkeys: **a plug-in command bound to an F-key never ran, and an F-key or keypad
  key ran the command bound to a letter** - `CPlugins::QueryHotKey` passed the key-down's virtual key
  through the character case table (`UpperCase[]`, `CharUpperA`) "for Caps Lock", but a letter's
  virtual key is always 'A'..'Z': the table changed only F1..F11 (-> P..Z), the numeric keypad 1..9 and
  its operators (-> A..O) and, by code page, OEM keys (cp1250 '.' -> ','). Ctrl+Shift+F6 sent to the
  panel opened Undelete (Ctrl+Shift+U); a Ctrl+Alt+F6 binding did nothing. Now the lookup uses the key
  code as it is (`src/common/salpluginhotkey.h`, `SalPluginHotKeyFromKeyDown`, 0 for code 0 or above
  0xFF; modifiers and the extended flag as before); the panel and the command line both reach it. A
  Shift+F6 binding kept from before 346 (`IsSalHotKeyKeptAtLoad`) now runs instead of Rename in Place
  (intended - the user's own binding wins). Traps: the item's "upper-case only letters" would have kept
  the defect (the codes 'a'..'z' *are* the keypad and F-keys); Plugins Manager's hot-key control stores
  F-keys without `HOTKEYF_EXT`, so the plug-in API's `SALHOTKEY(VK_F1, ... | HOTKEYF_EXT)` example
  could never match (comment fixed in `spl_base.h`, no ABI change). Limits: an Alt+NumpadN binding (never
  reserved) now runs and takes that key from typing Alt-codes. From backlog item
  `plug-in-hot-keys-on-f-keys-never-run-f-keys-run-commands` (measure:346). Probe `hk444_probe` 6 PASS /
  3 FAIL -> 9 / 0; saltests +118 checks (old rule: 59 of them fail); one refute-first review (MUST 0, SHOULD 1 and
  NOTE 4 fixed, 3 NOTEs recorded; its probe copy 17 / 0). One release-checklist line.
- 445-env-vars-wide: a variable the launcher passed to the program (a shortcut, a script, a parent
  program) lost every letter outside the ANSI code page - with "Reload Environment Variables" on (the
  default) `CEnvVariables` (`salamdr7.cpp`) took its snapshot with the code-page `GetEnvironmentStrings` and
  re-added what the shell's regeneration dropped with the code-page `SetEnvironmentVariable`: 90 CJK
  letters became 90 `?`, `à` became `a` (best fit), a non-ASCII **name** arrived as `TC445_ŘÍZENÍ_??` - in
  the program and every program it starts, at start and again at each "Environment" refresh. Now the
  header-only `salenvdiff.h` (`SalEnvParseBlock`, `SalEnvNameCompare` = `CompareStringOrdinal(..., TRUE)`,
  `SalEnvFind`, `SalEnvLauncherOnly`) decides on wide copies and the re-add is `SetEnvironmentVariableW`;
  the same set is re-added (nothing deleted, the regenerated value wins for a name in both). Found on the
  way: the old binary search never checked its last candidate (a launcher-only variable later added to the
  user's environment could be overwritten at a refresh); the DisallowRun / RestrictRun policy lists
  (`CSystemPolicies`, `salamdr5.cpp`) were read through the code page with a one-character value-name
  buffer (entries `10`+ never loaded) and compared with `StrICmp` against the callers' UTF-8 names, and a
  name of 260+ bytes skipped DisallowRun - now `RegEnumValueW` + UTF-8 + `SalNameEqualOrdinalCI`, compared
  whole; Debug seam `TC_PROBE_POLICIES_KEY` (a standard user cannot write the policy key). Traps: the
  regeneration replaces a launcher's COMSPEC (a system variable) with the system value; review 1's COMSPEC
  fix of the command line was the open item `command-line-comspec-read-wide` and was taken out again (kept
  in commit dc4b6e36 for that item); a listed batch file run as a control created no flag on the hidden
  desktop - the control is `copy nul`. From backlog item
  `environment-variables-passed-to-the-program-arrive-as` (measure:386). Probe `env445_probe` 3 / 7 ->
  16 / 0 (old core 4 / 7 on the 11 env rows; old policy loader 12 / 3, old length guard 15 / 1), RestrictRun
  variant 19 / 0; saltests 288,122 / 0 (`TestEnvDiff445`, the old lookup as negative control); four
  refute-first reviews (MUST 0; review 2 SHOULD 1 - COMSPEC left to its item, SHOULD 2 - the policy lists
  fixed; review 3 NOTEs 2-4 fixed; review 4 NOTE 1 - its RestrictRun probe added).
- 446-viewer-find-codepage: the internal viewer's Find searched the field's UTF-8 bytes also in a
  file it shows in a code page (no BOM, not UTF-8 - a Windows-1250 text): `café` was searched as
  63 61 66 C3 A9 in a file holding 63 61 66 E9 - "Cannot find the string 'café'" for every
  non-ASCII word the viewer shows (typed or pre-filled by 398), plain or regular expression - now
  the text is converted at each search into the ANSI code page the viewer draws such content in
  (after the Convert menu's table): the pure `SalViewerFindBytes` (`src/common/salviewfind.h`; round
  trip checked, `WC_NO_BEST_FIT_CHARS`, never cut), so a shown word is found, also with Match case
  off, Whole words and in a regexp class; the UTF-8 bytes stay a second pass from the same place up
  to the code-page hit, the nearer hit winning (the viewer detects UTF-8 only in the first 10,000
  bytes, so a UTF-8 file with a long ASCII start is shown as code-page content and was searched as
  UTF-8 - review 1's MUST: the first version lost those finds); a text the code page cannot hold
  (`ж` in 1250, a best-fit-only `ā`) is never searched as a look-alike, only as UTF-8, and not
  found it says "Cannot find '...'. It holds characters that the code page this file is shown in
  cannot show; if the file is in UTF-8, choose UTF-8 in the Convert menu." (12358, 8 languages, de /
  fr / hu / ro pinned - DeepL made the file hold the characters). Traps: a second-pass hit must be
  UTF-8 - a UTF-8 class holds single bytes that are code-page letters (`[čć]` = C4 8D 87, 8D = `Ť`)
  and Match case off lowers bytes (`č` C4 8D -> `äť`); a regexp match may end inside a UTF-8
  character (`ž.`), so the hit is widened to whole characters, but only in a line that is UTF-8 as a
  whole (else `ÝŠ` DD 8A passes; trimming a "cut" character at the line's end took a real
  `ă` E3 for one); a double-byte code page: a trail byte that is regexp syntax (`ソ` 83 5C) or,
  with Match case off, a letter keeps the UTF-8 pattern, a plain hit is checked character by
  character (`ア` 83 41 vs `ヂ` 83 61); Esc in the second pass discards the queued key (Esc is
  CM_EXIT); PowerShell names ignore case (`$R` overwritten by `$r`); Bash here-documents ate `\a`
  and `\b` (123). Limits: the shown code page is the ANSI one (not a custom font's charset); UTF-16
  content is not detected (UTF-8 bytes); a regexp range follows the code page's byte order; in a
  10,000-byte block of a longer UTF-8 line a regexp hit of part of a character is not taken; a "not
  found" scans twice. From backlog item `viewer-find-does-not-find-non-ascii-text-in-a-file-shown-in`.
  Probe `find446_probe.ps1` 12 / 8 (control: the viewer searching only UTF-8 bytes, as before) ->
  36 / 0 (18 rows; controls of the second pass 5 / 1, the nearer hit 5 / 1, the UTF-8 hit check
  7 / 3); 398's 14 / 0 (its legacy row now found), 397's 8 / 0; saltests 288,213 / 0 (negative
  controls 8, 3, 4 failed); six refute-first reviews (review 1 MUST - fixed; SHOULDs of reviews
  2-5 fixed; review 6 none).
- 447-installer-silent-simple: **the installer asks nothing to be accepted, and unattended
  installation is documented** (maintainer's request, no backlog item). `setup/tandemcommander.iss`
  shows no GPL *License Agreement* page (`LicenseFile` gone, `setup/license.txt` deleted - the
  licence texts are installed since 441), no AI *Disclaimer* page (its `[CustomMessages]` and `[Code]`
  gone; the disclosure stays in `README.md`) and no *Ready to Install* page (`DisableReadyPage=yes`);
  `CurPageChanged` gives only `wpSelectTasks` - the last pre-installation page, fresh and update
  alike - the language's `msgButtonInstall`. The install-mode logic is unchanged on purpose
  (maintainer: per-machine default kept; `dialog` override, previous-installation lookup); `README.md`
  *Unattended installation* gives `/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /CURRENTUSER` (per user, no
  elevation), the same with `/ALLUSERS` elevated, and no switch for an update (contract
  `contracts/installer-command-line.md`). Facts from Inno's source (`HandlePrivilegesRequiredOverrides`)
  and measured: a mode switch is applied before the previous-installation lookup, so the opposite
  switch makes a **second installation** (real installer per user over the per-machine 0.4.0);
  **`/VERYSILENT` without `/SUPPRESSMSGBOXES` still asks *Select Setup Install Mode*** when neither or
  both installations exist (exit 1 when cancelled); with both and suppressed boxes the per-machine one
  is updated; **`/DIR` on an update installs into the new folder and leaves the old one's files** (080's
  note "Setup ignores /DIR" does not hold for Inno Setup 7). Traps: Inno does not relabel *Next* when
  the Ready page is disabled, but it sets every page's caption itself before `CurPageChanged` runs -
  the help's example (Next on every other page) would turn a restart-needing Preparing page's
  *Finish* into *Next* (review 1); a page that disables *Next* needs a `WizardSilent` guard (072, kept
  as a comment); never compile a test installer into `setup/output` (a stray unsigned
  `tandemcommander-<ver>-x64-setup.exe` there looks like the release asset). In-app update, winget
  manifests and `PRIVACY.md` unchanged; no `## [Unreleased]` in the tree, the CHANGELOG entry is in the
  closing report. Probe `installer_probe.ps1` (hidden desktop, a probe installer generated from the
  real script with only identity and payload replaced, per user): before License + Disclaimer + Ready
  pages, after 0 FAIL (English fresh / Czech update page walks, silent install / update / uninstall,
  the S0 negative control, the real installer per user with its licence texts); elevated cases owed to
  a person. Two refute-first reviews (review 1: 8 findings, severity 1-4; review 2: 5 documentation
  findings, severity 1-3 - an over-the-shoulder elevated update installs a second copy per machine,
  an elevated per-user install marks its uninstaller admin-only; all fixed).
- 448-tabs-startup-no-jump: **with panel tabs on, the whole window jumped at every start** - the
  panels appeared without the tab strips and a moment later everything in them moved down by the
  strip's height (maintainer's report). Measured first (WinEvent order on the hidden desktop):
  `CMainWindow::LoadConfig` showed the window (`SetWindowPlacement`), painted it, changed and painted
  both panels, and only then turned the strips on (`SetTabsEnabled` -> `ToggleTabStrip`), moving the
  directory line 0 -> 30 and the list 23 -> 52 px after the show. Now the strips are created while
  the window is still hidden (`CFilesWindow::CreateTabStripBeforeShow`, called right before the show
  with the panels' saved start-up paths); the final `SetTabsEnabled` keeps capturing the active tab
  from the real start-up path and only repaints. The active tab's first title is the start-up path
  (`SalTabTakeStartLocation` in `saltabs.*`, never cut; a remembered archive / plug-in location is not
  restored at start-up anyway - review 1); with `-l` / `-r` / `-a` or a rescue path the title changes
  once in place, nothing moves. Traps: a child made visible while its top-level window is hidden
  raises no `EVENT_OBJECT_SHOW` (judge "created before the show"); the status line is anchored to the
  panel's bottom and follows a maximize / minimize (judge only the strip, directory line and list
  tops); the first start asks for the language and offers Open Salamander's settings import before
  the main window exists (a probe must answer "Not now"). Tabs off and the first start (strips
  already before the show) unchanged; no configuration, string, ABI or `PRIVACY.md` change; no
  `## [Unreleased]` in the tree, the CHANGELOG entry is in the closing report. Probe
  `startup448_probe.ps1` 14 PASS / 19 FAIL (control) -> 33 / 0 (A x10 reported start + saved tabs,
  command line, one tab, maximized x2, minimized, Dark, rounded, missing path, tabs off x10, run-time
  toggle, first start); saltests 288,213 -> 288,226; two refute-first reviews (review 1: severity 2
  first title, severity 1 test buffer - both fixed; review 2: no defect). Owed to a person: another
  display scaling and the Release build by eye.
- 449-git-client-plugin: **a new plug-in, the Git Client** - a graphical Git client in its own
  window with SourceTree's layout (sidebar, *History* with the graph, *File Status* with the commit
  box, repository tabs, a diff window), Fluent 2 icons, Light / Dark / High Contrast; opened by
  **Ctrl+Shift+G** (or *Plugins > Git Client*) at the repository of the active panel's folder
  (also through SUBST and from inside an archive). The browser-like tab keys' *Go to Shortcut*
  moved to Ctrl+Shift+L. Specify + clarify (94 answers) with the maintainer, the rest autonomous
  (decisions *(implement)* in the fix-log). Uses the system's `git.exe` (floor 2.41, detected,
  path in the options) and Git LFS; untrusted repositories open with hooks, filters, fsmonitor and
  external programs off; every argument list ends options with `--end-of-options`. Pure rules in
  `salgitrules.h` / `salgitparse.h` / `salgitpatch.h` (saltests). Plug-in interface **111**
  (`ViewFileW`, `EditFileW`, `OpenCommandShellW`, `CompareFilesW` queued for the idle main loop, `GetIconSet`). Traps: `--show-toplevel` fails in a
  bare repository and in the git dir (discovery is two `rev-parse` calls); Undo of a discard must
  write the snapshot's bytes, not `git restore` (autocrlf / filters change them); a multi-line edit
  sends no `EN_CHANGE` for `WM_SETTEXT` (`SetCommitText`); completions posted to a closing window
  leak unless registered (`GcPostAsync` / `GcFreePendingAsync`); `MIM_BACKGROUND` does nothing under
  the themed Light menu bar (items owner-drawn); `CopyFromScreen` fails on the hidden desktop
  (probes use `PrintWindow`); DeepL translates Git command names despite the context (the labels
  are pinned English, Q089) and breaks plural texts (hand-written; the plug-in passes one
  parameter). Probes I1-I4 green (fixtures `fixture@example.invalid`); saltests 288,226 ->
  288,707; two visual reviews (42 + 19 findings) and four refute-first reviews (the last two found a
  staged-rename Discard that overwrote the person's file at the source - fixed, probe row with a
  negative control). 13 backlog items
  `leftover:449`; owed to a person: 150 % / mixed DPI, real HTTPS / SSH remotes, a large clone,
  a network share, High Contrast, the glossary (Q090).
- 450-prohlizec-souboru-pomaly: **F3 showed an empty Code / Markdown Viewer window for seconds**
  (GitHub #38) - with the engine kept ready (default) every view waited on a name lookup of the
  made-up host (`codeview.invalid`, cut at 2 s) and its address went to SmartScreen, against
  `PRIVACY.md`. Cause: the keeper's hidden controller set no setting; reputation checking left at
  its default `TRUE` on one controller acts on the other web views of the data folder (the
  viewers had it off since 021). Now `TcWebApplyDataFolderSettings()` (`webhost.cpp`, declared in
  `webenvopts.h`) is the one place of such settings and every controller creator calls it (host
  and keeper); `tools/check_webview_settings.py` (every build) fails when a file that creates a
  controller does not call it, when the setting is written elsewhere, or when the arguments /
  options get a second home. Traps: a differing `AdditionalBrowserArguments` set is **not**
  silently ignored - measured, the second of two instances sharing the folder loses its viewers
  (engine unavailable), so the item's resolver rule was left out and architecture/11 corrected;
  the engine's exact rule for the setting is not known (a later default-TRUE controller did not
  turn it on again in one order) - every controller sets it; in the net-log the Markdown
  document (intercepted main navigation) is not a URL request - its favicon marks the commit;
  stale non-English Debug language modules stop a probe at a message box (`build.cmd full`);
  Windows 11 26300 gives every GUI process two visible `UAC ... Input Indicator` windows (the 081
  probe counted them as viewers - fixed). From backlog item `prohlizec-souboru-pomaly` (and the
  related `the-rendering-engine-keeper-leaves-smartscreen-reputation`). Probe
  `probe/run450.cmd` (lookup slowed to ~7 s): keeper 2.04-2.29 s and 4 SmartScreen requests ->
  65-94 ms warm / ~0.27 s cold and 0; burst 0/10 -> 10/10; pair with the before build no dialog in
  either order; 081 regression 24/24 both builds; one refute-first review (no MUST; guard widened
  to every creator call). Limits: an older instance that started the engine first keeps
  SmartScreen on while it runs; owed to a person: the 262/408/424/430 probes (they refuse while
  any instance runs) and F3 on a slow-DNS machine.
- 451-git-operation-progress: **the Git Client shows what a long operation is doing and can stop
  it safely** - a modeless progress window (owned by the Git window, one per run, shown only
  while its tab is active, after ~0.4 s so quick operations stay silent) with the step list, Git's
  measured phase and percent (no time estimate, Q1), the elapsed time, the output and
  *Cancel*; a strip at the bottom of the Git window and taskbar progress (`ITaskbarList3`); the
  end view closes itself after success, stays after a failure (an inactive tab is marked) and
  takes no focus. Specify + clarify with the maintainer (Q1-Q3, four clarify answers), the rest
  autonomous. Runs are `CGcOpRun` (worker reports under a lock, a 100 ms UI timer reads a
  snapshot) from `GcRunJob` steps; **a write step is never cancelled** (D3: no kill inside a
  checkout, merge, commit with hooks or stash pop - Q3), *Restores* steps (stash pop) run after a
  cancel too; `CanCancel` decides by the running step, else the next (`Snap.Next`). **The pull is
  two steps when the plug-in can reproduce `git pull` exactly** - fetch (cancellable), then the
  merge / rebase / fast-forward pull itself would run, decided after the fetch from FETCH_HEAD's
  for-merge line (Q2; about 200 compared pulls, `research/pull-two-step.md`; pure rules
  `SalGitPullPlan` / `StepA` / `StepB` in `salgitprogress.h`); anything it cannot reproduce
  (`submodule.recurse`, interactive / unusual config values, refspec branches, an operation in
  progress, a custom fetch refspec into local branches, ...) runs one plain `git pull` with the
  reason named. Step A's `Prepare` re-reads what the plan took from the tab's last refresh (the
  branch, unmerged files, `MERGE_HEAD` by file, the upstream, a clean tree by `diff-index`) and
  refuses with Git's own words. *Pull LFS Content* became `lfs fetch` + `lfs checkout`. Traps:
  the tree's nanosvg rasterizer writes **premultiplied B, G, R, A** (Open Salamander's patch) - the
  Git Client read it as straight RGBA: every icon had red and blue swapped and a dark fringe that
  looked blurred in Light (`salsvgpixels.h`); a `nonzero = nonzero || ...` short-circuit hung
  saltests (found with cdb); `far` is a Windows macro; `SalGitConfigBool` must accept only Git's
  plain decimal form - an unusual value read as a boolean gave two steps where pull would refuse
  or update submodules; an edit's own context menu sends `WM_ENTERMENULOOP` only to the edit
  (`GcCreateEdit` now counts it, rule 143); **a push that names nothing goes where Git pushes it**
  (`%(push:remotename)` + `%(push)`, `SalGitPushDest`) - `%(push)` alone is empty in the usual fork
  setup (`push.default=simple` + `remote.pushDefault`) and the upstream is wrong there; a rejection's
  question and *Force Push* come only when Git's own ` ! [rejected] src -> dst` line names exactly
  that branch and its tracking ref exists (`SalGitPushRejectedIncludes`; Git's status line shortens
  `refs/remotes/`, a hook can echo such a line); a probe that opens the Git window **must neutralise the
  saved tabs** (`OpenTabs`) or it acts on the maintainer's real repository (it did once in this
  run: read-only fetches and one failed push, nothing lost). Probe `probe/probe451.ps1` (slow
  transport `slow_transport.py`, both themes): 26 PASS, 0 FAIL, 4 NOT DRIVEN; negative control
  on the build before: 10 FAIL; 449 probes I1-I4 green; saltests 288,707 -> 288,958. Reviews:
  three refute-first rounds of UX/UI, engine and pull exactness (round 1 fixed 23 findings,
  rounds 2-3 no MUST), then rounds 4-8 each on the previous round's fixes (push destination,
  focus, rejection parsing). Owed to a person: the foreground / flash
  rules, Narrator, 150 % / High Contrast, a real sign-in prompt, the Esc key, the glossary of the
  new strings.
- 452-git-client-new-tab-panel: **"+" in the Git Client opens a *New Tab* page instead of a folder
  picker; "not a repository" is that page, not a box; the Help item and F1 are gone** - the page
  is the start panel (Open, Clone, Create, the recent repositories) in a tab of its own (Q1); a
  choice made on it replaces it, a menu or key route adds a tab (Q2 B); Ctrl+Shift+G (any route)
  in a folder outside a repository shows the page naming the folder, *Create* focused, the three
  actions start from it (Q3 A, the box replaced everywhere - Q4 A); recent entries removable
  (context menu, Delete; refused for an open one - Q5 A). Specify + clarify with the maintainer,
  the rest autonomous. **The page is a state of the frame (`CGcNewTabPage`), not a tab object**:
  `Active == -1` while it shows, the strip maps it in (`SalGitStripCount` / `SalGitStripToTab` in
  `salgitpage.h`), and every request started on it carries the page's serial so its result
  replaces that page only if it still exists (`SalGitPagePlace`) - a result for a page closed
  meanwhile is placed like a menu route. Traps: the frame's `WM_INITMENUPOPUP` walk
  (`GcUpdateMenuItems`) resets every item from `CmdEnabled` - a context menu's own state was
  overwritten (*Remove from List*, the commit options' *skip hooks* for an untrusted repository):
  items below `CM_NEWTAB` now keep their state, the window menu (`HIWORD(lParam)` of
  `WM_INITMENUPOPUP`) is not walked at all (Alt+Space showed Close grayed without a repository), a
  submenu of disabled items is grayed, but never
  *Recent Repositories* (filled only when it opens - grayed from stale items it could never open
  again); the progress strip's commands sat after `repo == nullptr` in `OnCommand` (a failed clone
  in the empty window could not close its error strip); a "not a repository" result under a box or
  menu is held (`HeldNotRepo`) like `HeldPaths`; the start panel is painted, so its window text is
  what a screen reader gets (focused row, heading, folder line); a row runs only on press and
  release on it (a release after a title-bar double click ran it); `WM_CONTEXTMENU`'s keyboard form
  on x64 is `GET_X_LPARAM == -1`, not `lParam == -1`; **the user profile here is itself a Git
  working tree** - fixtures under `%TEMP%` are inside a repository, the probe uses `C:\tc452_probe`.
  Help removed with its strings; `CM_HELP` / `CM_HELPF1` reserved. Probe `probe/probe452.ps1` (both
  themes): 35 PASS, 0 FAIL, 4 NOT DRIVEN; before: 30 FAIL; the static inventory of every offered
  item, shortcut and hint `probe/inventory.py`: 0 failures (before: 17); 449 I1-I4 and 451 green;
  saltests 288,958 -> 289,012. Reviews: round 1 code + UX (24 findings, highest sev 5, one declined
  as decided by the spec), rounds 2-3 refute-first on the previous fixes (7 + 5 findings, highest sev 3 / 4). Owed to a person: the real
  mouse, help mode, Narrator, 150 % / High Contrast, the glossary of the new strings.
- 453-modern-folder-picker: *Browse* for a folder (Change Directory, Copy / Move, Find, the drive
  menu's Network, hot paths, archive update, the plug-ins) opened the old `SHBrowseForFolder` tree -
  light in the Dark theme, and its title garbled in Czech (the UTF-8 caption went through
  `SetWindowText` A in `DirectoryBrowse`); Change Directory carried a cut "path hints" hyperlink -
  now one shared header-only picker `src/common/salfolderpick.h` (`SalPickFolderW`:
  `IFileOpenDialog` with `FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM`, wide title, the caller's comment
  as a text line via `IFileDialogCustomize::AddText`, opens in the nearest existing folder of the
  start text by the pure `SalFolderPickStartW` / `SalFolderPickParentW`) serves the core's
  `GetTargetDirectory` and the plug-ins' `SplBrowseForFolderU8`; core titles and comments go
  `LoadStrU8`; the plug-in service takes code-page or UTF-8 text (`SalLegacyToU8Alloc`) and still
  returns the code page (069); 286 / 121 / 304 (NetHood, whole-or-refused) unchanged; the hint
  link, control 457 and `IDS_CHANGEDIR_HINT` 13556 removed (bundle kept). Traps: the picker follows
  the Windows app theme only (the program's Dark theme is its own; no undocumented
  `SetPreferredAppMode`) - light on a machine with light apps; any thread works through
  `SalFolderPickDetail::WithCom` (no COM or the implicit MTA: `OleInitialize` for the call; an
  explicit MTA: a helper STA thread while the caller dispatches - otherwise `Show` waits for ever;
  the folder-shortcut reading after the picker goes through it too) and a child owner stands for
  its top-level window; the comment line is the only explanation for Undelete (TEMP on the
  recovered drive) and UnCAB; Find opens the picker in the look-in field's selection stored at
  the last focus loss (a probe must focus the field first); in the pick-folders form the folder
  field is `Edit` 1152 in the dialog, not the name box 1148; the program's popup menu is
  `PopupMenuClass` (opened by `WM_USER_BUTTON`); in saltests a thread "without COM" is in the
  implicit MTA (some code holds an MTA). Disabled languages keep the two removed `.slt` rows.
  From backlog item `modern-folder-picker`. Probe `probe/mfp453_probe.ps1` 7 FAIL -> 8 PASS
  (find-browse added by review 1); saltests `TestFolderPick453`, `TestFolderPickCom453`,
  `TestFolderPickShortcut453` (the run: 289,081 checks, 0 failed; negative controls 3, 2, 3 and 1
  failed); reviews: 4 refute-first rounds, no MUST (SHOULDs: COM on the Find thread, an MTA
  caller hanging, the lost comment line, two probe rows that proved too little - all fixed).
- 454-panel-tree-view: a new panel view "Tree" (Alt+1, the views lists of the Left / Right menus,
  the Views button, Alt + wheel): the panel's folder as an expandable tree like a project explorer of
  an IDE - Right / Left / Enter / the chevron expand and collapse, Alt+Shift+Right expands a folder
  with its subfolders up to a limit (Esc stops), Alt+Shift+Left collapses below; indentation 4
  characters per level with guides (Configuration > *Tree View*: indent 1-12, guides, remember
  expansion, expansion limit 100-100,000, exclusion masks and *show excluded*). The shown folder is the
  tree's root: *Set as Tree Root* / Ctrl+PgDn re-roots, Backspace / Ctrl+PgUp on a top-level row
  re-roots one level up with the old root expanded and focused; a path inside the root (Change
  Directory, hot paths, history, Find's Focus, the directory line) is revealed, outside it re-roots.
  A folder with nothing the tree would show has no chevron from the start: collapsed folders are looked into (the first shown entry, the expansion's own filter `TreeEntryShown`) on a local volume, in 50 ms slices on a timer (`IDT_TREEPROBE`, after the user's input; the shown rows and the focus's page first, before the paint), again after every listing and after a change of the rules of showing (`TreeProbeRules`); the folders found empty that are on screen are looked at again every second (`IDT_TREEPROBE_EMPTY`, rotating start, not while minimised; one full of hidden items every 5 s) - a folder's time in its parent's listing is updated lazily when a file is created in it and a flat watch does not see it (both measured), so nothing else tells; never inside a file operation, a listing (`TreeListingDepth`, per panel) or a reveal; a share or CD learns it when opened; a slow (300 ms) or failing drive is not looked into for 1, 2, 4 ... 16 minutes (`ProbeOff`), three slow looks within 10 s or three slow recheck rounds count as a slow drive; a folder read only in part off the screen (256 entries) is read whole on the screen, one full of hidden items read for half a slice says "cannot tell" (chevron) and is looked at again once 5 s later and at the next listing; reviews 26-48 shaped this. Every command works on the items shown, in their own folder (copy, move, delete, rename, attributes,
  pack, context menu, clipboard, drag and drop; F7 / Shift+F4 in the focused folder); a selection stays
  in one folder; quick search covers the expanded folders; the snooper watches the root's subtree and
  every expanded folder refreshes; each panel and tab remembers the expansion and focus of its last 10
  roots (registry `Tree` + `Tree State` per panel and tab, with *Save history* and *Remember expanded
  folders*; the portable edition relativizes them). Archives and plug-in file systems show Detailed and
  return to the tree on the disk. Design: rows are the panel's own `CFileData` with a `Name` relative to
  the root (no second model) - list positions are rows (`TreeItemOfRow`), commands take their folder
  from `TreeItemsFolder` / `TreeCommandFolder` and names from `TreeNameSkip`, packers and plug-in
  enumerators get `CTreeCommandProjection`; the tree core is `src/fileswnt.cpp` (`CPanelTreeState`,
  `TreeExpand`, `TreeExpandRecursive`, `TreeReadExpanded`, `TreeReveal`, `TreeGoUp`, the root memory),
  the pure rules `src/common/saltreeview.h` (relative names, display order, roots, parting folders,
  the state format, the refresh pause) with saltests incl. property-based `TestTreeView454Props`.
  Traps: **twins** - a root that ignores case may hold a folder that tells case (`fsutil
  setCaseSensitiveInfo`, only new subfolders inherit it): names below the root are compared exactly
  first, another spelling counts as the same item only where every folder the spellings part in is
  known to ignore case (`SalDirCaseSensitivity` 1/0/-1; -1 over SMB always, measured) or the file
  identity says so (`SalPathsAreSameFile`, `salsamefile.h`) - an unknown answer fails closed (reveal,
  Backspace up, the root memory, the refresh focus, Find's Focus); **refresh cost** - the subtree watch
  cannot say where a change was, so a refresh re-reads every expanded folder: the pause after a tree
  refresh is twice the shorter of its last two refreshes, at least 1 s, at most 2 min
  (`SalTreeRefreshPause`, also in an inactive window; a viewer's file enumeration forces a refresh past
  it - `InactiveRefreshForcedWnd`); the Inbox item *refresh only the expanded folder that changed* is
  the cure; **waits** - one `CTreeReadWait` (nested counter) spans a link's cycle check and its read,
  Esc polled by `Cancelled()`, the Esc that stopped a read is dropped (`WM_USER_TREE_DROPKEYS`), an Esc
  during a refresh stops the whole refresh (the unread expanded folders come back collapsed, never a
  retry per folder on a dead share); an unreadable expanded folder is kept for a retry with what was
  expanded below it, given up by the user's own attempt; links and junctions expand only on the user's
  action (FR-015), a folder leading to an ancestor never; **probes** send their operations with
  `PostMessage` + a barrier: a `SendMessage` reaches the panel inside a refresh's nested wait; the hidden
  desktop is never foreground (seam 14). Found and fixed on the way (not the tree's own): the icon
  reader re-entered `ICSleepSection` after feature 059's sync-root query without looking at `ICSleep`
  and could read `Files`/`Dirs` the panel was replacing (a crash, more likely with a tree's frequent
  refreshes); `CfGetSyncRootInfoByPath` leaves a handle per call (measured +200 / 200 calls) - answers
  cached per reader thread (`salsyncrootcache.h`, 1 min / 10 min); Find's Focus focused the twin
  folder's file; the Debug HANDLES table grew with stock objects selected at every paint. 0.4.0
  rewrites the inactive tabs' keys without the tree's values (they come back in Detailed; spec edge
  case). From the maintainer's request (Spec Kit run with clarify). Probes `probe/tree454_probe.ps1`
  (81 rows) and the test phases' suites `tree454_model.ps1` (model-based walk with shrinking),
  `tree454_twinid.ps1`, `tree454_soak.ps1`, `tree454_iconrace.ps1`, `tree454_g2.ps1`,
  `tree454_churn.ps1`, `tree454_heap.ps1`, `tree454_a5.ps1` (fault injection, seam 15),
  `tree454_a3.ps1` (reentrancy), `tree454_g4*.ps1` (names, configuration fuzz, 0.4.0 round trip,
  portable move, Release), all on `tree454_lib.ps1` and the Debug seams of `contracts/probe-seam.md`;
  saltests 329,229 checks, 0 failed; reviews: 48 refute-first rounds and four independent test
  agents (fix-log), no MUST left.
- 455-git-client-audit: **the Git Client after an in-depth audit** - seven independent reviewers
  (security, user data, threads, parsers, UI and text rules, host integration, every operation end
  to end; reports in the item's evidence, copied to the spec folder) found 55 defects, consolidated
  into 48 ids (S1-S6 security, D1-D10 data, T1-T3 wrong tab, P1-P9 hangs, O1-O6 output, G1-G8
  operations, H1-H6 host); all fixed, each with a test failing before and passing after (the
  maintainer's decision). Main points: *Open Safely* covers submodules (gitlinks by `ls-files -s`,
  nested, a submodule it cannot resolve, a reparse point or a cap is a finding), every program key
  Git has, `protocol.<x>.allow` forced to `never` by name; Discard / Remove / Reset / the conflict
  checkouts pass `--no-recurse-submodules` (also with `submodule.recurse=true`); Reset Hard lists
  and snapshots untracked paths in the way; `reset -q -- .` keeps a merge; Undo by
  `SalGitUndoIndexGate` (only an undo that is nothing but its index part needs both index trees -
  `write-tree` fails on an unmerged index), a checkout undone with `switch`; follow-up questions
  carry their tab id, wait while another question is open and then show their own tab
  (`WhenNoModal`, `ActivateTabById(id, true)`); a repository opened meanwhile waits too
  (`OpenPathDone`); window-thread Git calls moved to workers (`GcRunPumped` / `GcPumped`: no input
  dispatched while waiting, inside a `CGcModalScope`); console merge tools refused; diff reads capped
  at 32 MiB; a process-wide registry ends every Git process at a forced unload and an unattended
  close. Traps: the review's first round found that the new tab switch of T1 itself re-opened the
  wrong-tab defect under another question, that the D9 gate removed Undo of every resolve, and that
  Reset Hard still recursed into submodules; the second, that a repository opened under a question
  took over the tab, that the ownership question's `safe.directory` calls ran on the window thread
  and that Abort / Skip recursed into submodules (`-c submodule.recurse=false`; `SalGitStepKindOf`
  skips a global option's value) - all fixed and probed (`probe455_f.ps1`); the regression
  probes of 449 / 451 / 452 fail rows on the plug-in before 455 too (stale or timing rows: Inbox item),
  one real regression (a typed branch name in Checkout became a detached checkout, G8) was found by
  comparing them row by row with the plug-in before and fixed. Left: the 10 s wait for a
  background fetch at unload, a partial Undo (discard of a conflicted file, Reset Hard during a
  merge: `MERGE_HEAD`) and the held-question queue's edges (a held diverged-pull question dropped
  at a tab close leaves its stash unannounced) (Inbox); the PRIVACY.md wording of which actions reach the network (decision item
  `git-client-privacy-network-actions`). From backlog item `git-client-audit-stabilization`. Probes
  `probe455_a.ps1` .. `_f.ps1` (slow-git wrapper, marker programs, Debug-only shell-delay seam):
  negative control (the plug-in before) 48 FAIL, after 0 FAIL, 5 rows NOT DRIVEN with reasons;
  saltests 329,229 -> 647,434 checks, 0 failed; reviews: three refute-first rounds, the third without a MUST
  (its four findings of severity 1-3: Inbox) (fix-log *Review*).
  **Review round 4** (the maintainer's request, same day, after the close; fix-log *Review round 4*):
  six more reviewers over the whole plug-in, 30 findings, 22 fixed with tests. Traps worth knowing:
  a partial patch must put "\ No newline at end of file" only after the last line of *its* side
  (`SalGitBuildPartialPatch`, else two lines join); Discard runs `rm --cached` before `restore` (a
  refusal after the restore lost the changes); tab contexts carry `GIT_CEILING_DIRECTORIES` = the
  parent of the top level (`SalGitCeilingOf`) and a job step *appends* its environment; an untrusted
  tab with includes re-scans (whole scan, submodules too) before every job step, refresh, diff load
  and Undo (`CGcTrustLive`, `GcTrustRecheck`: an `includeIf onbranch:` comes into force after a Switch); ssh
  never asks (`SSH_ASKPASS_REQUIRE=force` + a missing askpass, and `GIT_SSH_COMMAND=ssh -o
  BatchMode=yes` for network commands unless the user chose the ssh command or, in the foreground,
  has an `SSH_ASKPASS` - a missing askpass
  alone makes ssh send empty passwords); lists keep focus and selection by identity across a
  rebuild (sidebar by kind + ref, a stash by oid; History by commit); `GcMakeSnapshot` keeps a
  folder by its files (directory/file conflict) and its Undo first removes the file the operation
  wrote in the folder's place (only when untouched; else refused before any change); the unload waits 3 s (not 10 s) for a background
  fetch and held questions stop at a close (`ClosingAll`). Left (Inbox): the trust value's strength (32-bit
  hash, hooks by size and time) and seven severity 1-3 leftovers. Two refute-first verifications of
  the fixes (the second found a 127 MB MSBuild tree in a commit: amended before any push). The 455
  probes a-f: 0 FAIL after.
- 456-third-party-notices: the third-party notice pointed at licence texts neither package carried
  (WebView2, md4c, the Code Viewer's licence manifest - all source-tree paths) and left out much of
  what the packages contain - now both packages carry every licence text the shipped third-party
  parts require: `doc/license/` gained the Apache 2.0, MPL 2.0, Info-ZIP and MS-PL texts and the
  WebView2, md4c, libssh2 and bzip2 licences; `codeview_third_party.txt` (generated by
  `tools/codeview/build_notices.py`) holds the notice of the 17 npm packages bundled into
  `engine.js` (esbuild metafile), of vscode-oniguruma / Oniguruma, of all 249 grammar modules and
  themes (also the 13 modules shipped grammars only embed - Angular, Vue - whose licence
  build_web.py never audited; the generator now refuses an incompatible one) and three upstream
  Apache NOTICE files; `libssh2_file_notices.txt` (`tools/build_vendored_notices.py`) the headers of
  the 50 libssh2 files SFTP compiles; `doc/third_party.txt` rewritten (Info-ZIP derived ZIP/TAR
  codecs marked modified, RSA-derived MD5, Allen diff, WTL, VC++ runtime, Jan Patera's engine not
  included, a "not part of these packages" section). `build.cmd` runs
  `tools/check_third_party_notices.py` (coverage, engine and bundle hashes, libssh2 notices, every
  reference a packaged file; 25 tests). Traps: the old notice wraps paths after "see" (a one-line
  matcher passed it); an esbuild rebuild is not byte-identical (only top-level packages pinned:
  2 % size tolerance); libssh2's crypto.c includes every backend (only wincng is compiled).
  Left to the maintainer: WTL under MS-PL in a GPL program, and the licence of the headerless
  Info-ZIP derived Reduce / deflate / unshrink code (two decision items). From backlog item
  `the-third-party-notice-points-at-licence-texts-that-neither`. Negative control on the old notice:
  3 findings; installer probe 0 FAIL (19 licence files, equal to the ZIP); two refute-first reviews
  (5 MUST, then 1 MUST - both fixed); the maintainer ended the loop after round 2.
- 457-git-sign-in-credentials: **the Git Client signs in** - a pull, push or fetch that needed a
  password failed with Git's "terminal prompts disabled", the progress window flickered, and the
  user could neither see which credential helper Git used nor enter, replace or remove a password.
  Now every Git run of the plug-in carries a private channel (named pipe with a random token, job
  bound) to its own askpass / credential helper `tcgitaskpass.exe`: Git's user name, password, SSH
  passphrase and host-key questions open the plug-in's own dialog in the Git window (deferred while
  a modal loop runs, rule 143); passwords go to Git's helpers when they exist, else to the plug-in's
  DPAPI store `%LOCALAPPDATA%\Tandem Commander\Git Client\credentials.dat` (portable: the edition's
  folder, one file per account) with an Options *Passwords* page (add, edit, delete, delete all,
  Start a New Store for an unreadable file, never deleting it); *Repository/Sign In...* shows Git's
  helpers per remote, enters, replaces and removes a password through Git (`credential approve` /
  `reject`, with the path under `credential.useHttpPath`) and sets Git Credential Manager after a
  confirmation naming the file, the replaced lines and the earlier-level helpers; failures say what
  was refused and by whom (`SalGitAuthFailure`, the background fetch in the window's band). Traps:
  a cancelled SSH question must end the run (ssh otherwise sends empty passwords - lock-outs); a
  prompt is matched to its request exactly, raw or percent-encoded, and an ambiguous unencoded one
  names no server (old Git); a write's left-over copy newer than the store becomes the store, one
  older is deleted only after a write; the lock file opens no link or directory and is retried
  while its last holder deletes it (`STATUS_DELETE_PENDING`, a time window from the first such answer failed a later waiter); `WS_CLIPCHILDREN` plus repaint-only-on-change stopped the
  flicker; `PowerShell` variable names ignore case (a probe's `$rows` replaced `$script:Rows`).
  Limits: SSH, real keyboards, pointer hover, installer Restart Manager and portable sticks are
  person checks (release checklist); `IDS_SI_STORED` joins storage names in code. From backlog item
  `git-client-sign-in-errors-and-credentials`. Probes `flicker.ps1` (output edit repainted 10 times
  in 10 s -> 0), `signin.ps1` (21 of 21 rows), `rm_askpass.ps1` PASS; saltests 647,760; security
  rounds 1 - 3 and six review rounds (refute-first, data safety, packaging, UX, translations) - all
  findings fixed in the run (the maintainer's instruction).
- 458-git-credential-security-audit: **the Git Client's sign-in and password store audited and
  fixed**.
  - **Audit:**
    - The audit, the maintainer's request, had eight reviewers of separate areas:
      - askpass channel;
      - DPAPI store;
      - routing;
      - configuration and trust;
      - askpass and SSH;
      - secrets;
      - UI and threads;
      - plumbing.
    - They found 58 findings in feature 457 (one, R3-5, not a defect). Each defect was fixed with a test that failed before.
  - **Worst before:**
    - checkout / reset in a partial or LFS clone, and a background fetch with `core.sshCommand`, sent empty SSH passwords (lock-outs);
    - a squatter pipe instance passed the askpass's server check;
    - on FAT / exFAT the store's left copies were never recovered and were deleted two writes later;
    - the Sign In dialog's Git calls blocked the window.
  - **Now:**
    - one refusal function ends the asking ssh on every refused path;
    - the pipe carries a mandatory label at the token's own integrity level;
    - the portable store is one file per account and computer (`credentials-<SID>-<16 hex>.dat`), and the older file is adopted;
    - left copies on volumes without ACLs are decided by DPAPI;
    - the dialog's Git calls are time-limited and the question is thread-modal;
    - the typed password is wiped in every copy;
    - an inherited `SSH_ASKPASS_PROMPT` is dropped;
    - every secret of a configured command is hidden in the log, the failure message and the progress window:
      - `-c` / `config set` / `--value` arguments;
      - `config list` / `get` output;
      - the shell's echo of a failing helper, filter, hook or ssh command, including cut texts.
  - **Traps:**
    - the echo redaction became whack-a-mole over review rounds 11-16, so the maintainer decided *security before readability*;
    - the final rule: an echo hides every earlier line of its stream except Git's unambiguous own lines;
    - over-hiding a hook's own output is the accepted cost;
    - a generated matrix of 8,107 real Git 2.51.1 runs (`src/saltests/git458_matrix.inc`) holds it;
    - a probe shares the product's registry key: it refuses to start while the installed program runs.
  - **Limits:**
    - FAT sticks, FIDO keys, an elevated program, two computers and the translated failure texts are person checks (release checklist);
    - findings of severity 1-3 from review rounds 16-17 are Inbox items (the maintainer, 2026-12-08).
  - From backlog item `git-client-sign-in-security-audit`.
  - **Probe and reviews:**
    - probe `probe458.ps1`: 32 pass, 1 owed to a person;
    - the 457 probes `signin.ps1`, `rm_askpass.ps1` and `flicker.ps1` pass;
    - saltests 647,760 -> 657,532;
    - 17 refute-first review rounds, the last with nothing of severity 4 or more.
- 459-git-window-always-tab: **the Git Client window always has a tab** - the empty window without a
  tab (after the last repository tab, at the start, after closing the New Tab page) is gone; the New
  Tab page is the window's empty state, closing a page that is the only tab (Esc, Ctrl+W, its close
  button) closes the window through the ordinary `WM_CLOSE` question, "+" / File > New Tab / Ctrl+T
  are off while the page is active (tooltip "A New Tab is already open") and "+" shows the page
  without the folder line; a page that is the only tab is replaced by the first repository of any
  route (a restore only when the page has no folder). Five maintainer decisions of 2026-12-09
  (amending 452 FR-003, FR-007, FR-022).
  - **Traps:** the probe's `TcGit.Tabs` was set only by the status bar (`UpdateTabs` sets it now);
    the saved `OpenTabs` cannot be planted in the registry while the program runs (the
    configuration lives in the program) - a probe makes them by opening and closing a window;
    `PendingRestores` keeps the tabs still being restored saved when the window closes during the
    start (F1, severity 4); a `static thread_local` object with a constructor in a plug-in DLL is
    built by the TLS callback in every thread started while it is loaded and its debug container
    proxy leaks at the exit (F2, the 457 sign-in queue; found with a `_CrtSetAllocHook` stack in a
    scratch copy) - use a lazily created `thread_local` pointer; Esc on the lone page keeps an
    unacknowledged run result (451 S11, review SHOULD-1).
  - **Limits:** START-NOPATH (the plug-in menu) and the "+" hover / tooltip are a person's check;
    probe452's new row ESC-RESULT and the final probe459 run are owed (the installed program ran).
    The 457 sign-in rows Q4 / Q6 fail before and after 459 - Inbox item
    `git-client-no-failure-view-after-a-cancelled-or-refused-sign`.
  - From backlog item `git-client-window-always-has-a-tab`. Probe `probe459.ps1` 11 FAIL -> 17 PASS
    / 0 FAIL / 2 NOT DRIVEN; probe452 35 PASS; saltests 657,542; 1 refute-first review (no MUST,
    1 SHOULD fixed).
- 460-git-sidebar-expand-state: **the Git Client's sidebar remembers per repository which groups are
  expanded** - sections, branch folders (`F:a/b`) and remotes (`R:origin`) come back as the user
  left them after closing the tab, the window or the program; a repository without a remembered
  state opens with only WORKSPACE and BRANCHES expanded (TAGS, REMOTES, STASHES collapsed). Before:
  the folds lived only in the tab (`CGcTabRepo::SidebarCollapsed`, defaults tags + stashes) - the
  maintainer's assumption "Branches and Remote Branches expanded" confirmed. Decisions of
  2026-12-10 with the maintainer (WORKSPACE stays expanded). Stored as `Recent\<n>\Sidebar`
  (UTF-8 `1\n<key>\n...`, at most 256 keys) with the repository's other settings, so it follows
  *Save history* / *Clear History* / *Remove from List*; `PRIVACY.md` names it. Pure rules
  `salgitsidebar.h` (encode, decode, prune, `SalGitSidebarCanToggle`).
  - **Traps:** `GcRepoTouch` replaces the whole recent entry with the caller's copy - a second
    window, a splitter drag or the trust box moved an older fold state back; the stored `Sidebar`
    of an existing entry is kept and changes only through `GcRepoSetSidebar` (review MUST-1). A
    failed `for-each-ref` leaves `Refs` empty with `Loaded` true - a prune then forgets every
    folder; it is gated by `CGcTabRepo::RefsOk` (SHOULD-1). A click / Left / Right on a header
    while the filter holds text, or on an empty section, flipped a fold the user could not see -
    now refused (found on the way, FR-007).
  - **Limits:** the state reaches the next run when the program saves its configuration (exit);
    a repository that falls out of the recent list loses it; mouse clicks (probe row CLICK-EMPTY)
    are a person's check.
  - Probe `probe460.ps1` (new seam `TcGit.SideFold`, `TcGit.SideSection`) 11 PASS / 0 FAIL /
    1 NOT DRIVEN; regression probe459 17 PASS / 2 NOT DRIVEN, probe452 36 PASS / 4 NOT DRIVEN
    (ESC-RESULT PASS); saltests 657,542 -> 657,571 (negative control: old defaults 5 FAIL);
    1 refute-first review (2 MUST, 2 SHOULD fixed).
- 461-git-progress-autoclose: **every Git operation shows its progress window at once, a clean
  success closes it at once, and the repository is locked while the operation runs** - the
  maintainer's report "after a Pull the window sometimes closes by itself, sometimes stays" was
  451's rule: a success closed only after 1.5 s of visibility with the pointer away and nothing
  "interacted"; a run under 1.5 s showed no window (measured on the hidden desktop: the same clean
  pull ended kept or closed by pointer and timing). Now (spec + 12 clarify answers of 2026-12-10):
  the window appears 0.3 s after the start of any operation of the Git window (quicker ones show
  only the status note "✓ <op> finished.", 4 s); a success is kept only when the operation printed
  a message (`hasMessage`), asked a question (`Asked`: forms, boxes, sign-in, Git's own window, a
  follow-up started by an answer) or the new option *Close the progress window when an operation
  succeeds* (`AutoCloseProgress`, default on; replaces `ShowProgressWindow`, not migrated) is off
  and it ran 0.3 s or more; a failure or cancel is always kept. *Run in Background* removed;
  Cancel is the default while running; Esc / the close box act only after the end. While a run
  holds the repository (running or a kept result) its views are veiled (layered child, alpha
  150 / HC 170) and take no input, repository commands are refused (beep), its diff windows are
  veiled too; other tabs and the rest of the program stay usable; a tab whose result waits shows
  the Info icon. A background fetch is cancelled and the operation waits for it. Pure rules in
  `salgitprogress.h` (`SalGitSuccessKept`, `SalGitWindowWanted`, `SalGitRunLocks`,
  `SalGitVeilWanted`, `SalGitDoneNoteWanted`).
  - **Traps:** a follow-up started by an answer (merge / rebase after the pull's question, Pull /
    force push after a refused push, the stash-first checkout, the stash pop after Cancel) is
    posted and runs after the asking run ended - it inherits `Asked` only through
    `CGcFollowUp(tabId)` around the start (review MUST-2). Shift+F10 arrives as `WM_SYSKEYDOWN`
    and a dialog's own loop skips the frame's filter: a locked diff window refuses
    `WM_CONTEXTMENU` and `ApplySel` itself (MUST-1). `BeginOp` sets `BusyOp` before the old run is
    replaced - the old ended run must not count, or the veil flashes (SHOULD-3). An auto-close
    inside a modal loop of the thread hides the window and destroys it later (`PwDestroyLater`,
    rule 143). `TcGit.Locked` follows the active tab - a probe that switches tabs reads another
    repository.
  - **Limits:** Commit + Push: the posted push closes a kept commit result (451 S13); cancelling the
    background fetch can leave a `*.lock` (the waiting operation then fails with Git's message);
    real pointer / keyboard checks and the look of veil and tab icon are a person's (manual-checks
    item).
  - Probe `probe461.ps1` (+ `slow_transport.py`, seams `TcGit.Locked` / `Veil` / `DoneNote`) all
    rows PASS on the final build (R1-R14, 451 PUSH-FAIL; 11 probe fixes, none in the product);
    saltests 657,571 -> 657,597; 1 refute-first review (2 MUST, 1 SHOULD, 2 more fixed). Regression
    on the 461 build and a base build (control): 449 I1 / I3 / I4, 452, 459, 460 0 FAIL; 451's six
    rows of the replaced behaviour fail by design; older probes adapted to the kept window and the
    lock (I3 skips the progress window and closes a kept result before a command, 451 waits for the
    running note, 452 keeps a failed clone's window). **Probes 449 I1-I4 / 451 do not clear
    `OpenTabs`** - clear it first, or they drive the user's saved repositories (an LFS track landed
    in one, reverted).
- 462-git-tab-order-drag: **the Git window's repository tabs come back in the order the user left
  them with the active one, *New Tab* is always the last tab, tabs move by drag and drop and by
  Ctrl+Shift+PgUp / PgDn; text that fits is drawn whole; Git terms in all eight translations** -
  the maintainer's report: opened for a folder outside a repository, the restored tabs appeared
  right of *New Tab*. Measured on the build before (probe462, 15 FAIL rows): the tabs were already
  kept across restarts (`OpenTabs`), but the page was created first at a stored `Page.Pos = 0` that
  later tabs never moved, and the restores were appended as their parallel lookups (`GcAsync`)
  ended, so a slow repository came back last. Now the page is always at `PagePos() == Tabs.size()`
  (the stored position removed); a restore carries its rank in the saved list (`SessionOrder`) and
  is inserted by `SalGitRestoreInsertAt`; the active tab is saved as `OpenTabsActive` and restored
  by `SalGitRestorePlace` (fallback: the leftmost restored tab; until then no restored tab is shown
  active); `CGcTabs` drags a repository tab after `SM_CXDRAG` with a live slot (`SalGitDragSlot`,
  hysteresis at the neighbour's middle; never past the page), Esc / `WM_CANCELMODE` / capture loss
  cancel, the drop posts `WM_GC_TABMOVE` (`CGcFrame::MoveTab`); `CM_MOVETABLEFT / RIGHT`
  (`IDS_M_MOVETABLEFT` 1008 / `IDS_M_MOVETABRIGHT` 1009) with `SalGitTabMoveTarget`. Added by the
  maintainer: *File Status* headers cut ("Připravené soubory (...") - `DrawTextW`'s
  `DT_END_ELLIPSIS` needs 1 px more than `GetTextExtentPoint32W` for bold Segoe UI at 120 DPI and
  more, and every layout of the window measures with the latter (`GcTextWidth`); `GcText` drops the
  ellipsis flags when the text fits by that measure. And the terminology (the Czech "háček" for a
  hook): one reviewer agent per language, 1637 pins in `ui-overrides.json` (note `_feature_462`,
  glossaries in `specs/462-*/translations/`), the auto-stash name quoted in English
  (`IDS_E_STASHKEPT`: gcops.cpp writes it in English); access-key clashes in English (25) and the
  translations removed (19 English keys moved in `lang.rc2`).
  - **Traps:** a probe that sends mouse messages must be per-monitor DPI aware - from a DPI-unaware
    PowerShell Windows scaled the x of `WM_LBUTTONDOWN` by 1.25 at 120 DPI, the click meant for one
    tab landed on the next (the drag rows passed only because their targets scaled alike). The
    merge's `dedupe_accelerators` moves `&` across a whole STRINGTABLE bundle in unpinned rows - a
    pin of one menu makes new clashes elsewhere: iterate solver -> pins -> merge until
    `menu_keys.py` says 0 (converged in round 3). An English text change does not retranslate an
    existing row; pin it. A temporary trace with `OutputDebugStringW` + `[Tc449Dbg]` capture found
    both the cut headers and the DPI scaling quickly - prefer it to guessing.
  - **Evidence:** saltests 657662 checks 0 failed (5 new tests: all 120 arrival orders of five
    restores, a random-width drag sweep that never flips back); probe462 after 26 PASS / 0 FAIL / 1
    NOT DRIVEN (MOUSE-REAL), registry identical; STATUS-HEADER classifies the painted end of each
    label from a `PrintWindow` shot (before: all 8 "shortened"); `terms_check.py` 3199 pins applied,
    0 literal terms (HEAD before: 1857 findings); `menu_keys.py` 0 clashes in 61 menus / dialogs,
    English + 8 languages; `inventory.py` (452) 143 commands / 56 shortcuts, 0 failures; two person
    checks in *Manual checks owed*.
- 463-git-tab-drag-live: **a dragged Git Client tab now moves with the mouse** - in 462 a drag of a
  repository tab was static: nothing moved while the mouse did, the tab only jumped to its new
  place on release. Now the strip behaves as the panel tab strip (404 / 413): the dragged tab is
  lifted and painted under the pointer on top of the others (clamped to the strip, never past the
  New Tab page), the neighbours slide out of its way and every tab glides 150 ms ease-out
  (`SalGitEaseOut` = `SalTabEaseOut`) into place on the drop and back on Esc / cancel; a press ends
  a glide at once; with Windows *Animation effects* off (`SPI_GETCLIENTAREAANIMATION`, Debug seam
  `TC463_GIT_NOANIM`) the tabs are placed at once. `CGcTabs` keeps glides by the tab's `Id`
  (`CGcTabItem::Id`, -1 the page): `Relayout` takes the drawn lefts before laying out and starts the
  glides from them after (only while a drag or glide is on or a drop / cancel armed it, only when
  the item ids are the same); a 16 ms timer advances them, reads Esc and stops when idle. The slot
  rule generalises the panel's centre-over-centre rule to unequal widths (`SalGitDragSlotAt`, equal
  to `SalTabDragSlot` for equal widths at every left; 462's `SalGitDragSlot` removed). Probe seam
  `GC_TABS_DRAWNRECT` (`WM_USER + 2`). Fixed on the way: a middle / right click during a drag acted
  on the strip under the captured mouse - now ignored, a right press cancels the drag as in the
  panel; and (review 1, from 462) the drag knew its tab by index and title, so with two repositories
  of the same folder name a key move of the other into its index went unnoticed and the drop moved
  the wrong tab - now by id. From backlog item `git-client-tab-drag-live-animation`.
  - **Traps:** after a cancel the lifted tab is no longer the dragged one but still glides - it must
    stay painted last and opaque until its glide ends, or it passes under its neighbour (review 1;
    the panel never shows it because its pressed tab is the active one). A probe expectation that
    subtracts the grab offset twice looks like a defect of the program (ANIM-OFF-DROP, first run).
    "Only the drag animates" must still let the drop's own move glide: the frame's `MoveTab` lays the
    strip out a second time inside the drop (`InDrop` around the `SendMessage`); a key move or a
    resize during a glide ends it (review 2).
  - **Evidence:** probe463 before 11 FAIL (FOLLOW shift 0, SLIDE `0 0 0`, no glide), after 25 PASS /
    0 FAIL / 1 NOT DRIVEN (MOUSE-REAL; FOLLOW shift 40 px, bravo `113 56 23 6 1 0`; CANCEL-ON-TOP,
    SAME-TITLE and KEYMOVE-IN-GLIDE FAIL before their fixes); probe462 regression 0 FAIL; saltests 657676 checks 0 failed,
    negative control (slot `<=` -> `<`, ease squared) 10 failed; registry identical in every run;
    two refute-first reviews, no MUST (review 1: the cancelled tab under its neighbour, the drag by title; review 2: a key move during a glide animated - all fixed with probe rows that fail on the build before); one person check in *Manual checks owed*.
- 464-shell-menu-utf8-labels: **menus whole and right under Windows' system-wide UTF-8 setting** (GitHub #40)
  - with "Beta: Use Unicode UTF-8" (ANSI code page 65001) the panel's context menus cut the
  shell's labels ("Otev", "Otevřít v Termin", "Ctrl+") - the copy of a Windows menu read each label with
  `GetMenuItemInfoA`, which returns as many bytes as the label has UTF-16 units; and when the setting was on at
  the start the main menu, About © and 20 of 21 plug-in About boxes showed U+FFFD - code-page text decoded with
  the code page 65001. Now the copy reads every label wide and whole (`salmenutext.h`, `CMenuPopup::LoadFromHandle`,
  system menu, the viewers' dark menus); every label of the program's menus is UTF-8 (`LoadStrU8` in the template
  loader and every `mii.String =`, Paste and tab-key labels); code-page text that is shown goes through one display
  decoding (`SalAcpToWDisplay*`: `CP_ACP`, but under 65001 valid UTF-8 as UTF-8 and the rest with the legacy code
  page of the system locale - contract `contracts/display-decoding.md`) and is drawn with the W GDI functions
  (`salacpdraw.h`); `LoadStr` reloads a string `LoadStringA` stopped before a multi-byte character; measuring
  falls back character by character. On the way: 1252 with Czech showed `Zmenit` in the menus (fixed by the UTF-8
  labels), saltests that assumed a single-byte code page, the copy dialog / plug-in subject cut inside a character.
  - **Traps:** GDI A functions decode with the font charset of the boot, not `GetACP`: a fresh sandbox switched
    to 1250 without a restart shows `Zmìnit`, and after switching back from 65001 without a restart plug-ins'
    own A drawing shows `?` until Windows restarts (Inbox). The shell drops a static verb label of 100 units or
    more, so the long-read path is reachable only from a shell extension (saltests cover it). A probe of menus
    must warm the context menu up (OneDrive / Notepad items appear later) and wait for the popup thread to be
    idle; an old partial paint of menu popups (submenu arrow and rows below missing) hits 0.5.0 and 464 alike
    in bursts - measured 20/180 vs 15/180 and 15/99 vs 13/99 (Inbox, release-checklist line).
  - **Evidence:** host probe `probe464.ps1` (plain / UTF-8 / 1250 / 932 manifest copies) d1350ae3 45 pass /
    15 fail -> 464 58 / 2 (environmental) and 16 / 0 after the last change; the reporter's empty-area menu
    (`bkgnd464.ps1`) `Otev` -> whole; Windows Sandbox (`sbx464.ps1`, states fresh / 1250 / switched / 65001 /
    switched back / 1252) 63 pass / 11 expected differences, the fix pixel-equal across states; an independent
    sandbox test (CJK + emoji and `&Ř` shell verbs, Dark, 1250 / 932) no defect; saltests 657762 / 0 and a
    UTF-8-manifest copy 657736 / 0 (d1350ae3 with the manifest: 5 failed); static audit and two refute-first
    reviews (round 1 MUST: the partial paint - shown older than 464; round 2 no MUST). From backlog item
    `polozky-v-kontextove-nabidce-jsou-orezane`.
- 465-window-text-reads: **long texts in dialogs whole or refused under every code page** (backlog item from 464's analysis)
  - under Windows' system-wide UTF-8 setting (ANSI code page 65001) an A window-text read (`GetWindowTextA`,
  `GetDlgItemTextA`, `WM_GETTEXT`, list / status-bar text) into a buffer too small for the text's UTF-8 form fills
  it to the last byte without a terminator and returns more than its size: a Master Password of 100 Czech letters
  crashed the Configuration (access violation), a CJK one was cut to 42 letters, an in-place list rename starting
  with a CJK letter or an emoji was dropped (`edtlbwnd.cpp` read 2 bytes), the window-text dump ran past its buffer.
  Now the 116 inventoried sites in the core and the built plug-ins read through header-only rules (`salwintext.h`:
  `SalGetWindowTextCp` / `SalGetDlgItemTextCp` / `SalGetWindowTextCpAlloc` / `SalWindowTextFitsCp`, plug-ins also
  `SplGetWindowTextU8(Alloc)`): UTF-8 user text read wide and whole or refused, code-page text whole or refused
  (`IDS_TEXTTOOLONG` in salamand / ftp / zip / dbviewer, `IDS_MASTERPASSWORD_TOOLONG`), numbers whole or
  invalid, labels terminated at a whole letter, no A fallback without memory. The packer / unpacker / external
  archiver pages read and wrote their UTF-8 settings as code page (a CJK program path stored as `????`) - now
  UTF-8, and a value the loader's `MAX_PATH + 1` cannot hold is refused. On the way: OldOK read 100 bytes into 30,
  the unpacker masks buffer, FTP `CheckboxEditLine` `strcpy`, the info line's error selection in units, the
  Master Password confirmation compared with `stricmp`.
  - **Traps:** the Master Password stays code-page bytes (at most 127) so existing verifiers match (`CompatA465`
  covers 1250 and 65001; 932 cannot be imitated by a manifest - `activeCodePage` `ja-JP` changes `GetACP()` but
  not the window-text conversion; a person check); a refusal in `Transfer` comes after earlier fields were
  written back - refuse in `Validate` (FTP fixed; DBViewer CSV to the Inbox); `ES_PASSWORD` fields answer no
  cross-process `WM_GETTEXT`; the registry is written at the exit, so a probe reads it after `End-Row`.
  Limits (Inbox): the 093 D4 whole-letter cut of core `EditLine` / list edits stays (100 CJK letters -> 86); a
  Master Password letter outside the code page is `?`; FTP parser error selection in bytes. `selfextr` and the
  plug-ins that are off are listed, not changed. From backlog item
  `under-the-utf-8-code-page-a-window-text-reads-into-small`.
  - **Evidence:** probe `wt_probe.ps1` (plain + UTF-8 manifest copy): before mp rows 8/0 and 6/4 (two crashes),
  HEAD0 field rows 10/4 and 11/3, unfixed `elb-*` UTF-8 6/2 -> after 34/0 and 36/0; saltests 657,762 -> 657,808 /
  0 (UTF-8 copy 657,731 / 0), a mutation test of `wt465_tests.inc` failing 2-12 checks per defect; three
  refute-first reviews (1: MUST `edtlbwnd.cpp` - fixed; 2: no MUST, FTP refusals moved to `Validate`, `stricmp`;
  3: no MUST, two severity 2-3 findings to the Inbox); one person check in *Manual checks owed*.
- 466-i2-probe-diff-rows: the Git Client GUI probe 449 I2 failed staging one line and discarding hunk 2
  in the diff window since 455/458 - probe or product? The product is right: it stages / discards
  exactly the row clicked (paint, hit test and the `TcGit.RowH` seam use the same live row height). The
  probe was fragile - it clicked computed rows under the tester's own Git Client settings (2 context
  lines reproduce 461's LINE rows byte for byte) and, in 461, a row height of 34 px (150 %) against
  22 px rows (only that explains DISCARD-HUNK; not reproducible on one 96 DPI monitor - a person check).
  Now probes only: `Set-GcProbeEnv [-PinDiff]` in `gc_probe_lib.ps1` sets the tester's saved tabs and
  `GitPath` aside and pins the six diff options / removes `DiffPlace` for the run (I1-I4 and 457's
  `flicker.ps1` call it); I2 measures the row height by a click scan (row ROWH = seam), checks the
  selection count and a row map before posting any stage / discard (else `probe: ... - nothing
  posted`), `-PreSet` / `-RowHSkew` test parameters, row DECOY; the probes keep the key backup unless
  the restore is identical.
  - **Traps:** probes I1-I4 opened the tester's saved repositories (the 461 hazard) - only with
  `RestoreTabs` on, so a decoy test must set it; the maintainer's key held 455b leftovers
  (`GitPath` = the slow-git wrapper, `AllowForcePush 1`, ...) that slowed I1 HISTORY-TIME - Inbox;
  `probe_i*.ps1 -Exe` is mandatory: without it PowerShell waits for input on the hidden desktop.
  From backlog item `git-client-probe-449-i2-staging-one-line-and-discarding-hunk`.
  - **Evidence:** I2 at 37a59df4 0 FAIL, old probe with context 2 -> LINE-PLUS / LINE-MINUS FAIL (461's
  blobs); after: I2 0 FAIL default / ctx2 / sbs / ws / place / tabs, `-RowHSkew 12` -> LINE / DISCARD
  rows fail without acting, DECOY negative control fails (tabs 2); I1 / I3 / I4 0 FAIL; registry
  restored identical in every run; four refute-first reviews (no MUST; fixes of severity <= 4 in the
  feature, round 4 only severity 1-2 -> Inbox); one person check in *Manual checks owed*.
- 467-master-password-letters: **a Master Password in another script was the same as one of question marks**
  - the Master Password is taken as system code-page bytes (since Open Salamander, kept by 465): a letter the code
  page cannot hold became `?` and a best-fit letter its look-alike (`ā` -> `a` under 1250), so `Пароль1` was set
  and then removed by typing `??????1`; the confirmation compared those bytes, so two different Cyrillic
  passwords of one length counted as matching. Now a new Master Password is accepted only when every letter is
  kept (round trip through the code page, `salmasterpwd.h` `SalWTextKeptInCp` / `SalNewMasterPasswordCp`):
  otherwise `IDS_MASTERPASSWORD_NOTKEPT` and nothing is set; the confirmation compares the typed text; an
  existing password is read the old way (its verifier keeps matching, the stored data is unchanged), and when
  its typed text has a non-kept letter the Enter Master Password dialog warns once per run
  (`IDS_MASTERPASSWORD_WEAKOLD`, review 1).
  - **Traps:** a new scheme (UTF-8 key, verifier version, migration) changes stored data - maintainer-owned,
  not done (the item's *Expected* allows the refusal); the Enter dialog of the FTP plug-in appears only at
  exit (`SaveConfiguration` with a scrambled bookmark password), so the probe drives it there; under the
  UTF-8 code page every letter is kept and only the 127-byte limit refuses. Limits (Inbox): the Enter
  dialog's help page does not mention the warning; "once per run" is not probed. From backlog item
  `a-master-password-with-letters-outside-the-system-code-page`.
  - **Evidence:** 465 probe row limit-mp-cyr at 5703dc8d: `??????1` removed the Cyrillic password; probe
  `mp467_probe.ps1` plain 21 PASS / 0 FAIL, UTF-8 10 / 0, negative control (main's `pwdmngr.cpp`) 15 PASS /
  6 FAIL (exactly mp-cyr, mp-bestfit, mp-retype-cyr, mp-change-cyr x2, mp-enter-old-cyr); saltests 657848
  checks, 0 failed; two refute-first reviews (review 1: one SHOULD fixed, notes fixed; review 2: only
  severity 1-2 notes -> Inbox).
- 468-refuse-long-field-text: **a long name typed into a list's in-place edit or a dialog field was stored cut**
  - the in-place edit of the edit lists (User Menu, Highlighting, Viewers / Editors masks, Find options and
  ignore list, archiver auto-configuration folders, packer pages) limits UTF-16 units while its owners keep
  `MAX_PATH` bytes of UTF-8: 100 CJK letters were stored as 86, nothing asked (093 contract D4 cut at a whole
  letter); `CTransferInfo::EditLine` and some `Validate`-less fields (title bar prefix, Command Shell program
  and arguments, network user / password, Pack name, Copy/Move mask) cut the same way. Now the edit is
  measured whole (`SalWindowTextFitsU8`) and a text that does not fit is refused ("The text is too long.
  Please shorten it." / "The path specified is too long." for `ELB_PATHITEMS` lists), the edit stays open
  with the text; the fields are measured in `Validate` (`DlgItemTextFitsU8(..., msgID)`), and `EditLine`
  refuses as a last guard (`WLS_TEXT_TOO_LONG`, `SetWinLibStrings` third text).
  - **Traps:** a refused edit stays open across the owner's commands - it is saved into the item it was
  opened on (`EditIndex`), never the selection; the list takes no key while it is open; the owner changing
  the list under it (`OnItemsChanging`) moves `EditIndex` or gives the edit up; the constructor must set the
  edit state before `DeleteAllItems` (Release heap garbage, review 3); focus to the dialog's Cancel gives the
  edit up, focus to another program asks nothing and takes no focus back; the refusal is posted (a message
  box inside `WM_KILLFOCUS` breaks the focus change) and releases the capture of a clicked OK. Limits: real
  mouse / keyboard / Alt+Tab not driven (release checklist); the give-up branch, Find options and the Validate
  checks of network password / Pack / Copy-Move mask by reading; `dialogse.cpp` is not built. Inbox: Find
  ignore list `strcpy` overflow (severity 7), archiver auto-configuration 259-byte display cut (2). From
  backlog item `core-dialog-fields-and-list-edits-cut-a-long-name-at-a-whole`.
  - **Evidence:** probe `ft468_probe.ps1` before 12 PASS / 7 FAIL -> after 47 / 0; negative control
  (`main`'s program) 24 / 19; 465 `wt_probe` 34 / 0, 251 `dlg251_probe` 42 / 0 (its page indices fixed);
  saltests 657848 checks, 0 failed; four refute-first reviews (MUST in 1 and 3 fixed, round 4 only
  severity 1-2 -> Inbox).
- 469-find-ignore-long-path: **Find's ignore list crashed on a folder path longer than 259 bytes and lost such a path at
  the next start** - Find log > Ignore of a deep folder (a long CJK name) put the path into the list, and the list
  `strcpy`'d it into `CEditListBox::Buffer[MAX_PATH]` (a DeleteObject failure box at the exit, the program hung, the
  path not saved); `CFindIgnore::Load` read the stored value into 260 bytes ("Error Loading Configuration (234)", the
  item emptied and saved empty), and the empty item, prepared as `\`, made every search ignore every subfolder;
  `Prepare` also dropped the whole list for a path of 520+ bytes. Now the list shows a long path cut at a whole letter
  for display only (`salelbtext.h` `SalElbDisplayCopyU8`, saltests), the path is read at its own size and prepared on
  the heap, and the in-place edit of an item shown cut opens **empty** (`EDTLB_DISPINFO::Cut`, `OnBeginEdit`): Enter /
  Esc keep it whole, a typed text replaces it whole - also for Find options names of 260-529 bytes (pre-existing since
  468: a changed cut name was stored cut).
  - **Traps:** the item's premise ("the loader keeps any length") was wrong - measuring found the load and search
  defects; keeping the path only for an *unchanged* cut edit still stored a *changed* cut text (review 1), refusing
  the edit took away renaming (review 2); an empty edit is never saved (465/468), so opening empty is the safe form;
  the list counts one extra row (the new-item row). Limits: the cut row carries no mark; a stored path that cannot be
  read (out of memory, a concurrent write) still becomes an empty item (Inbox); the settings import still skips an
  ignore path of 260+ bytes (a refusal); a real mouse / Modify button / click route by reading (release checklist).
  From backlog item `the-find-ignore-list-copies-a-path-longer-than-259-bytes`.
  - **Evidence:** probe `find469_probe.ps1` before 5 PASS / 9 FAIL -> after 23 / 0; 468 `ft468_probe` 47 / 0;
  saltests 657874 checks, 0 failed; three refute-first reviews (MUST in 1, SHOULD in 2 fixed; round 3 only
  severity 1 -> Inbox), negative controls in reviews 1 and 3 failed exactly the guarded rows.
- 470-backlog-czech-overview: **the backlog's items were readable only as technical work orders** (`file:line`
  evidence, function names, probe rows) - the maintainer had no quick plain-language picture of an item, and
  `BACKLOG.md` had no way to jump to a section. Now `/tandem-backlog overview <item | items | section | filter>`
  (SKILL.md §2.17, rules and value words in reference.md §7) explains items in plain words, **Czech by default**
  (another language only when asked), one item as 2-6 sentences plus facts (severity, effort, place, who, what it
  waits for / what waits for it), several as a table in backlog order, optionally into one Markdown file outside
  `backlog/`; read-only, allowed in agent mode and during a run; nothing is stored, so items, their format, the app
  and runs are unchanged. The backlog tool writes a derived `Go to:` line before the first section (links with item
  counts, GitHub heading ids) on every write of `BACKLOG.md`; check rule `navigation` reports it missing /
  duplicated / misplaced / stale and `sync` repairs it (it is not an `Overview.errors` entry, which would make
  `sync` refuse its own repair); it never gates a run (`NON_BLOCKING_RULES`: the loop's tree gate and the
  implement skill's start check ignore it - `start` rewrites the line).
  - **Traps:** the request went through three forms (translate the whole backlog -> a stored Czech `## Overview`
  section in every active item -> an on-demand operation); the stored forms were dropped because the project's
  English vocabulary serves runs and greps, and a stored summary goes stale. The loop refuses a run while `check`
  has findings, so the real `BACKLOG.md` got the line in the same change. A `BACKLOG.md` conflict in a run's merge
  now also happens when only counts differ; the step-9 backlog recipe rewrites the line - but two branches that
  changed the same count by the same amount merge *cleanly* with a stale count (review 1), hence the non-blocking
  rule. Only the line's full form (`Go to: [In progress](#in-progress)`) is the tool's; other "Go to:" text stays.
  Found on the way: 17 of the
  44 enterprise items of 2026-12-13 had `depends-on` stored as `related` (a TSV read with `IFS=$'\t'` collapses an
  empty column) - corrected with `BL set`.
  - **Evidence:** `test_backlog.py` 193 -> 200 tests and `test_loop.py` +1 (stale line does not stop the loop;
  negative control fails), tool + loop + traces 339 OK; backlog app vitest 692 passed / 2 skipped on the shared
  fixture; quickstart B1-B8 pass and a 20-item faithfulness review clean (independent agent; its 14 instruction gaps
  fixed); refute-first review 1: severity 3, 2, 2, 1, 1 - all fixed, no further round (only severity <= 3).
- 471-bzip2-cve-fix: **opening a crafted `.bz2` / `.tar.bz2` wrote past a decoder table (CVE-2019-12900)** - the
  core's vendored bzip2 1.0.6 (ZIP bzip2 members, UnISO DMG blocks, ZIP packing) and the TAR plug-in's own copy 1.0.5
  (`.bz2`, `.tar.bz2`, `.tbz`, RPM) checked the 15-bit selector count only against 1, so a count up to 32,767 wrote
  14,765 bytes past `DState.selectorMtf[18002]` into the decoding tables; the TAR copy also lacked CVE-2010-0405's
  run-length bound. Now one vendored bzip2 **1.0.8** (`src/common/dep/bzip2`, upstream archive with its SHA-256 in
  `readme.txt`; one documented local `(Int32)` cast in `compress.c`) is compiled by the core, the TAR plug-in (its
  library files removed, its reader `bzip/bunzip.cpp` kept) and saltests; selectors past the table are read but not
  stored and the count is clamped (an lbzip2-style stream still decodes); `doc/third_party.txt` and the shipped
  licence name 1.0.8.
  - **Traps:** the overflow stays inside the `DState` heap block, so a heap checker sees nothing - a canary over
  `len..minLens` set after `BZ2_bzDecompressInit` plus a stream whose coding tables are invalid (code length 31)
  shows it; for the same reason a GUI run of the crafted file cannot tell the old build from the new (both report
  a data error). The TAR copy had the compression half of `bzlib.c` commented out: TAR now compiles all seven
  files (release linking drops the unused half). `bzlib_private.h` read with `BZ_NO_STDIO` in C++ declares
  `bz_internal_error` with C++ linkage - saltests reads it without and `#undef`s its macros.
  - **Evidence:** from backlog item `vendored-bzip2-heap-overflow-cve-2019-12900`. Harness `probe/bzprobe.c` on
  `corrupt.bz2`: canary overwritten (1.0.6, 1.0.5) -> intact (1.0.8). saltests `TestBzip2Selectors471` (34 checks):
  10 fail on 1.0.6 -> 657,908 / 0. TAR probe `tar471_probe.ps1` NOT DRIVEN (the maintainer's installed program
  ran; release checklist line). Refute-first review 1: no MUST (2 SHOULD, 4 NOTE - documentation and test hygiene,
  done).
- 472-first-start-language: **a first start without a language module of the Windows display language
  stopped at a modal "Select Language" window whose Exit ended the program** - on mandatory or non-persistent
  profiles (VDI) at every logon, for Polish, Italian, Swedish, Japanese, Portuguese, Russian, Ukrainian and every
  other unshipped language. Now a start with no stored language (fresh profile, or a remembered module that is gone)
  chooses silently: a module of the exact UI language, else of its primary language (German - Austria -> German),
  else English, else the first module (`src/common/salslgpick.h`, `SalSlgPickIndex`; the order the selector already
  pre-selected); the choice is stored as before and the Languages page still changes it. Debug-only probe seam
  `TC_PROBE_UI_LANGUAGE=<LANGID hex>` (`GetUILanguageForSLGChoice`, `dialogs2.cpp`).
  - **Limits:** the item's "machine default language (policy or HKLM preference)" is not built - the policy root is
  the maintainer's open decision (`enterprise-decide-policy-root-and-semantics`); Inbox item
  `machine-default-ui-language-for-first-starts-policy-before` (stop-rules §2.14, reasoning in the fix-log). The
  "not found" box of a removed module stays. The selector's start-up-only branches are unreachable, left in place.
  - **Traps:** the installed-edition probe shares `HKCU\Software\Tandem Commander` and refuses while any copy
  runs - the probe runs the portable Debug edition on copies under `%TEMP%` (own `settings\tandemcommander.reg`,
  HKCU only hashed); the Debug portable build has only `english.slg`, so the probe copies `Debug_x64\lang`
  (`-LangDir`). `config.reg` is imported after the language is loaded (its import shows localized messages).
  - **Evidence:** from backlog item `first-start-language-dialog-blocks-managed-profiles`. Probe
  `firstlang_probe.ps1` 2 PASS / 5 FAIL (COPY: the selector, Exit, no main window) -> 7 / 0; saltests
  `TestSlg472` (34 checks; negative control 8 fail) -> 657,942 / 0. Refute-first review 1: no MUST (1 SHOULD -
  the §2.14 reasoning written down; 3 NOTE). Owed to a person: the installed Release build's first start with an
  unshipped display language (release checklist).
- 473-user-namespace-mutexes: **on a shared host (RDS) another user could hang the start for good or misguide
  it** - the configuration lock, the first-instance mark and the legacy-session mark were
  `Global\TandemCommander<Name>_<SID>` mutexes with an Everyone descriptor that any user could create first;
  the configuration read then waited without a bound. Now the three objects live in a private namespace bounded
  by the user's SID (boundary `TandemCommanderUser`, alias `TandemCommander`, descriptor user + SYSTEM;
  `SalUserCreateMutex` / `SalUserOpenMutex`, `salamdr6.cpp`), which only a token with that SID can create; the
  lock's wait asks Retry / Cancel after 20 s (`salcfglock.h`). After *Cancel* the session is read-only: a read
  made without the lock may have seen another copy's save half-done, so nothing of the configuration (core or
  plug-ins) is saved, the old configurations, the plug-in keys and the critical-shutdown backup are left, the
  settings import refuses, and a notice says so once (`IDS_CFGREADONLY`).
  - **Traps:** after *Cancel* the holder's "Save In Progress" mark is its running save, not damage (review 2:
    the root search renamed it to `.corrupted` / offered removal); `SaveConfig` clears a section before it
    writes it again, so a read without the lock can be half-empty and a later save wrote it back (review 3,
    probe row SAVEDROP 1/1/0); threads of one process stay serialized by a process-local critical section
    around the kernel mutex (review 1). Outside the namespace the first-instance mark fails closed (not first).
  - **Limits:** 0.6.0 and older running together with this version share neither the lock nor the marks; an
    elevated and a normal copy, and two sessions of one user, share the namespace (person checks). Without the
    user's SID no inter-process lock exists. A critical shutdown of a read-only session still enters the lock
    first, the import wizard refuses only at *Apply* (Inbox `read-only-session-after-the-lock-box-probe-rows-and-two`).
  - **Evidence:** from backlog item `global-mutex-squatting-hangs-start-on-shared-hosts`. Probe
    `mutexsquat_probe.ps1` before: LOADSAVE, FIRST, LEGACY, TIMEOUT fail (hung start, no TEMP question, saved to
    `0.1`), NSFOREIGN shows another user's SID refused (error 5) -> 13 / 0 (with SAVING, SAVEDROP, FALLBACK);
    saltests 658,000 / 0 (`TestCfgLock473`). Five refute-first reviews: 1-2 SHOULD fixed, 3 one MUST (the
    half-read save) fixed, 4 two SHOULD fixed, 5 only notes (Inbox).
- 474-regedt-registry-policy: **the Registry Editor plug-in (on by default) ignored the Windows policy
  `DisableRegistryTools`** (Group Policy *Prevent access to registry editing tools*) - where an administrator
  had closed registry tools, the plug-in still browsed, edited, searched and exported the registry. Now it
  reads the value from HKCU and HKLM `...\CurrentVersion\Policies\System` at every entry point and any
  non-zero value refuses with one box "Registry editing has been disabled by your administrator (the
  Windows policy DisableRegistryTools)": the `reg:` file system (`ChangePath` = no accessible path,
  `ListCurrentPath` silent), every FS operation, the plug-in menu (Find, New Key, New Value, Export), Export
  before and after its dialog (before an existing target is deleted), the Find window's search and Focus,
  Open Folder > Active Folder. Rule header-only `salregtoolspolicy.h` (REG_DWORD or 4-byte REG_BINARY;
  other forms ignored as absent); Debug seam `TC_PROBE_REGTOOLS_USER_KEY` / `_MACHINE_KEY` (scratch keys
  under HKCU).
  - **Traps:** the item's guess "2 = refuse only edits and imports" is not regedit's meaning - 1 and 2 both
    close regedit's window and differ only in `regedit /s`; the plug-in has no silent mode, so both refuse
    everything. A refused path change in a panel makes the core retry the old path on the same FS at once
    (`fileswn2.cpp`) - a second box; the FS instance now stays silent for 2 s after it told the user
    (`SalRegToolsRetryOfTold`). The core re-opens Change Directory after any refused typed path.
  - **Limits:** the real policy keys are a person check (a standard user cannot write them); a policy that
    arrives mid-session leaves a registry listing on screen until the next path change or refresh (each
    operation on it is refused); both panels in the registry at start give one box per panel. Found on the
    way: Export deletes an existing target before the export runs (Inbox
    `registry-editor-export-deletes-the-old-file-before-the-new`, severity 7, pre-existing).
  - **Evidence:** from backlog item `registry-editor-ignores-disableregistrytools`. Probe
    `regtools474_probe.ps1` main 5 / 11 (every blocked row opens the registry, Find, Export) -> 16 / 0
    (1 NOT DRIVEN); saltests 658,034 / 0 (`TestRegToolsPolicy474`; a reviewer's five mutants of the rule all
    caught). One refute-first review: no MUST, SHOULD (the enterprise analysis) fixed, a NOTE to the Inbox.
- 475-uniso-dmg-adc-bounds: **a crafted DMG image opened in the ISO plug-in (on by default) wrote past the
  ADC decoder's buffer** - an ADC-compressed (Apple Data Compression) block whose tokens produce more bytes
  than the block declares, or point back before its start, corrupted the program's heap (a crash, Debug:
  HEAP CORRUPTION at `dmg.cpp`); a truncated block was silently unpacked with heap memory in the file, and
  "Delete archive after unpacking" then deleted the image. Now every ADC token is checked against the
  input and the output before it is copied (header-only `saldmg.h`, `SalAdcDecode`: truncated, bad
  offset, overflow, short, trailing input all refused); the property list's range, the `mish` record's
  length and every block entry (sectors, image end, compressed sizes <= 64 / 128 MiB, input inside the
  file, a COPY block's output inside the file) are checked before anything is allocated
  (`SalDmgPlistRange`, `SalDmgMishBlockCount`, `SalDmgBlockValid`). A damaged block shows "Unpacking an
  ADC-compressed block failed. The disk image seems corrupted." (new `IDS_ERR_BF_ADC` 1081); a block that
  cannot be read (ADC, zlib, bzip2, a gap in the block table, a short COPY read) marks the listing
  incomplete (feature 328's mark), so a whole unpack keeps the image.
  - **Traps:** a decoder that tolerates trailing input accepts the item's own crafted block (a valid
    prefix, then unused bytes) - the strict rule (all input consumed exactly) refuses it. The format
    detection reads sector 0 four times, so a damaged sector-0 block shows four boxes (spec clarification).
    The plist was terminated with -1, so every `strstr` ran past the buffer. A bare `msbuild` without
    `OPENSAL_BUILD_DIR` builds into the source tree.
  - **Limits:** no real Apple DMG was available - a check with real ADC / zlib / bzip2 images is owed to a
    person (release checklist). The property list is capped at 128 MiB (about 2.4 million chunks); a
    crafted image can still make the cache hold 32 blocks of 64 MiB (2 GiB). The ISZ reader is unchanged
    (it shares `CBlockedFile` and gets the damaged-block mark).
  - **Evidence:** from backlog item `iso-plug-in-a-crafted-dmg-writes-past-the-adc-decoder-buffer`. Probe
    `dmg475_probe.ps1` main 19 / 15 (heap corruption, a crash, silent unpacks that deleted the image, memory
    boxes, 49 windows) -> 40 / 0 (20 rows; main's plug-in on this build 22 / 18); feature 403's probe
    16 / 0; saltests 658,123 / 0 (`TestDmgAdc475`, guard zones; 11 mutants of the rules all caught). Two
    refute-first reviews: review 1 no MUST, two SHOULDs fixed (an unreadable plain block, the COPY range);
    review 2 no MUST / SHOULD (fuzzing under AddressSanitizer, a mutant without the listing mark), a NOTE
    to the Inbox.
- 476-sftp-open-double-free: **a hostile SFTP server could make the SFTP plug-in (on by default) free one
  of its replies twice** - CVE-2026-66032 (GHSA-83r8-6c29-8gwr) in the vendored libssh2 1.11.1: `sftp_open()`
  freed a STATUS FX_OK answer to OPEN / OPENDIR, waited for the HANDLE into the same pointer, and when that
  wait failed with anything but EAGAIN / BUFFER_TOO_SMALL freed the stale pointer again (heap corruption
  chosen by the server, on listing a folder or opening, viewing, copying a file). Now upstream's one line
  (commit 5e477614, `data = NULL;`) is a recorded local patch of `sftp.c`; `src/common/dep/libssh2/readme.txt`
  lists it - and the local patches of feature 217, which it had missed.
  - **Traps:** "FX_OK, then the connection ends" (the advisory's example) does not reproduce on loopback: a
    pause lets the blocking session's wait answer EAGAIN first and re-enter on a path that frees once, no
    pause lets the transport fail while the STATUS is still read, and a reset (shutdown both + close) makes
    Windows drop the unread STATUS. The deterministic reproduction is FX_OK plus an invalid SFTP header in
    the same send (row `okbad`). Visual Studio's `vcvars64.bat` prints "'vswhere.exe' is not recognized" -
    not the harness scripts' lookup.
  - **Limits:** the library itself is still 1.11.1 (item `update-vendored-zlib-sqlite-libssh2`); after an
    FX_OK the real error is reported as SFTP_PROTOCOL and a second FX_OK waits out the timeout (Inbox).
  - **Evidence:** from backlog item `sftp-libssh2-frees-a-server-reply-twice-cve-2026-66032`. Regression
    `src/plugins/sftp/test/run_hostile_open.cmd` (vendored sources + tracking allocator, paramiko server)
    6 / 8 -> 8 / 8, negative control 6 / 8 (`okbad`: double free); feature 258's GUI probe 19 / 1 as at 279
    (DROPDIR2 superseded); the plug-in harness 265 / 0. Two refute-first reviews: no MUST / SHOULD; review
    1's NOTEs (harness headers, a temp folder) fixed, the rest to the Inbox.
- 477-sftp-view-cache-escape: **viewing (F3) an SFTP file whose name a hostile server chose wrote the file
  outside the disk cache** - a name such as `x\..\..\Startup\run.bat` (legal on a POSIX server, where only
  `/` is reserved) was joined to `%TEMP%\SALnnnn.tmp\` as it was: the server's content was written where it
  pointed, an existing file there overwritten and, when the cache released the entry, deleted. Now SFTP's
  `ViewFile` names the copy by the download rule `SanitizeLocalName` (made callable, `operats.h`;
  `x_.._.._Startup_run.bat`), and the core's disk cache refuses a name in the cache that is not one name
  (`salcachename.h` `SalCacheTmpNameIsOneComponentU8`: empty, `\`, `/`, `:`, only dots and spaces) in
  `CDiskCache::GetName` before it touches the disk and again in `CCacheDirData::GetName` - new internal code
  `DCGNE_INVALIDNAME`, the plug-in service shows its existing "Unable to put file to temporary directory."
  box, no new string.
  - **Traps:** a name starting with `.` is a hidden file to the SFTP plug-in and the default panel hides it -
    a probe must start the hostile name with a letter. The core's archive F3 / F4 never reach the refusal
    (F3 makes the name valid, F4 refuses an invalid one first with `IDS_UNABLETOEDITINVFILES`).
  - **Limits:** Undelete appends an NTFS stream name read from the volume after the cache's name
    (`fs2.cpp`), which the core cannot see - Inbox item `undelete-a-crafted-ntfs-stream-name-writes-outside-the-cache`.
  - **Evidence:** from backlog item `sftp-viewing-a-file-named-with-dotdot-writes-outside-cache`. Probe
    `sftp477_probe.ps1` (paramiko server `dotsftp.py`) 1 / 3 -> 4 / 0 rows (8 / 0 with the END rows);
    negative control with the SFTP cleaning removed: the core alone refuses, nothing written; saltests
    658,157 / 0 (`TestCacheTmpName477`, 34 checks; the rule off fails its 20 refusals). One refute-first
    review: no MUST; S2 (the probe passed on a refusal box alone) fixed, S1 (Undelete streams) to the Inbox.
- 478-gz-stored-name-escape: **unpacking a downloaded .gz could write its data anywhere the user can write** -
  the TAR plug-in named the data of a .gz by the "original name" its header stores, chosen by whoever made
  the file; only `:` was replaced, so `..\..\Startup\run.bat` was joined to the target and written two
  folders above it (Unpack with `*.*` and F5 of the listed member alike, no question). Tar and cpio member
  names kept `:` (an NTFS stream of another file), trailing dots and device names (`t.txt.`, `CON` - files
  Windows programs cannot open), `q?.txt` failed. Now the stored name keeps only its last component (after
  the last `/` or `\`, taken after decoding - in a DBCS code page `\` can be a trail byte) made safe by
  `SalArcCleanItemName`; an empty / `.` / `..` last part takes the archive's own name (also made safe -
  `..gz` gave `.`); every component of every member and link name is made safe after the `..`
  normalization (`salarcname.h` `SalArcCleanPathComponentsU8`, `SalArcStoredFileNameU8`), so listing,
  matching, links and extraction read one name (`c:x.txt` -> `c_x.txt`, a link to it still resolves).
  - **Traps:** the cleaning's `_` before device-name folders let a plain ustar name exceed the listing's
    folder bound, which ustar names skipped (their fields kept them short) - the whole archive failed to
    open (review 1); a name the cleaning made longer now takes 306's bound like a PAX name. A saltests
    variable named `small` is a Windows header macro.
  - **Limits:** two stored names that clean to the same name meet the Overwrite question; a hard link to
    the first of them takes the latest (Inbox `tar-hard-link-to-name-clashing-after-cleaning-copies-other`);
    a stored name over 64 KiB with a short last part after `\` is still refused as too long (Inbox
    `gz-stored-name-over-64k-with-short-last-part-refused`); the over-255 refusal of 260 is unchanged (open
    decision `a-gz-file-whose-stored-name-is-too-long-for-windows-refuse`).
  - **Evidence:** from backlog item `tar-a-gz-stored-name-with-dotdot-is-extracted-outside-target`. Probe
    `name478_probe.ps1` 10 FAIL / 2 PASS RUN rows -> 16 / 0 (32 / 0 with the END rows; negative control with
    the rule off: the same 10 fail); regression probes 306, 308, 309, 310, 321 x 2, 325, 393, 396 all 0 FAIL;
    saltests 658,213 / 0 (`TestArcNames478`, a sweep of 1,111,110 names; rule off: 32 fail). Two refute-first
    reviews: review 1 no MUST, SHOULD-1 and two NOTEs fixed; review 2 two severity-1 NOTEs to the Inbox.
- 479-uncab-dotdot-name: **unpacking a downloaded .cab could write files anywhere the user can write** - the
  UnCAB plug-in (on by default) joined a member's stored name to the target as it was: `..\..\esc.txt` was
  written two folders above the target (Unpack and F5 alike, no question), `a.txt:s` wrote an NTFS stream,
  `CON` / `t.txt.` created files Windows programs cannot open, `C:\x` failed with an error box. Now every
  member name is made safe by 087's `SalArcCleanItemPath` once, where the notify callback decodes it
  (`CabMemberNameToU8`), so the listing, the selection matching and the extraction read one name
  (`sub\..\..\up.txt` -> `sub\up.txt`, `a.txt:s` -> `a.txt_s`, `CON` -> `_CON`); buffers that hold a listed
  name take the cleaning's growth (`U8_MAX_CAB_ITEM`). A cabinet header naming its next cabinet - or a
  non-empty next disk label - otherwise than by a plain name (no `\` `/` `:`, not only dots / spaces, in
  the code-page and the UTF-8 reading) is refused as a whole with a message (`IDS_UNSAFENEXTCAB`), at every
  `fdintCABINET_INFO` and again at `fdintNEXT_CABINET` (`cabname.h` `CabNextNamesAccepted`).
  - **Traps:** measured, `..\evil.cab` as the next cabinet was not even read at HEAD (`Open` uses the `\\?\`
    form, which keeps `..`) - the user saw "Unable to create or open file" + "Cabinet not found."; `Error()`
    appends the system text of the last error - `SetLastError(ERROR_SUCCESS)` before it; makecab writes an
    empty next-disk label for an empty template - a "non-empty" rule refused valid sets (review 1 MUST); a
    probe focusing the cabinet with `Home, End` unpacked the *last* volume of a set (`Home, Down` now).
  - **Limits:** a free-text disk label with `:` or `/` (`Setup: Disk 1`) still refuses a valid set, as the
    item asked (decision `uncab-should-the-next-disk-label-of-a-cabinet-header-be`, recommendation: check
    only the cabinet name); two names cleaning to one meet the Overwrite question; a later volume refusing
    leaves the earlier volumes' files extracted; `CabPathToWExtAlloc` still decodes the whole joined path in
    the code page for a code-page next name (Inbox `uncab-a-code-page-next-cabinet-name-makes-the-whole-cabinet`).
  - **Evidence:** from backlog item `uncab-a-member-named-with-dotdot-is-extracted-outside-target`
    (analysis 2026_12_13 TC-SEC-002). Probe `cab479_probe.ps1` (fixture `mkcab479.py` + makecab sets) 9 FAIL
    -> 28 PASS / 0 FAIL; regression 381 18 / 0; saltests 658,275 / 0 (`TestCabNames479`, a
    `GetFullPathNameA` oracle over 1,554 names; rule off: 21 failed). Two refute-first reviews: review 1
    MUST (empty disk label) fixed + rows MKNODISK-UNP / -OPEN, SHOULD (disk label) -> decision item and the
    message names the disk; review 2 no MUST (its 5 extra rows: 0 fail, 14 fail on the old plug-in), SHOULD
    spec / contract text fixed, a severity-2 NOTE to the Inbox.
- 480-zip-unshrink-bounds: **opening a crafted old ZIP could crash or hang the program, or write outside the
  decoder's memory** - the ZIP plug-in (on by default) decoded Shrink (method 1, PKZIP 1.x) members with
  Info-ZIP 5.20's `unshrink.c` without its later bounds checks: a code size raised past 13 bits read before
  the slide window, a self-linked or looping parent chain wrote 256 KiB below it and crashed (Unpack, Copy,
  and an archive whose other members were fine), a full dictionary looped for ever or wrote a `short` 4 KiB
  before it. Now the decoder is the header-only `src/common/salunshrink.h` (`SalUnshrink`, `int` codes,
  tables in the slide window) with five refusals - code size above 13, a code out of the table, a chain
  longer than the stack, a chain through a cleared node (or KwKwK of the escape code), a new code with no
  free slot - and a refused member shows the existing *Error in compressed data* box (Skip / Skip all /
  Cancel); the partial file is deleted as for other data errors. Valid streams decode as 5.20 did
  (full-range partial clear, unknown escapes ignored, escape at the end ends the stream).
  - **Traps:** the old decoder's hang made the measurement harness need one process per case; a "full"
    case only showed the write when a free-looking `short` was planted before the window; Debug plug-ins use
    `/RTCc`, so every narrowing cast is masked; `small` is a Windows macro (fixture source); mutant M6
    (escape at the end not ending) survived until a 13-bit fixture with padding bits set was added.
  - **Limits:** a full dictionary is refused although 7-Zip accepts it (7-Zip stops adding codes; the item
    and Info-ZIP 6.0 refuse) - PKZIP clears before the table fills, so no real archive should hit it; only
    the run's own encoder streams (confirmed by `7z t`) and a reviewer's orphan-making encoder were tested,
    real PKZIP 1.x archives are a release check. The mutation pass over Explode / Reduce / Inflate found
    Explode reading the heap behind its 16 KiB input buffer when an Implode member's data ends early
    (severity 7, Inbox `zip-a-crafted-implode-member-makes-the-decoder-read-past-its`).
  - **Evidence:** from backlog item `zip-a-crafted-shrink-member-writes-outside-decoder-buffers` (analysis
    2026_12_13 TC-SEC-004 / TC-SEC-046). Probe `zip480_probe.ps1` 8 PASS / 10 FAIL (3 crashes, 2 hangs) on
    main's plug-in -> 18 / 0; saltests 658,330 / 0 (`TestUnshrink480`, 55 checks, a 5.20 copy that throws
    on every out-of-table index, guard zones, 10,000-stream campaign); mutants 10 / 10; timing new/old
    0.86-1.02; `mutate480` ASan harness. One refute-first review: no MUST, SHOULD (doubled BOM) fixed.
- 481-zip-dotdot-member-names: **unpacking a crafted ZIP wrote files outside the chosen folder** - the ZIP
  plug-in (on by default) kept `..` and `.` components, trailing dots and device names in member names
  (`CZipCommon::ProcessName`), so Alt+F9 or a Copy out of the panel of `../../x` created the file two folders
  above the target (the core resolves the climb when it canonicalizes), `sub/./a` stopped the unpacking and
  `CON` / `trail.` became files Explorer cannot handle. Now `ProcessName`'s text pass lives in
  `src/common/salzipname.h` (`SalZipCleanMemberName` = the old pass verbatim + 087's `SalArcCleanItemPath`),
  so listing, F3, unpack, test, delete and add all use the cleaned name the panel shows (`_CON`, `trail_`,
  `x\escape3.txt`); `ExtractSingleFile` checks the joined path again (`SalZipMemberPathIsSafe`) and refuses
  one that is not clean with the existing "Incorrect data format." box - nothing written.
  - **Traps:** the cleaned name can be longer than the stored one (a `_` per device name), so all seven
    `ProcessName` buffers became `ZIP_NAME_BUFFER_SIZE` (3 x 64 KiB: the name + the function's scratch, no
    allocation, never cut); identity is by the member's central-directory index (`ItemNumber`,
    `LocHeaderOffs`), so two names cleaning to one stay apart for delete and extract; adding a file of a
    cleaned name asks per member (110) - `CON` is replaced by `_CON` only after Yes. The first negative
    control stopped at `sub\.` before the device-name rows (review 1) - row UNP-WINNAMES added.
  - **Limits:** a folder entry of dots only (`./`) becomes a folder `_` (087's rule); a member `a/..` becomes a
    file `a` that can meet a folder `a` (inside the target only); the pre-481 cut of a legacy name growing
    past 64 KiB in UTF-8 stays; the self-extractor stub (`selfextr/extract.cpp`) keeps `..` but is not built
    or shipped.
  - **Evidence:** from backlog item `zip-a-member-named-with-dotdot-is-extracted-outside-target` (analysis
    2026_12_13 TC-SEC-001). Probe `zip481_probe.ps1` on main's plug-in 10 PASS / 4 FAIL (3 files written
    outside, `CON` / `trail.` created, `_CON` stored beside `CON`) -> 14 / 0; a mutant with only the join
    check writes nothing outside either; saltests 658,417 / 0 (`TestZipNames481`, 87 checks, a verbatim copy
    of the old pass, 200,000 random names); opening 100,000 members +4% (Debug). Two refute-first reviews:
    no MUST, no SHOULD; a severity-1 probe row to Inbox.
- 482-dbf-record-bounds: **F3 on a crafted `.dbf` showed program memory, crashed or hung the DB Viewer** - the DBF
  reader (`cDBF`, `dbviewer/dbflib/dbflib.cpp`, plug-in on by default) laid the fields out by summing their
  declared lengths and never compared them with the record size, so `GetCellText` read past the one-record
  buffer (a 65,535-byte FoxPro character field, a date or currency declared 1 byte, a record size of 0), and a
  header length below the fixed header wrapped the field count to 0xFFFFFFFF (a 206 GB allocation: the viewer
  hung). Now the open refuses (`DBFE_NOT_XBASE`) a record size of 0, a header length below header + terminator
  (33 / Visual dBase 7 69) before counting, and any field whose position + max(declared length, the bytes
  `GetCellText` reads for its type) passes the record - for dBase II, the dBase III family and Visual dBase 7;
  the rule is `src/common/saldbflayout.h` (`SalDbfFieldFits`, `SalDbfFieldReadBytes`), `GetCellText` checks it
  again (empty cell). The dead `cDBF::GetMemoField` (unbounded copy, `*dataSize--`) and the `.dbt` / `.fpt`
  lookup only it used are removed.
  - **Traps:** a file the DBF reader refuses is not shown with "unrecognized database format": `CDatabase::Open`
    falls back to the CSV reader (as for every non-DBF file) and shows the bytes as text - the first probe
    expected the box; the probe judges by the Properties dialog ("Record size" only for a DBF). A read width
    and a declared length both have to fit (a date declared 1 byte reads 8). `SalDbfFieldReadBytes` must change
    with `GetCellText`.
  - **Limits:** a dBase II file with record size 0 and no fields now shows as CSV text instead of an empty
    table; `GetRecord`'s 32-bit seek offset wraps past 4 GB (wrong rows, no memory hazard); the CSV reader is
    not covered.
  - **Evidence:** from backlog item `db-viewer-reads-past-a-dbf-record-when-field-lengths-exceed` (analysis
    2026_12_13 TC-SEC-018). ASan harness over the plug-in's `dbflib.cpp` (`probe/harness.cpp`): main 7
    heap-buffer-overflows + 2 huge allocations of 9 crafted files -> 9 refused, 4 controls byte-identical.
    Probe `dbv482_probe.ps1` main's plug-in 17 PASS / 9 FAIL (7 opened as DBF, 2 hangs) -> 26 / 0; saltests
    658,487 / 0 (`TestDbfLayout482`, 70 checks, 22,500-case brute force). One refute-first review: no MUST,
    no SHOULD; severity-1 format notes to Inbox.
- 483-git-hook-name-case: **a repository with a hook named `Post-Checkout` or `PRE-COMMIT.EXE` opened in the
  Git Client without the trust question** - `SalGitIsHookFile` (`src/common/salgitrules.h`) compared the
  hooks-folder name case-sensitively with Git's lower-case hook names, but Git for Windows runs such a file as
  the hook (NTFS ignores case), so a repository handed over with its `.git` folder opened trusted and the hook
  ran at the next Switch, Commit or Pull. Now the name is folded ASCII-only (`SalGitLower`) before the
  `.sample` and hook-name tests; the finding keeps the on-disk name (the question lists `Hook: Post-Checkout`).
  Rider: `merge.guitool`, `diff.guitool`, `mergetool.guiDefault` are trust findings.
  - **Traps:** on NTFS `pre-commit.SAMPLE` written beside `git init`'s `pre-commit.sample` is the same file
    (the probe uses `post-checkout.SAMPLE`); a probe variable `$rows` overwrites the 098 library's
    `$script:Rows` (PowerShell names ignore case); the 098 library's right-panel default folder must be set
    (`$StartDir`) or an error box blocks the Git window.
  - **Limits:** non-ASCII look-alikes are not folded (NTFS does not fold them; Git did not run them); a
    repository already trusted with a rider key or a `*.SAMPLE` file beside other findings is asked once
    more, one whose only finding was a `*.SAMPLE` file opens without a question.
  - **Evidence:** from backlog item `git-client-trust-scan-misses-a-hook-named-in-another-case` (analysis
    2026_12_13 TC-SEC-008). Probe `probe483.ps1` main's plug-in 4 PASS / 3 FAIL (Post-Checkout and
    PRE-COMMIT.EXE opened without a question, post-checkout.SAMPLE asked) -> 7 / 0; saltests 658,517 / 0
    (`TestGitHookCase483`, 30 checks, 16 fail at main's rule). One refute-first review: no MUST, no SHOULD;
    severity-1 notes to Inbox.
- 484-uniso-isz-header: **opening a crafted ISZ image (the ISO plug-in, on by default) ended the program** -
  `CISZFile::CISZFile` took the header's sector size, chunk-pointer width, chunk count and chunk size
  unchecked: a sector size of 0 divided by zero, count x width overflowed the 32-bit pointer-table size (a
  254-byte table read gigabytes past its end), a width of 0 read before the table and one above 4 shifted by
  32 bits; a failed table allocation freed the block table but kept its pointer (use after free, double
  free). Now the header-only rule `src/common/salisz.h` (`SalIszGeometryValid`) checks before anything is
  allocated: sector size > 0 dividing the chunk size, chunk size 1 .. 64 MiB, width 1-4, count 1 .. 2^26, the
  pointer table inside the file (64-bit), the image ending in the last chunk; a zlib / bzip2 chunk stored with
  more than 128 MiB is refused (`SalIszChunkValid`); every refusal is the existing "does not contain a valid
  ISZ header" box and leaves `pBlocks` NULL. Rider (review 1): `CBlockedFile::LoadBlock` searched the block
  table linearly for every chunk - ISZ blocks now use a binary search (`SalSortedBlockFind`, `bBlocksSorted`;
  DMG keeps the linear one).
  - **Traps:** a generator that pads the last chunk to the full chunk size makes even valid zlib / bzip2
    images fail on main (the last chunk must inflate to exactly its shorter size); a saltests run that holds
    `saltests.exe` open makes the next build keep the old binary (LNK1168) - the check count proves the new
    tests ran; the in-place mutant script needs minutes per mutant and, stopped at the tool's limit, left a
    mutant in the header - mutants now compile the tests alone under %TEMP% (`mutants484_fast.py`).
  - **Limits:** valid images come only from the run's own generator - a check with real UltraISO images is
    owed to a person (release checklist); a header whose total sectors do not end in the last chunk (main
    opened truncated images or extra chunks) is refused; 2^26 chunks of width 1 (a 64 MiB file) still make a
    2.5 GiB block table; a chunk whose data lies past the end of the file fails only when it is read.
  - **Evidence:** from backlog item `iso-plug-in-a-crafted-isz-header-crashes-the-program-on-open` (analysis
    2026_12_13 SEC-07 / TC-SEC-016). Probe `isz484_probe.ps1` main 20 / 12 (C-SECT0 and C-OVERFLOW ended the
    program with a bug report, 8 more crafted headers opened) -> 34 / 0 (17 rows; V-MANY 48.5 s -> 8.3 s);
    feature 475's DMG probe 40 / 0; saltests 658,591 / 0 (`TestIszGeometry484`, 74 checks; 20 of 23 mutants
    caught, 3 equivalent). Two refute-first reviews: review 1 no MUST, two SHOULDs fixed (clang-format, the
    person check) and the linear lookup fixed; review 2 no MUST / SHOULD.
- 485-pictview-libexif-update: **PictView's Exif window ran a 2010 copy of libexif (0.6.20 plus a few
  2010-11 commits, none of the CVE fixes since 0.6.21 in 2012)** - a crafted photo's Exif block (60
  RATIONAL components, an unterminated XPTitle, a Nikon lens record with zero denominators) overflowed
  a stack buffer, read past a heap buffer or divided by zero inside the program's process (the 0.6.0
  release: the program ended or showed a bug report). Now upstream libexif 0.6.26 (tag v0.6.26,
  b2edc5a8, 2026-04-14; three more CVEs fixed than 0.6.25), vendored as released (commit bb40cdd1)
  plus three local patches listed in `libexif/VENDORED.md` (TranslateText, the 142 wide loader,
  crtdbg); EXIF.DLL version 9, exports unchanged.
  - **Traps:** the new library lists more Canon array values, so the stored Exif highlight numbers
    (tag + 0x5678, + 0x1000 per repeated value) moved to other entries (TITLE 88 / LOST 12 over the
    91 sample photos) - the pure rule `src/common/salexifnoteid.h` (`SalExifNoteNumber`) keeps the
    0.6.20 counter over the values 0.6.20 titled (its Canon tables copied) and gives new-only values
    `0x40000000 | tag << 13 | position`; review 1 found the first range (0x80000000) lost after a
    restart: PictView reads the stored numbers with `_ttoi`, which clamps above INT_MAX - every
    number stays below 2^31. The 132 IFD1 guard is upstream since 0.6.21 (pristine 0.6.20 crashes on
    an IFD offset near 4 GB, 0.6.26 not). `config.h` has no include guard: a file that restores a
    warning after it must do so after `i18n.h` too. `sed -i` turns a CRLF file into LF.
  - **Limits:** a few entries change: `Gamma` in IFD 0 is no longer listed (Exif 2.3 puts it in the
    Exif IFD), Canon entries with an invalid format are rejected, some titles / values read
    differently (F-Number, Exif version 2.32, shutter speed rounding); crafted Canon maker notes
    with one tag in several entries can still number a highlight wrongly (Inbox item
    `pictview-exif-highlights-crafted-canon-maker-notes-can-give`); the Apple maker note is not
    vendored (disabled upstream).
  - **Evidence:** from backlog item `pictview-exif-library-is-libexif-0-6-20-without-later-fixes`
    (analysis 2026_12_13). ASan harness `probe/exif_asan_harness.c`: crafted inputs PASS 4 / CRASH 6
    -> 10 / 0; mutation fuzzing over 91 real photos: crash at iteration 1033 -> 1,000,000 mutants
    without a crash; listing comparison 3,566 of 3,613 entries identical, every difference
    explained. GUI probe `pv485_probe.ps1` 0.6.0's EXIF.DLL 4 / 4 -> 8 / 0; 132's thumbnail probe
    20 / 0 (with the 142 wide-name rows), 267's probe 80 / 0; saltests 658,900 / 0
    (`TestExifNoteId485`). Two refute-first reviews: review 1 one MUST (the highlight range, fixed)
    and a warning-scope NOTE (fixed); review 2 no MUST, one SHOULD (the pragma placement, fixed).
- 486-regedt-export-safe-replace: **the Registry Editor's Export deleted an existing `.reg` file before the
  new export ran** - after *Yes* to "replace?", any failure (the key deleted meanwhile, a folder that
  allows deleting but not creating files, a key name holding `"`, the whole registry for an
  administrator with UAC: `regedit.exe` failed to start with 740) left the user with no file at all.
  Now the export goes into a reserved `tcrXXXX.tmp` in the target's folder (`SalCreateTempNextToW`),
  `reg.exe ... /y` may overwrite only that file, success is exit code 0 and a non-empty file, and only
  then `SalReplaceWithTempW` (105) puts it in place - a file symbolic link is followed (399); a failure
  keeps the old file and says so; the export kept under its temporary name is named
  (`IDS_EXPORTLEFTAT`, `%ls`). On the way: the key argument escaped by the CommandLineToArgvW rules,
  `regedit.exe` started with `__COMPAT_LAYER=RunAsInvoker` (the whole-registry export works without
  elevation, what the user can read), a missing tool folder or a command line over 32,766 characters
  refused, explicit error codes (no stale system text), the target used as its full path
  (`GetFullPathNameW`) for the question, the replace and the panel refresh. Rules header-only
  `src/common/salregexport.h`.
  - **Traps:** `reg.exe EXPORT` onto an existing file without `/y` waits at a prompt on its hidden
    console for ever; `regedit.exe` ends with 0 also when it wrote nothing (a missing key) - the size
    decides; the temporary file is made in the folder up to the last backslash, so a typed
    `C:/.../x.reg` must become a full path first (review 1), and the existence check must use that
    same full path (a trailing dot or space, review 2); a UTF-8 `%s` insert in a code-page template
    garbles a non-ASCII path - `%ls` (129). The probe must treat a main window blocked in the export's
    wait as busy (the wait window does not show on the hidden desktop).
  - **Limits:** a tool that ends with 0 after a partial write (a full disk) would still replace the
    target (not measured); a target path near 259 characters with a short name is refused safely
    (the temporary name is longer); the link path and the kept-export message are not driven (a
    release-checklist line; reading). Review-3 notes in Inbox
    `registry-editor-export-small-leftovers-of-review-486-link`.
  - **Evidence:** from backlog item `registry-editor-export-deletes-the-old-file-before-the-new`. Probe
    `regexport486_probe.ps1` main 4 / 4 (every failing row lost the file) -> 12 / 0 (new rows SLASH,
    DOT, UNICODE from the reviews); saltests 659,014 / 0 (`TestRegExport486`, mutants of the quoting
    and the success rule caught). Three refute-first reviews: 1 one SHOULD (forward slashes, fixed),
    2 one SHOULD (`%ls`, fixed) and two NOTEs (fixed), 3 four NOTEs of severity 1-3 (Inbox).
- 487-sftp-hostkey-approval: **after the user approved an unknown or changed SFTP host key, the next
  round of the same connect accepted any key** - the plug-in's connect is a series of new connections
  (the host-key question, passphrase retries, the password fallback), and *Trust* / *Connect Once* set a
  plain flag (`TrustHostKeyOnce`) under which `EvaluateHostKey` accepted every key the trust store did not
  hold: a man-in-the-middle could relay the first round to the real server (the user checks the genuine
  fingerprint) and present its own key in the round that sends the password. Now the approval is the
  exact key: the whole base64 blob, the host and the port (`src/common/salsshhostkey.h`
  `SalSshHostKeyApprovalCovers`, header-only); any other key brings the question back in the warning
  variant ("HOST KEY HAS CHANGED") with the approved fingerprint as the previous one, a log line names
  both, and nothing is sent on that connection; an approval lasts one `Connect`. *Trust* stores the whole
  heap blob, no longer the dialog's 4096-character copy (severity 2 on the way, unreachable with the
  accepted key types).
  - **Traps:** the warning text holds two fingerprints - a probe that reads the first one sees the stored /
    approved key, not the presented one. The test server must count SSH connections only after it is
    ready: a TCP readiness check of the port takes "connection 1" (key A) itself.
  - **Limits:** after *Once* the warning says "Stored fingerprint" for a key that was never stored (Inbox
    `sftp-key-changed-after-once-shown-as-stored-fingerprint`); the key-authentication rounds are covered
    by the same check but not driven by a probe (Inbox `sftp-host-key-probe-drives-no-key-authentication-rounds`).
  - **Evidence:** from backlog item `sftp-an-accepted-host-key-is-not-the-key-the-retry-checks` (analysis
    2026-12-13, Codex SEC-02 / Antigravity TC-SEC-009). Probe `sftp487_probe.ps1` (paramiko server
    `swapsftp.py`: key A, then key B) 7 / 3 (the password reached B after Once and after Trust) -> 10 / 0;
    negative control with the rule weakened to the flag 7 / 3; 477's probe 8 / 0; saltests 659,028 / 0
    (`TestSshHostKey487`, 14 checks; the weakened rule fails 3). One refute-first review: no MUST / SHOULD,
    NOTEs of severity 1-3 to the Inbox.
- 488-rpm-cpio-bounds: **F3 on a crafted `.rpm` crashed or hung the program or showed program memory, and
  opening a crafted `.cpio` / `.rpm` crashed it** - the TAR plug-in (on by default, viewer registered for
  `*.rpm`) allocated an RPM header's index and data section by the sizes in the file (0xFFFFFFFF entries:
  a 64 GB request, the program hung) and printed every index entry at the offset and count the file gave
  (an access violation, or heap bytes - guard bytes, a `C:\WINDOWS\system32` path - in the dump); a cpio
  member stored with name size 0 (newc, odc, binary, also an rpm payload) read the byte 4 GB past its
  buffer. Now a header beyond rpm's own limits (0xFFFF entries, 0x0FFFFFFF bytes) or larger than the rest
  of the file is refused before allocating ("Corrupted file header record."); an entry whose data is not
  wholly in the section prints `damaged entry - its data lies outside the header section`; all entries of
  a header together read at most 2 x the section + 64 KB to be checked and printed (`not shown - ...`
  past it); a cpio name size of 0 is refused like one above 10000 and the name is copied by its length -
  rules in header-only `src/common/salrpmbounds.h` (`SalRpmHeaderSizesFit`, `SalRpmEntryFits`,
  `SalRpmCheckEntry`, `SalCpioNameSizeValid`). The `.Z` reader clears its whole prefix table at start
  (the entries made since the last clear on a CLEAR code) and refuses fewer than 9 bits per code.
  - **On the way:** an I18N string (the package summary) printed as one hex byte - now as text; a second
    "Error reading" box after a failed signature dropped; a header ending near the 32 KB read buffer's
    end left too few payload bytes (debug assertion, payload not recognised) - the buffer is topped up;
    a main header right after a signature ending at the buffer's end was "not an RPM archive" - read
    through `FReadBlock`.
  - **Traps:** a budget that limits printing does not limit scanning (review 2: 65,000 NUL-less strings
    over 4 MB hung the viewer) - the check itself is budgeted; overlapping entries made a 2 MB package dump
    196 GB (review 1); the binary cpio is recognised only with 10,240-byte padding (fixture).
  - **Limits:** the dump prints up to about 25 characters per section byte (an empty string of an array),
    so a well-formed huge header still makes a large temporary dump; a leak when the signature padding is
    cut off (Inbox `tar-the-rpm-viewer-leaks-its-header-buffers-when-the`).
  - **Evidence:** from backlog item `tar-a-crafted-rpm-or-an-empty-cpio-name-reads-out-of-bounds`
    (analysis 2026_12_13 TC-SEC-017, TC-SEC-056). Probe `rpm488_probe.ps1` (fixtures `mkrpm488.py`) main
    18 / 32 and 4 / 4 (8 crashes, 3 hangs, 5 heap dumps) -> 66 / 0; main's plug-in on the rows added
    later fails them; 393 28 / 0, 395 46 / 0; saltests 659,116 / 0 (`TestRpmBounds488`, brute force
    over guarded sections, six mutants caught). Three refute-first reviews: 1 one SHOULD (dump budget,
    fixed), 2 one SHOULD (scan budget, fixed) and NOTEs (fixed), 3 NOTEs of severity 1-3 only (one to the
    Inbox).
- 489-undelete-disk-structures: **opening a crafted or damaged disk image (or volume) in Undelete crashed,
  killed or hung the program** - the NTFS, FAT and exFAT parsers trusted the boot sector, MFT records,
  attributes, data runs, LZNT1 units, FAT chains and exFAT directory entries (measured at a46564b5: 12
  crashes or process deaths, 7 hangs over 32 images). Now a boot sector outside its rules is refused with
  the existing "Unrecognized volume type" message, a bad MFT record 0 with "first record is damaged",
  any other bad record, attribute or run is skipped and the rest lists; FAT / exFAT chains go by their
  distinct length (Brent, no memory) and end at the first repeated cluster; LZNT1 decompresses inside both
  buffers; exFAT directories are scanned inside their buffer, cycles found by the path, depth 200; a
  listing reads at most 8 x the clusters the image or volume really holds of directory clusters
  (`CVolume::MediaBytes`: the image's size or `IOCTL_DISK_GET_LENGTH_INFO`); NTFS `Mark` is iterative -
  rules in header-only `src/common/salundeletedisk.h`.
  - **On the way:** buffers of 256 KB smaller than a cluster (exFAT allows 32 MB) overflowed or never
    advanced; 32-bit sector arithmetic over 2 TB; leaks of the first MFT record on a refusal; a `delete`
    of a `new[]` array.
  - **Traps:** every per-directory read count hid a deleted folder's real path behind the copies renames
    and moves leave (reviews 4-6: three images that main lists correctly failed in turn) - exFAT counts
    nothing now, only the medium-bound budget ends growth; the budget must come from what the image holds,
    not the boot sector's claim (review 5: a 10 MB image claiming 2^30 clusters hung); a refusal of a
    healthy image passed the probe until the images whose content is checked had to list.
  - **Limits:** FAT still counts 8 reads per directory and a deep tree of rename copies can meet the exFAT
    budget - the real path of a deleted folder can be empty there (Inbox
    `undelete-hides-a-deleted-folder-behind-rename-copies`); exFAT encodes a file's whole FAT chain
    (Inbox `undelete-exfat-walks-a-whole-fat-chain-for-every-file`); the NTFS MFT and bitmap are sized
    by the boot sector (Inbox `undelete-sizes-the-ntfs-mft-and-bitmap-by-the-boot-sector`). Raw volumes
    were not driven (admin rights; the same parsers).
  - **Evidence:** from backlog item `undelete-trusts-on-disk-ntfs-fat-and-exfat-structures`. Probe
    `undel489_probe.ps1` (fixtures `make_images489.py`, 42 images) before 12 crashes / 7 hangs -> PASS
    124 rows (the 17 exFAT images rerun 48 / 0 after a probe fix), NOT DRIVEN 2; saltests 659,322 / 0
    (`TestUndeleteDisk489`, guard-page tests of the attribute and LZNT1 parsers). Seven refute-first
    reviews: 1 MUST (exFAT scan past the buffer), 2 MUST (LZNT1 unit end) + SHOULD, 3 SHOULD (quadratic
    reads, Mark lattice), 4 SHOULD (renamed directories hidden), 5 MUST (budget by the boot sector) +
    SHOULD, 6 SHOULD (any read count hides copies), 7 severity 1-3 only (two Inbox items; one more from review 1).
- 490-zip-implode-input-end: **unpacking a crafted or truncated old ZIP crashed the program or wrote its
  memory into the extracted file** - when an Implode (method 6, PKZIP 1.x) member's data ended before its
  declared size, the ZIP plug-in (on by default) kept reading the heap behind its 16 KiB input buffer until
  it had produced that size (Unpack / Copy: access violation; until then heap contents decoded into the
  file). The refill routines (`Refill`, `VerifyRefill`, `InflateBufferRefill`) reported the end or an
  error but left `NextByte` at the end of the buffer, and `NextByte()` reads on after a refill without
  looking. Now every non-data refill path calls `InputAtEnd`: the input points at 4 read-only zero bytes;
  Inflate / Unreduce / Unshrink stop at the first error as before, Explode's `NEEDBITS` stops when its
  look-ahead uses the zeros up (a valid stream needs at most 1-2 bytes), and the member shows the existing
  *Error in compressed data* box (partial file deleted).
  - **On the way:** a *valid* Implode stream ending exactly on the 16 KiB boundary read one byte behind the
    buffer for its look-ahead; Deflate cut there did too; a refused Implode tree description (`get_tree`
    4 with no input error) dropped the member silently - now the data-error box (review 1, severity 4).
  - **Traps:** the decoder legitimately looks ahead past the last byte (9-bit look-up, shorter last code) -
    treating `IDS_EOF` as an error at once refuses valid members (a 1-byte zero block fails the boundary
    member); the harness corpus was built from `explode.cpp` / `inflate.cpp` themselves, so editing them
    changed the corpus - the sample texts are pinned to 7ec78f9c with `git show`.
  - **Limits:** only streams of the run's own encoder (`mkimplode490.py`, confirmed by `7z t`) were tested -
    a real PKZIP archive with imploded members is a release check; the read-error and AES MAC paths of
    `Refill` are changed by inspection (no injection seam).
  - **Evidence:** from backlog item `zip-a-crafted-implode-member-makes-the-decoder-read-past-its` (measure:480).
    ASan harness `mutate490` (from 480's `mutate480`) before 51 explode + 1 valid + 3 cut findings -> 0
    (300 and 2,000 per family), unreduce / inflate results identical before and after; negative control
    (zero block without the Explode check: 96 cases decode 62 MB of zeros); probe `zip490_probe.ps1`
    PASS 4 / FAIL 6 (3 crashes) -> 12 / 0 (BADTREE row added by review 1). Two refute-first reviews: no MUST,
    no SHOULD (notes on the contract wording, the tree refusal fixed).
- 491-undelete-stream-names: **viewing (F3) or restoring a deleted file from a crafted disk image could write
  one of its NTFS streams anywhere above the chosen folder** - Undelete writes each named stream to
  `<target>:<name>` with the name read from the image as it is: a stream named `\..\..\x` was written two
  folders up from the disk-cache copy on F3 (into `%TEMP%`) and from the restore target on Copy / Move, `/`
  did the same, `:$DATA` named the file's own data (a false "overwrite?" question, the file's other streams
  lost). Now every named stream is decided before anything of the file is written (`CopyFile`): a name that
  is empty or holds `\`, `/` or `:` (`SalUndeleteStreamNameUsableU8`, header-only `salundeletedisk.h`)
  gets the core's Skip / Skip all / Cancel box ("The name of this stream is not valid on Windows, so the
  stream cannot be recovered.", new string, 8 languages) - Skip keeps the file's own data and its other
  streams, Cancel writes nothing of the file, a record left with no stream writes nothing and F3 opens no
  viewer; the encrypted-file (EFS raw) route leaves the same names out.
  - **On the way:** the module's Skip / Skip all / Cancel boxes loaded their text through the code page
    into a UTF-8 box (letters outside the system code page lost) - now UTF-8 (`LoadStrU8`, also the old
    "Target path is too long").
  - **Traps:** a name only of dots and spaces is NOT trimmed - every write opens the extended-length form
    (`SalPathToWExtAlloc` collapses only whole `.` / `..` components), so `<file>:.. ` stays a stream and
    NTFS stores such names; the first rule copied feature 477's one-name check and refused them, losing
    real streams (review 1).
  - **Limits:** a crafted deleted file or folder *name* still restores outside the target (F3 is refused
    by 477) - Inbox `undelete-a-crafted-deleted-file-or-folder-name-restores`; the file's own progress bar
    stops short of 100% after a skip - Inbox `undelete-the-file-progress-stops-short-of-100-when-a-stream`;
    EFS and raw volumes not driven (an EFS certificate, admin rights; the same `CopyFile` route).
  - **Evidence:** from backlog item `undelete-a-crafted-ntfs-stream-name-writes-outside-the-cache`
    (review:477). Probe `undel491_probe.ps1` (NTFS images by `make_images491.py` on 489's writer) before
    19 / 13 FAIL -> 54 / 0 (cases bs, fs, colon, dots, ok, skipall, cancel, only); 489's probe 130 / 0;
    saltests 659,354 / 0 (`TestUndeleteStreamName491`; rule off: 18 failed, 477's rule: 7 failed). Two
    refute-first reviews: 1 no MUST (S1 to the Inbox, S2 dots names, N1 UTF-8 fixed), 2 NOTEs of severity
    1-3 only (one to the Inbox).
- 492-uniso-met-again-mark: **a whole Unpack of a crafted or damaged disc image with "Delete archive after
  unpacking" deleted the image although one of its folders was never extracted** - when two ISO 9660 folder
  records name one directory with the same block and length (a "hard-linked" folder) or a folder names its
  own ancestor (a loop), the ISO plug-in lists the second path empty (328's visited set) but did not mark
  the listing, so the unpack counted as complete. Now the listing walk marks the listing incomplete when it
  meets a folder again (`SalIsoMetAgainMarks`, `src/common/salisowalk.h`; `CISO9660::ListDirectoryRe`), as
  the UDF and Xbox walks do since 400 - the unpack fails, the image is kept, no window; the quiet fit walk
  and the Rock Ridge count walks (`FitCheck`) never mark.
  - **Traps:** the reader's three walks share `ListDirectoryRe` (fit walk, listing walk, `CountUnder`'s
    count walks in the listing walk's own visited set) - only `FitCheck` FALSE may mark; on 401's plain
    ISO 9660 images the fit walk meets the same folder first, so a build where only the quiet walks marked
    passed every plain row (review 2) - the Joliet row JO-HLINK (no fit walk, no count walks) tells them
    apart; a saltests case of a folder counted and then left out (review 1) models a state the plug-in
    never reaches (`CountUnder` applies the listing's own length rule first) - removed.
  - **Limits:** the whole unpack fails silently (no window says why "Delete archive after unpacking" did
    nothing) - as UDF / Xbox since 400; an empty folder met again also marks (fail closed); Rock Ridge
    decide mode with a hard-linked folder is covered by the saltests model only; 401's probe now fails its
    rows IS-LOOP / IS-HLINK by design - `iso492_probe.ps1` replaces them (note in 401's probe).
  - **Evidence:** from backlog item `iso-plug-in-an-iso-9660-folder-met-again-is-listed-empty-and`
    (measure:401). Probe `iso492_probe.ps1` (401's five rows + JO-HLINK by `img492.py`) before 8 / 2 (IS-LOOP,
    IS-HLINK; JO-HLINK FAIL on main's code) -> 12 / 0; negative control (only quiet walks mark) 11 / 1;
    regressions 328 20 / 0, 400 48 / 0, 368 24 / 0 (G-BIG not driven: no 4 GiB seed), 403 16 / 0, 326
    28 / 0, 327 77 / 0; saltests 659,354 -> 659,373 / 0 (`TestIsoWalk492`; rule mutants: always 3 failed,
    never 7 failed). Two refute-first reviews: 1 no MUST (SHOULD 401 probe note, NOTE count-walk test -
    fixed), 2 no MUST (SHOULD Joliet row, SHOULD model-only case removed, format - fixed).
- 494-regedt-topindex-deep: **Enter on a subkey below a Registry Editor key deeper than 259 characters
  corrupted the plug-in** - the top-index cache (`CTopIndexMem`, the scroll position remembered per level
  for Enter on "..") kept its path in `WCHAR[MAX_PATH]` while the panel can show a key path of 511
  characters; `wcscpy` ran past it into the cached indexes and their count, and the next store wrote at
  an offset taken from the key name (Debug: "Buffer is too small" assertion; Release: a wild write).
  Now the cache is the header-only `CSalTopIndexMemW<PathCap, Levels>` (`src/common/saltopindexmem.h`):
  the Registry Editor's holds `MAX_FULL_KEYNAME` (545) characters - `regedt.h` asserts it against the
  panel limit at compile time - and `Push` measures the path first and clears the cache instead of
  copying one that does not fit (never cut); the decisions are unchanged. On the way: the Find routes
  (context Search, Alt+F7, menu Find) and the menu Export pass the room left after `reg:` to
  `GetCurrentPathW`; Find's *Focus* closes the key it opens to test that the item exists.
  - **Traps:** the boxes "too long path name" (3-5 per Enter below a 259-byte key) are not this bug -
    the core asks every plug-in for its path into `char[MAX_PATH]` (Inbox
    `registry-editor-shows-up-to-five-too-long-boxes-on-each`); a key is listed with "(Default)" after its
    subkeys, so a probe walks with Home, Down, Enter, not End; a bounded cache of the old size passes the
    probe too (deep levels just not remembered) - the compile-time assert is what ties the capacity.
  - **Limits:** the restored scroll position is proven by saltests only (a probe cannot read the panel's top
    index); FTP, Undelete and DemoPlug keep their own copies (their paths fit their buffers).
  - **Evidence:** from backlog item `registry-editor-overflows-its-top-index-cache-below-deep-key`
    (analysis:2026_12_13 TC-SEC-020 / TC-SEC-041). Probe `topindex494_probe.ps1` (chain of 239 / 370 / 501
    characters) DEEP FAIL at the second Enter -> SHORT and DEEP 4 / 0; reviewer's negative control with the
    old `regedt.spl` fails the same way; saltests 659,373 -> 659,414 / 0 (`TestTopIndexMem494`; the length
    check removed ends in 0xC0000409; a `MAX_PATH` typedef fails the build). Refute-first review 1: no MUST
    (SHOULD capacity tie and the boxes item's Notes, NOTEs - fixed).
- 495-session-ipc-trust: **any program of the session could break, end, re-path or freeze a running
  copy, or crash every new start** - the process list (memory, mutex, the Tasks / "only one instance" /
  Break events) and the copy-hook memory of the Explorer extension were session objects with an
  Everyone GENERIC_ALL descriptor and no label, and every reader trusted the item count (0xFFFFFFFF or
  600 crashed the next start and the Tasks dialog), the mapped size (a 4 KB section claiming 200 items
  crashed the start), the texts (no terminator) and the copy-hook mutex (held = no main window; a forged
  paste event froze the main window). Now every object belongs to one class - the user's account at one
  integrity level: its name is `<base>_<user SID>_<integrity RID hex>` (still the session namespace,
  after the portable scope of 428), its descriptor `D:P(A;;GA;;;<sid>)(A;;GA;;;SY)S:(ML;;NWNRNX;;;
  S-1-16-<rid>)`; an object found existing is used only when its owner is the user (or the token's
  default owner) and its label is not below the copy's level, a view only when it holds the whole
  structure, a count only bounded (read once), the texts only terminated; anything untrusted = the copy
  runs alone (fail closed; the first-instance mark is decided independently). Copy-hook objects are made
  only when the shell extension is registered, every wait on their mutex is bounded to 5 s (the step is
  skipped), the extension opens the names of its own class and checks them the same way. The settings
  import also looks for a copy of another class by image path in the session (an unreadable process of
  the same name counts). Pure rules: `src/common/salipcobj.h` (C, no CRT).
  - **Traps:** the handle checker has no `CreateMutexW` / `CreateFileMappingW` (`NOHANDLES` for create
    and close); the paste event now appears after the control thread started - its wait set is rebuilt
    on a process-local re-arm event; the shell extension links no CRT and is not in the normal build
    (built separately into `%TEMP%`); `tools/salbreak`'s linker writes into its ignored `Release`
    folder whatever `OutDir` says.
  - **Limits:** copies of 0.6.0 and older and this version do not see each other (other names); an
    elevated and a normal copy are separate classes (no "only one instance" between them, Tasks shows
    only its class); the copy hook of an elevated copy is not reachable from Explorer (Medium); an
    elevated copy and another account were not drivable in the run (person check; the reviewer drove
    the Low case); the bounded wait of
    a registered copy is not driven by the probe (the Debug tree registers no extension).
  - **Evidence:** from backlog item `session-ipc-objects-trust-any-writer-process-list-copy-hook`
    (analysis:2026_12_13 SEC-04 / SEC-13 / TC-SEC-011 / TC-SEC-035). Probe `ipcsquat_probe.ps1` (DESC, COUNTSTART, COUNTTASKS, SMALL, SQUATLOW,
    HOLD, PASTE + controls BREAKCTL, ACTIVATE) before 2 PASS / 7 FAIL -> 9 / 0, registry identical;
    saltests 659,414 -> 659,474 / 0 (`TestIpcObj495`; out-of-tree negative controls: no count bound 5
    failed, any view 4 failed); refute-first review 1: no MUST - it drove the Low
    integrity case the run could not (a Low token is refused with error 5 on all four list objects;
    control: an unlabelled object opens); SHOULD 1 (import misses a copy of another path or version),
    NOTE 1/3/4 (COUNTSTART proof, self-break hang without the list, salbreak unchecked) - severity 1-3,
    to the Inbox by the maintainer's rule.
- 496-pinned-wingetcreate: `tools/winget/publish.ps1 -Submit` handed the publishing token (a classic
  PAT able to write the account's public repositories and release assets) to whatever `wingetcreate`
  it found - first on PATH, a reused `%TEMP%\wingetcreate.exe`, or the floating
  `aka.ms/wingetcreate/latest` - unchecked, and `-SkipSignatureCheck -Submit` only warned - now only
  the release pinned in `tools/winget/wingetcreate-pin.ps1` (1.28.1.0, versioned URL, SHA-256) runs:
  put into a new `%TEMP%\tc-wingetcreate-<guid>` folder (a plain PATH file only as the source of a
  copy), checked there (SHA-256, Authenticode Valid, subject exactly Microsoft Corporation, issuer
  `Microsoft Code Signing PCA`), started once with `--help` without the token (a .NET host error
  `0x800080xx` stops it with the runtime named), and only then is the token looked up; every
  wingetcreate start gets an environment without the token variables and without `DOTNET_*` /
  `CORECLR_*` / `COR_*` / `COMPlus_*`, with the real `ProgramFiles`; `winget validate` runs without the
  token; `-Submit -SkipSignatureCheck` is refused. The workflow's first step tests the secret's
  presence by an expression and the token step starts `powershell.exe` by its full path. README: the
  pin, the bump procedure, the errors.
  - **Traps:** the pinned release is framework-dependent (needs `Microsoft.NETCore.App` 9.0 x64; the
    run's machine had 6/7/8) - the hash pins only the launcher, the runtime is chosen by `DOTNET_ROOT`
    and friends (a planted `hostfxr.dll` got the token in review 2); the Store `wingetcreate` is an
    app-alias reparse point that cannot be hashed; a helper variable named like a parameter is
    overwritten by the dot-source (`$WingetCreatePinnedUrl`); Windows PowerShell 5.1 throws on a native
    program's redirected stderr under `Stop`; this session spells the variable `PROGRAMFILES`.
  - **Limits:** a machine that submits needs the .NET 9 runtime, whose support ended 2026-11-10
    (runner images may drop it - then move the pin); the token step's own `pwsh` is still found on
    PATH by the runner (Inbox `winget-workflow-token-step-runs-pwsh-found-on-path`); a fork-limited
    token and a protected `release` environment are the person's part (release checklist); the issuer
    check alone has no test file; the changed workflow has not run on GitHub yet.
  - **Evidence:** from backlog item `winget-publishing-runs-an-unverified-wingetcreate-with-token`
    (analysis:2026_12_13 SEC-06, TC-SEC-025, TC-SEC-060 part 3). Script probe `winget_publish_probe.ps1`
    (R1-R9; `-Network` downloads the real pin, `-DotNet9Root` a private .NET 9 for the control): `main`
    7 FAIL / 2 NOT DRIVEN (a fake wingetcreate on PATH and a fake `winget` received the token) -> 9 / 0;
    refute-first reviews: 1 no MUST (S1 the step's pwsh -> Inbox, 3 NOTEs fixed), 2 MUST (the .NET 9
    requirement; `DOTNET_ROOT` hijack) fixed, 3 no MUST (4 NOTEs fixed).
- 497-webview-helper-exit: **any WebView2 engine helper process that ended (GPU, utility, network,
  sandbox, crashpad) or a renderer that crashed closed the Code / Markdown Viewer with "the web
  engine is not available" and dropped the warm keeper** (the host treated every `ProcessFailed` as
  fatal) - now the shared host decides by the failure's kind (`src/common/salwebprocfail.h`, pure,
  saltests): helper kinds 4-9 (utility, sandbox helper, GPU, PPAPI, "unknown process") are ignored
  (the engine restarts them), a renderer that exited or hangs (kinds 1-3) reloads the viewer's page -
  at most 2 reloads in a row of failures less than 60 s apart, the third reports as before - and only
  a browser exit, an unreadable kind or one newer than the build is fatal; the keeper disarms only on
  those or its own renderer. The reload goes to the view's
  document (`Reload()` when the view shows it, else `Navigate(lastNavigateUrl)`, nothing when nothing
  was asked for yet); new optional callback `OnPageReloading` lets Code Viewer reset its ready state
  and status bar and Markdown Viewer its scroll-keep sequence. Architecture 11 §2.3 / §2.4 amended.
  - **Traps:** a fixed 60 s window let a page that dies every 31 s reload for ever (review 1 - a row
    of failures instead); `Reload()` of `about:blank` (a renderer dead before the first document) is
    silently cancelled by the navigation gate - blank viewer, Code Viewer waiting for `ready` (review
    2); the probe seam `TC_WEBHOST_PROBE_LOG` is a macro, compiled out of Release (strings too); a
    probe instance writes into the product key even when killed - export / import / hash check;
    `Copy-Item` keeps the old time stamp, a restored header is not recompiled; a screenshot cannot
    tell a reloaded page on the hidden desktop (negative control did not fail - dropped).
  - **Limits:** an unresponsive renderer is not drivable (the rule covers it; a same-site reload may
    stay in the hung process, the box comes at the third report); a renderer dying during a Markdown
    rebuild reloads the older shown address and the next rebuild opens at the top once (Inbox
    `a-renderer-reload-during-a-markdown-rebuild-opens-the-page`); that the page paints after a GPU
    process exit is a release-checklist line.
  - **Evidence:** from backlog item `a-webview2-helper-process-exit-closes-the-web-viewers-and`.
    Probe `wvfail_probe.ps1` (hidden desktop, own engine folder, kills GPU / utility / renderer /
    browser processes of a real viewer): `main` 33 rows, 24 FAIL -> 39 rows, 0 FAIL; 081 regression
    24 PASS; saltests 659,634 checks (negative controls 100 and 17 failed); refute-first reviews: 1
    no MUST (SHOULD reload budget, NOTE Release strings fixed), 2 no MUST (3 NOTEs fixed), 3 no MUST
    (NOTE 1 -> Inbox).
- 498-filter-long-off: a panel filter longer than 259 bytes (a tab's filter holds 1000) could not
  be switched off, kept or edited - Change Filter refused every OK with "The path specified is too
  long.", also with "Do not use filter", and its field took no more typing; after a restart with
  such a filter active the program showed "Error Loading Configuration: (234) More data is
  available" and the panel came up without the filter - now the dialog's limit is the panel's
  group (`MAX_GROUPMASK`: 1000 bytes of UTF-8 measured at OK, 1000 characters of typing), the
  panel's saved `Filter` is read into the same size, and the directory line shows the whole filter
  (`src/common/saldirlinefilter.h`; it was cut at 259 bytes, possibly inside a character). This
  moves feature 270's Change Filter limit from 260 bytes to 1001: 270's probe rows `flt` /
  `flt-unused` now type 1001 bytes (333 CJK letters + `*Q`). Traps: a probe helper named `Group`
  is shadowed by PowerShell's `group` alias (empty texts, no error); the untitled `#32770` splash
  at every start is not a message box. Limits: a saved value over 1000 bytes (hand-edited) is still
  not read (box at start, as before); the `ConfigVersion < 22` conversion (now bounded) is not
  driven; the "too long" message still calls a filter a path (270's wording). From backlog item
  `filter-dialog-cannot-switch-off-a-panel-filter-longer-than`. Probe `fltlong_probe.ps1` 6 of 7
  rows FAIL -> 10 / 0 (+ END rows, 20 / 0); 392's probe 8 / 0; 270's filter rows 6 / 0 at the new
  limit; saltests 659,642 / 0 (negative control 3 failed); refute-first reviews: 1 no MUST (2
  SHOULDs fixed: the header test, 270's rows), 2 no MUST / SHOULD (one cosmetic NOTE fixed).
- 499-nrg-audio-names: an NRG (Nero) image's audio tracks were listed as `NN <CD-Text title>` with
  the title's bytes as stored - a title `..\..\X` or `a:b|c` was listed (and named in Copy / Unpack)
  as `01 ..\..\X` / `02 a:b|c`, and a Latin-1 title as invalid UTF-8 the core showed through the
  system code page (`na EF ve.` -> `naďve.` on 1250) - now the title is made UTF-8 (strict UTF-8 kept,
  else ISO 8859-1 with 0x80-0x9F read as windows-1252, review 1) and the whole name made safe by
  feature 087's one-name rule before the listing's rule decides (`SalNrgAudioTrackListedNameAlloc`,
  `src/common/salnrgcdtext.h`; `..\..\X` -> `01 .._.._X`, `naïve.` -> `02 naïve_`, `Don<92>t` ->
  `01 Don’t`); never cut. Traps: nrg.cpp's CDTX chunk is raw 18-byte packs (a generator that put 4
  bytes before them made every title empty); the probe library's window texts come escaped
  (`\uXXXX`) and with whitespace collapsed (an NBSP reads as a space). Limits: the declared CD-Text
  character code (MS-JIS) is not read; a title strict UTF-8 by chance is kept; a title with ~390+ high
  bytes now exceeds the 780-byte listing bound (left out and reported); the image information still
  prints the stored bytes; which code page reads a non-UTF-8 title is put to the maintainer (Inbox
  `iso-plug-in-which-code-page-reads-a-non-utf-8-nrg-cd-text`: a 1250-burnt title showed right on a
  1250 system before). From backlog item `iso-plug-in-nrg-audio-track-names-are-listed-without`.
  Probe `nrg499_probe` 8 / 2 -> 10 / 0 (12 / 0 with review 1's windows-1252 row); 350's probe 20 / 0;
  saltests 659,642 -> 659,680 / 0 (mutants: no conversion 10, no cleaning 12, no windows-1252 4,
  surrogates accepted 2 failed); refute-first reviews: 1 no MUST / SHOULD (NOTE 1, C1 controls ->
  windows-1252, fixed), 2 no MUST / SHOULD (NOTE 1 -> Inbox decision, 2 NOTEs recorded).
- 500-uniso-hfs-hard-links: a disc image whose HFS+ part holds hard-linked files (made on a Mac) unpacked
  every name of such a file as an EMPTY file and its data as an unexplained `iNode<n>` at the root of
  `HFS (...)` (the metadata folder "<4 x U+0000>HFS+ Private Data" is not listed, so its contents landed at
  the root); "Delete archive after unpacking" then deleted the image - now `CHFS::ListDirectory` finds the
  metadata folder, indexes its `iNode<n>` file records (`CSalHfsINodeIndex`) and leaves everything inside it
  out (329's left-out set), and `CHFS::ListRecord` lists a file hard link (`hlnk` / `hfs+`, both forks empty,
  the link number in permissions.special) with its iNode's record - size, date, read-only and
  `CFilePos::Extent`, so Unpack / Copy / View extract the iNode's data (338 / 339 apply). A link without its
  iNode, an iNode that is itself a link and a directory hard link (`fdrp` / `MACS` + `kHFSHasLinkChainMask`,
  an empty data fork) are left out and mark the listing incomplete (a whole unpack fails, the image kept, no
  message); directory links are not resolved (each linked subtree would be listed under every link), their
  data stays reachable as `.HFS+ Private Directory Data_/dir_<n>`. Rules in `src/common/salhfscatalog.h`
  (`SalHfsFileLinkKind`, `SalHfsINodeName`, `SalHfsIsPrivateDataFolder`; 332's metadata-name test shared).
  Traps: review 1's MUST - macOS writes a directory link with a 464-byte alias record in its resource fork
  and tells it from a Finder alias by the link-chain flag (xnu `cat_makealias` / `cat_lookupbykey`); the
  first rule required empty forks and never matched a Mac-made link; a metadata folder with a reserved ID
  (the root's 2) would have left out the whole volume (349's trap) - not used; the first mutant run built
  saltests into `src\vcxproj\saltests\tandemcommander\` (no `OPENSAL_BUILD_DIR`) and ran the unchanged exe
  (0 failures - invalid). Limits: xnu's creation-date test is not used (a hand-typed `hlnk` user file whose
  number names a real iNode would show that data); an orphan iNode / `temp<n>` file is not listed and does
  not mark the listing; no Mac-made image tried (2 release-checklist lines); HFS+ files are handed to the
  track their catalog index names (pre-existing, Inbox `iso-plug-in-hfs-files-are-read-from-the-track-their-catalog`).
  332's probe row U-FILE expectation updated (feature 400 now extracts `UDF/zlast/z.txt`). From backlog item
  `iso-plug-in-hfs-hard-links-extract-as-empty-files-their-data`. Probe `iso500_probe` (seed
  `mkimg500.sh` xorriso `-hfsplus`, links by `img500.py`) main 8 / 0 with its `-Before` expectations (links
  empty, iNode101 at the root, images deleted) -> 8 / 0 after (Mac-shaped directory link after review 1);
  332 16 / 0, 339 20 / 0, 349 10 / 0; saltests 659,746 / 0 (`TestHfsLinks500`; 9 mutants fail 1-6 each);
  refute-first reviews: 1 (MUST fixed: the directory-link shape), 2 (no MUST; SHOULD spec wording fixed,
  clang-format fixed, NOTE track selection -> Inbox).
- 501-nrg-etnf-bounds: opening a Nero disc image (`.nrg`) whose track-at-once table (ETNF chunk) claimed a huge
  size made the ISO plug-in allocate and zero that size before reading (1 GiB claimed in a 47 KB image: 1.1 GB;
  0xFFFFFFF0: 4.2 GB), and an ETNF chunk lying within the image - or 96 MiB of back-to-back chunks of 99 entries,
  ETNF or ETN2 - built a track per entry and froze the window for minutes. Now `readETNF` reads as `readETN2`:
  only a chunk within the image (`SalNrgChunkFits`), of at most a disc's 99 entries (`SalNrgEtnChunkPlausible`)
  and keeping the image's track table within the CUEX reader's 4,950 + 99 (`SalNrgEtnTotalPlausible`, also
  in `readETN2` - a finding on the way), entry by entry with the read length checked, decoded as before
  (`src/common/salnrgcdtext.h`). Review 1's NOTE: a chunk the bounds skip, or a short read inside one, now marks
  the listing incomplete in the ETNF, ETN2 and CUEX readers, so Unpack with "Delete archive after unpacking"
  keeps the image (it was deleted with tracks never extracted; as `readSINF`, 369). Traps: PowerShell's
  `if (Want (...) -or $k -eq 'ok')` passes `-or ...` to the function as arguments (review 1 SHOULD: partial
  probe runs failed every bound row); the audio-track probe images cannot show the mark (audio is not
  extracted), so the D rows use 334's genisoimage seeds. Limits: a chunk that does not fit the image still
  ends the chunk list (plain-image fallback, Inbox `iso-plug-in-a-failed-nrg-table-read-leaves-its-tracks-for`);
  no positive control for a DAO data image (Inbox `iso-plug-in-no-probe-unpacks-a-well-formed-dao-data-nrg`).
  From backlog item `iso-plug-in-an-nrg-etnf-chunk-claiming-a-huge-size` (analysis TC-SEC-043). Probe
  `nrg501_probe` (images by `img501.py`) on `main` 8 / 8 -> 16 / 0, with review 1's D rows 5 / 3 (410bc91a)
  -> 24 / 0; regressions 350 20 / 0, 365 22 / 0, 369 10 / 0; saltests 659,765 / 0 (+20); refute-first
  reviews: 1 (no MUST; SHOULD probe fixed, NOTE 1 incomplete mark taken), 2 (no MUST / SHOULD; NOTE -> Inbox).
- 502-nrg-cuex-index-records: a Nero disc image (`.nrg`, disc-at-once) of a disc whose tracks have index points
  (classical recordings, test discs, a data track with index marks) lost its second session: the ISO plug-in
  paired the CUEX chunk's 8-byte index records into 16-byte entries and made a track of each, so index points
  gave extra tracks (2 tracks of index 1..99 made 100), session 2's DAOX entry filled one of session 1's extra
  tracks with an extent offset from session 1's records, and an unpack gave "Error reading directory structure
  ... Incomplete content of ISO image." - only `Session 01/a.txt`, with index 1..99 nothing at all (measured; the
  item had only reasoned it). Now `readCUEX` reads the chunk whole (at most 79,216 bytes by 350's bound) and
  `SalNrgCuexDecode` (`src/common/salnrgcdtext.h`) makes one track per track number from its index 1 record -
  the lead-in and lead-out never tracks, a repeated index 1 no second track, more than 99 tracks a damaged chunk
  (skipped, listing incomplete); a chunk with no track's index 1 record (the zero-filled chunks earlier probes
  build) keeps the old 16-byte reading, so those images list as before; 350's / 501's bounds and marks kept, the
  image-wide bound checked with the tracks really added. Traps: every earlier NRG probe (329, 350, 351, 499, 501)
  builds CUEX chunks of zero bytes - a strict record reader would have stopped them all listing, against the
  item's *Expected*; for tracks of index 0 and 1 only the decoded sectors equal the pairing's exactly (saltests
  proves it for 1..99 tracks); no BCD decoding is needed (index 1 is 0x01 either way, track numbers only
  compared). Limits: a damaged order (a track without index 1, a track number seen again after another) is read
  without a mark (Inbox `iso-plug-in-a-damaged-nrg-cuex-track-order-is-read-without-a`); a chunk past the
  image-wide bound is now read (79 KB) before it is skipped; crafted images only (a release-checklist line).
  From backlog item `iso-plug-in-nrg-cuex-index-records-are-paired-into-wrong`. Probe `nrg502_probe` (images by
  `img502.py` on 365's genisoimage seeds) 7 / 3 -> 10 / 0; regressions 350 20 / 0, 365 22 / 0, 369 10 / 0, 501
  24 / 0, 351 10 / 0 (reviewer); saltests 659,765 -> 659,787 / 0 (`TestNrgCuexRecords502`; mutant "always the
  pairing" 13 failed); refute-first review 1: no MUST / SHOULD (its own negative control - 1f862e42's plug-in -
  7 / 3), NOTEs 1-2 -> Inbox, the rest recorded.
- 503-git-ui-smooth: the Git Client's operation feedback was restless: every text and the bar of the progress
  window were painted straight to the screen (38 paints a second while the bar moved, the statics repainting
  themselves on every text change), the bar jumped back (99 -> 0 between phases), phase texts lasted 62 - 94 ms
  and the numbers changed 7 times a second; a quick Pull showed the window and the veil for 0.6 - 0.9 s and
  greyed the toolbar 0.35 s before the veil appeared, the veil was a hard 150 alpha switch, the strip pushed
  the lists up and down by 18 px, and with AutoRefresh on a "Press F5" banner flashed for 0.4 - 0.5 s when the
  window came back. Now the progress window paints off-screen (`CGcBuffer`: statics, the bar and the dialog's
  background; a static's WM_SETTEXT no longer paints at once); phase / detail / percent / bar go through a pace
  (`CSalGitPaced`, 0.8 s per phase, 4 changes a second for numbers; urgent: stopping, a wait window, the
  background-download wait, the end) shared by the window, the strip and the taskbar; the bar counts per
  activity of a step (`CSalGitBarPace`): Git's pack phases share one bar from the first phase seen (bands
  `SalGitPhaseBand`, never back - a branch switch's "Updating files: 45%" reads 45 %), a new pack sequence or
  another activity (LFS, filtering, rebasing) starts again from 0 %, never the activity bar again; the note line
  is reserved while a write step exists (no resize); a window shown less than 1 s after a clean success stays
  1 s reading "finished", disabled (`PwLinger`) - the lock still ends as 461 decided; the veil fades in 150 /
  out 200 ms, is held 1 s (`CSalGitShowHold`) and lets the mouse through after the unlock, and the toolbar /
  commit bar take their locked look from the veil; the strip appears at 0.3 s, is held 1 s with "finished"
  after a success (a failure or cancel the user closes goes at once), and lies over the views of the locked
  active tab (WS_CLIPSIBLINGS on the details view) instead of moving them; with AutoRefresh on the stale
  banner is not shown, the view is read again when the Git window or a progress window is activated (with it
  off, and after "Stop reading", the banner stays). Traps: `HoldRun` hid the window before `AckRun` could keep
  it (the first try lingered 0 ms) - the hide for a question moved to `GcNoteQuestion`; a newly created child
  is at the bottom of the z-order, so the overlaid strip is raised after every Layout; fixed phase bands gave
  a branch switch 92 - 96 % (review 2) - the bar now starts at the step's first phase; a shot taken right at
  the unlock precedes the window's repaint (the probe waits and checks pixels). Limits: push buttons still
  paint straight to the screen (0.4 - 0.5 a second); the toolbar keeps its locked look (ignores clicks) while
  the veil is held after a quick success (FR-010); LFS / rebasing steps jump back once (Inbox
  `git-client-progress-bar-jumps-back-to-0-when-an-lfs-filter`); the first phase text is seen ~0.5 s (Inbox
  `git-client-progress-window-shows-its-first-phase-text-only`); the look in Light / Dark / HC on a real
  screen is a release-checklist line. From backlog item
  `git-client-ui-is-not-smooth-the-progress-window-flickers-and`. Probe `probe503` (seams `TcGit.Seam503`,
  `TcGit.TbLocked`, `TcGit.Stale`, `TcGit.PwPaint` / `TcGit.PwScreen`) at HEAD 3 / 18, on the seam build
  3 x 3 / 8 -> after the fix 3 x 8 / 8 (+ after reviews 1 and 2, + SHOT 3 / 3), and 8 / 8 in each reviewer's own
  run (3 independent confirmations, the maintainer's decision); negative control of the rules (`neg_rules.py`,
  7 mutations all caught); regressions 461 65 / 0 FAIL (3 times), 457 flicker unchanged; saltests 659,787 ->
  659,877 / 0 (`TestGit503`); refute-first reviews: 1 (no MUST; 2 SHOULD + 1 NOTE fixed), 2 (no MUST; the bar
  bands SHOULD fixed, NOTE fixed), 3 (no MUST / SHOULD; NOTEs -> Inbox 2).
- 504-git-diff-peak-memory: **opening the diff of a huge one-line change grew the program's memory by 262 MB
  again** (455 P8's bound is 150 MB) - now +63 MB, 455's own number. Cause bisected over plug-in builds swapped
  into a copy of the program: 458 review 2 (1ffac1b9, "the log redacts before it cuts") made the command log's
  excerpt (`SalGitLogExcerpt`) read to the end of the line its limit falls in and redact all of it - for a line
  without an end in the 32 MiB the diff window keeps, every byte, copied by each redaction pass (+70 -> +198 ->
  +230 -> +262 MB over 458's rounds); `GcConfigLogOut` copied every run's whole output too, and
  `SalGitRunMessage` redacted a failed run's whole stdout (up to 256 MiB). Now `SalGitExcerptEnd`
  (`salgitcred.h`) bounds both to limit + 1 MiB + 1 MiB (`SALGIT_EXCERPT_LINE_MAX`): byte-identical whenever a
  line end is within reach (every stderr: GcRun keeps 1 MiB), a longer line left out whole (never cut through,
  marked cut); the log reads a non-config run's output without a copy. Traps: 455's fixture is ONE line (its
  format string is single-quoted, the backtick-n stays two characters) - the same change as 1.7 million lines
  grew only 86 MB and passed, so a probe without the one-line form misses the defect; PowerShell reads a hash
  like `378e2900` as a number. Limits: a failed merge / pull / cherry-pick / rebase with more than about 10,000
  conflicts (stdout, stderr empty) shows `***` lines in its message (fails closed, 458's rule); the diff
  window's own 32 MiB is 455's accepted cost. From backlog item
  `git-client-a-170-mb-diff-grows-the-peak-working-set-by-262`. Probe `probe504` (unstaged / staged / untracked
  / commit one-line, many lines, small) one-line rows +262 MB FAIL -> +63 MB PASS (twice; LINES 86 -> 65 MB);
  455 part E P8 261 -> 63 MB; negative controls: the 249e9dcc plug-in fails 4 rows, review 2's half-reverted
  build fails at +230 MB; saltests 659,853 -> 660,040 / 0 (`TestGit504`, a debug-heap high-water check: 0 KiB
  vs 192 MiB for the old rule); regression probes of the area (449 i1-i4, 451, 452, 455 a-f, 457, 458, 459,
  460, 461, 462, 463, 483, 503) - no row fails that passed before (451, 452, 457 Q5 fail the same with the old
  plug-in: Inbox items); fixed on the way: 455c G3-LOCALUPSTREAM made timing-safe (493's row change);
  refute-first reviews: 1 (MUST: five probes missing from the regression set - run, no new FAIL), 2 (no MUST /
  SHOULD).
- 505-uniso-hfs-listed-track: a disc image of more than one track (a mixed-mode CD, a multi-session NRG / CCD)
  gave its HFS+ files to the wrong track's reader - `CISOImage::UnpackFile` chose the track by
  `GetTrackFromExtent(CFilePos::Extent)` as if it were a disc sector, but for HFS+ it is the catalog record
  index: files were not extracted (handed to an audio track), written with another session's sectors or with
  another session's file of the same record index - and the image deleted by "Delete archive after
  unpacking" - now every listed file records `CFilePos::ListedTrack` (`hfs.cpp`, `udf.cpp`, `xdvdfs.cpp`,
  `iso9660.cpp` set it from `GetOpenedTrack()`), and `SalIsoReadTrack` (`src/common/salisotrack.h`) reads an
  ISO 9660 record by the track its sector lies in (unchanged) and every other file (HFS+, UDF, Xbox) by its
  listed track; a track that cannot be told (none recorded, outside the table, above 255) is refused (the
  existing "Unknown track type.", not written, the image kept). Review 1 (S1): an ISO 9660 record pointing
  into an HFS+-only / UDF-only / Xbox track is refused too (`SalIsoTrackTakesDiscAddress`, `IsoReaderKind`) -
  its reader took the sector as its own number and wrote another file. Fixed on the way: F1 - in "Session NN"
  mode a hybrid's HFS+ part was listed at the image root (`CUDFISO::ListDirectory` overwrote the session
  prefix; two sessions with one volume name merged, 88 overwrite questions); F2 - `CUDFISO::UnpackFile`
  dereferenced a missing ISO / UDF / HFS part. Traps: xorriso refuses a later session with `-hfsplus`, so the
  probe relocates a hybrid's ISO 9660 part (`img505.py relocate`); xorriso keeps a second copy of the volume
  descriptor set at sector 48 (`wipeiso` must clear sectors 16..128); an HFS+-only track lists under its
  volume name, not "HFS (...)". Limits: with "Show Session As Directory" off an earlier session's HFS+ part
  is still not listed and the image deleted (pre-existing, Inbox); a non-ISO file is not checked against its
  listed track's reader kind (Inbox, severity 2). From backlog item
  `iso-plug-in-hfs-files-are-read-from-the-track-their-catalog`. Probe `iso505_probe` (crafted NRG images of
  xorriso hybrids, audio tracks, UDF) 10 / 8 -> 20 / 0 (R-XISO: pre-S1 plug-in FAIL - another file written,
  image deleted); main's plug-in 11 / 9; saltests 660,065 / 0 (`TestIsoReadTrack_505`, 28 checks), rule
  mutants fail 7 / 4; regression probes of the whole ISO area (47: 322-370, 377, 378, 400-403, 475, 484,
  492, 499-502) after and with main's plug-in - every row identical; refute-first reviews: 1 (MUST: probes
  missing from the regression set - run, all identical; SHOULD S1 fixed; S2 Inbox), 2 (no MUST / SHOULD;
  NOTEs to the Inbox).
- 506-undelete-item-names: Undelete restored a deleted file or folder whose name, read from the volume, was not
  one name - `..\..\x`, `a/../../x`, `x:y`, `..`, `.. ` (a crafted NTFS, FAT or exFAT image) - outside the target
  folder (two folders up, into the target's parent) or as a stream of another file, with every restore (F5,
  drag and drop) - now such an item gets one box "This name is not a valid file or folder name on Windows, so
  the item cannot be recovered." (`IDS_BADITEMNAME` 107, 8 languages) with Skip / Skip all / Cancel, nothing
  of it is written, the well-named items around it are restored. The rule is feature 477's one-name rule
  (`SalUndeleteItemNameUsableU8` = `SalCacheTmpNameIsOneComponentU8`, `src/common/salundeletedisk.h`), checked
  in `CopyFile` (restore only; View already refused by 477) and `CopyDir` on the name as read and again on the
  name typed in FAT's "Damaged Filename" dialog; `RenameDuplicateFiles` never numbers a refused name (".. (1)"
  would be another, valid name). Fixed on the way: F1 - a deleted folder named exactly ".." was listed beside
  the panel's own up-dir and leaked memory (Debug "Detected memory leaks!"); now left out of the listing;
  F2 - Cancel inside a folder did not end the restore (`CopyFileList` always returned TRUE); F3 - "No" to the
  partial-recovery question ended the rest of the folder; F4 - `SourcePath` not reset after a cancelled
  damaged-name dialog of a folder. Traps: Undelete offers no Move (F6); FAT numbers equal deleted names itself
  while reading, so the duplicate case is made on NTFS and exFAT; a folder whose name ends in a space or a dot
  is refused by the core's `SafeFileCreate` (error 123) for every caller - not this feature's. Limits: raw
  volumes, EFS files and drag and drop not driven (release checklist). From backlog item
  `undelete-a-crafted-deleted-file-or-folder-name-restores`. Probe `undel506_probe` (39 images, NTFS / FAT12 /
  exFAT) before 106 / 55 -> after 207 / 0 (main's plug-in on the review-1 cases 16 / 9); negative controls N1
  (rule off) 51 FAIL, N2-N4 7 FAIL, N5 (refused names numbered) 4, N6 (typed name unchecked) 4; saltests
  660,097 / 0 (`TestUndeleteItemName506`); regression probes 114 (with 148), 115, 489, 491 identical with
  main's plug-in; refute-first reviews: 1 (no MUST; S1 - FR-004 / FR-005 / F4 not driven - probe cases added;
  NOTEs measured: "NUL" restored as an ordinary file, a listed file ".." clean), 2 (no MUST; re-measured, own negative
  controls - main's plug-in 20 FAIL, `CopyFileList` back to TRUE 4 FAIL; NOTE 1, the top level no longer
  reporting a low-memory failure, fixed via an optional `listFailed` and reviewed again; two files named
  `..` stay unrecoverable - Inbox `undelete-cannot-recover-deleted-files-whose-names-are-not`).
- 507-push-tags-lightweight: the Git Client's Push with the tags option pushed only annotated tags
  (`--follow-tags`): a tag made without a message (a lightweight tag - what *New Tag* makes with an empty
  message) stayed local while the push reported success, with nothing on screen - now the push names
  every tag in the pushed branch's history that the remote does not have, lightweight and annotated alike
  (`refs/tags/<name>` refspecs listed on the worker right before the push, `GcPushTagsStep`; the rules
  `SalGitPushTagPlan` / `SalGitPushNewTags` in `src/common/salgitrules.h`), the progress window stays open
  with "Tags pushed to the remote: a, b." (first 10, then "and N more"; also under the reason of a failed push, review 1), and a tag the remote has for
  another commit fails the push with its own note naming it (`sgfTagExists`; never forced, also in a
  force push, which forces only the branch under its lease; no Pull / Force Push question). The checkbox
  reads "Also push this branch's tags the remote does not have". Traps: an explicit tag refspec is
  refused by Git as "already exists" when the remote has it for another object - that is the clash, not a
  rejection that a pull fixes (`SalGitPushRejectedBehind` stays false); `for-each-ref --merged` peels
  annotated and nested tags and leaves out a tag of a tree; a branch with very many tags would exceed the
  32,767-character command line - beyond 24,000 characters the glob `refs/tags/*:refs/tags/*` with a
  negative refspec for each other tag is used, beyond that the push is refused naming the count ("push
  the tags you need with Push Tag"); a failed or cut tag listing fails the step, nothing pushed (a push
  without its tags would be the old silent success). Without a local branch (detached HEAD) and in the
  quick-sync push (no dialog, option off) `--follow-tags` stays. Behaviour change: a tag the user moved locally (the remote has the old one; fetch never
  overwrites a tag) now fails every push with the box checked, and a tag deleted on the remote but still local is pushed back. From backlog item
  `git-client-push-with-tags-skips-lightweight-tags`. Probe `probe507` 3 / 5 -> 8 / 0 (T5 text, T1
  up-to-date lightweight + annotated, T2 new commit, T3 clash, T4 clean success closes, T6 force push);
  461 regression rows R4, R6, 451 PUSH-FAIL 12 / 0; saltests 660,143 / 0 (`TestGit507`, negative
  controls of the old arguments and headline; the reviewer's five rule mutants all caught); refute-first reviews: 1 (no
  MUST; S1 FR-009 amended - the tag clash is now said in words for New Tag's push and Push Tag too; S2 a failed push
  names the tags that landed; N4 the strip's `ShowError` case), 2 (no MUST; S1 a kept "not remembered" note hid the
  tags - fixed; NOTEs to the Inbox `git-client-push-with-tags-three-small-gaps-left-after`); the quick-sync question
  is the decision `git-client-should-the-quick-sync-push-also-push-the-tags-of`.
- 508-git-history-background-tab: a Git Client tab whose first read ended while another tab was
  active (a tab restored at the start and replaced a moment later by the panel's repository - the
  maintainer's report -, or any switch during a first or stale read) showed an empty History ("0
  commits") until F5 or reopening: `Refresh`'s completion returned for a hidden tab before its
  history load, and `ActivateTab` read only a tab that was `Stale` or never read. Now the hidden tab
  keeps the load as `CGcTabRepo::HistoryWanted` and its activation loads it (pure rules
  `SalGitHistoryOnRead` / `SalGitActivateHistory` in `salgitpage.h`, saltests `git508_tests.inc`); no
  `git log` for tabs nobody looks at. The switch also clears the changed-files header (the left
  tab's "N files" stayed over an empty list) and the two history filter fields (the program's
  filter was cleared, the fields kept the text over another tab's unfiltered list, and the filtered
  list came back without a filter shown - a list loaded with a filter is now loaded again), and
  closing a tab in the background no longer re-activates the active tab (review 1: that cleared its
  filter and, also before 508, replaced the commit message being typed with its old draft).
  - **Traps:** a probe reads another process's edit text with `WM_GETTEXT`, not `GetWindowText` (the
    caption, always empty); the header's first-visit check passed before the fix (a first read's
    history load clears it - the second visit of a loaded tab shows the defect); the slow-git
    wrapper of 455 times the background read (`slow <ms> <repo>.* status` slows the tab read only);
    `run_on_hidden_desktop.ps1` from pwsh 7 needs `PSModulePath` cleared (Windows PowerShell's
    `Get-FileHash` in `Restore-Reg` fails otherwise, after `reg import` ran).
  - **Limits:** a history load that fails in the background is not retried or shown on activation,
    and a stale tab with a read still running loads its history twice - Inbox
    `git-client-history-load-leftovers-of-508-a-failed-background` (severity 2).
  - From backlog item `git-client-tab-loaded-in-background-shows-empty-history`. Probe `probe508`
    4 FAIL -> 10 PASS / 0 FAIL (SWITCH-DURING-LOAD, RESTORE-START 0 -> 5 of 5 commits, HEADER-CLEARED,
    FILTER-SWITCH, CLOSE-BACKGROUND, CLOSE-LEFT; negative controls on the plug-ins of 2a36ca4c and
    7c1dcc03); regressions probe462 / probe459 0 FAIL; saltests 660,198 / 0; refute-first reviews 1 (no
    MUST, SHOULD the background close - fixed) and 2 (no MUST, severity 1-2 only - probe row taken
    over, the rest to the Inbox).
- 509-uniso-flat-earlier-hfs: with the ISO plug-in's "Show Session As Directory" off (non-default), Unpack of a
  multi-session NRG / CloneCD image with "Delete archive after unpacking" extracted the last session and
  deleted the image although an earlier session's HFS+ / UDF / APFS / Xbox part (referred to by no later
  session) was in no listing - now `SalIsoFlatTrackOutcome` (`src/common/salisotrack.h`, the flat branch of
  `CISOImage::ListTracks` with `FlatParts`) leaves such a track out, so the listing is incomplete, the whole
  unpack fails and the image is kept; review 1 added an ISO 9660-only track when the listed last track has no
  ISO 9660 part (S1) or the track lies after it (N1). Panel, F3 / F5, boxes unchanged; no UI string.
  - **Traps:** `FSType` is detected for every track at `Open`, so the rule needs no track opened; audio /
    unknown tracks moved from LEFT_OUT to NOT_TRIED in a one-session image without effect (their kind marks
    them); the regression runner refuses while any tandemcommander.exe runs (the maintainer's portable
    copy stopped round 1), and a background command's 2 h limit cut round 2 inside a probe - its key was
    restored from the probe's backup.
  - **Limits:** an earlier ISO 9660-only session before a listed ISO 9660 directory that does not import it
    is still taken as carried and deleted with the image - Inbox decision
    `iso-plug-in-flat-listing-trusts-the-last-session-to-carry` (severity 7); multi-session UDF bridge discs
    now keep their image after a flat whole unpack (fails closed).
  - From backlog item `iso-plug-in-earlier-session-hfs-lost-without-session-folders`. Probe `iso509_probe`
    (crafted NRG images: earlier hybrid HFS+, HFS+-only, UDF + ISO 9660, ISO 9660 before an HFS+-only last
    session; ISO 9660-only controls) 16 / 0, main's plug-in 12 / 4 (exactly the four defect rows); saltests
    660,382 / 0 (`TestIsoFlatTrack_509`), rule mutants fail 10 / 2 / 6 / 6; regression probes of the area
    (`regress505.ps1`, 47 probes, now also `509`) after and with main's plug-in - 47 pairs identical;
    refute-first reviews 1 (MUST: regression round incomplete - run; SHOULD S1 fixed, S2 severity raised)
    and 2 (no MUST / SHOULD; the probe added to the runner).
- 510-lfs-progress-stdout: while the Git Client downloaded Git LFS content (*Fetch LFS Content*, *Pull LFS
  Content*) its progress window, strip and taskbar said "Contacting origin..." with an activity bar for the whole
  download, and a push that uploaded LFS files did the same - git-lfs prints its meter on **stdout**, the window
  took a status line only from stderr. Now `SalGitProgressForStatusStream` (`src/common/salgitprogress.h`) takes a
  stdout line too when it is in Git's exact progress form (458 round 16), without "remote: " and names one of Git
  LFS's meters (Downloading / Uploading / Checking out LFS objects): the window shows "Downloading Git LFS files"
  with the bar, "n of m · amount · rate" and the taskbar value; new phase "Checking out Git LFS files"
  (`IDS_PW_PH_LFSCHECKOUT`, id 2196, 8 languages, pinned to the module's "Checkout" term).
  - **Found on the way (severity 5, fixed):** *Checkout LFS Files* and the checkout step of *Pull LFS Content* did
    nothing - every run passes `--literal-pathspecs`, Git hands it to git-lfs as `GIT_LITERAL_PATHSPECS=1` and
    `git lfs checkout` then matches nothing (exit 0, no output). `SalGitLiteralPathspecsFor`
    (`salgitrules.h`): `lfs checkout` / `lfs pull` without a path run without it (449 contract amended).
  - **Traps:** the meter is padded to 80 columns and ends in CR (below the 256-character bound); a commit subject
    "Fix: 12" has the exact form too - only the LFS phases count on stdout; the push's pre-push hook prints the
    upload meter on stdout as well (not in the item); a probe command posted during the 1 s lock / veil hold of
    the previous run (461 / 503) is not taken; LFS throttled for the probe by a custom standalone transfer agent
    (`probe/slow_lfs_agent.py`).
  - **Limits:** the probe's checkout (< 1 s) never shows its phase - a release-checklist line; "Working..."
    before the first meter line is the existing Inbox item `git-client-progress-window-shows-its-first-phase-text-only`.
  - From backlog item `git-client-lfs-progress-on-stdout-not-shown`. Probe `probe510` (local LFS remote, slow agent;
    L1 fetch, L2 checkout, L3 push) before 2 / 2 (L1 'Contacting origin...' x140, L2 6/6 pointers) -> 5 / 0;
    old-rule build 2 / 3; regression probe 507 8 / 0; saltests 660,382 -> 660,433 / 0 (`TestGit510`, rule
    mutants fail 8 / 5); refute-first reviews 1 (no MUST; SHOULD - the 449 contract - fixed) and 2 (no MUST /
    SHOULD).
- 511-dark-pictview-menus: in the Dark theme PictView showed a light line under its menu bar, a light
  edge around the image and a light grey (`#ABABAB`) area around the picture. Disabled menu items
  everywhere were almost unreadable: the core's shared popup menu (`CMenuPopup`) drew them etched,
  `#464646` on `#2D2D2D`, 1.46:1. That menu serves the core's menus, the panels' context menus and
  every plug-in menu built with SalamanderGUI.
  - **Now, in Dark:**
    - disabled text is drawn flat in `COLOR_GRAYTEXT` (`#969696`, 4.66:1; a selected row
      `#AAAAAA` on `#264F78`), its icons, bitmaps and submenu arrows as flat grey silhouettes
      (`themes_menu.h`, `menu3.cpp`; Default runs the old etched code);
    - PictView's rebar takes the Dark colours, the image window and the Histogram graph get a dark
      client edge, and the default background is `#202020` (a colour the user chose stays);
    - the Histogram window is themed and follows a live switch.
  - **Found on the way and fixed:**
    - the plug-ins' property sheets (PictView, File Comparator, FTP, DemoPlug, DemoView) had a
      light frame because the centring `CWindow` attach / detach dropped the core's sheet subclass;
      now `spl_sheetcenter.h`, a comctl subclass that removes itself;
    - the comctl tab strip of a sheet was light; the core paints it in Dark
      (`ThemePaintSheetTabs`);
    - etched separators kept a white line; disabled radio labels were etched;
    - the hot key field (`msctls_hotkey32`) was blank in Dark. It paints nothing for
      `WM_PRINTCLIENT` and draws its text on the screen even when given a memory DC, so it now paints
      itself and the field is read back from the window DC and remapped by brightness. Keeping its
      ClearType fringes drew coloured columns.
  - **Traps:**
    - on the hidden desktop the core's popups close about 0.4 s after opening, and a capture taken
      too early lacks the last rows and the submenu arrows (two Inbox items were capture
      artefacts; one was removed again);
    - `PrintWindow` can miss the tab strip of a sheet or the hot key's paint under load, so
      decisions read the tab control alone or the window's own surface;
    - File Comparator's *Colors* page blocks a synchronous repaint in Dark, also before 511
      (Inbox item);
    - a worktree build without `full` has no icon data, so it draws other icons in a before
      comparison.
  - **Limits:** native (system) menus stay light; Git Client, Markdown Viewer and Code Viewer draw
    their own dark menus (disabled ink by code reading). From backlog item
    `dark-pictview-chrome-and-unreadable-disabled-menu-items`.
  - **Evidence:** probe `pvdark511_probe`: before: Dark menus 1.46, `PV-LINE` 2655 px,
    `PV-EDGE` 4236 px, `PV-BACK` `#ABABAB`, sheet frames 16211-22132 light px. after7 / after8:
    every Dark row PASS (4.66, 0, 0, `#202020`, 0), except File Comparator pages 1-2 NOT DRIVEN.
    Default and the Classic icon set unchanged against the old build with the same icon data.
    saltests 660,433 -> 660,455 / 0 (`TestDarkMenuDisabledLook511`, `TestDarkDisabledRadioLabel511`).
  - **Reviews:** three UI agents (decision 1); verification rounds 1-4 (decision 4); refute-first
    reviews 1 (screenshots across the program and plug-in sheets missing), 2 (hot key white box),
    3 (ClearType fringes) and 4 (no MUST; the remap rule's saltests and a date-picker capture to
    the Inbox).
- 512-dark-program-wide: the Dark theme was inconsistent across the program. Checkboxes showed the
  accent blue (Configuration > Confirmations a black strip); fields, lists and group boxes had white or almost
  invisible frames; Code View and MD View drew black submenu arrows; the internal viewer (= PE Viewer's window), File
  Comparator and Disk Map kept white menu bars; several plug-ins kept light parts.
  - **How:** the maintainer's system. Material agents captured every window, dialog, menu and control state in Dark
    and Default; three independent UI reviewers judged them (73 findings); a coordinator merged them into 35 (F-01..F-35)
    with one palette table and one rule per control kind (`review/consolidated.md`); implementation agents worked in
    three packages; two UI checkers per iteration verified the result until ITERATION PASS (3 iterations).
  - **Now, in Dark** (Default runs the old code):
    - one checkbox glyph, also in list views and trees: inside #383838, border #969696, mark #F0F0F0; disabled flat;
    - structure line #555555 for field, list, group box, separator and push-button rings; #969696 focused or default;
      #464646 disabled;
    - dark spins and date pickers;
    - dark owner-drawn menu bars in every viewer (`themes_darkmenu.h`), submenu arrows in the row ink, the row under
      a menu bar over the scrollbar column too (`ThemeMenuBarLineRight`);
    - DB Viewer, the Disk Map path bar, the Registry Editor status bar, Undelete and Renamer follow the palette;
    - pure rules in `themes_controls.h` / `themes_menu.h`.
  - **Found on the way:** a disabled password field showed its text in Dark (also before); now masked
    (`ThemeMaskPasswordText`).
  - **Traps:**
    - the first fix round made checkbox labels cut and list checkboxes slow, and round 3 regressed again; only the
      material with content inventories caught it. Dark checkboxes are now drawn through one kept DIB per thread
      (DC reset per use);
    - on the hidden desktop Default captures miss push-button strips about once per run on both builds (a capture
      artefact; the probes retake from the window DC);
    - **privacy:** a BitBlt from the window DC of a captioned top-level window returns the maintainer's real screen
      in the DWM frame. Captures showed a browser window. The probes now mask the frame (`MaskFrame`), and the
      unpushed branch was rebuilt with every such capture masked (`probe/rewrite512.py`, `verify_privacy512.py`).
      Feature 511 has the same leak (wallpaper) in eight captures in main; the maintainer decides. Any new probe
      must not commit a window-DC or screen capture with its frame.
  - **Limits:**
    - menus Windows owns, and the outer frame of the Code View / MD View / Git Client popups, stay light;
    - the text selection inside edits stays the system blue;
    - 150 % DPI and real-screen hover / focus are person checks.
  - From backlog item `dark-theme-code-view-md-view-chrome-and-program-wide-review`. The 511 items: group box frames
    fixed, PictView Zoom combo focus frame fixed, sheet tab insets fixed by code (150 % owed).
  - **Evidence:** probes `dark512_core` / `dark512_plugins` (820 captures per run), gate before3 -> after7:
    INVENTORY 0, MISSING 0, CONTROL 1 (intended). Speed against HEAD0, alternating: Dark 1.006, dialogs 1.049 /
    1.043. saltests 661,248 / 0.
  - **Reviews:** UI checkers 1-2 RETURN, 3 PASS (both); refute-first review: no MUST, no functional regression;
    16 Inbox items (`review:512`, `measure:512`).
- 513-filecomp-colors-repaint: in the Dark theme, opening File Comparator's configuration and
  clicking the *Colors* tab crashed the whole program (the 511 probe saw it as a repaint that never
  returned; 33 crash reports of 2026-12-17 were this) - now the page opens and works in Dark as in
  Default.
  - **Cause:** winliblt's `CPropSheetPageProc` (and `CDialogProc`) applies the Dark theme to a page's
    controls **before** the page's own `WM_INITDIALOG` (feature 036); a themed push button then sends
    `WM_NOTIFY` to the page. `CPropPageColors::DialogProc` broke only for `PSN_SETACTIVE` and let every
    other notification fall through into `WM_SYSCOLORCHANGE` -> `UpdateColors(CB_ERR)` ->
    `ItemChanged(-1)` -> `ColorItems[-1]`, an access violation; the main thread then sat in the crash
    handler. Default: `ThemeApplyToDialog` is a strict no-op, no early notification.
  - **Fix** (`dialogs2.cpp`): `break` for every `WM_NOTIFY`; `Preview1/2` and `ColorButtons` NULL
    from the constructor and guarded; `ItemChanged` and the colour-button commands refuse an index
    outside the item table. The shared winliblt order is unchanged.
  - **Trap (shared):** in Dark every plug-in dialog or property page built on winliblt gets
    `WM_NOTIFY` (and other messages) from its themed controls before its own `WM_INITDIALOG` - its
    handlers must be safe on state not created yet (standing rule in `CLAUDE.md`). A review scan of
    the plug-ins' `WM_NOTIFY` handlers found no other page using such state.
  - **On the way:** the fall-through also re-ran the colour refresh on every button paint
    notification; the Colors page in Default now repaints in 7.0 ms instead of 11.0 ms (captures
    identical). A different crash in the day's reports (DB Viewer's menu bar during shutdown) went to
    the Inbox (`db-viewer-a-click-on-its-menu-bar-while-the-program-closes`).
  - **Limits:** picking a colour through the popup and the Choose Color dialog is not driven (path
    unchanged) - a release-checklist line.
  - From backlog item `file-comparator-settings-the-colors-page-blocks-a-repaint-in`. Probe
    `fccolors_probe` before2 -> after: 3 FAIL (Dark crash) -> 0 FAIL, Default page captures 0 pixels
    different, medians within bounds; refute-first review: no MUST (own negative control with the old
    plug-in: 3 FAIL).
- 514-diskmap-block-table: Disk Map's map of a folder with more than about 5.5 million files wrote past
  the block table of its store (256 blocks of 1 MB; the layout fills it, not the scan) and corrupted the
  program's memory - now the number of blocks is limited only by memory, and a failed memory request of the
  scan or the layout ends it with "Not enough memory to show the map..." in the window.
  - **Store** (`Utils.CRegionAllocator.h`): Open Salamander's `a201fa3` taken over (a vector, `std::bad_alloc`);
    one catch in `CDiskMap::PrepareView`, one in `CZRoot::PopulateThreadProc`; names, arrays, log lines and
    paths throw; guards release the search handle and the new item.
  - **Trap (shared, found only by the GUI probe under a job-object memory limit):** the core's new-handler
    (`src/common/allochan.cpp`, `_set_new_mode(1)`) serves every plug-in through the shared CRT - no `new` or
    `malloc` simply fails, the box "Insufficient memory... Abort / Retry / Ignore" opens first, on the thread
    that asked (in the layout: inside `WM_SIZE`). A plug-in that wants to handle the failure itself chains its
    own handler (`Utils.CNoMemoryScope.h`: refuses at once inside a scope, else asks the previous one).
  - **Trap:** with no memory left a thread's stack cannot grow, and throwing the exception overflows it - the
    scan's and the window's thread get 1.5 MB committed at `CreateThread` (a scan level is 2.4 KB in Release,
    390 levels at most).
  - **On the way:** `ZoomIn` without a selection (NULL); the log counted a line it had not stored; a scan
    cancelled before its thread ran leaked its root; a thread that could not start left the window
    "scanning"; a failed screen copy (`CreateDIBSection`) left a black window without a word (review 1); old
    blocks kept through a rescan; no `GetDiskFreeSpaceA` with a UTF-8 path.
  - **Limits:** the start of a scan and the window's texts and icons still ask the core's box; with the memory
    used up GDI may fail to draw even the message's text (1 of 4 Release runs); a real computer out of memory
    not tried (release-checklist line: a whole system drive).
  - From backlog item `disk-map-writes-past-its-block-table-on-a-huge-folder`. Harness
    `diskmap_nomem_harness` before -> after: `fill 6000000` heap corruption -> 275 blocks intact, 58 failed
    allocations 50 defects -> 0, `deep` stack grown 600 KB -> 0; probe `diskmap514_probe` before: the program
    ends (`0xC000012D`) -> 15 of 15 PASS in Debug and Release, maps pixel-identical; two refute-first reviews
    (no MUST; round 1 SHOULD fixed, round 2 severity <= 3 to the Inbox).
- 515-viewer-close-in-box: the program crashed with heap corruption (0xc0000374, the configuration then
  reported "corrupted" at the next start) when it was closed - or the viewer window was closed - while the
  internal viewer asked "This file contains line with more than 10000 characters ... hexadecimal mode?"; the
  item saw it after F3 on a 32,000-character path, but the path length was incidental - now the viewer is never
  destroyed under its own code: the close waits until the box, dialog or menu has ended, then happens as before.
  - **Cause:** `CViewerWindow::WindowProc` had no `WM_CLOSE` handler. The exit posts `WM_CLOSE` to every viewer
    (`mainwnd3.cpp`); the modal loop of the viewer's own box dispatched it, `DefWindowProc` destroyed the window,
    WinLib deleted the `ooAllocated` object at `WM_DESTROY`, and the code that opened the box
    (`FindPreviousEOL` under the thread body's direct `OpenFile`; the context menu's `TrackPopupMenuEx`) ran on
    in freed memory. The question appears only in forced text mode (`*.txt;*.602;*.xml` masks, or text mode
    chosen) - with Auto-Select a long line switches to hex quietly; on a configuration where `.txt` opens Code
    Viewer only `.602` / `.xml` reach it.
  - **Rule (extends 143 to the core viewer, `salloopclose.h`):** the viewer thread counts the frames of the
    viewer's own code in a `thread_local` (every window-procedure call, the thread body's `OpenFile`) - never in
    the object, a handler may delete it. A close at depth <= 1 closes at once; deeper it is pending:
    `EndMenu`, the viewer's own `#32770` dialogs (owned directly or through a dialog) get Cancel, else No (a
    `CMessageBox` Yes/No refuses Cancel), else Abort; a box with only OK is left for the person (the
    "copy kept in <temp file>" box says where the only copy of the data is); a 100 ms timer repeats it for a
    box opened later; the thread's main loop sends `WM_CLOSE` once it is back at depth 0. Both `CM_EXIT` sites go
    through it, and the window's creation in the thread body is counted too. Alt+F4 / the X button
    (`DefWindowProc` sends `WM_CLOSE` from inside `WM_SYSCOMMAND`) are now carried out by the main loop a moment
    later - same result.
  - **The program's exit is different (review 3):** it waits only a short time for viewers, then
    `TerminateAuxThreads` kills their threads - `WM_DESTROY` never runs, the disk-cache copy of a file viewed from
    an archive stays in TEMP, a Debug build stops at "handles remained opened". So the exit's broadcast marks
    its `WM_CLOSE` (lParam `VIEWER_WMCLOSE_PROGRAMEXIT`) and only then an OK-only box is ended with OK.
  - **Traps:** the hidden desktop shares the window station's clipboard - a probe row using Copy Full Name
    replaced the maintainer's clipboard (now opt-in `-Clipboard`, Sandbox only); `-l` refuses a start path
    over `MAX_PATH` (the probe goes down the chain with Enter); the core's `CM_EXIT` is 734 (6051 is the
    plug-ins'); a probe that crashes the program corrupts the configuration for every later row (restore the
    backup after a failed row); `WM_ENTERIDLE` reposting a cancel could busy-loop on a box that ignores it
    (dropped, review 1); the forced No to the long-line question keeps text mode, so a huge one-line file
    is still scanned before the close (as after the person's own No).
  - **Not changed:** a long name dropped onto the viewer is still cut at `MAX_PATH` - the open item
    `drop-onto-user-menu-bar-command-line-or-viewer-long-names` owns that site; plug-in viewers not audited; a
    dialog without Cancel / No / Abort / OK waits for the person; a drag is not interrupted (at the exit the
    thread is killed as before).
  - From backlog item `heap-corruption-after-f3-on-a-32-000-character-path`. Probe `hcf3_probe` (hidden
    desktop + Windows Sandbox): before - Debug Q/X 4 of 4 access violation, 0.6.1 Release Q32000/X32000
    0xC0000374 and "configuration corrupted", Sandbox page heap Q/X 8 of 8 and context menu 2 of 2 use-after-free;
    after - hidden desktop 30 PASS (3 clipboard rows NOT DRIVEN), Sandbox 36 + 40 (page heap) + 9
    (`LongPathsEnabled` 0) + 8 (OK-box and exit rows, page heap) PASS, the clipboard holding the whole 1,000 /
    10,000 / 32,000-character name; saltests `TestNestedClose515` (661,891 checks); four refute-first reviews
    (1: drop change reverted to its own item, `WM_ENTERIDLE` dropped; 2: OK-only box left for the person; 3:
    MUST - an OK-only box at the exit got the thread killed and left the disk-cache copy, fixed by the exit
    mark; 4: no MUST, three NOTEs to the Inbox).
- 516-drop-long-names: a file dropped onto the user menu bar with a name over 259 bytes (a 400-byte
  narrow name) overwrote the bar's stack, a Unicode name outside the code page became `?`, the command
  line refused or cut long paths, the viewer cut a dropped name to 259 units, the directory line read
  the drop into 520 bytes, and a pasted copy record guessed unconvertible names - now one bounded reader
  (`SalDropFilesFirstPathU8`, `salclip`) reads the first dropped path whole (wide: < 32,767 units, WTF-8;
  narrow: strict decode from the ANSI code page, refused rather than guessed) for the user menu bar,
  the command line (inserted only when it fits the line's limit, `SalEditInsertFits`, else "The path
  specified is too long."), the viewer (`DragQueryFileW` length first, heap) and the directory line;
  paste / drop into a folder validates the `CF_HDROP` and name-map blocks before parsing and refuses a
  record whose name cannot be decoded strictly.
  - **The user menu keeps what the bar creates (reviews 1-2):** refusing at 259 bytes broke the
    binding decision "lengths follow Windows" (UTF-16 units); the user menu now loads, checks, runs,
    shows, gives an icon to and imports an item's name and command of fewer than 32,767 units
    (`SalUMItemTextFits`, `USRMNU_TEXT_SIZE`; `ExpandCommand2` and the command line on the heap,
    `CheckIfCanBeExecuted` in units incl. the batch line's `call `; the list text via
    `SalElbDisplayCopyU8` + `Cut`; tooltip via `CopyToolTipAnswer`).
  - **Traps:** heap buffers of 98 KB can fail where stack arrays could not - a user menu not loaded
    whole is never saved over the stored one (`UserMenuNotLoadedWhole`), `LoadUMI` replaces the items
    only when every copy exists (appended all at once), the configuration page never copies back a
    menu it could not copy, the import parser reports low memory (stop reason 3) and its plan fails;
    an edit control cuts what `EM_REPLACESEL` pushes past its limit (measured) - check before inserting;
    the encoding guard flags `MB_ERR_INVALID_CHARS` (the narrow list is code-page text by format,
    suppressed with a reason).
  - **Left:** the user menu's arguments (32,772 bytes), initial directory and icon (`MAX_PATH`), a name
    typed in the configuration list (the shared list's buffer) and the icon dialog's file field stay
    byte-limited - logged on `259-byte-limits-kept`; an older build drops a user menu item over 259
    bytes at its exit save; a refused copy / move still falls back to the shell's own drop target.
  - From backlog item `drop-onto-user-menu-bar-command-line-or-viewer-long-names`. Scratch harness
    `probe/measure.cpp` before (stack canary overwritten by a 400-byte narrow name, 87 CJK -> `????`,
    300 units refused / cut to 259) -> `probe/measure_after.cpp` all PASS (negative control: 2
    mutations caught); `probe/um_check.cpp` 4 PASS / mutated to bytes 3 FAIL; saltests 661,968 checks
    (`TestDropFirstPath516`, import `maxNameCmd`); drag and drop and the clipboard NOT DRIVEN (release
    checklist); four refute-first reviews (1: MUST - the bar created buttons the user menu could not
    hold; 2: MUST - the 259-byte refusal broke the lengths decision, the limits lifted; 3: no MUST, low
    memory could empty the stored menu; 4: no MUST, the page copy) plus a read-only second opinion.
- 517-menu-popup-captions: in all eight shipped translations the top menus of six windows (internal
  viewer, File Comparator, Disk Map, two FTP menus, ZIP SFX) showed the last popup's caption on every
  popup (Czech viewer: seven times "Nápověda"; 66 menus in all 11 language folders) - the merge keyed
  every popup by id 0 since 038. Now a popup is keyed `#popup:<anchor>:<rank>` (anchor = id of the
  first command after it) and carried only when its shape agrees (`PopupShape`: chain length, command
  sets, no command moved between popups - else a gap); a string is matched by its id, so removing a
  bundle needs no re-key (084's hazard: main 1074 gaps a language, now 0). `translate.menucheck`
  fails a translated menu that gives popups with different English one caption - in the merge (exit
  1 after writing) and in the language-module build (languages it builds). 273 captions restored from
  3945ecf7, 8 translated, pins for cs/sk/ro "&Log", fr "&Options" (with `IDS_FFMENU_OPTIONS` kept
  "Op&tions": the Find dialog's "N&om:" owns Alt+O, the menu bar takes Alt first), fr zip "&Fichier",
  nl "B&ewerken" / "&Help". Traps: the accelerator dedupe treats a flat MENU section as one scope;
  a `#text` pin rewrites every row of that English text, also strings of other menus; restored
  originals can share a letter with the host dialog (Inbox). Ukrainian (off) keeps English popups
  until merged. `build_langs.ps1` now quotes translator paths with spaces (they hung the export).
  From backlog item `translated-menus-show-the-last-caption-on-every-popup`. menucheck main 253 pairs
  / 66 menus -> 0; built `.slg` 48 menus -> 0; 28 unit tests (22 of 25 fail on main); four
  refute-first reviews (1: MUST build check on disabled languages; 2: no MUST, carry across moved
  commands; 3: MUST the French Find Alt+O; 4: clean) plus a read-only second opinion.
- 518-path-length-recycle-bin: deleting to the Recycle Bin destroyed items without a word - a folder
  holding a path longer than the shell recycles was deleted permanently, and once one item of an
  operation was destroyed the rest of the operation went with it (Find's Delete too); the panel and
  the worker counted the limit in UTF-8 bytes, so a Cyrillic folder of 184 units (324 bytes) was
  refused as "too long". Now every delete to the Recycle Bin (panel, worker for masks, Find) goes
  through `CShellDelete` (`salshdelete.h/.cpp`): `IFileOperation` with a sink whose `PreDeleteItem`
  vetoes an item the shell offers without `TSF_DELETE_RECYCLE_IF_POSSIBLE` (the veto stops before
  anything is touched, also across processes); the operation runs in the system's surrogate
  (`CLSCTX_LOCAL_SERVER`, `dllhost.exe`, not long-path aware - as deep as File Explorer; the own
  process is the fallback); the set-aside items are named in one question (delete permanently, cannot
  be restored, default No), and a report lists what is still there with the reason (copy-engine codes
  mapped to Win32 texts, `SalShDelErrorCode`). Lengths are counted in UTF-16 units (`salpathfits.h`,
  `SalPathFitsU8`; the shell's parse limit 32,746).
  - **The limit, measured:** out of process 259 UTF-16 units of the path's short (8.3) form (or of the
    path, whichever is shorter - a 3,000-unit path of 200-letter folders is recycled), in process 259
    units of the path; a volume without 8.3 names (most data drives) has short form = path.
  - **Traps:** one long FILE in a batch makes the shell offer every item of it without the recycle flag
    (classic-length batch, longer items alone shortest first, a retry alone only for a batch
    set-aside); `GetAnyOperationsAborted` is TRUE also after a skip and `PerformOperations` may succeed
    after a cancel (cancel by code only); each shell operation costs ~2 s (network / removable / SUBST
    drives and drives that refused a classic-length item set aside up front - learnt only from a path of
    classic length, never through a link; size and depth limits learnt per volume); a name ending with
    a space or a dot is trimmed by the shell (never handed over); "30 separators" (review 8) was an
    artefact of folders whose short names were 8 letters; MSBuild's file tracker ignores `%TEMP%`, so an
    incremental build of a worktree there misses header changes (rebuild a negative control).
  - **Left:** short-form lookups for every item and the walk's measure (Inbox
    `recycle-bin-delete-reads-the-short-form-of-every-item-before`); the probe's guard against a running
    surrogate (Inbox); over-quota files, `LongPathsEnabled=0`, paths of 32,747-32,766 units not measured;
    the masks mode clears the read-only attribute as before; person checks (the program's own recycle
    question, Find Shift+Delete, a "don't move to the Recycle Bin" drive, the surrogate's windows in
    front) are release-checklist lines.
  - From backlog item `one-path-length-rule-and-the-recycle-bin-limit` (merged with
    `recycle-bin-delete-that-ends-half-done-is-not-reported`). Probe `rb518_probe.ps1` 9 PASS / 7 FAIL
    (build of `main`) -> 40 PASS / 0 FAIL (20 rows); saltests 662,100 checks (`TestPathFits518`,
    `TestShellDelete518`); ten refute-first reviews (1-9 each with a MUST: one operation per refused
    item, SUBST drives, mixed volumes, the drive type through links, the volume of a link, two speed
    limits, the surrogate, the short-form rule; 10: no MUST, severity 1-3 to Inbox) plus read-only
    second opinions.
- 519-code-page-path-calls: five core places handed the core's UTF-8 paths to code-page Windows calls -
  a move with *Copy security* of an accented, Chinese or long name stopped with "Error Reading or
  Writing Owner or Permissions"; Calculate Occupied Space said "Unable to get compressed file size" for
  such compressed files on a volume without 8.3 names; Drive Information showed no mount point or GUID
  for a mount folder named outside ASCII; an unlistable share named outside the code page could not be
  listed, connected or signed in to; the bug report's module line showed `?`. Now: `SalGetNamedSecurityInfo`,
  `SalGetCompressedFileSize`, `SalGetVolumeNameForVolumeMountPointU8`, `SalGetModuleFileNameU8`
  (`salfileio.h`), a wide UNC chain (`CheckAndConnectUNCNetworkPath` takes the root whole,
  `ConnectUncRootW` = the Windows 7+ flow of the removed `RestoreNetworkConnection`, plug-in service
  `SalWNetAddConnection2InteractiveU8` with UTF-8 strings), the Explorer-extension registration wide
  (not shipped).
  - **Traps:** the \\?\ form of `SalPathToWExtAlloc` drops the trailing backslash that
    `GetVolumeNameForVolumeMountPointW` needs (put back); the 8.3 retry of the old compressed-size code
    hid the failure on C: (8.3 names on) - the probe needs a volume without them; a move within one
    volume keeps the descriptor anyway, so a probe proves the missing error and the moved item; the old
    `FileExists` refuses folders; `WNetAddConnection2` never reads `lpComment` (a plug-in need not fill it);
    `GetResolvedPathMountPointAndGUID` overran its stack buffer for a path of `MAX_PATH` bytes (now refused).
  - **Left:** the volume walk still cuts at `MAX_PATH` bytes (Inbox
    `volume-checks-cut-a-path-at-max-path-bytes-before-resolving`); dead `CEnterPasswdDialog` /
    `IDS_RECONNET_*` (Inbox); Windows' real sign-in dialog and a bug report from a non-code-page folder
    are release-checklist lines.
  - From backlog item `moving-with-permissions-reads-them-by-a-code-page-call` (merged with four items:
    occupied space, UNC sign-in, volume names, bug-report module line). Probe `cp519_probe.ps1` 18 PASS /
    8 FAIL -> 26 PASS / 0 FAIL (Debug seam `TC_PROBE_UNC_*` for the UNC rows); saltests 662,134 checks
    (`TestWrappers519`, real compressed files and junctions); two refute-first reviews (no MUST; two
    SHOULDs fixed) plus a read-only second opinion.
- 520-forbid-cp-calls: the core keeps names as UTF-8 but is built without UNICODE, so every un-suffixed
  Windows file call was the code-page one and named another file for accented, Chinese or long names -
  each case was found one at a time (088-519). Now the compiler refuses them: `src/common/salnocpcalls.h`
  (included last by `precomp.h`) lists 188 code-page functions with `#pragma deprecated` and makes C4995
  an error in every configuration; an exception is `#pragma warning(suppress : 4995) // code-page call:
  <reason; item slug>` on the line before a one-line call (54, `check_cp_calls.py --list`: the Debug handle
  tracker, older plug-ins' code-page services, the 069 places, the copy hook). The 188 sites of the Debug
  build were converted (new `SalGetDriveTypeU8`, `SalGetVolumeInformationU8`, `SalGetDiskFreeSpace(Ex)U8`,
  `SalWNetGetConnectionU8`, `SalEnumNetDisksU8`, `SalGetPathFromIDListU8`, system folders; `ExtractIconsW`;
  `salfileurl.h` decodes a browser's %-escaped UTF-8 in `file://`), their code-page fallbacks removed, or
  marked. `tools/check_cp_calls.py` runs at every `build.cmd` (marks, any spelling of 4995, `__pragma`,
  `/w14995`, project PCH opt-outs, code-page `SHCNF_PATH`, shlwapi path functions, `GetProcAddress`
  literals); `build.cmd full` runs `--negative-control` (an added call must fail with C4995 against the
  build's own PCH).
  - **Traps:** a member named like a Windows function is flagged (viewer `OpenFile` renamed); a multi-line
    call is reported at its last line, so `suppress` needs the call on one line; the negative control must
    use the recorded compiler host (x86-hosted, C1853) and private copies of the PCH/PDB/IDB (`/Zs` still
    writes the PDB); removing a code-page fallback can turn "" into a crash (`strrchr(...)+1` at start,
    review 1); `PathCreateFromUrlW` reads `%XX` per byte; an icon location copied through `CP_ACP` lost
    icons outside the code page (review 2); MSBuild of the core without `OPENSAL_BUILD_DIR` writes into
    `src/vcxproj/`.
  - **Left:** older plug-ins' code-page services stay marked (`plugin-ansi-services-interface-decision`);
    a network share named outside the code page and overlay icons under such a folder are release-checklist
    lines; small guard gaps (15 unlisted functions, `system_header` + `/external:W0`) are Inbox
    `the-code-page-call-guard-of-the-core-has-small-gaps-left-by`.
  - From backlog item `forbid-code-page-windows-file-calls-in-the-core`. Probe `cp520_probe.ps1` 13 PASS /
    3 FAIL (URL-LONG, URL-PCT8, URL-PCT1) -> 16 PASS / 0 FAIL, NET-INTL not driven; saltests 662,201 checks
    (`TestWrappers520`, `TestFileUrl520`); three refute-first reviews (4 + 1 MUST fixed, the third none)
    plus a read-only second opinion (11 findings, 9 fixed).
- 521-plugin-cp-calls: the plug-ins receive names in UTF-8 as well and are built without UNICODE, so a
  plain Windows file call compiled and failed only with accented, Chinese or long names (code-page
  fallbacks that passed UTF-8 bytes to `CreateFileA`; FTPS's OpenSSL folder and the ZIP
  self-extractor's icon change and settings dialogs - both unreachable in the shipped build). Now
  feature 520's guard binds the shipped plug-ins, their helpers and the shell extension: each
  `precomp.h` includes `salnocpcalls.h` last (21 on plug-ins, fcremote, tcgitaskpass, salextx64 - 24
  guarded projects; DB Viewer's two sources without the precompiled header include it themselves),
  the 183 C4995 sites of the Debug build were converted to the wide functions (ASCII resource / system
  DLL / drive-root places, FR-008), renamed (members named like a listed function: viewers'
  `OpenFile`, `GetOpenFileName`, `CResEdit::BeginUpdateResource`, Registry Editor's `PathAppend`, ...)
  or marked (36: the Debug handle tracker's 30 twins, 3 calls of the interface's `GetDiskFreeSpace`
  method, File Comparator's header fallback, the copy hook's 2 `GetShortPathNameA`).
  `check_cp_calls.py` finds the guarded projects from `salamand.sln` + `plugins.cfg`, reports (never
  fails) the 11 off plug-ins with a count, the vendored 7za / exif / sqlite and the projects not built
  in x64; it expands `ClCompile` wildcards, reads every form of the precompiled-header setting
  (anything but Use / Create = not using), fails closed on an item it cannot read, follows every
  quoted include (`.rh2` too; vendored headers get the C4995 rule only), requires an opt-out source's
  guard before its code and outside a warning push, and reads every `Directory.Build.*`;
  `--negative-control` also compiles against Checksum's precompiled header.
  - **Traps:** a header included after the guard (PictView's ATL in `wiawrap.cpp`) gives C4995 inside
    the system header - move it into `precomp.h` before the guard; the guard needs `src/plugins/shared`
    on the include path (`htmlhelp.h`, also the 085 probe); the shell extension is not built by
    `build.cmd` (direct MSBuild); Visual Studio writes "not using precompiled headers" as an empty
    element, and a project may list its sources with a wildcard (`gc*.cpp`); a probe whose fixture root
    equals the run's scratch folder deletes it.
  - **Left:** the converted ZIP self-extractor code and FTPS are unreachable in the shipped build (no
    `.sfx` package and no OpenSSL libraries ship - features 106, 212), so not driven and owed to nobody;
    the check's nested-import and split push / pop gaps are Inbox
    `the-plug-in-code-page-call-check-misses-items-of-nested`; a header a precompiled header reads before
    the guard is not refused (as in 520).
  - From backlog item `forbid-code-page-windows-file-calls-in-plug-ins`. Probe `cp521_probe.ps1` 10 PASS /
    0 FAIL / 3 NOT DRIVEN (viewers and ZIP pack on Chinese / Czech names, clean exits; the three rows
    unreachable); saltests 662,211 checks (`TestModuleName521`); check self-test 78 / 0; negative control
    6 / 6 Debug and Release; five refute-first reviews (MUSTs in rounds 2-4, all gaps of the check; round
    5 none) plus a read-only second opinion (5 findings fixed).
- 522-plugin-encoding-strict: four shipped plug-ins still showed or stored a name in the wrong encoding,
  and the plug-in scan of `check_encoding.py` was only a report: UnISO HFS+ turned an unpaired
  surrogate in a file or volume name into U+FFFD (lenient `CP_UTF8`), UnISO Joliet / ISO 9660 / UDF
  8-bit / XDVDFS and TAR re-read a WTF-8 name in the code page (`EnsureU8Name` / `ConvertNameToU8` used
  the strict UTF-8 probe), Renamer's preview showed such a name as mojibake, and DB Viewer's *Columns*
  dialog showed a length of 1000 or more as `1Â 024` (UTF-8 no-break space read in the code page). Now
  the stored-name rule is `SplStoredNameIsU8` (`splnameread.h`: ASCII, UTF-8 or WTF-8 kept byte for
  byte), HFS+ converts with `SplWToU8`, Renamer's preview with `SplU8ToW`, DB Viewer recomposes the
  length text (`fieldlen.h` `DbvSizeTextToW`: the number as UTF-8, the words in the code page; no new
  string, no interface change), and `build.cmd` runs `check_encoding.py --plugins --strict`: a finding
  in a source a shipped plug-in compiles fails the build, the off plug-ins stay a report
  (`[shipped]` / `[report only]`, `SHIPPED: n`, `--self-test-plugins`).
  - **Traps:** the shipped set comes from `check_cp_calls.guarded_projects` (521) and must be compared
    without case (7-Zip's project names `..\fstreams.cpp`, the file is `FStreams.cpp`); `plugins.cfg`
    is read as the build reads it (`ON` and `on`); a missing project file fails closed; the HFS+ volume
    name is read whole and becomes the `\HFS (<name>)` label when it fits the listing's limit
    (`hfslabel.h`); a refused label resets `bSkipRootParent`, so the volume is the folder `\HFS\<name>` as
    before 522 (a first fix with a 127-byte budget made the name disappear - review round 2); every
    xorriso HFS+ hybrid shows "Cannot read sector #00000020." twice (322, not this feature).
  - **Left:** code-page bytes of an 8-bit name that happen to form WTF-8 are kept as bytes (as valid
    UTF-8 already was); askpass's lenient conversion is a marked false positive; item
    `tar-wtf8-names-read-in-code-page` is fixed by this feature (left open for the maintainer).
  - From backlog item `plugin-encoding-scan-strict-in-build`. Probe `enc522_probe.ps1` 9 PASS / 5 FAIL
    -> 14 PASS / 0 FAIL (HFS+, Joliet, TAR unpack names, Renamer preview cells, DB Viewer length cell);
    saltests 662,259 checks (`TestEncoding522`, mutation of the stored-name rule -> 3 failed); strict
    scan on main's tree SHIPPED 8 -> 0 on the branch; three refute-first reviews (round 1: the gate
    missed shipped files named in another case, `plugins.cfg` `ON`, a missing project; round 2: the HFS+
    label rule; round 3 none) plus a read-only second opinion (3 findings, fixed).
- 523-regression-suite: nothing ran the main operations over long paths and foreign names in the whole
  program before a release, and the suite written for the fork comparison of 2026-12-20 reported the 0.6.1
  crash of F3 on a 32,000-character path as passed (its verdict ignored crash events and the close) - now
  `tools/regression/run-regression.ps1` runs browse, copy, move, delete, rename, find, view, compare, pack and
  unpack over prepared names (accented, Chinese, emoji, NFD, unpaired surrogates, special and paired names)
  and paths of 259 / 260 / 300 / 1,000 / 32,000 characters in Windows Sandbox, in four states (code page 1250 /
  "Beta: Use Unicode UTF-8" x `LongPathsEnabled` 1 / 0), about 72 minutes. A row fails on any crash evidence
  (the process ended, unresponsive, crash window, exit code, bug report, WER dump, Application-log event - read
  after the suite closed the program) and on the disk (manifest of every item with its SHA-256); a state fails
  when it did not finish, its suite did not end normally, it skipped a group, or it left crash evidence no row
  names; the host's registry key, clipboard and leftover sandbox session clients are checked. KNOWN rows
  (`known-failures.json`) name their owning backlog item. Fixed on the way: Ctrl+C / Ctrl+X of a selection
  with `dot.`, `space `, `CON` put nothing on the clipboard, and of `twin.` beside `twin` (also below a folder
  `twin.` in the tree view) put `twin` there - now the program's own CF_HDROP carries a path Win32 would read as
  another item (a component ending with a dot or a space, a bare device name `CON` / `nul` / `COM1`-`COM9`; not
  `NUL.txt` or `COM0`, ordinary files on Windows 11) as `\\?\` (`salexactpath.h`), and its own paste takes back
  only `\\?\X:\` / `\\?\UNC\`; the viewer's title of a long path showed its first 259 bytes - now `...` and
  the end; legacy names of ZIP (CP852, no UTF-8 flag), TAR, CAB and ISO 9660 images became U+FFFD under "Beta:
  Use Unicode UTF-8" - now read in the system locale's legacy code page (`spllegacycp.h`).
  - **Traps:** the sandbox speaks the host's language (Czech system dialogs) and the shell's windows in
    `dllhost.exe` draw their buttons in a `DirectUIHWND` (UI Automation); `WM_GETTEXT` to the viewer converts
    through the code page (`InternalGetWindowText`); .NET's clipboard reader cuts names at MAX_PATH and
    `ZipArchive` turns WTF-8 names into U+FFFD (own readers); `ZipArchive` stamps the current time (the
    generator sets a fixed one); a manifest depends on its root folder; every `wsb connect` leaves a
    `WindowsSandboxRemoteSession.exe` that outlives `wsb stop`; Windows PowerShell 5.1 only (`Get-FileHash` and
    `native.cs` fail when started from PowerShell 7's environment).
  - **Left:** Copy and the permanent delete refuse `dot.` / `space `
    (`copy-refuses-a-file-whose-name-ends-with-a-dot-or-a-space`); the Recycle Bin's set-aside items are not
    deleted after Yes (`delete-to-the-recycle-bin-leaves-what-the-recycle-bin`); pack / archive listing over 259
    bytes (`plug-in-interface-for-long-paths`); drag and drop and the shell context menu still bind `twin.` to
    `twin` (`drag-and-drop-and-the-shell-context-menu-act-on-twin-when`, older); the tree view's Ctrl+C is not
    driven by the suite (`regression-suite-ctrl-c-in-the-tree-view-and-an-end-to-end`); the off UnMIME and
    UnRAR keep the code-page reading; whether the run joins the release steps
    (`run-the-long-path-and-unicode-regression-suite-before-every`, decision).
  - From backlog item `long-path-and-unicode-regression-suite`. Full run 1 218 PASS / 2 FAIL (legacy ZIP under
    UTF-8) / 28 KNOWN -> full run 2 224 PASS / 0 FAIL / 28 KNOWN; negative controls: the 0.6.1 build fails
    `view_lp32000` (crash 0xC0000374), `browse_s` and `browse_p`, and in a UTF-8 state the four legacy-name
    unpack rows (ZIP, TAR, CAB, ISO); a manifest with one added item fails the copy row; `nc_known.ps1` /
    `nc_state.ps1` and their mutants; after the reviews browse + unpack in all four states 108 PASS / 0 FAIL /
    4 KNOWN; saltests 662,353 (`TestLegacyCp523`, `TestExactPath523`); four refute-first reviews (round 1: 2 MUST
    - a failed state reported 0 rows and exit 0, leftover sandbox session clients - and the `twin.` clipboard;
    round 2: `\\?\Volume` paste, Windows 11 device names, the other archive plug-ins; round 3: the tree view,
    `COM0`, over-flagging not caught; round 4: none above severity 3) plus a read-only second opinion (codex).
- 524-byte-limits-kept: path limits in the core counted UTF-8 bytes against `MAX_PATH` where Windows counts
  UTF-16 units (or has no 259 limit at all), so a folder of 87-174 CJK letters or 300 ASCII letters was "too
  long" - now each place takes what Windows takes there: Compare Directories marks folders of any length
  (heap buffers); `-L/-R/-A` take any length Windows opens and a running copy receives them through a
  version-checked hand-over mapping (`TL_CAPS_LONG_CMDLINE_PATHS`; an older running copy is not asked, the
  path is refused, never cut; a request whose paths cannot be read is not acknowledged); `-c` as long as
  Windows opens it (beside the program, in `%APPDATA%`), a relative one that fits nowhere refused (was cut
  and used); hot paths of any length (a longer stored one was read as empty and lost at the next save; the
  settings import too); 7-Zip (the program's own commands) takes archives, targets and list files of any
  length with the deepest fitting folder as its working folder, RAR and custom archivers 259 units (a
  working folder is the folder or its short form, R1: folder + `\` <= 259 units); Pack takes a long archive
  name for an external packer and a plug-in built for 107+, Unpack a long target for an external
  unpacker; User Menu lists, arguments (32,766 units), initial folder (its short form when longer) and icon
  of any length; Archive Update > Copy Selected To copies items over 259 units itself (asks first, replaces
  through a temporary file); the rescue path (Documents or the configured one) whole; the core's folder
  picker callers on heap buffers; the in-place list edit takes 259 units of any letters (3 x MAX_PATH bytes)
  and owners show a longer stored text marked `Cut` (469); the archivers' auto-configuration searches
  folders by units.
  - **Traps:** a started program's current folder is limited to 258 units + `\` even with long-path
    awareness (`ERROR_DIRECTORY`), and `cmd.exe` enters a longer one with `cd /d` but nothing starts there;
    `CProcessList` must keep its pre-524 size readable both ways (`TL_PROCESSLIST_SIZE_BEFORE_524`); a
    stored value longer than the old load buffer was silently replaced and saved over (hot paths, User Menu
    arguments / folder / icon, the rescue path); `GetIfPathIsInaccessibleGoTo(path, TRUE)` would have
    compiled as a size of 1; an overwrite in place of a long copy target loses the old file when the copy
    fails (review 1); `GetOurPathInRoamingAPPDATA` measured bytes (review 2); the interface widened the
    archive name for plug-ins (097), never the extraction target; the probe's Windows PowerShell started
    from PowerShell 7 lacks `Get-FileHash`; an ended program's `SAL*.tmp` makes the next start ask.
  - **Left:** the plug-in interface keeps MAX_PATH bytes for the folder picker
    (`folder-picker-other-dialogs-refuses-over-259-bytes`), the extraction target
    (`archiver-plug-ins-extract-target-in-maxpath-bytes`) and `SALCFG_IFPATHISINACCESSIBLEGOTO`; the
    other callers of the roaming settings folder and folder shortcuts
    (`appdata-folder-and-folder-shortcuts-in-maxpath-bytes`); RAR's 259-unit rule not measured on a real
    Rar.exe (`measure-rar-console-at-259-260-units`); the hand-over across elevation waits 5 s
    (`long-path-hand-over-elevated-sender-waits`); labels of hot paths stay display text cut at a whole
    letter.
  - From backlog item `259-byte-limits-kept` (merged five items). Probe `pr524_probe.ps1` before: every
    item row FAIL (20 rows) -> after 85 PASS / 0 FAIL / 0 NOT DRIVEN (39 rows, the mixed-version hand-over included); negative controls on main (+ the picker seam):
    ARC-COPYSELTO 3 FAIL, RESCUE 5 FAIL, ELB 3 FAIL, UM 7 FAIL, HOT-SAVE FAIL, CFGC 2 FAIL, ARC-EXTRACT,
    UNPACK-DLG-C300, PACK-DLG 2 FAIL; saltests 662,440 (`TestLongLimits524`, the hot path import); four
    refute-first reviews (round 1: 2 MUST - `-c` capped at 259 units, Copy Selected To overwrote in place;
    round 2: 1 MUST - `-c` in `%APPDATA%` in bytes; round 3: 1 MUST - Pack refused plug-in archive names by
    bytes; round 4: none above severity 3) plus a read-only second opinion (codex).
- 525-fixed-path-buffers: **the core still held users' paths in 332 of its 974 fixed buffers, some of them 98 KB on the stack of
  recursive functions** - a folder over 780 characters was not refreshed by itself, Convert, Make File List and "C:sub" failed in
  folders Windows opens. Now every fixed path-sized array of the core (642) is listed with its class and reason in
  `tools/path_buffers.tsv`, `tools/check_path_buffers.py` (run by `build.cmd`) fails when one is added, a path lives in a heap type
  (`CSalMaxPathBuffer`, `CSalHeapArray`, `CSalPathBuf`, `CSalHeapString`) and no array of the long-path size is on the stack
  (functions with a frame of 32 KB or more: 89 -> 1). The remembered folder of a drive and the Make File List name have any length.
  - **Traps:** 0.6.1 drops its whole plug-in list, or reports an error at each start, when a stored value does not fit its
    260 bytes: longer values have names of their own (`DLL Long`, `Default Directories Long`, `Make File List Name Long`);
    `sizeof` of a heap type is a pointer; `GetRootPath`, `SalGetFullName`, `SalParsePath` take the size of the buffer; Make File
    List with *Append* deleted the user's file when the list failed (old defect, found by review); `GetLongPathNameW` of a plain
    path loses a trailing dot; the check's first scanner skipped functions returning `char*`.
  - **Left:** the plug-in interface (`plug-in-interface-for-long-paths`), a tree row below 780 bytes
    (`tree-view-limit-of-780-bytes-below-the-root`), `make-file-list-append-decides-before-opening`.
  - From backlog item `fixed-path-buffers-in-the-core-replaced-by-a-path-type`. Probe `pb525_probe.ps1` before: REFRESH,
    CONVERT, MFL, DRIVE, LISTNAME, APPEND-FAIL, PLUGLONG FAIL -> after 40 PASS / 0 FAIL; saltests 662,523; three review rounds
    (round 1: 2 MUST, round 2: 1 MUST, round 3: none above severity 3).
- 526-lossy-code-page-fallbacks: **names were still turned into the code page in the last few places** - the "alternate streams will
  be lost" question showed `??` and left names out (or did not come when the names could not be read), a typed command failed with a
  COMSPEC shell in a folder with Czech or Chinese letters, a custom external packer got another file's name in its list. Now
  names stay in UTF-8 / UTF-16 to the end (`salstreamlist.h`, `salcomspec.h`, `salshellname.h`, `salpacklist.h`), what a packer's code
  page cannot write is refused aloud, and each of the 225 lines left with the code page is sorted in the feature's
  `code-page-lines.tsv` (`check_lines.py`). `recommendation.md`: do not set `activeCodePage=UTF-8` now - stored passwords and old
  files would be misread.
  - **Traps:** "Reload Environment Variables" (on by default) replaces COMSPEC at the start, so a probe that sets it proves
    nothing; the policy "do not run" was asked with the quoted shell and let it through; in a packer's list only file names are
    written - the source folder and empty folders must never be a reason to refuse (both were regressions of this feature, found
    by review); a selection of the viewer is bytes of a file, also when they are valid UTF-8 (`CTextDataObject`); `Execute()` = -1
    fell through the switch of a question and went on.
  - **Left:** `SalU8ToACP` still loses letters for old plug-in services (`plugin-ansi-services-interface-decision`);
    `move-into-an-existing-folder-loses-the-folder-streams`; a packer marked "ANSI" that in fact reads UTF-8 needs
    `$(ListUnicodeFullName)`; long shares, server links and dragged text are proven by reading only.
  - From backlog item `lossy-code-page-fallbacks-for-icons-shares-and-streams` (merged four items). Probe `cp526_sbx.ps1` (Windows
    Sandbox) before: 7 of 13 rows FAIL -> after 14 PASS / 0 FAIL, three negative controls; saltests 662,604; two review rounds
    (round 1: 2 MUST, round 2: none).
- 527-plugin-utf8-services: the services the program gives to plug-ins answered in the code page, so sizes, times, counts, error texts,
  command names and picked folders showed `?` or named another folder - now interface **112** has a UTF-8 or UTF-16 variant of each
  (`contracts/plugin-api-112.md`), every plug-in of the tree uses them, the SDK headers state the encoding of every service
  (`// encoding:`), and `tools/check_plugin_services.py` fails the build for a call of a replaced one. The old services are unchanged,
  proven with a plug-in built before the change.
  - **Traps:** names of conversion tables stored by older versions are compared by converting the raw name forward, never back (932 /
    936 / 949 / 950 lose letters); a file's *content* in a code page still goes to the clipboard by the old service, marked
    `// code-page content:`; `CPlugins::Save` clears the list of plug-ins, not a plug-in's own settings key, so a *Long* value must
    be deleted when the short one is written, and the short one is read first; a probe's FTP client runs in passive mode, else Windows
    Firewall asks on the real desktop.
  - **Left:** titles, check box texts and column names (`plug-in-captions-and-column-names-only-in-the-code-page`); the checker's
    blind spots (`the-plug-in-service-check-can-overlook-a-call-after-a-wide`); file dialogs with a 259-byte buffer
    (`folder-picker-other-dialogs-refuses-over-259-bytes`).
  - From backlog item `plugin-ansi-services-interface-decision`. Probe `gui527_probe.ps1` before: 4 FAIL -> after 32 PASS / 0 FAIL;
    `svcprobe` 0 different (old plug-in), 0 wrong (new); saltests 663,102; three review rounds (1 MUST, 1 MUST, none).
- 528-plugin-long-paths: folders deeper than 259 bytes inside an archive, on an SFTP or FTP server and in the Registry Editor could not be
  opened, were left out of the panel or showed an error box at every step - now they open, copy, delete and rename like any other (plug-in
  interface **113**, `specs/528-plugin-long-paths/contracts/plugin-api-113.md`; limit 32,767 UTF-16 units, 512 for registry keys).
  - A plug-in declares its size (`GetPathBufferSize`, `GetArchivePathBufferSize`) and gets the `...Ex` methods with the size of every buffer; one
    built earlier, or one that declares nothing, works as in 112. Every call is judged by the plug-in that **receives** it (`salfspathfits.h`,
    `sallistingname.h`): an archive may be listed by one plug-in and edited by another.
  - Traps: a longer limit makes harmless recursions deadly - an archive 4,000 folders deep overflowed the stack when its listing was released;
    walk a listing in a loop. `GetLastError()` after a refused `AddFile` tells a too long item from low memory. libssh2 sends one request of
    at most about 32 KB. A default body of a new method must refuse and never call the old one (it writes `MAX_PATH` bytes blindly).
  - Data loss fixed on the way: Registry Editor deleted or renamed another key than the one focused; 7-Zip removed the archive before its
    replacement had the name.
  - Limits: CAB 255 bytes (format), SFTP 32,500 bytes of paths in one request, ZIP pack masks 780 bytes; Folders, the samples and the switched-off
    plug-ins keep 259.
  - From backlog item `plug-in-interface-for-long-paths`. Probes `arc528`, `focus528`, `srv528`, `hostile528`, `old528` (112 plug-ins in the new
    program): 280 rows PASS, 0 FAIL (before: 25 boxes, 1 of 4 files copied, the addresses refused); three rounds of review, 1 MUST in the first.
- 529-ftp-local-long-paths: an FTP download into, or upload from, a local folder deeper than 259 bytes failed or stayed in the queue
  (sooner with Czech or Chinese names), and Batch Rename refused new names and patterns over 519 bytes, deep subfolders and a deep panel
  folder - now both work up to Windows' limits (255 units a name, the long form's 32,766 a path, counted in UTF-16 units) and never cut
  a name. The FTP disk work, dialogs and data connection keep paths on the heap; an invalid server name is made valid without a cut
  (`src/common/salvalidname.h`); Batch Rename walks subfolders by a loop (4,100 levels), reads manual mode's real lines
  (`CManualLines`), survives a regex stack overflow (`_resetstkoflw`) and stores long values under `<name> Long` (rule 525).
  - Traps: in a band just below the long form's limit (measured 32,751..32,766 units with `\\?\` on `C:`) Windows refuses a create
    with 206 and `GetFileAttributesW` answers **0** with the last error untouched - read as "exists", the FTP automatic rename numbered
    forever; the FTP loops never take 206 for a taken name (a core fix testing the last error was a no-op and was reverted). A
    multi-line edit's `WM_SETTEXT` sends no `EN_CHANGE`.
  - Limits: View (F3) of an FTP file with a long name is refused by the core's disk cache (260's byte rule); the shared rule overcounts
    the real limit by about 16 units (Inbox).
  - From backlog item `ftp-local-long-paths` (absorbed two Renamer items, carried over the stopped run 282). Probes `ftp529` 5 / 16 ->
    22 / 1 (VIEW), `ren529` 22 / 14 -> 36 / 0; regressions 199, 206, 207, 209, 210, 215 (passive wrapper), 254 pass; two reviews, 1 MUST
    in the first.
- 530-viewer-utf16-text: the internal viewer showed UTF-16 text as garbage, Find Files missed text in UTF-16 files and letters whose case
  or encoding differed, and the DB Viewer's Find took every letter outside the code page for `?` - now the viewer shows, wraps, searches,
  selects and copies UTF-16 LE / BE by whole characters (chosen by itself or in *Convert*), Find Files finds the typed text in UTF-8, UTF-16
  and the code page with *ignore case* and expressions for all languages, and the DB Viewer compares Unicode cells as they are.
  - One set of rules in `src/common/`: `saltextenc.h` (detection, decoding), `saltextsearch.h`, `salregexu.h`, `saltextgrep.h` (Find Files),
    `saltextlayout.h`; the viewer's code for UTF-8 / UTF-16 is `src/viewer4.cpp`, code page content and hex mode keep their old path.
  - Traps: a file detected as UTF-16 may go on in single bytes (PowerShell `>`, then cmd `>>`) - search both, and do not count one byte
    beside a zero byte; an expression must be tried on an empty cell; a detection that reads its sample byte by byte costs 6 to 8 % on
    small ASCII files.
  - Fixed on the way: Find Files looped for ever on an expression, a file over 40 MB and a line over 10,000 characters; copying more than
    4 GB allocated a too small block; the DB Viewer's search history came back garbled.
  - Limits: an expression is not compared with UTF-16 text inside a binary file; no normalisation (`e` + accent is not `é`) in the
    viewer and Find Files; the mark decides the encoding shown.
  - From backlog item `internal-viewer-shows-utf-16-text-as-garbage`. Probe `utf530` 130 PASS / 0 FAIL, and 3 rows (11 searches) added by the review;
    regressions 311, 397, 398, 446 pass; two reviews, 2 MUST in the first.
- 531-one-time-code-dpapi: an SFTP server that asked for a one-time code got the saved password as the answer and the login failed; saved FTP,
  proxy and SFTP passwords were only scrambled, or under a weak key derivation with a Master Password - now every question that is not
  the plain password prompt is shown, a key or a password followed by a second step works, and passwords are stored with DPAPI, or with
  PBKDF2-HMAC-SHA256 (600,000) and AES-256-GCM under a Master Password. Older values stay readable and are converted at the next save.
  - Rules: `src/common/salsshkbdint.h` (whole-text match; in doubt the user is asked), `salpwdblob` forms 1 to 4 in
    `specs/531-*/contracts/stored-password.md`. The portable edition without a Master Password keeps the scrambled form (DPAPI would
    lose the passwords on the next computer). A value that cannot be opened is kept, never replaced.
  - Traps: the settings import passes stored forms on, so a value made in memory must not be DPAPI; a change of the Master Password must
    not go through the form without one (it can fail); `DeleteKey` fails for a key with subkeys, use `ClearKey`; a running older
    version can leave both check records; libssh2 `userauth_list` leaked at the second call (local patch); `/RTCc` stops on a cast
    without a mask, and `saltests` does not build with it.
  - Limits: questions were driven against a test server only. From backlog item `sftp-login-with-a-one-time-code`. Probe `otp531`:
    OTP, CODEFIRST, KEY, PWOTP FAIL before, all rows PASS after; regressions 245, 467, 487 pass; two reviews, 2 MUST in the first.
- 532-update-vendored-libs: a security scan matched the bundled zlib 1.2.11, SQLite 3.28.0 and a libssh2 "1.11.1_DEV" that is no release - now zlib
  1.4, SQLite 3.55.0 and libssh2 1.11.1 as released (still the newest), and `tools/check_vendored_versions.py` (run by `build.cmd`) fails
  when a readme, `sqlite.rc`, `doc/third_party.txt`, `architecture/04`, `12` or `PRIVACY.md` names another version than the source.
  Saving the plug-in icons (`pnglite.c`) wrote past its block when they did not compress - now it has the reserve.
  - Traps: libssh2's git tags always say `_DEV`; only the release archive carries the number, the code is the same. zlib's and bzip2's
    `compress.c` make one object name in one project: `saltests` gives zlib's its own (`ObjectFileName`); a stale `compress.obj` survives
    the correction.
    zlib 1.4 cuts integers on purpose: under the core's Debug `/RTCc` the program ended in `deflate_slow` while saving the plug-in icons
    at exit (`SmallerTypeCheck` is off for all zlib files and `sqlite.dll` now); `saltests`, built without it, had passed.
    `SHGetFolderPath` follows `%USERPROFILE%` of the process when that folder exists, so a probe can redirect `%LOCALAPPDATA%`.
  - Limits: libssh2 lacks upstream's security fixes made after 1.11.1, no release has them (Inbox item
    `sftp-libssh2-security-fixes-made-after-1-11-1`). `sqlite.dll` still builds with `/GS-` (its own item).
  - Evidence: from backlog item `update-vendored-zlib-sqlite-libssh2`. CVE-2018-25032 reproduced on 1.2.11 (streams damaged at 5 of 9 memory
    levels), none on 1.4 (`zlib532_tests.inc`). `saltests`
    776,591 / 0; probes Google Drive 7 / 0, 484 34 / 0, 475 40 / 0, 481 14 / 0, 531 39 / 0, 258 19 / 1 (DROPDIR2, superseded by 279);
    two reviews, no MUST.
- 533-security-policy: a company's security review found no policy and only a public issue tracker for a vulnerability - now `SECURITY.md`
  states the supported versions (latest MINOR; serious defects of the previous one for 30 days), the private report form, what follows and
  where advisories appear; `README.md` links it.
  - `backlog/RELEASE.md` *Security fixes and advisories* describes a fix of the previous MINOR. Traps: `release.py` refuses a lower version,
    the GitHub release must not become the latest one (the update check reads it), and the winget workflow would run the tag's old script
    with the token.
  - Fixed on the way: `release.py` counted the build from the previous version, so a later release would have repeated the build of such a fix.
  - The policy names no version numbers but one dated example, so a release does not make it stale. Limit: private reporting is a repository
    setting the maintainer switches on; until then the policy names a public issue without details.
  - From backlog item `security-policy-and-private-vulnerability-reporting`. `test_release.py` 53 OK; two reviews, 1 MUST in the first.
- 534-managed-update-defaults: **managed installations downloaded and offered updates their users cannot install, and an older installer
  silently replaced a newer version** - now an all-users installation used by a standard user, and every installation on a multi-session
  host, is only told about a new version (no download, no plan, no installer start; the window and the About box link the release notes),
  and the installer ends with exit code 1 where a newer version of the same kind is installed.
  - One decision place, `UpdiDecideNotifyOnly` (`src/updinstall.cpp`): a policy overrides the default there; an MSI install must be
    recognised there *before* the `_is1` entry counts and never updates itself (`contracts/managed-updates.md`). Neither exists yet.
  - Administrator = the Administrators group anywhere in the token, also deny-only (UAC); a failed query = notify only. `VER_SUITE_TERMINAL`
    is set on every Windows with Remote Desktop: only without `VER_SUITE_SINGLEUSERTS` is it a session host.
  - The downgrade check reads the entry of the run's own install mode (`HKA`); an entry whose program is gone does not refuse. Installers up
    to 0.6.1 do not have it.
  - Traps: DeepL's quota was used up - merge without the network and pins (as 531); string id 14100 still has the old crash reporter's text in
    the switched-off languages, pinned there too.
  - From backlog item `enterprise-decide-update-defaults-and-support-window`. Probes `downgrade534_probe.ps1` (a silent downgrade went through
    -> 0 FAIL), `notify534_probe.ps1` 25 PASS; one refute-first review, no MUST (the probe on `main`: 10 FAIL).
- 535-ci-release-checks: **nothing checked a change on the server** (the workflow ran for pull requests only, had never run, and would have
  failed on each: Win32 does not compile, x64 stopped at 78 warnings) - now every push to `main` and every pull request runs `build.cmd` +
  `saltests` and `build.cmd full release`; the release text carries the SHA-256 of both files (`release.py body`); the certificate renewal
  has dates (`backlog/RELEASE.md` *Standing dates*).
  - `build.cmd` is the one list of guards; the workflow repeats none. Actions are pinned by commit, `tools/check_workflow_pins.py` (every
    build) refuses a tag, a branch or a checkout that keeps the token; `.github/dependabot.yml` proposes newer commits.
  - Traps: a runner's `TEMP` is an 8.3 path - `saltests` failed 7 checks there and now uses the long form; "this is linear" checks measure
    processor time (`ThreadCpuMs`), never the wall clock; an incremental build in a clone below `%TEMP%` does not see a changed `.inc`;
    started from PowerShell 7, Windows PowerShell 5.1 inherits `PSModulePath` and reads no signature or certificate (`build.cmd`,
    `build_setup.cmd`, `release.py`, `dist_summary.py` clear it).
  - AppLocker / App Control publisher values measured on 0.6.1: `architecture/13-enterprise-readiness.md` §9.1. The AppLocker publisher holds
    no CN. Revocation never reaches installed copies: a stolen key is disowned only by a version without its thumbprint.
  - Limits: the workflow has not run on GitHub yet (release checklist); no attestation, no `/Brepro` (`builds-not-bit-reproducible`).
  - From backlog item `ci-builds-only-debug-and-runs-none-of-the-build-checks`. Probe `run_workflow.py` runs the workflow's own steps in new
    clones: 0 of 2 legs -> 2 of 2; three negative controls fail as they should; three reviews (MUST: the 8.3 `TEMP`, the wall-clock bounds).
- 536-per-monitor-dpi: **on a monitor with another scaling, after a change of the scaling or a reconnect of a remote session Windows
  stretched the whole program and it was blurry** - now the main window, panels, bars, menus, dialogs, Find and the internal viewer are
  per-monitor aware and lay themselves out again on `WM_DPICHANGED`.
  - The manifest stays system aware on purpose: a plug-in's own thread starts in the process default. A window thread of the core calls
    `SalDpiEnterThread()` (`src/saldpi.h`); sizes come from there, never from `GetSystemMetrics` / `LOGPIXELSX`. Icons and fonts exist
    once per scaling (`SalDpiGfx()`). A dialog that places its own controls needs `SalDpiOwnDialogScaling` + `SalDpiScaleDialog`.
  - Stored sizes stay in pixels of the system scaling (`SalDpiBase()`), rectangles for plug-ins go through `SalDpiRectToSystem`; plug-ins
    that measure with system metrics on the main thread use `CSalSystemDpiScope` (`src/common/saldpisystem.h`). No interface change.
  - Traps: an emptied icon cache must be marked invalid or the panel keeps simple icons; moving the window inside `WM_DPICHANGED` can bring
    a second one; icons an open menu paints with may be destroyed only once no menu uses them; pens and brushes shared with other threads
    are not remade; a window caption painted active / inactive breaks a pixel comparison of whole windows.
  - Limits: plug-in windows on their own threads are as before (right size, blurry on another scaling); the machine has one 96-DPI
    monitor, so the probe sends the message itself - real monitors and Remote Desktop are 4 lines of the release checklist.
  - From backlog item `per-monitor-dpi-awareness`. Probe `dpi536_probe.ps1` 11 FAIL -> 23 PASS in both themes, 424 probe 7/7, 100 %
    layout identical; three reviews (1 MUST in the first: panel icons lost after a change).
- 537-pictview-image-buffer-sizes: **PictView computed the memory for a picture in 32 bits** - a header claiming
  65536 x 16385 points gave 262,144 bytes instead of 4,295,229,440. Now `src/common/salimagebuf.h` computes it in 64
  bits and refuses what a 32-bit size cannot state; the picture ends with "Not enough memory to process the image."
  - **Measured:** `CreateDIBSection` refuses everything above 2^31 bytes, so the two decodes into a DIB were never
    wrong; only the reduced decode for thumbnails (`TryReducedDecode`) told a decoder the wrapped size. Shown with a
    stand-in decoder (`probe/bufharness.cpp` includes the engine source whole), not with a real file.
  - **Found by opening the crafted files in the viewer:** a picture about 100,000 times wider than the window hung it
    (zoom 0 doubled for ever in `DetermineZoomIndex`); a flat picture with unequal resolutions (1000 x 1, 72 x 300 dpi)
    ended the program with a division by zero when turned; Image Information showed wrapped or negative sizes; the
    megapixel limit of thumbnails wrapped too. All fixed here.
  - **Traps:** `AllocDib` refuses after `FreeDib`, so the state after a failure is as before. The text of
    `IDS_BYTES` has `%d` in every language; the 64-bit number is put in its place by the code.
  - From backlog item `pictview-computes-image-buffer-sizes-in-32-bits`. Probe `pv537_probe.ps1` 8 rows FAIL -> 21 PASS;
    harness 3 FAIL -> 0; one review, no MUST.
- 538-sftp-libssh2-fixes: **a hostile or broken SFTP server could crash the program or make it read foreign memory** - 90 of the 531
  commits upstream made after libssh2 1.11.1 are ported into the vendored copy (no release has them); a link, path or handle whose length
  does not fit the reply is refused. List, verdicts and our own additions: the vendored `readme.txt` and the feature's `research.md`.
  - **A taken upstream commit is not proof of itself:** 823a2286 brought in a crash (KEXINIT together with half of the next packet) and
    5131a70a an upload that stops at a key renewal; both are still in upstream's master and are corrected here.
  - **One family of standstills:** a half-sent packet is finished only by its owner - the key exchange, an answer of the packet reader, a
    keepalive - while the caller tries its own packet for ever, or a lost wait direction. A change there needs the transfer rows, the
    keepalive rows and a randomized correct server; two rare failures of it looked like timing and were real defects.
  - Traps: `patch` puts hunks into the wrong function without a word (read the whole difference); a wait direction given back to a
    caller that has nothing to send makes a wait without end; started from PowerShell 7 the 5.1 probes need a clean `PSModulePath`.
  - Limits: the operation time-out is not kept with keepalive on, and closing a file in the middle of a send loses the session (both in
    1.11.1 too, *Inbox*). DROP the patches when a release that contains them is vendored.
  - From backlog item `sftp-libssh2-security-fixes-made-after-1-11-1`. `run_hostile_packets.cmd` 123 -> 199 of 199 rows; OpenSSH with a key
    renewal every megabyte 18 -> 48 of 48 transfers; six reviews (3 MUST, one of them our own).
- 539-folder-streams-on-merge: **moving a folder over a folder of the same name lost the alternate streams of the folder itself** - they were
  left out without a word and the move deleted them with the source, also on FAT32. Now they are merged into the existing folder (also
  one that appears meanwhile); a stream with other data asks as a file does, *Skip* keeps both and the source folder; FAT32 asks the "streams
  will be lost" question. All questions come before the first write; *Cancel* takes back only what was added.
  - **What a clean-up deletes must be marked from the start:** the "added" mark was set only while the questions were asked, so *Cancel* at the
    first one deleted the TARGET's own later streams (60 of 61). The probe passed on that build by luck (zero memory): run it with `-Heap` (page
    heap in the sandbox), and put the cancelled question before other streams, not after them.
  - A new stream on a read-only folder is refused: the attribute is cleared and set back through a handle (follows a junction). The source folder is
    kept by `OPFL_KEEP_SOURCE_DIR` on the create step, found through the label that follows a move's `ocDeleteDir`.
  - Limits: a stream changed by another program between the copy and the delete of its folder is lost (so for new folders too); after *Skip* of a
    nested stream the outer folder's delete still reports "not empty"; a network share was not driven.
  - From backlog item `move-into-an-existing-folder-loses-the-folder-streams`. Probe `ads539_sbx.ps1` 16 FAIL -> 24 of 24 rows, also with page
    heap, and 9 rows of a reviewer; two reviews without MUST, the serious mistake was found by `codex`.
- 540-menu-bar-close-crash: **a window closed while its own menu was open crashed the program or left its thread hanging** - Database Viewer when the
  program closed (the report), and the same in PictView, Batch Rename and Find; the main window lost the request. Now the menu ends without a
  command and the window closes after it. Fixed in the core's menu, so plug-ins built elsewhere have it too; interface unchanged (113).
  - **Not a race of two threads, as the report looked:** the window's own thread dispatches `WM_CLOSE` inside its menu loop, and `WM_DESTROY`
    deletes the menu bar and the menu whose loops are on the stack (`HotIndex` 0xDDDDDDDD). With the bar's loop alone there is no crash, but
    `PeekMessage` eats `WM_QUIT` and the thread never ends.
  - Rules in `src/common/salmenuloop.h`: a posted close is put back into the queue after the menu (`SalMenuLoopEndsFor`); a menu object is deleted
    when no menu code of the thread is on the stack (`SalDestroyMenuBar` / `SalDestroyMenuPopup`); a window with code of its own around a menu
    keeps a *sent* close with `SalMenuLoopPostAfter` (Find, main window). Never re-post it at once: a modal box above the menu would spin.
  - **A fix that makes a hung loop return wakes up the code behind it:** Find's `OnContextMenu` and the toolbar's drop-down ran on in deleted
    objects - a hang became a crash (reviews 1 and 2). After such a change list the callers above every loop and close the window in each.
  - Also: `CMenuWindowQueue` called window procedures of menus of other threads and read a flag outside its lock; it posts to them now.
  - Limits: a dialog or box of a viewer open while the viewer is closed; the cross-thread part has no failing control.
  - From backlog item `db-viewer-a-click-on-its-menu-bar-while-the-program-closes`. Probe `menuclose_probe.ps1`: normal use the same, the close
    rows crash, hang or lose the close -> 50 of 50 PASS; three reviews.
- 541-sftp-keepalive-timeout: **SFTP ended a slow operation after the keepalive interval, or never ended a dead one** - with an interval shorter than
  the operation time-out the library took the wait for the next keepalive message for the time-out (-9 after 2 s of 4), or never looked at the
  time. Now only the operation time-out ends a wait, and always; the keepalive message goes out and the wait goes on. With the default settings
  (keepalive 60 s, time-out 30 s) a slow operation ends as before. Our patch of the vendored libssh2 (its `readme.txt`).
  - **"Look at the elapsed time on every pass" alone would cut slow transfers that work:** 1.11.1 counts from the start of the call. With a
    short interval the time counts from the last moved channel data (`data_moved`, `data_partial`); elsewhere the old rule stays - disconnecting
    relies on it.
  - A blocked send waits only for "writable" (`send_blocked`): with unread data waiting, "readable" made the wait a busy loop (7 s of processor
    time). A key exchange can end inside the sending of a keepalive message and leave no direction: then the caller tries again.
  - The library has a second limit of 60 s for one answer (`packet_read_timeout`); it no longer ends a wait before a longer operation time-out.
  - `run_hostile_packets.cmd` checks the processor time of every step. A row proves its part of a fix only when it fails with that part taken
    out: 218 green rows missed three parts (review).
  - Limits: a server that keeps sending channel data in small pieces is never timed out; *Cancel* is asked only between two buffers.
  - From backlog item `sftp-keepalive-interval-shortens-the-operation-time-out`. `run_hostile_packets.cmd` 203 -> 222 of 222 rows, randomized
    correct server 32 of 45 -> 90 of 90, real OpenSSH 48 of 48; one review without MUST.
- 542-exact-names-shell-delete: Windows reads `twin.` and `twin ` as `twin`, so Properties, the context menu, an e-mail or an SFTP upload of such a
  file worked with the file beside it (a move then deleted it), and a copy or permanent delete ended with an error - now each acts on exactly the
  selected item or is refused with a message, and what the user agreed to delete permanently is deleted by the program's worker, not by the shell.
  - `src/common/salexactpath.h`: `SalPathWin32Alters` says whether Windows would read a path as another item, `SalExactPathU8Alloc` gives the
    exact `\\?\` form. A drag, Copy and Cut carry the exact form; whatever hands a plain path to another program (shell menu, archivers, e-mail,
    Command Shell) asks the first and shows `ShowShellNameRefused`.
  - **A search for file calls misses these routes:** a path also leaves the program in a list file, a working folder, a mail message or a shell
    structure (`SHFileOperation` in a plug-in). Three reviews each found another one.
  - `src/saldelscript.cpp` builds the worker's script. Any question (hidden folder, "cancel?") lets time pass, and a folder may be a junction
    afterwards: whatever the answer, all open folders are looked at again (`OpenFolderReplaced`), each one just before it is listed,
    and every folder of the script after the last question (`LeadsThroughLinkNow`).
  - A new name with such an ending is still never written; the User Menu and commands inside plug-ins' own windows are outside (PictView and Git
    Client: Inbox). A folder replaced by a link while the worker already deletes stays a gap of every permanent delete (Inbox).
  - Probe traps: a PowerShell function named `Del` loses to the alias; the mask `twin.` lists `twin` too; a shell sheet left open disturbs later rows.
  - From backlog item `drag-and-drop-and-the-shell-context-menu-act-on-twin-when`. Probe `exact542_sbx.ps1` (Windows Sandbox): most rows of the
    old build FAIL -> 0 FAIL, page heap included; regression suite 28 of 28, four known failures gone; five reviews.
- 543-probe-capture-privacy: pictures taken by the GUI probes could show the maintainer's real screen - now every probe takes them through
  `tools/probe_capture.ps1` (`TcProbeCapture`), and `tools/check_probe_captures.py` fails the build for any other way.
  - Traps: a window's surface starts as a copy of the real screen, so not only the frame but every pixel nobody paints shows it, through the
    window DC, the client DC and `PrintWindow` alike. The helper fills the surface grey (read back: one `FillRect` can leave out a child) and
    asks for a repaint; the grey DWM frame is the mark that the surface is still that one. A window that grows gets a new surface; one that
    grows and shrinks back between two looks has the old size (its events are watched). `PrintWindow(…, 2)` gives the last composed picture,
    which may be older than the repaint. Outside of the monitors nothing can be painted.
  - All 3,007 image blobs of the history were looked at; 77 pictures masked in the tree (`probe/mask543.py`). What published history still
    holds, and whether to rewrite it, is the maintainer's: decision item `published-history-holds-private-pictures`.
  - A test window that changes its size without end takes all memory of the computer (60 GB in two minutes, not counted for any process):
    such a window needs its own end, and the commit charge is watched beside the test.
  - From backlog item `probe-captures-committed-by-earlier-features-may-show-the`. Probe `capture543_probe.ps1`: helper of review 1 fails 20
    rows, of review 3 6, now 0; four reviews, the fixes of the fourth not reviewed again (maintainer 2026-12-23).
- 544-email-default-mail-app: *Files > Email* wrote behind a memory block when several files were selected (a 200-character name and a
  second file ended the program every time) and called the selected Simple MAPI client instead of the default mail app: with the new
  Outlook as default the user got classic Outlook's "create a profile" dialog - now the message opens in the default mail app of Windows,
  with exact names, and every failure is explained by a message of the program.
  - **The default app is asked, not `mapi32.dll`**: `AssocQueryString` for `mailto` (program file, app id). `mapi32.dll` calls the default
    value of `Software\Clients\Mail`, whatever opens `mailto`; it is used only when that client *is* the default app. The app's own DLL
    is loaded directly otherwise.
  - An app without Simple MAPI (new Outlook) gets an unsent message file (`X-Unsent: 1`, `src/common/salmaildraft.h`), opened by **that
    app's own** `.eml` handler (`SHAssocEnumHandlers`, "recommended", the same app id or program) - the default app of `.eml` is often
    classic Outlook again. The file is pure ASCII without a byte order mark and has a `Message-ID` never used before.
  - The system's `MAPISendMailW` gives a client without a wide function best-fit names (`voila` for `voilà` = another file): names are
    checked against the code page first, a name that does not pass sends the whole selection the message-file way.
  - Message files live in `%TEMP%\TandemCommanderMail`, are deleted an hour after they were written (start, exit, next use, a timer),
    only by exactly our name, never through a link. `PRIVACY.md` says so.
  - `CreateSafeWaitWindow` shows its window only while the window it got is the foreground one: give it the main window, never a panel.
  - No real mail app was driven; new Outlook, classic Outlook and Thunderbird are a line of the release checklist.
  - From backlog item `email-files-subject-heap-overrun`. Probe `mail544_sbx.ps1` (Windows Sandbox, stand-in mail programs, page heap): two
    files with a 200-character name 20 of 20 crashes -> 0, the wrong program called -> never; two reviews, the second without a MUST.
- 545-plugin-exact-names: with a name that ends with a dot or a space PictView's *Delete* / *Copy To* and the Git Client's *Discard* took the
  file beside it (`dir\photo.png` for `dir.\photo.png`, `twin` for `twin.`) - now every shipped plug-in acts on exactly the chosen item or
  refuses with a message, and `tools/check_plain_paths.py` fails the build for a new call that gets a plain path without a marked reason.
  - `SHFileOperation` refuses the exact form (124) and takes the plain one for the neighbour: such an item is deleted or copied by the
    program (`GcExact`, `SalExactPathWAlloc`), after a question, never through the Recycle Bin. `LoadLibraryEx`, `SHGetFileInfo`,
    `ExtractIconEx`, a current folder and most programs refuse the exact form too; `regedit /e` takes it.
  - **Git cannot be given such a name at all.** `git clean -- twin.` deletes `twin`, `git -C rep.` works in `rep`. The guard sits where Git is
    started (`GcRunNamesOk`, rules in `salgitrules.h`): named files, whole-tree sweeps (untracked and tracked) and commands that move the work
    tree. With the default `core.protectNTFS` Git leaves the neighbour alone in the moving ones, except for `--autostash`; with it
    switched off a switch, merge, rebase, revert or pop deletes or overwrites it. A rebase counts every name its commits touch, a stopped
    one is judged by Git's state files. A neighbour is also a file `dir` for `dir./x`; submodules get `core.protectNTFS=true`; Git follows
    renames, so a run that saw such a name gets `merge.directoryRenames=false`. A new Git command of the plug-in must be known to `SalGitMoveOf` / `SalGitRunSweepsTracked`.
  - `--literal-pathspecs` reaches Git's own clean-up inside `stash -u` (`clean :/`): the files were stashed and stayed in the work tree.
  - The check judges by where a value comes from (a converter, a buffer filled again, a parameter); what it cannot follow needs a mark
    `// plain path: <reason>`. The 501 places are listed in `specs/545-plugin-exact-names/places.md`.
  - A path the user types for a *new* file keeps Windows' reading of its last name (`SalNewNameLikeWindowsW`), only the folders are exact:
    the exact form of the whole path made `a.reg ` beside `a.reg` and skipped the overwrite question.
  - From backlog item `plug-ins-delete-or-copy-another-file-when-a-name-ends-with`. Probe `exact545_sbx.ps1` (Windows Sandbox): 23 of 37 rows fail before, none after;
    `guard545.py` (the guard against real Git) 88 rows, 0 wrong; six reviews.
- 546-loadstr-ui-letters: on a Windows whose code page lacks letters of the program's language (Czech under 1252) the program
  and every plug-in showed texts without them (`Zmenit atributy`, `?`) - now every text of the core and of the 21 shipped
  plug-ins is UTF-8 from `LoadStrU8` to the place that shows it.
  - The rule is one: load `LoadStrU8` / `LoadStrW`, join in UTF-8, show by `src/common/saltextu8.h` or a `W` function
    (`contracts/text-contract.md`). `LoadStr` and the other old services of the interface keep code-page answers for older plug-ins;
    texts older plug-ins give are recognised (not UTF-8 = the code page, for the whole text).
  - Traps: a control subclassed by a code-page procedure paints and takes its text through the code page
    (`AttachToWindowKeepKind` in both window libraries); Windows takes the title of a dialog made by `DialogBoxParamA` through the code
    page although the template is UTF-16 (`SalDialogTitleFromTemplate`, `SalDialogBoxParamU8`), and `GetWindowTextW` on such a dialog of the
    same process reads it back through the code page (`SalGetWindowTextU8` reads the stored title); a plain literal with the
    copyright sign is code-page text and drags the whole composed text along (`SAL_U8_LITERAL`); a UTF-8 text cut in a letter is shown
    without that letter, never whole through the code page.
  - `salnocptexts.h` (C4995) and `tools/check_cp_texts.py` refuse new code-page texts; a real exception is marked
    `// code-page text: <reason>`. The list of all 3,529 old places with a judgement is `text-places.tsv`.
  - A text file with UTF-8 sentences needs every raw text beside them converted (`SplLegacyToU8`): one byte that is not UTF-8 and the viewer reads
    the whole file in the code page (UnISO).
  - A probe with changed string tables did not see the dialogs' titles; the Windows Sandbox run with the real language did - change the dialogs too
    (`mkfix546.py dialogs`).
  - From backlog item `under-a-code-page-that-cannot-write-the-ui-language-loadstr`. Probe `ui546_probe.ps1` / `sbx546.ps1`: 139 windows with a lost
    letter under 1252 before, 0 after, the same texts as under 1250; two reviews, the second without a MUST.
- 547-chdir-hide-plugin-option: *Change Directory* (Shift+F7) showed a grey *Send path directly to plugin* on a disk and in an archive, where it does
  nothing - now the check box is there only when the active panel shows a plug-in's file system; elsewhere its row is gone and the dialog is lower.
  - `CChangeDirDlg::RemoveSendDirectlyRow` runs **after** `ChangeToIconButton`: that gives the browse button the height of the path field, and a row
    measured before it is right at 100 % and 4 to 8 px off at 150 % and 200 %.
  - The hidden box is disabled too: the access key of a control that is only hidden can still work.
  - `ChangeDir` asks for the option at **every** opening of the dialog: a plug-in that refuses the new and the old path drops the panel to the
    disk and the dialog comes back; the old tick then acted there and a disk path was refused.
  - The layout of 150 % and 200 % was tested at 96 DPI with a larger dialog font in copies of the `.slg` files (`scale547.py`). A scaling changed
    while the dialog is open is owed to a person.
  - From backlog item `change-directory-hides-the-plug-in-option-where-it-does`. Probe `chdir547_probe.ps1` (9 languages, both themes) 55 rows FAIL
    before, 115 PASS / 0 FAIL after; one review without a MUST.
- 548-remove-help-buttons: about a hundred dialogs of the program and the plug-ins, the Help menus of the viewers, F1 and Shift+F1 offered a manual the
  product does not ship; each ended in *Help Error: Unable to find help file* - now none is shown, F1 opens nothing, the rest of each button row is placed
  again. *About*, the version check and the small hints from the program's own texts stay.
  - The interface keeps `SetHelpFileName`, `OpenHtmlHelp`, `OpenHtmlHelpForSalamander`, `MSGBOXEX_HELP`, `HelpForMenuItem`: a plug-in that installs its own
    help file still opens it, without a file the answer is FALSE and no box.
  - `tools/check_help_ways.py` fails the build for a new Help button, F1 command, help call or text that sends to a manual; `// help way: <reason>` marks
    one that must stay (21 places). All old places: `specs/548-remove-help-buttons/places.md`.
  - Tool bar entries 52 and 53 are retired; they leave the stored text only when the bar is stored again.
  - A check box with `BS_PUSHLIKE` stands in button rows too: a script that looks for push buttons tears the row (EXIF window of PictView).
  - On the way: `translator.exe` did not compile from scratch since 546 while every local build used an old copy; `build_langs.ps1` now runs MSBuild for it
    every time and makes a language module again when the tool is newer.
  - From backlog item `help-buttons-lead-nowhere-because-no-manual-is-shipped`. Probe `help548_probe.ps1` 41 rows FAIL before, 65 PASS / 0 FAIL after in
    English, German and Czech dark; `dlgdiff548.py` compares all 2,315 compiled dialogs: 909 lost only the button; two reviews.
- 549-chinese-russian-ukrainian-on: Simplified Chinese, Russian and Ukrainian were switched off with 1,400 texts missing and more that said something
  else - now all 11 languages are complete, built and offered. Texts: DeepL with a description of the place, read by codex, corrected and written by Claude,
  plurals by hand (`--journal` of `translate.merge` keeps every answer: two languages at once ended with HTTP 429 and lost paid characters).
  **Layout**: `tools/translate/fit.py` measures every text in the font Windows really draws ("MS Shell Dlg" + `DS_SHELLFONT` = Tahoma, on a Chinese
  Windows SimSun) and moves the controls; it works for every language, since the eight that already shipped had 94 to 296 cut texts each. A text the
  program writes into a control at run time is measured when `tools/translate/runtime_texts.tsv` names it - a control a new call writes into needs its row there
  (`tools/test_translate_fit.py` fails without it; a control named by a variable it cannot see); a closed drop-down list gives its width up last. Check new
  texts with `probe/layout549.py` (compiled dialogs), `probe/lists549.py` (closed lists: name a new one there) and `probe/buffers549.py` (fixed buffers:
  Cyrillic takes two bytes a letter; one such buffer crashed the first start). **Plurals**: in a Russian or Ukrainian program a Cyrillic plural text takes its form
  by the last digits (`salplural.h`: 21 as 1, 22 as 2). **Chinese access keys** are `文本(&F)`, made and parted by the tools. A pin of a symbol hits every
  control of that name (`IDC_STATIC_1`): inherited human texts are corrected in the `.slt`, machine texts by pins; never `sed -i` a `.slt` (CRLF). Romanian
  got its diacritics back (3,971 texts); about 830 misspelled texts of the older languages corrected (`probe/spell549.py`; compare each correction with the English:
  a misspelled "Move Down" had become "Move Up"). **Reading**: samples kept finding wrong texts round after round; only reading
  every text of every language whole ended it (33 readers and 11 second readers, 6,702 corrections, 186 of severity 4 and 5). Its lessons are checks now: `translate.menukeys`
  (an access key twice in a menu, also one built by calls), `translate.validate` (filters, plurals, addresses, options, comment lines). A corrected text whose pin in
  `ui-overrides.json` is not changed comes back at the next merge. Not covered: message boxes and *Cancel* of a property sheet are in the language of Windows; the engine texts of
  PictView and the section names of PE Viewer are English in every language. From backlog item `chinese-russian-and-ukrainian-are-switched-on-again`.
  **A wider window** (fix of 2026-12-26): only what reached to the right side followed it, so in *Copy* / *Move* a gap opened between the path and the folder button; `follow` in
  `fit.py` gives the room to the field before a control that moved, `test_no_field_stands_far_from_its_button` watches all languages.
  Probes `run549.ps1` (239 windows a language) and `sbx549.ps1` (code pages 1252, 1250); eight reviews, the last without a MUST.
- 550-dark-calmer-panel: in the Dark theme everything in a panel was equally bright, the corners of push buttons shone and the FTP wait windows were light - now names are
  200 and the other columns 142, header and information line 176, icons are drawn with 80 % of their colour and 82 % of their opacity, a button's corner is never
  brighter than its outline, and the wait windows and a few tooltips and windows of plug-ins are dark. The numbers of the look stand in `themes_palette.h`, the colour of a
  column is chosen by `PanelColumnInk` (`themes_panel.h`); each part is a commit of its own, so the panel can be taken back alone. Traps: the outline of a themed button is one
  pixel at every scaling (a band scaled with the DPI recolours its inside); icons are dimmed while they are drawn (`IL_DRAW_DIM` of `CIconList::DrawOnBk`), never in the lists,
  and pixel by pixel this cost 11 % of the painting time - `SalDrawDimmedIconRow` (`salicondim.h`) does four at once with the same results; `CIconList::Copy` read a narrower
  source wrongly. On the way: `.ico` files opened by a Store app all showed the icon of the first. Limits: a selected name during quick search has a contrast of 4.35 : 1 (the
  maintainer's colour); the windows of ZIP, Disk Map, PictView and File Comparator were not seen running. From backlog item `dark-push-buttons-have-too-bright-corners`.
  Probe `run550.ps1` / `judge550.py`: Dark as specified, Default the same pixel by pixel, painting 5.3 ms before and after; one review without a MUST.
- 551-native-language-names: the language list and the *Language* page of the configuration named the languages in the display language of Windows, whatever language the
  program ran in - now every language is written in itself with a capital first letter, the same on every Windows (`SalGetNativeLanguageNameW` in `src/common/sallangname.h`, used by
  `CLanguage::GetLanguageName`, the one source of the name; also the list for a plug-in without the program's language). Traps: Windows gives most native names with a
  lower-case first letter, the capital follows the language's own rule (`LCMAP_LINGUISTIC_CASING`); the Spanish name is the longest one (it names the sort order).
  On the way: the columns of the list are set after each filling, so *Refresh* with more modules brings no horizontal bar.
  The names in ZIP's self-extractor and in PE Viewer still follow Windows: they name the language of a package or a resource.
  From backlog item `the-language-list-shows-names-in-the-language-of-windows`. Probe `run551.ps1` 11 of 12 rows wrong -> 0 (37 rows PASS, six runs side by side in 21 s); one review without a MUST.
- 552-dark-small-window-titles: in Dark the small wait window ("Reading directory tree, press ESC to cancel...", about 30 places) had a light title bar over dark content - now dark from
  the first frame, as are PictView's scan progress window, the frame of a running external archiver and the main window after a start with an import; windows open during a theme switch
  follow it (`ThemeSyncOpenWindows`: windows that called `ThemeApplyToTopLevel` / `ThemeApplyToDialog` are marked, dialogs and pages answer the registered message
  `TandemCommanderThemeSwitched`). Traps: a synchronisation must not touch the mark `SalThemeDark`, the window's own later call needs it to give the default look back; Windows keeps the painted
  background of a tab page until WM_THEMECHANGED (a check box with light text on a white bar); a window without a title bar has a light frame no DWM attribute changes
  (`ThemePaintPopupFrame`). Limits: the content of an open Git Client form keeps the old look; the scan window and High Contrast were not driven.
  From backlog item `dark-theme-small-wait-and-progress-windows-keep-a-light`. `tools/check_dark_titles.py` guards the build. Probe `run552.ps1`: Dark 14 rows wrong -> 0, Default 11 -> 0;
  two reviews, the second without a MUST.
- 553-7zip-2606: 7z and RAR archives were opened by 7-Zip 26.03, three releases with security fixes behind - now the engine is 26.06 (66 of the 527 files of the
  subset; the only local patch stays `C/Threads.c`; how to upgrade: `src/plugins/7zip/7za/TC-PATCHES.md`). The one decoder fix in what we compile is a read error in a
  RAR 1.5-4 archive with PPMd (an exception left a `throw()` function through C code): undefined behaviour, measured not to crash in our C++14 build, so no fixed crash is claimed.
  Traps: 7z.exe without administrator rights writes an archive's link as a plain file, so it is no reference for links; a damaged first block of a RAR5 item gives
  "data error" also for a read error (upstream, both versions); Windows PowerShell started below PowerShell 7 does not find `Get-FileHash` (`Restore-Reg` counts by .NET now).
  From backlog item `update-the-7-zip-engine-from-26-03-to-26-06`. `tools/check_vendored_versions.py` compares 12 places with the engine's version. Probes `engine553_probe.py` (new against
  old engine, 600 damaged archives) 0 failed, `rar553_probe.ps1` PASS 8; one review without a MUST.
- 554-mark-of-the-web: files unpacked or opened from a downloaded archive lost the Mark of the Web, so Protected View, the block of macros and SmartScreen
  did not apply - now every file gets the archive's `Zone.Identifier`, always, with no switch of ours; Windows' own `SaveZoneInformation` setting is honoured. The core does it, no
  plug-in: `CArchiveMarkScope` (`src/arcmark.cpp`) around `UnpackArchive` / `UnpackOneFile` / `UnpackWholeArchive`, written by `SafeFileCreate` before any data are in the file; an
  external archiver's output is marked in our temporary folder, before the move. An unpacker that makes its files without `SafeFileCreate` loses the mark. Rules: `src/common/salzonemark.h`.
  Traps: a read-only file refuses the stream (the bit is taken off through the open handle), writing the stream changes the time of the file; a WSL share has no streams, yet opens the
  name and leaves a separate file - only a volume with `FILE_NAMED_STREAMS` is written to. Limits: FAT / exFAT, FTP / SFTP downloads, Git checkouts, a self-extracting program made from
  a marked ZIP; about 1 ms per file (7-Zip needs the same). From backlog item `mark-of-the-web-lost-on-extraction`. It ran a custom unpacker without `$(TargetPath)` in a temporary folder, which broke those that name the
  archive by `$(ArchiveFileName)`; undone by 555, never released. Probe `motw554_probe.ps1` 9 of 23 -> 33 of 33,
  `motw554_sbx.ps1` (the setting, exFAT; only in Windows Sandbox) 10 of 10; three reviews, one MUST (the working folder, corrected).
- 555-custom-unpacker-as-before: since 554 (not released) a custom unpacker whose command names the archive by `$(ArchiveFileName)` and does not name `$(TargetPath)` unpacked nothing, one that ends with
  an error code or is cancelled kept nothing, and 7-Zip without the variable refused targets of 247 to 258 characters - now such a command runs exactly as before 554, straight in the target
  folder, and what it wrote there gets the archive's mark afterwards. `CSalZoneWatch` (`src/common/salzonewatch.h`) watches the folder while the program runs; in doubt (changes lost, a short 8.3 name)
  it searches the folder by the change time. Traps: rewriting the user's command or running it elsewhere has no end of special cases; Windows reports a rename of letter case only as three events and a name in the form
  the program used, so entries are followed by their file number; a mark with a control character is read as "local" by Windows; `ReadDirectoryChangesExW` is not in the headers the core is compiled
  with - `saltests` compiled, the core did not. Limits: such a program decides itself about existing files, as in 0.7.0; a file another program writes there meanwhile is marked too.
  From backlog item `custom-unpacker-with-a-bare-archive-name-unpacks-nothing`. Probe `motw554_probe.ps1` with 130 new rows 163 of 163, six older probes without a FAIL; five reviews, a MUST in the first three.
- 557-mark-without-freeze: while the files of an external unpacker got the Mark of the Web, the window did not answer (8,000 files: 9 to 11 s, on a network folder 30 to 64 s), and some files got no mark, silently - now a
  worker thread (`CArchiveMarkRun`, `src/arcmark.*`) lives from before the program starts to the end of the marking, the wait window answers, says what goes on and has Cancel, also when a server is silent; one
  message per unpack tells how many files have no mark. The mark also reaches the archive's folder, folders and files the command names, links in the target, and what is moved out of them on the same disk. Header-only
  rules: `salzonework.h` (progress, threads, walk, removal), `salzonewatch.h` (one watch of a disk at its root), `salcmdpaths.h` (what a command names), `salzonerun.h` (one run). Traps: a command line must be read the way the
  program gets it (quotes anywhere, `cmd /c`, PowerShell) - every exception for a spelling was followed by the next one until `SalCommandNames` did that; Windows takes a dot at the end of a name away, 7-Zip keeps it; ReFS and servers tell a
  rename by halves; a named folder can be renamed before the program ends; a temporary folder is removed only through handles checked to be in it; the end of the program waits as long as that removal goes on.
  Limits: fix-log, *What stays open*. From backlog item `window-freezes-while-unpacked-files-get-the-mark` (taken over from the stopped run 556). Probe `mark557_probe.ps1` 35 rows without a FAIL, longest time
  without an answer 64.4 s -> 42 ms, marking on a network folder 22.3 -> 10.9 s; `mark557_sbx.ps1` (ReFS, exFAT; only in Windows Sandbox) 23 of 23; ten reviews in 556 and four in 557, the last without a MUST.
- 558-mark-target-only: after 557 the program looked for files of an external unpacker also beside the archive, in folders its command names and where files were moved to (about 1,300 lines more, that
  read command lines and followed moves), and *Cancel* on a server still stopped the main window for 4 to 12 seconds, with a held file up to 4 minutes - now only files in the **target folder** and below it get
  the archive's mark, the program does not look anywhere else, and the window answers in every phase: preparing, watching, marking and the removal of the temporary folder are on a thread of the
  unpack. Traps: `CancelSynchronousIo` itself can wait for a server (minutes) and can end the *next* call of the thread, so only a thread of its own calls it and the worker waits until it is over; the root of the
  volume or share is watched, not the target, because an open folder cannot be renamed through its parent and the user's command must run as in 0.7.0; a server reports a move to another folder
  as removed + added with nothing that connects them; ReFS refuses `ReadDirectoryChangesExW`; the network keeps a just filled folder open for up to 50 ms, so the move out of the temporary folder was refused
  now and then ("Moving directory ... Access is denied", also in 0.7.0: tried again now); a target folder the program made itself goes only after the temporary folder in it is gone, on a thread, and only the
  empty folders that were there at *Cancel*. Limits: `PRIVACY.md`, *Where an unpacked archive came from*; a file with a second name elsewhere (hard link) has the mark there too; the same unpack repeated within
  seconds after *Cancel* can leave or remove an empty folder (Inbox item). From backlog item `mark-only-files-in-the-target-folder`. Probe `mark558_probe.ps1`: longest time without an answer after *Cancel* on a
  server 3.8 to 11.9 s -> under 0.3 s; three reviews, the last two without a MUST.
- 559-cancel-retry-server: three defects of one batch. After *Cancel* of an unpack by an external program the clean-up could delete a document the user had saved meanwhile, or an empty folder of somebody else; *Undelete*
  after *Retry* of a write error opened its target with `CREATE_ALWAYS` and left a file that began with zeros, silently; a server that stopped answering blocked the main window for minutes (unpack 272 s, copy more than
  5 minutes, a panel up to 199 s) with nothing to cancel - now what the unpacker has left is noted **once**, when it ends or is told to, and only what is on that list and is unchanged goes (`CSalZoneRemover`; a folder moved there by the user keeps all its times, so without the note nothing would tell it), a file *Undelete* could not finish goes only when it is still the one it made (`CSalMadeFile`), *Undelete* goes on where it stopped or says the error again, and the calls to
  a disk that the main thread needs are made by a helper thread (`CSalAnswering`, `src/common/salanswer.h`, used by the wrappers of `salfileio`): the window answers, says which path is waited for and has *Cancel*; 3 s
  after it the call is left alone, every further one fails with `ERROR_CANCELLED`, and what the late call still brings is undone when the server is back. Traps: Windows answers from its cache for some seconds after a server
  went silent, so each run meets the silence in **another** call - look at the stack, and search for every direct call on the way (volume, drive kind, free space, `FindClose`, the current folder of the process on the
  server, the watch of the folder); `CancelSynchronousIo` can be without effect for minutes, a call must be *left*, not ended; a watch (`FindFirstChangeNotificationW`) ends, and reports a change, when the **thread that
  began it** ends - begun by a short-lived thread the panel would be read again without an end (`CWatchThread`, `snooper.cpp`); `FindNextChangeNotification` waits for the server too, so the thread that watches the folders must not call it while it holds the data the main thread wants; the last call of an ended unpacker is done when the server is back, so its file is **newer** than its end, also on a local disk (7-Zip with a big file ends up to 20 s after *Cancel*) - what is whose is decided by the table of cases in the fix-log, one rule and one test for each row: change the table first, never the rule for one case (it was changed three times that way and each time broke another row); the note and the last call come in either order; the window "Reading directory" was shown only while the main window is the foreground one, and
  Windows says "none" while a window whose thread waits is being activated; Windows keeps a closed process until its last call ends; one *Cancel* holds to the end of the message being handled, else the next step asks the server again; Esc counts only when the window that says so is on the screen, else a tap meant for something else would end a reading; one passed run proves nothing here - drive a row five times; the Debug `HANDLES` macro held its lock during the call. Limits: while a panel
  reads a folder of a silent server the main window does not answer, but Esc or *Close* ends it; the window of a copy that already runs stays until the server or Windows ends the call; plug-ins, packing to a server and
  *Delete* there wait as before. From backlog item `unpack-repeated-after-cancel-leaves-or-deletes-an-empty` (three items merged). Probes `clean559_probe.ps1`, `undelete559_probe.ps1`,
  `freeze559_probe.ps1` (a relay that goes silent): the main window without an answer 272 s -> 0.26 s, 42, 21 and 3 rows without a FAIL; eight independent reviews (12 MUST in the first seven, all repaired; the last one without a MUST or SHOULD).
- 560-dll-loading-hardening-sbom: Windows looked for some of its own libraries in the folder of the program first: of 32 harmless copies put there 8 ran inside Tandem Commander, some
  before its own code. The binaries had no shadow stack (CET), no Spectre fences and no restricted imports, `fcremote.exe` neither CFG nor `/GS`, `sqlite.dll` no `/GS`; there was no list of the
  third-party parts - now a library of Windows comes only from System32 and ours by full path (`src/common/saldllpath.h`, `RestrictDllDirectories` first in `MyEntryPoint`, the delay-load hook,
  `/DEPENDENTLOADFLAG:0x800`, `tools/check_dll_loads.py`), Release has `/CETCOMPAT` and `/Qspectre`, checked by `tools/check_binary_hardening.py` on every Release tree, and
  `tools/sbom/components.json` gives the CycloneDX SBOM attached to a release (`build.cmd dist`, checked by `release.py artifacts`) and the weekly question to NVD and OSV
  (`.github/workflows/vulnerabilities.yml`). Traps: `LOAD_LIBRARY_SEARCH_DEFAULT_DIRS` contains the program's folder - libraries of Windows load each other by bare name with the rules of the
  process, so 7 of the 32 still came from there; the process has `SYSTEM32 | USER_DIRS`. `/DEPENDENTLOADFLAG` alone stops the program on a computer without an installed runtime: the four
  runtime files are `<file>` entries of `src/manifest_release.xml` (Release only), compared with `copy_vc_runtime.cmd`. `/Qspectre-` does nothing with `/GL`, `__declspec(spectre(nomitigation))` does
  (`inflate_codes`: 15 % slower with the fences, 0 % without; bzip2 is 11 to 15 % slower, accepted). The header of a file does not show `/GS-`: the C runtime brings a cookie, so the project files are
  searched too. NVD files one program under several names (`info-zip:unzip`, `unzip_project:unzip`), gives an empty answer for a wrong name and entries without a score: each of them must be told, never
  read as "nothing found". A crash injected with a thread that starts in `RaiseException` proves nothing (0xC0000409 on any build): write to address 0. argparse before Python 3.13 refuses a file after an
  option: run the tools of a server job in WSL. Found on the way: a crafted `.tar.gz` with 32 distance codes ended the program (`gunzip.cpp`), two unbounded `sscanf` in NanoSVG. Limits: a library a foreign
  plug-in asks for by bare name is no longer found in the program's folder; `/Qspectre` leaves no trace to check. From backlog item `dll-search-order-hardening` (three items merged). Probes
  `plant560_probe.py` 8 -> 0 loaded, `helpers560_probe.py` 21 rows, `sbx560.ps1` (Windows Sandbox without the runtime) 5, `crash560_probe.py`, `targz560_probe.py`; two independent reviews (one MUST, repaired; the second without one).
- 561-dos-name-variables: commands of external archivers with a short (8.3) name - `$(ArchiveDOSFullName)`, `$(ArchiveDOSFileName)`, `$(ListDOSFullName)`, `$(TargetDOSPath)` - failed on a disk
  where Windows makes no short names - now these variables are gone, stored (and imported) commands are converted once, by content at every load, to the long name in quotation marks
  (`src/common/salarcdosvar.h`), and nothing offers a DOS variable any more: user menu, viewers, editors, Make File List, Batch Rename, Registry Editor; commands stored there stay and work
  (maintainer decisions). Traps: **a quotation mark is read differently by every program** - `\"` and `""` are characters for the C runtime, marks for 7-Zip, RAR and Delphi; `cmd /c` takes the
  outer marks away unless there are two around the name of a program, and `$(SevenZipExecutable)` brings two of its own. Five reviews found one more form each until the old and the new
  command were run by the real `cmd.exe` side by side (`probe/cmd561_compare.cpp`): do that first when a rule rewrites commands. Found on the way: packing with *Support long names* off
  was refused in nearly every folder (since 069). Limits, in the changelog: PowerShell `-Command`, `bash -c`, a nested `cmd /c "..."`, `for /f`, `hh.exe`; the option *Support long names* of an
  unpacker has no effect any more. From backlog item `short-dos-name-variables-are-removed-from-commands-of`. Probe `dos561_probe.ps1` 15 -> 44 PASS; comparison: 0 of 5,794 commands differ;
  six independent reviews (the sixth without a MUST).
- 562-phone-view-thumbnails: **the panel of a phone froze in a folder with many photos, F3 / Enter / a double-click did nothing on a file, there were no thumbnails** (GitHub #42) - every request to a
  device now runs in a thread of its own (a *lane*, `src/plugins/portables/wpdsession.cpp`), the main thread waits with a window and *Cancel* and always answers; a folder is asked for in batches
  (`IPortableDevicePropertiesBulk`), a driver without them one object at a time; F3 and Enter work with a whole temporary copy (Enter: read-only, never written back - maintainer decision); the view
  *Thumbnails* shows only the previews the device has ready (interface **114**: `CanHaveThumbnail`, `LoadThumbnail`). It is not known whether the reporter's freeze was slowness or a request that never
  returns, so both are survived: a request that does not return after *Cancel* is **left behind** with its thread, its connection and everything it writes to; the plug-in's module then stays loaded.
  Traps: Windows calls a window "not responding" when its thread only asks for messages with a filter, also while it paints; a request that **changes** the device and is left may have been done - the
  user is told "not known" (`WPD_E_MAYBEDONE`), and while an original is renamed aside a request gets 15 s, not 2; `IPortableDevice::Cancel` ends whatever runs, so the next job waits for a late Cancel;
  a thread is counted by its handle, not by a counter it lowers itself; a preview is shown only after the file's name, size and time were asked for again (ids can move at a reconnect). A repair of a
  review was wrong three times and a probe row or the next review found it: a repair needs its own row. In a PowerShell probe a block sees the variables of the functions it runs below: `$n` of a helper made every listing row one file long, and three of four still passed - a row checks that its fixture is what it asked for. The simulated device (Debug, `TC_WPD_FAKE_DEVICE`) can now be slow, hang in one kind of request,
  come back late from Cancel or go away, and keeps real devices out of the list. The Debug program can hang at its end (about 1 of 100 runs, not in Release): its note about open handles is shown while
  Code Viewer is unloaded, and the main window then waits for a thread that cannot start. One probe row (ICON-BESIDE) once saw the window silent for 7 s, never again in 22 repeats; the cause is not known. Limits: at most 8 requests of a device are left behind, then it has to be connected again; not tried on a real
  phone (release checklist). From backlog item `portables-open-view-and-thumbnails-of-phone-files`. Probe `wpd562_probe` before: 190.2 s without an answer for 3,000 files, nothing opened, 0 of 3
  previews -> 113 PASS / 0 FAIL (105 lines of the whole run, the eight of four listing rows from a run of their own); `wpd433_probe` 93 PASS / 0 FAIL; four rounds of independent review (three MUST in the first, none later).
- 563-phone-close-next-picture: **a click on Close of the wait window did not stop the reading of a phone folder (the window came back), and Space / Backspace in a viewer did not go to the next picture of a
  phone** (found by the maintainer on a real phone) - one click is enough: `CSalWaitPress` (`salwaitpress.h`) never clears a press nobody has read; the activation the click itself caused used to clear it when it came in the
  0.3-0.5 ms between storing and reading. Next / previous: the panel only names the file, `viewnext.cpp` has it copied by the file system's own `ViewFile` in the idle part of the main loop, the viewer's thread waits
  and draws. Traps: a row with one simulated activation failed 4 of 5 once and then passed 60 of 60 on the old build - **repeat the negative control before calling a race proven**; while a file system works for a viewer the
  main window must be disabled (its plug-in could be unloaded under its own code); PictView takes messages from the queue while it loads a picture it draws, also inside such a wait (`AskingForFile`); an object with a
  container as `thread_local` is made in every thread and shows as a leak at the end; buttons of a viewer must not ask for neighbours of a temporary copy (`TemporaryCopy`), each would be copied. Only `portables` is switched
  on (`SalViewNextFS`); FTP and SFTP need the active panel. Limits: commands not greyed at the ends of the folder; not tried on a real phone (release checklist). From backlog item
  `phone-panel-close-of-the-wait-window-and-next-picture`. Probe rows of 563 before: 5 of 5 clicks lost, next / previous dead -> 52 PASS / 0 FAIL, rows of 562 128 PASS / 0 FAIL; two rounds of independent review (three MUST in the first, none in the second).
- 564-sftp-etm-macs: SFTP could not connect to a server that offers only encrypt-then-MAC (ETM) algorithms, the usual setting of a hardened OpenSSH (GitHub issue #46) - now it offers
  `hmac-sha2-256-etm@openssh.com` and `hmac-sha2-512-etm@openssh.com`, behind the two ordinary MACs, so a server that worked before agrees on the same as in 0.7.0; a failed negotiation says which kind
  of algorithm has nothing in common, in fixed texts. The lists are in one place, `src/plugins/sftp/sshalgs.h`, for the plug-in and its test client. Traps: libssh2 wants a common MAC for
  chacha20-poly1305 too, sshd does not; the ETM code of libssh2 1.11.1 was broken until feature 538 (the library before it crashes in 38 of the new rows), so a new version of the library has to
  pass `run_hostile_packets.cmd` with each ETM MAC as its third argument before it is shipped. Corrected on the way in libssh2: a packet whose MAC could not be computed was compared with zeros; a
  refused renewal of the keys waited for the time-out (`kex_failed()` is the one end of a failed exchange now: the reason stays, the session is dead); the SFTP structure leaked when the server had ended the
  connection; the goodbye message on a session with half of the new keys crashed (memory refused in a renewal, `refuse=<n>` of the test client). Limits: no `umac`, no AES-GCM, no Ed25519 / Curve25519 (the Windows cryptography backend). From backlog item `sftp-cannot-connect-to-a-server-that-offers-only-etm-macs`. Hostile
  server: the new rows 306 of 423 before -> all 454 after, and 222 of 222 with each ETM MAC alone; real OpenSSH 9.6 and 9.9 `openssh564.py` 57 of 57; `sftp564_probe.ps1` in the program: the old message before, 9 of 9 after;
  two rounds of independent review, no MUST in either.
- 565-tree-not-supported-note: *Alt+1* in an archive, on FTP, a phone or in another plug-in's panel did nothing one could see (454: *Tree* stays chosen, *Detailed* is shown), and a panel that went there from a tree
  changed its view without a word - now the user's own choice of *Tree* there (keys in the panel and in the command line, Left / Right menu, Views button) is answered by a message box, and a panel that shows a
  tree and goes there says it in its information line until the focus moves. The box is in `ChooseViewTemplate()`, never in `SelectViewTemplate()`, which the start, tabs, the configuration and plug-ins call too; it is
  the last thing a key handler does, after the skip flag is set (the character of the key arrives in the loop of the box). The note (`TreeGoneNote`) is set at the one place where a tree gives way
  (`TreeSyncTemplate`), not at the start and not on a change of tabs. Traps: a listing, a refresh and another sort order set the focus too, and `LastFocus` cannot tell them from the user (a move right behind a
  refresh) - the note remembers the item it began at, by name; a place without items never focuses anything, so there the idle part of the main loop settles the note. Found on the way: one refresh of
  `HKEY_CURRENT_USER` in the Registry plug-in started hundreds of them - opening a root by an empty name (`RegOpenKeyEx(root, "")`) renews the handle the whole process has for it and signals every
  `RegNotifyChangeKeyValue` that waits on it; a root is read by its predefined handle now. Not tried: a real phone (release checklist). From backlog item
  `alt-1-says-nothing-where-the-tree-view-is-not-supported`. Probe `notree565_probe.ps1` 29 PASS / 24 FAIL -> 53 PASS / 0 FAIL; two rounds of independent review, no MUST in either.
- 566-configuration-first-page-flash: **in Dark the whole Configuration window flashed when a page was shown for the first time** (found by the maintainer) - every page calls `ThemeSubclassPropSheetFrame` when it is
  created, which is at its first visit, and that themed and invalidated the frame, the tree, the buttons and all older pages again; the frame has no `WS_CLIPCHILDREN`, so its background went over all of them. A frame that
  is dark already is left alone now; the mark `THEME_DARKENED_PROP` goes away with the light look, so a switch of the theme still passes. The frame themes itself again at `WM_THEMECHANGED`, which the next new page did by
  chance before. The sheets of plug-ins (comctl32 frame, winliblt) take the same way and flashed too. Measured by `GetUpdateRect` from the probe right after `TVM_SELECTITEM`, before the program paints. No backlog item. Probe
  `flash566_probe.ps1` 11 PASS / 3 FAIL -> 14 PASS / 0 FAIL; one independent review, no MUST.
- 567-short-name-column: **the column *DOS Name (8.3)* is called *Short Name (8.3)*** (asked for by the maintainer; removing the column was considered and refused: it is off by default, stored views use it and
  `COLUMN_ID_DOSNAME` / `DosName` belong to the plug-in interface). Only texts: five strings of `texts.rc2` (`IDS_COLUMN_NAME_DOSNAME`, `_DESC_`, `_CFG_`, `IDS_FILEDATA_FILEDOSNAME`, `IDS_HDR_DOS` - the last one is used only
  by code in a comment) and their pins in 11 languages, with the word `IDS_WHY_SHORTNAME` of the sftp module already uses. Symbols, ids and the name of the variable stay. No backlog item. Trap: `translator.exe` hung at the
  template export when `OPENSAL_BUILD_DIR` was a long path (the session's scratchpad), it worked in `%TEMP%\tc567`; the cause was not looked for.
- 568-codeql-weekly: **CodeQL analyzes the C++ sources once a week and on a manual run** (`.github/workflows/codeql.yml`, asked for by the maintainer) - an own workflow, because GitHub's default setup also runs on every
  push. It builds by `build.cmd` (mode *manual*, the most exact one); in that mode `paths-ignore` has no effect, so `tools/codeql/filter_sarif.py` takes out the findings in third-party folders before the upload and prints
  numbers only (the log is public, the findings are not). Old code that was taken over and changed stays in. The wider queries have a category of their own. Checked: `tools/test_codeql_filter.py`, `check_workflow_pins.py`,
  actionlint. **Not run yet**: it can be started only from `main` on GitHub; the time it takes, its memory (GitHub recommends 64 GB above a million lines, the runner has less) and the number of findings are not known.
- 569-configuration-width: **the Configuration window can be made wider, not only higher** (asked for by the maintainer), its width is stored as *Configuration Width* next to the height. Which controls of a page follow the
  width is one table, `src/cfgstretch.h` (page, control, how far its left and right edge go, which column of a list takes the rest); `CElasticLayout` in `sheets.cpp` does both directions in one step from the design layout, so
  a small window is again exactly as designed. **A new page or a new control at the right side needs its row there**: `tools/test_cfg_stretch.py` (part of `build.cmd`) fails without it, and tries the table on the layouts of
  all 11 languages. Corrected on the way: the page layout began its envelope at the screen's 0,0, wrong on a monitor above the primary one. Also: the two icons of *Confirmations* stood on black in Dark, because the image list
  of the check boxes has no mask there (512). Trap: an icon drawn into a 32-bit bitmap leaves an alpha channel and `ImageList_Add` then puts **white** under it - draw it into 24 bits; a check that looked only for black
  passed. No backlog item. Trap: `EnumChildWindows` also gives an editor open
  inside a list; one window of another parent in a `DeferWindowPos` batch and nothing moves. Not driven: a drag with the real mouse. Probe `width569_probe.ps1` in 5 combinations of theme and language, 30 pages each: 12 of 12;
  one independent review, no MUST.
- 570-segoe-ui-text-size: dialogs, messages and texts drawn by plug-ins were in Tahoma 8 and ignored the text size of Windows - now the whole program is in Segoe UI and follows the text size up to
  150 %, in all 11 languages; a change while running shows in the main window at once, in a dialog when it opens next. One rule: `src/common/saluitext.h` (pure, `saltests`) and `saluifont.h`
  (`CSalUiTemplate` = a copy of a "Segoe UI" template with other points, `SalUi...` fonts; both CRT-free for the self-extractors through `saluistub.h`). Traps: Windows writes the text size into its
  own fonts, `TextScaleFactor` in the registry alone means nothing; **8 points are skipped below 144 DPI** - Segoe UI's letters there are too wide for its dialog units, 265 English texts would be
  cut; a dialog that does not fit its monitor goes down to 7 points; the frame of Windows' own property sheet is changed in `PSCB_PRECREATE`; the `// code-page text:` mark must stand directly before
  its call, a `// ui font:` mark before it. **after a change of the text size Windows posts every window with a frame its old size** (`SWP_ASYNCWINDOWPOS`) - a rebar with `RBS_AUTOSIZE` merged its rows, so a rebar calls `SalRebarOwnSize` (`salrebar.h`). **The windows of the Git Client are made by code**, no check of templates sees them:
  a form is laid out with points that fit `SalUiWorkArea`, strips and rows grow by `GcRowDip` / `GcTextDip` - never a plain `Dip` for the height of a text (`probe/git570.ps1`). Not limited to 150 %: what Windows draws itself (title bars, native menus of plug-ins in Light, system boxes). Templates of plug-ins of others keep their
  font. `tools/check_ui_fonts.py` 370 findings on `main` -> 0; `fit.py` measures 61 combinations of points and scaling. From backlog item `segoe-ui-everywhere-and-the-windows-text-size`.
  Probes `dialogs570.py` (Windows creates all 3,090 dialogs at 100 / 125 / 150 / 225 %: 0 findings), `run570.ps1`, `sbx570.ps1` + `change570_in.ps1` (real setting, changed while running).
