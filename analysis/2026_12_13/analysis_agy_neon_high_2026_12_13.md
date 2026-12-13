# Bezpečnostní statická analýza zdrojového kódu — Tandem Commander

- **Datum analýzy:** 2026-12-13
- **Analyzovaný repozitář:** `D:\Projects\tandemcommander` (větev `474-regedt-registry-policy`, commit `c2e33e6a`, produktová linie 0.6.0 / build 199)
- **Rozsah:** Celý zdrojový kód projektu (~2 000+ souborů: jádro C++ Win32, sdílená knihovna `src/common/`, všech 32 pluginů v `src/plugins/`, pomocné nativní binárky `shellext`, `salopen`, `sfx7zip`, `tserver`, `reglib`, `setup`, vendored závislosti v `src/common/dep/` i uvnitř pluginů, MSBuild `.vcxproj`/`.props` a zkompilované PE hlavičky `Release_x64`, instalátor Inno Setup, skripty pro podepisování a winget, GitHub Actions `.github/workflows/`, webová aplikace `tools/backlog-app/`, skripty v `tools/` a `bin/` a hygiena pracovního stromu)
- **Metodika:** Přísně read-only defenzivní statická analýza provedená **6 nezávislými specializovanými analytickými agenty** s následnou křížovou verifikací kritických a vysokých nálezů přímo proti zdrojovému kódu a odstraněním duplicit:
  1. **Core Win32 & C++ Security Analyst** — jádro aplikace, paměťová bezpečnost, IPC, načítání DLL/pluginů, spouštění procesů, auto-updater, pomocné nativní binárky.
  2. **Crypto & Network Security Analyst** — FTP/FTPS, SFTP/SSH, Git Client, WPD/NetHood/CheckVer, kryptografie, správa hesel, náhodnost, `PRIVACY.md`.
  3. **Binary & Archive Parser Security Analyst** — archivní extraktory (`7zip`, `zip`, `tar`, `uncab`, `uniso`, `unchm`, `unrar`, `unmime`, `unole`), binární a diskové parsery (`undelete`, `peviewer`, `pictview`, `dbviewer`, `checksum`, `diskmap`, `filecomp`, `renamer`) a `regedt` (vč. nové větve `474-regedt-registry-policy`).
  4. **WebView2, Frontend & Scripting Security Analyst** — `src/common/webhost/`, `mdview`, `codeview`, `automation`, `mmviewer`, CSP, izolace prohlížeče a mosty do nativního kódu.
  5. **DevSecOps & Supply Chain Analyst** — kompletní inventář vendored knihoven, kompilátorové a linkerové mitigace, Inno Setup, podepisování kódu, winget a CI/CD workflows.
  6. **IT Systems Architect & Tooling Security Analyst** — podniková bezpečnostní architektura, hranice přenosné (portable) a instalované edice, `tools/backlog-app/`, Python/PowerShell/Bash nástroje a hygiena citlivých údajů.

---

## 1. Manažerské shrnutí (Executive Summary)

Tandem Commander vykazuje **velmi kvalitní moderní bezpečnostní inženýrství v nově přepsaných a nedávno opravených subsystémech** — zejména v architektuře WebView2 (`webhost.cpp`, `mdview`, `codeview`), v auto-updateru (`updcheck.cpp`, `updinstall.cpp`), v ochraně přihlašovacích údajů a IPC u Git Clientu (`gccred.cpp`, `tcgitaskpass.cpp`), v bezpečném rozbalování v `7zip` (`salarcname.h`), v nově nasazených privátních namespace zámcích (feature 473) a v centralizovaném CSPRNG (`salrandom.h`).

Zároveň však hloubková statická analýza odhalila **řadu závažných zranitelností** soustředěných především ve třech oblastech:
1. **Zděděné nativní C/C++ parsery a archivátory z Open Salamanderu (Critical / High):** Chybějící filtrování `..` při rozbalování v `zip` a `uncab` (Zip-Slip / Path Traversal), nechráněné paměťové operace v dekodérech `uniso` (DMG ADC, ISZ), `zip` (Unshrink), `undelete` (NTFS/FAT/exFAT často spouštěný s právy správce), `tar` (RPM/CPIO), `dbviewer` (DBF), `peviewer`, `regedt` a přibalená historická knihovna `libexif` z let 2008–2009 v `plugins\pictview\exif.dll` s více než 15 známými CVE.
2. **Síťové pluginy, kryptografie a Win32 hranice důvěry (High / Medium):** Neošetřený název vzdáleného souboru v SFTP `ViewFile` (path traversal do cache), obejití skenu důvěryhodnosti Git repozitáře přes velikost písmen názvů hooků na Windows, nevázaný jednorázový příznak `TrustHostKeyOnce` při ověřování SSH host key, FTP CRLF command injection, cross-privilege sdílená paměť v `CTaskList`/`SalShExtSharedMem`, načítání nepodepsaných `.spl`/`.slg` z `HKCU` bez omezení cesty a chybějící `SetDefaultDllDirectories` / `/DEPENDENTLOADFLAG` a nešíření Mark of the Web (`Zone.Identifier`).
3. **Dodavatelský řetězec, CI/CD a vývojářské nástroje (High / Medium):** Zastaralé dodávané knihovny `zlib 1.2.11` a `SQLite 3.28.0` (kompilovaná s `/GS-`), neověřené stahování/znovupoužití `%TEMP%\wingetcreate.exe` s GitHub PAT (`public_repo` + `workflow`), bezpečnostní mezery v `.github/workflows/pr-comments-guard.yml` a nepinované akce (`@master`), nevalidovaná URL předávaná do `rundll32.exe` v `tools/backlog-app`, autonomní `--permission-mode bypassPermissions` na stejné stanici jako code-signing certifikát a uložený DeepL API klíč uvnitř stromu repozitáře s právy zápisu pro `Authenticated Users`.

### Souhrnné počty konsolidovaných a deduplikovaných nálezů

| Závažnost | Produkční kód a pluginy (`on`) | Neaktivní / legacy moduly (`off` / Utils) | Build, CI/CD, dev tooling a hygiena | Celkem |
|---|---:|---:|---:|---:|
| **Critical** | 6 | 0 | 0 | **6** |
| **High** | 16 | 2 | 5 | **23** |
| **Medium** | 17 | 2 | 5 | **24** |
| **Low / Info** | 13 | 1 | 6 | **20** |
| **Celkem** | **52** | **5** | **16** | **73** |

---

## 2. Konsolidovaný registr nálezů

> **Poznámka ke sloupci Stav:** `prod` = jádro/dodávaná binárka, `on` = plugin zapnutý v `plugins.cfg`, `off` = plugin vypnutý v `plugins.cfg`, `utils` = build pouze v konfiguraci `Utils`, `ci/dev` = CI/CD nebo vývojářský nástroj.

| ID | Závažnost | Oblast / Komponenta | Stav | CWE | Stručný název | Hlavní lokace |
|---|---|---|---|---|---|---|
| **TC-SEC-001** | **Critical** | `zip` | `on` | CWE-22 | Path Traversal (Zip-Slip) — `..` není filtrováno při rozbalování | `src/plugins/zip/common.cpp:1727-1787`, `extract.cpp:1468-1550`, `src/common/salpath.cpp:203-249` |
| **TC-SEC-002** | **Critical** | `uncab` | `on` | CWE-22, CWE-73 | Neošetřené cesty členů CAB a `NextCAB` (Path Traversal & NTFS ADS) | `src/plugins/uncab/uncab.cpp:215-232, 1184-1232, 1837-1848` |
| **TC-SEC-003** | **Critical** | `uniso` (DMG) | `on` | CWE-122, CWE-125 | Neomezené přetečení a podtečení haldy v dekodéru DMG ADC | `src/plugins/uniso/dmg.cpp:54-72, 141-166, 253-265, 307-395` |
| **TC-SEC-004** | **Critical** | `zip` (Unshrink) | `on` | CWE-787, CWE-122 | Chybějící kontroly mezí tabulky a zásobníku v ZIP Unshrink (LZW) | `src/plugins/zip/unshrink.cpp:200-278` |
| **TC-SEC-005** | **Critical** | `undelete` | `on` | CWE-787, CWE-125, CWE-835 | Neověřené indexování MFT, ofsetů atributů a hranic FAT/exFAT | `src/plugins/undelete/library/ntfs.h:245-435`, `dataruns.h:209`, `fat.h:835`, `exfat.h:765` |
| **TC-SEC-006** | **Critical** | `pictview` (`exif.dll`) | `on` | CWE-1104, CWE-190, CWE-787 | Zastaralá dodávaná `libexif` (~0.6.17–0.6.19, 2008–2009) s 15+ CVE | `src/plugins/pictview/exif/libexif/exif-data.c:268, 393`, `canon/olympus/fuji` |
| **TC-SEC-007** | **High** | `sftp` + `cache` | `on` | CWE-22 | Path Traversal a zápis libovolného souboru přes SFTP `ViewFile` | `src/plugins/sftp/fs.cpp:1210`, `src/cache.cpp:556-568` |
| **TC-SEC-008** | **High** | `gitclient` | `on` | CWE-178, CWE-863 | Obejití skenu nedůvěryhodného Git repozitáře přes velikost písmen hooků | `src/common/salgitrules.h:283-299`, `src/plugins/gitclient/gcgit.cpp:511-551` |
| **TC-SEC-009** | **High** | `sftp` | `on` | CWE-295, CWE-367 | Obejití ověření SSH host key přes nevázaný příznak `TrustHostKeyOnce` | `src/plugins/sftp/session.cpp:697-703, 1149-1171` |
| **TC-SEC-010** | **High** | `ftp` | `on` | CWE-93, CWE-74 | FTP Command (CRLF) Injection a NUL truncace přes `%XX` dekódování | `src/plugins/ftp/ftputils.cpp:1274-1298`, `ctrlcon2.cpp:44-220`, `ftp2.cpp:1692`, `sockets.cpp:1300` |
| **TC-SEC-011** | **High** | Core IPC (`CTaskList`) | `prod` | CWE-269, CWE-732, CWE-787 | Cross-privilege řízení sdílené paměti, obejití UIPI a přetečení `ItemsCount` | `src/tasklist.cpp:110-199, 273-309, 531-532`, `src/salshlib.cpp:55-82` |
| **TC-SEC-012** | **High** | Core DLL/Plugin Loader | `prod` | CWE-427, CWE-22, CWE-345 | Načítání nepodepsaných `.spl`/`.slg` z `HKCU` (+ `HKCR` v `shexreg.c`) | `src/plugins1.cpp:2278-2300`, `src/salamdr1.cpp:4340-4342`, `src/shexreg.c:481-492` |
| **TC-SEC-013** | **High** | Core DLL Search Order | `prod` | CWE-427 | Chybějící `SetDefaultDllDirectories` / `/DEPENDENTLOADFLAG:0x800` a dynamický CWD | `src/vcxproj/sal_base.props:28`, `src/salamdr1.cpp:129`, `src/mapi.cpp:28-34`, `src/shiconov.cpp:1204` |
| **TC-SEC-014** | **High** | Core / Archivy / Přenosy | `prod` | CWE-829, CWE-345 | Nešíření Mark of the Web (`Zone.Identifier`) při rozbalování a stahování | `src/fileswn6.cpp:1898`, všechny archivní a síťové pluginy |
| **TC-SEC-015** | **High** | `salopen.exe` | `utils` | CWE-121, CWE-787, CWE-125 | Přetečení zásobníku, globální OOB zápis, signed-char čtení a `/GS-` | `src/salopen/salopen.cpp:54, 74-99, 198-209, 755-759`, `salopen_base.props:17` |
| **TC-SEC-016** | **High** | `uniso` (ISZ) | `on` | CWE-190, CWE-122, CWE-369 | Celočíselná přetečení, podtečení haldy a dělení nulou v ISZ parseru | `src/plugins/uniso/isz.cpp:90-151`, `BlockedFile.cpp:46-158` |
| **TC-SEC-017** | **High** | `tar` (RPM / CPIO / TAR) | `on` | CWE-125, CWE-191, CWE-73 | Heap over-read v RPM vieweru, underflow v CPIO `namesize==0`, chybějící ADS filtr | `src/plugins/tar/rpm/rpmview.cpp:732-945`, `untar.cpp:1075, 2563-2599`, `saltarlink.h:47-94` |
| **TC-SEC-018** | **High** | `dbviewer` (DBF) | `on` | CWE-122, CWE-125, CWE-191 | Unsigned podtečení, OOB čtení záznamu a chyba v `GetMemoField` | `src/plugins/dbviewer/dbflib/dbflib.cpp:220-275, 601-657`, `parser.cpp:580-625` |
| **TC-SEC-019** | **High** | `peviewer` | `on` | CWE-125, CWE-190, CWE-400 | Neověřené ofsety/RVA, debug smyčka 28x DoS a OOB čtení v `BinaryReader` | `src/plugins/peviewer/pefile.cpp:104-152, 272, 1005-1058`, `dump_res.cpp:115-245`, `BinaryReader.h:167` |
| **TC-SEC-020** | **High** | `regedt` | `on` | CWE-120, CWE-787, CWE-88 | Přetečení pevných bufferů cest a mezera v escapování argumentů při exportu | `src/plugins/regedt/regedt.h:260`, `fs.cpp:174, 457`, `fs3.cpp:1104`, `fs5.cpp:2051`, `export.cpp:121, 137` |
| **TC-SEC-021** | **High** | Vendored `zlib` & `SQLite` | `prod` | CWE-1104, CWE-787 | Zastaralé `zlib 1.2.11` (CVE-2018-25032) a `SQLite 3.28.0` (30+ CVE, `/GS-`) | `src/common/dep/zlib/zlib.h:40`, `src/common/dep/sqlite/sqlite3.c:1165`, `sqlite_base.props:18` |
| **TC-SEC-022** | **High** | Build Hardening | `prod` | CWE-693, CWE-121 | Vypnuté `/GS-` a chybějící CFG na dodávaných a pomocných binárkách | `fcremote_base.props:13-29`, `sqlite_base.props:18`, `shellext_base.props`, `selfextr/sfx7zip` |
| **TC-SEC-023** | **High** | `ftp` (FTPS) | `on` (dormant) | CWE-1104, CWE-327, CWE-476 | Zakompilovaný loader EOL OpenSSL 1.0.x bez blokace SSLv2–TLS1.1 a s NULL/uninit chybami | `src/plugins/ftp/openssl/opensslv.h:28`, `src/plugins/ftp/ssl.cpp:222, 482, 560, 834-844` |
| **TC-SEC-024** | **High** | `automation` & `setup/sfx7zip` | `off` / `utils` | CWE-94, CWE-377, CWE-22 | Neomezený Active Scripting + `%ProgramData%` LPE; `rmb1.bat` TOCTOU & ZipSlip v `sfx7zip` | `src/plugins/automation/scriptlist.cpp`, `src/setup/remove/remove.c:1438-1515`, `src/sfx7zip/7zip.c:285-431` |
| **TC-SEC-025** | **High** | Winget / CI-CD | `ci/dev` | CWE-494, CWE-377 | Neověřené stažení/znovupoužití `%TEMP%\wingetcreate.exe` s `WINGET_PAT` | `tools/winget/publish.ps1:340-369`, `.github/workflows/winget-publish.yml:6, 58, 84-101` |
| **TC-SEC-026** | **High** | GitHub Actions | `ci/dev` | CWE-829, CWE-200, CWE-693 | `pull_request_target` + auto-label bypass, `clang -E` disclosure, `synchronize` bypass, `@master` | `.github/workflows/pr-comments-guard.yml`, `auto-label-author.yml`, `pr-msbuild.yml:51` |
| **TC-SEC-027** | **High** | `tools/backlog-app` | `ci/dev` | CWE-78, CWE-20, CWE-362 | Nevalidovaná URL z `instance/boot` předaná do `rundll32.exe` před `restrictToOwner()` | `tools/backlog-app/packages/server/src/main.ts:65-165` |
| **TC-SEC-028** | **High** | `tools/backlog` | `ci/dev` | CWE-250, CWE-74 | Autonomní `--permission-mode bypassPermissions` nad GitHub issues na podpisové stanici | `tools/backlog/loop.py:1028-1029, 1485-1486` |
| **TC-SEC-029** | **High** | Hygiena repozitáře | `ci/dev` | CWE-312, CWE-732 | Živý DeepL API klíč v pracovním stromu s právy `Authenticated Users:(M)` | `temp/deepl_key.txt` (gitignored), `tools/translate/deepl.py:66-76` |
| **TC-SEC-030** | **Medium** | `ftp` | `on` | CWE-918 | Passive Mode (`PASV`) IP spoofing / interní SSRF a port-scan bounce | `src/plugins/ftp/ctrlcon4.cpp:399-404`, `datacon1.cpp:66-132` |
| **TC-SEC-031** | **Medium** | Core Crypto (`pwdmngr`) | `prod` | CWE-916, CWE-312, CWE-327 | Slabá KDF (1 000 iterací PBKDF2-SHA1), výchozí `ScrambleTable` bez DPAPI a export hesel | `src/pwdmngr.cpp:73-183, 681, 1152`, `src/common/dep/crypt/fileenc.h:59`, `salamdr2.cpp:3069` |
| **TC-SEC-032** | **Medium** | Core / FTP / SFTP / Git | `prod` | CWE-14, CWE-226, CWE-200 | Neúplné / optimalizovatelné mazání hesel (`memset`) + HTTP proxy `Authorization: Basic` | `src/pwdmngr.cpp:130, 671, 819`, `fileenc.c:82-115`, `ftp/sockets.cpp:1283-1303`, `sftp/dialogs.cpp:885` |
| **TC-SEC-033** | **Medium** | `mdview` | `on` | CWE-1021, CWE-200, CWE-79 | Průchod raw HTML: DNS/preconnect úniky, link clickjacking bez status baru, `<iframe srcdoc>` | `src/plugins/mdview/htmlgen.cpp:685-716, 1026`, `webhost.cpp:268, 367`, `viewer.cpp:1385-1467` |
| **TC-SEC-034** | **Medium** | `mdview` | `on` | CWE-407, CWE-400 | Kvadratická složitost `O(N*R)` ve zvýrazňování kódu a neomezený `codeBuf` (CPU DoS) | `src/plugins/mdview/htmlgen.cpp:192, 408-429, 732-738` |
| **TC-SEC-035** | **Medium** | Core / `shellext` | `prod` | CWE-704, CWE-125, CWE-276 | Chyba dereference ukazatele `GetLengthSid(psidEveryone)` (`PSID*` místo `*psidEveryone`) | `src/salamdr6.cpp:2299-2316`, `src/shellext/shellext.c:53-70` |
| **TC-SEC-036** | **Medium** | `tserver.exe` & `trace` | `utils` | CWE-732, CWE-190, CWE-125 | NULL DACL, libovolné `DuplicateHandle`, integer overflow a neověřený offset | `src/tserver/tserver.cpp:114, 275, 373-386, 587-596`, `src/common/trace.cpp:534` |
| **TC-SEC-037** | **Medium** | `shellext` | `utils` | CWE-787 | Out-of-bounds NUL zápis v `CH_CopyCallback` uvnitř `explorer.exe` + `/GS-` | `src/shellext/copyhook.c:214-219, 319-324`, `shellext_base.props:20` |
| **TC-SEC-038** | **Medium** | Core Archivers (`pack2`) | `prod` | CWE-88, CWE-121 | Argument injection u `Rar.exe` (chybí `--`) a přehlédnuté stack overflows | `src/pack2.cpp:36, 415-420, 782-788` |
| **TC-SEC-039** | **Medium** | Core Crash Reports | `prod` | CWE-209, CWE-532 | Expozice výpisů paměti zásobníku/registrů a cest v plaintextových crash reportech | `src/bugreprt.cpp:735-868, 1428-1531` |
| **TC-SEC-040** | **Medium** | Core / Podnikové politiky | `prod` | CWE-863, CWE-636 | Mezery v `CSystemPolicies` (jen HKCU, fail-open `RestrictRun`, parsing) a chybějící GPO vrstva | `src/salamdr5.cpp:1453-1542`, `src/updcheck.cpp:28`, `src/updinstall.cpp:1393` |
| **TC-SEC-041** | **Medium** | `regedt` (větev 474) | `on` | CWE-863, CWE-367 | Post-dialog TOCTOU u `DisableRegistryTools`, `CChangeMonitorThread` a únik handle | `src/plugins/regedt/utils.cpp:625-678`, `fs.cpp:406`, `fs3.cpp:142-1260`, `chmon.cpp:61`, `finddlg2.cpp:949` |
| **TC-SEC-042** | **Medium** | `pictview` (WIC) | `on` | CWE-190 | 32bitová celočíselná přetečení v `TryReducedDecode` a `OpenFromCallbacks` | `src/plugins/pictview/wicengine.cpp:420-431, 736-743` |
| **TC-SEC-043** | **Medium** | `uniso` (NRG/XDVDFS/HFS+) | `on` | CWE-770, CWE-835 | Neomezené alokace a DoS smyčky v `readETNF`, `ScanDir` a `CHFS::Open`/`BTree` | `src/plugins/uniso/nrg.cpp:226`, `xdvdfs.cpp:256`, `hfs.cpp:133-161, 870-923` |
| **TC-SEC-044** | **Medium** | Build Hardening | `prod` | CWE-693 | Chybějící `/CETCOMPAT` (100 % binárek), `/SDL`, `/Qspectre`, `/ZH:SHA_256` | `src/Directory.Build.targets:71-78`, `sal_base.props`, `plugin_base.props` |
| **TC-SEC-045** | **Medium** | Code Signing & Updater | `prod`/`ci` | CWE-347, CWE-295, CWE-328 | Vypnutá revokace v updateru, SHA-1 pinning, slabá kontrola katalogových podpisů, HTTP TSA | `src/updinstall.cpp:527-549`, `tools/codesign/sign_release.ps1:58, 124-190`, `codesign.cfg:13` |
| **TC-SEC-046** | **Medium** | Vendored Legacy Libs | `prod` | CWE-1104, CWE-787 | `PNGLite 0.1.17` heap overflow v `png_write_idats`, `NanoSVG`, Info-ZIP 1995–2002 | `src/common/dep/pnglite/pnglite.c:494-516`, `nanosvg.h`, `src/plugins/zip/*.cpp` |
| **TC-SEC-047** | **Medium** | Neaktivní archivy | `off` | CWE-22 | Chybějící `SalArcCleanItemPath` v `unchm`, `unrar`, `unmime`, `unole` | `unchm/chmfile.cpp:273`, `unrar/unrar.cpp:1600`, `unmime/decoder.cpp:684`, `unole/unole2.cpp:434` |
| **TC-SEC-048** | **Medium** | `tools/backlog-app` & skripty | `ci/dev` | CWE-74, CWE-78, CWE-538 | Nepřímá prompt injection + Auto-apply; `cmd /c` injection v `run_on_hidden_desktop.ps1`; slabý `.gitignore` | `tools/backlog-app/.../chat/service.ts`, `tools/run_on_hidden_desktop.ps1:71-77`, `.gitignore` |
| **TC-SEC-049..068** | **Low / Info** | Různé komponenty | `prod`/`ci` | Různé | WebView2 defense-in-depth, `remotefetch`, `reglib`, `salbatchtext`, `portable`, `tar` LZW, `release.py` aj. | Detailně viz sekce 6 |

---
## 3. Kritické zranitelnosti (Critical — priorita P0)

Všech 6 kritických nálezů se nachází v **aktivních, standardně dodávaných pluginech** (`plugins.cfg` = `on`) a bylo nezávisle ověřeno přímo ve zdrojovém kódu.

---

### TC-SEC-001 — Path Traversal (Zip-Slip) při rozbalování archivů v pluginu `zip`
- **Závažnost:** Critical | **Stav:** `zip=on` | **CWE:** CWE-22
- **Lokace:**
  - [src/plugins/zip/common.cpp](file:///D:/Projects/tandemcommander/src/plugins/zip/common.cpp#L1727-L1787) (`CZipCommon::ProcessName`)
  - [src/plugins/zip/extract.cpp](file:///D:/Projects/tandemcommander/src/plugins/zip/extract.cpp#L445-L472), [extract.cpp](file:///D:/Projects/tandemcommander/src/plugins/zip/extract.cpp#L1468-L1550) (`ExtractSingleFile`)
  - Interakce s [src/common/salpath.cpp](file:///D:/Projects/tandemcommander/src/common/salpath.cpp#L203-L249), [salpath.cpp](file:///D:/Projects/tandemcommander/src/common/salpath.cpp#L325-L333) (`SalCanonicalizePathW` / `SalPathToWExtAlloc`)
- **Technický rozbor a příčina:**
  Na rozdíl od pluginu `7zip` nepoužívá plugin `zip` sdílenou sanitizační funkci `SalArcCleanItemPath()` ([src/common/salarcname.h](file:///D:/Projects/tandemcommander/src/common/salarcname.h)). Funkce `CZipCommon::ProcessName()` odstraňuje úvodní lomítka a nahrazuje řídicí znaky a znaky `*?<>|":` podtržítkem, ale **nikdy neodstraňuje ani neblokuje segmenty `..`, koncové tečky či rezervované názvy Windows zařízení**. Při rozbalování (`ExtractSingleFile`) se `fileInfo->Name` přímo připojí k `targetDir` a předá do `CheckAndCreateDirectory` a `SafeFileCreate` -> `SalPathToWExtAlloc`. Protože `SalPathToWExtAlloc` před přidáním prefixu `\\?\` volá `SalCanonicalizePathW(w, rootLen)` ([salpath.cpp:226-234](file:///D:/Projects/tandemcommander/src/common/salpath.cpp#L226-L234)), segmenty `..` se vyhodnotí směrem nahoru až ke kořeni disku či sdílené složky (`rootLen`). Operace rozbalení celého archivu (`UnpackWholeArchive`) prochází do `ExtractSingleFile` přímo bez panelové hierarchie.
- **Bezpečnostní dopad:** Rozbalení nedůvěryhodného `.zip` archivu může zapsat nebo přepsat libovolný soubor mimo zvolený cílový adresář s oprávněními aktuálního uživatele (např. do uživatelské konfigurace či adresáře po spuštění).
- **Doporučená náprava:**
  1. V `CZipCommon::ProcessName()` vyčistit všechny cesty členů pomocí sdílené funkce `SalArcCleanItemPath()` (stejně jako v `7zip`).
  2. V `ExtractSingleFile()` přidat obrannou kontrolu (defense-in-depth), která ověří, že kanonizovaná cílová cesta zůstává striktně pod `targetDir`.

---

### TC-SEC-002 — Neošetřené cesty členů a `NextCAB` v pluginu `uncab` (Path Traversal & NTFS ADS)
- **Závažnost:** Critical | **Stav:** `uncab=on` | **CWE:** CWE-22, CWE-73
- **Lokace:**
  - [src/plugins/uncab/uncab.cpp](file:///D:/Projects/tandemcommander/src/plugins/uncab/uncab.cpp#L215-L232) (`CabNameToU8`)
  - [src/plugins/uncab/uncab.cpp](file:///D:/Projects/tandemcommander/src/plugins/uncab/uncab.cpp#L1184-L1232) (`UnpackFile`), [uncab.cpp](file:///D:/Projects/tandemcommander/src/plugins/uncab/uncab.cpp#L1786-L1800) (`fdintCOPY_FILE`)
  - [src/plugins/uncab/uncab.cpp](file:///D:/Projects/tandemcommander/src/plugins/uncab/uncab.cpp#L434-L442), [uncab.cpp](file:///D:/Projects/tandemcommander/src/plugins/uncab/uncab.cpp#L1837-L1848) (`NextCAB`)
- **Technický rozbor a příčina:**
  `CabNameToU8()` provádí pouze konverzi kódování bez jakékoli sanitizace cesty — nefiltruje `..`, písmena jednotek (`C:`), UNC prefixy, znak `:` (NTFS Alternate Data Streams), koncové tečky/mezery ani rezervovaná zařízení. `UnpackFile()` připojí `fileName + RootLen` přes `SalPathAppend` k `TargetDir` a předá výsledek do `SafeFileCreate()` (který `..` kanonizuje nad `TargetDir` a `:` předá přímo NTFS). Navíc vícesvazkový CAB načítá `NextCAB` z hlavičky archivu a bez kontroly oddělovačů či `..` jej připojuje k adresáři archivu.
- **Bezpečnostní dopad:** Zápis/přepis libovolných souborů mimo cílovou složku při rozbalování `.cab` archivu, vytváření skrytých NTFS ADS proudů a traversal při otevírání navazujícího svazku `NextCAB`.
- **Doporučená náprava:** Sanitizovat cesty všech položek při výpisu i rozbalování pomocí `SalArcCleanItemPath()`; u `NextCAB` vyžadovat prostý název souboru bez `\`, `/`, `:` a `..`.

---

### TC-SEC-003 — Neomezené přetečení a podtečení haldy v dekodéru DMG ADC (`uniso`)
- **Závažnost:** Critical | **Stav:** `uniso=on` | **CWE:** CWE-122, CWE-125
- **Lokace:**
  - [src/plugins/uniso/dmg.cpp](file:///D:/Projects/tandemcommander/src/plugins/uniso/dmg.cpp#L307-L395) (`CDMGFile::CADCBlock::CADCBlock`)
  - [src/plugins/uniso/dmg.cpp](file:///D:/Projects/tandemcommander/src/plugins/uniso/dmg.cpp#L54-L72) (`UnBase64`), [dmg.cpp](file:///D:/Projects/tandemcommander/src/plugins/uniso/dmg.cpp#L141-L166) (`plist`), [dmg.cpp](file:///D:/Projects/tandemcommander/src/plugins/uniso/dmg.cpp#L253-L265) (`mish` tabulka)
- **Technický rozbor a příčina:**
  Konstruktor `CADCBlock` alokuje `Buffer = malloc(outSize)` a `inBuf = malloc(inSize)` z metadat DMG a následně v dekompresní smyčce `while (size > 0)` (řádky 342–392) neprovádí **žádné kontroly mezí**:
  - V žádné ze tří větví (literál `0x80`, 3bajtový odkaz `0x40`, 2bajtový odkaz) se nekontroluje `out + len <= Buffer + outSize`.
  - U zpětných odkazů `BYTE* src = out - ofs;` (řádky 356, 376) se neověřuje `out - ofs >= Buffer` (umožňuje čtení až 64 KiB před začátkem bufferu).
  - Před čtením ze vstupního bufferu se nekontroluje, že zbývá dostatek bajtů (`size >= len + 1`, `size >= 3`, `size >= 2`).
  - Vedle toho řádek 165 zapisuje `plist[plistSize] = -1` (`0xFF`) místo NUL terminátoru před voláním `strstr()`, řádek 149 `plistSize -= ofs` může podtéct, řádky 253–265 neověřují `partDataLen >= 0xCC` a `UnBase64` posouvá čtení po 4 bajtech bez kontroly průběžného `\0`.
- **Bezpečnostní dopad:** Otevření poškozeného nebo podvrženého `.dmg` obrazu vede k deterministickému poškození haldy, čtení/zápisu mimo meze, pádu aplikace nebo potenciálnímu narušení paměťové bezpečnosti procesu.
- **Doporučená náprava:** Doplnit přísnou kontrolu všech vstupních i výstupních hranic (`in`, `out`, `out - ofs >= Buffer`, `out + len <= Buffer + outSize`) v `CADCBlock`, nastavit horní limit na `inSize`/`outSize`, opravit NUL terminaci `plist[plistSize] = '\0'`, ověřit `ofs <= fileSize`, `partDataLen >= 0xCC` a ošetřit délku vstupu v `UnBase64`.

---

### TC-SEC-004 — Chybějící kontroly mezí tabulky a zásobníku v dekodéru ZIP Unshrink (LZW)
- **Závažnost:** Critical | **Stav:** `zip=on` | **CWE:** CWE-787, CWE-122, CWE-125
- **Lokace:** [src/plugins/zip/unshrink.cpp](file:///D:/Projects/tandemcommander/src/plugins/zip/unshrink.cpp#L200-L278) (`CZipUnpack::Unshrink`)
- **Technický rozbor a příčina:**
  Zděděná implementace Info-ZIP 5.20 pro metodu komprese 1 (Shrink/LZW) postrádá tři zásadní kontroly:
  1. Řádek 205 (`++codesize;`) nemá horní limit `< MAX_BITS` (13), což vede ke čtení za hranici `mask_bits[17]` a indexování `parent[]`/`Value[]` s `code >= HSIZE (8192)`.
  2. Řádky 232–236 (`do { *newstr-- = Value[curcode]; curcode = parent[curcode] & CODE_MASK; } while (curcode != BOGUSCODE);`) nekontrolují `newstr >= stack` ani cykly v `parent[]`, takže mohou zapisovat pozpátku před alokovanou paměť.
  3. Řádky 270–277 (`while (parent[freecode] != FREE_CODE) ++freecode;`) neověřují `freecode < HSIZE`, takže při zaplnění slovníku skenují za konec `parent[8192]` a zapisují mimo alokované pole.
- **Bezpečnostní dopad:** Rozbalování ZIP archivu s metodou komprese 1 (Shrink) a upraveným LZW proudem vyvolá čtení a zápis mimo meze na haldě.
- **Doporučená náprava:** Vynutit `codesize < 13`, `curcode < HSIZE`, `newstr >= stack` (včetně limitu iterací `<= HSIZE`) a `freecode < HSIZE` před vložením nového uzlu, případně převzít opravený Unshrink z moderního Info-ZIP 6.0 / libarchive.

---

### TC-SEC-005 — Neověřené indexování MFT, ofsetů atributů a hranic FAT/exFAT v pluginu `undelete`
- **Závažnost:** Critical | **Stav:** `undelete=on` (často spouštěno s oprávněními správce) | **CWE:** CWE-787, CWE-125, CWE-191, CWE-835
- **Lokace:**
  - [src/plugins/undelete/library/ntfs.h](file:///D:/Projects/tandemcommander/src/plugins/undelete/library/ntfs.h#L245-L289), [ntfs.h](file:///D:/Projects/tandemcommander/src/plugins/undelete/library/ntfs.h#L299-L435) (`CMFTSnapshot::ParseRecord`)
  - [src/plugins/undelete/library/dataruns.h](file:///D:/Projects/tandemcommander/src/plugins/undelete/library/dataruns.h#L209-L220) (`GetRunValueSigned`, `CRunsWalker`)
  - [src/plugins/undelete/library/fat.h](file:///D:/Projects/tandemcommander/src/plugins/undelete/library/fat.h#L835-L845) (`CFATSnapshot`)
  - [src/plugins/undelete/library/exfat.h](file:///D:/Projects/tandemcommander/src/plugins/undelete/library/exfat.h#L765-L805) (`CexFATSnapshot`)
- **Technický rozbor a příčina:**
  Plugin `undelete` parsuje surové diskové struktury (včetně vyměnitelných médií a připojených VHD obrazů), přičemž pro přístup k raw svazku uživatel aplikaci obvykle spouští **s oprávněními administrátora**:
  - `ntfs.h:272, 282`: U rozšiřujících MFT záznamů (`rheader->BaseRecord != 0`) se `index = LODWORD(rheader->BaseRecord)` použije přímo jako index `MFT[index]` bez ověření `index < MFTItems`, což umožňuje zapsat ukazatel libovolně za pole `MFT`.
  - `ntfs.h:245-263, 299-435`: Chybí kontrola `UpdateOffset` (USA fixup), ofsetů atributů (`FirstAttrOffset`, `aheader->Length`, `NameOffset`, `DataRunsOffset`) vůči `BytesPerMFTRecord` i kontrola `aheader->Length == 0` (nekonečná smyčka). Řádek 428 (`aheader->Length - aheader->DataRunsOffset`) může unsigned podtéct.
  - `dataruns.h:217-218`: Bitové posuny o `(length - 1) * 8` a `length * 8` bez ověření `1 <= length <= 8`, a `CRunsWalker` nevynucuje limit `RunsSize`.
  - `fat.h:835-845`: `FAT[cluster]` není ověřeno proti `FATItems`.
  - `exfat.h:765-805`: `GetClusterChainLen` postrádá detekci cyklů (nekonečná smyčka) a `LoadClusterChain` nekontroluje přetečení `chainLen * BytesPerCluster`.
- **Bezpečnostní dopad:** Poškozený nebo podvržený souborový systém NTFS/FAT/exFAT (USB disk, VHD) může způsobit zápis mimo meze na haldě (v kontextu elevovaného procesu), pád nebo zacyklení aplikace.
- **Doporučená náprava:** Ověřovat `index < MFTItems`, striktně kontrolovat všechny ofsety a délky uvnitř `BytesPerMFTRecord` (s podmínkou `aheader->Length >= 8`), omezit délku datarunů na `1..8` v mezích `RunsSize`, ověřovat `cluster < FATItems` ve FAT a doplnit detekci cyklů + horní limit alokace v exFAT.

---

### TC-SEC-006 — Zastaralá dodávaná knihovna `libexif` (~0.6.17–0.6.19 z let 2008–2009) v `plugins\pictview\exif.dll`
- **Závažnost:** Critical | **Stav:** `pictview=on` (dodáváno v každém instalátoru i portable ZIP) | **CWE:** CWE-1104, CWE-190, CWE-787, CWE-125
- **Lokace:**
  - [src/plugins/pictview/exif/libexif/exif-data.c](file:///D:/Projects/tandemcommander/src/plugins/pictview/exif/libexif/exif-data.c#L179-L182), [exif-data.c](file:///D:/Projects/tandemcommander/src/plugins/pictview/exif/libexif/exif-data.c#L268-L281), [exif-data.c](file:///D:/Projects/tandemcommander/src/plugins/pictview/exif/libexif/exif-data.c#L393-L397)
  - [src/plugins/pictview/exif/libexif/canon/exif-mnote-data-canon.c](file:///D:/Projects/tandemcommander/src/plugins/pictview/exif/libexif/canon/exif-mnote-data-canon.c#L229-L260)
  - [src/plugins/pictview/exif/libexif/olympus/exif-mnote-data-olympus.c](file:///D:/Projects/tandemcommander/src/plugins/pictview/exif/libexif/olympus/exif-mnote-data-olympus.c#L324-L383)
  - [src/plugins/pictview/exif/libexif/fuji/exif-mnote-data-fuji.c](file:///D:/Projects/tandemcommander/src/plugins/pictview/exif/libexif/fuji/exif-mnote-data-fuji.c#L191-L220)
  - [src/plugins/pictview/vcxproj/exif/exif_base.props](file:///D:/Projects/tandemcommander/src/plugins/pictview/vcxproj/exif/exif_base.props#L33) (`/FORCE:MULTIPLE /IGNORE:4006`)
- **Technický rozbor a příčina:**
  Nezávisle potvrzeno jak DevSecOps analytikem, tak Parser analytikem: `plugins\pictview\exif.dll` obsahuje zhruba 17 let starou verzi `libexif` před bezpečnostními opravami z let 2012–2020 (chybí makro `CHECKOVERFLOW` z verze 0.6.22). Přímo ve zdrojovém kódu byly potvrzeny aktivní zranitelné úseky:
  - `exif-data.c:393`: `if (offset + 12 * n > ds)` trpí 32bitovým celočíselným přetečením (**CVE-2012-2836**).
  - `exif-data.c:268-272` a `canon/exif-mnote-data-canon.c:258-260`: neověřené násobení `exif_format_get_size(...) * components` před alokací a `memcpy` (**CVE-2016-6328**, **CVE-2020-13112**).
  - `olympus/exif-mnote-data-olympus.c:324-383`: kontrola `o2 >= buf_size` místo `o2 + 8 > buf_size` (čtení za konec bufferu) a předčasná alokace až 65 535 položek bez ověření velikosti vstupu (**CVE-2020-13114**).
  - Celkově je knihovna zasažena více než 15 známými CVE (CVE-2012-2812..2814, CVE-2012-2836..2841, CVE-2016-6328, CVE-2017-7544, CVE-2018-20030, CVE-2019-9278, CVE-2020-0093/0182/0198/12767/13112..13114).
- **Bezpečnostní dopad:** Zobrazení EXIF metadat nebo náhledu upraveného JPEG obrázku v PictView může vést k čtení/zápisu mimo meze na haldě a narušení paměťové bezpečnosti procesu `tandemcommander.exe`.
- **Doporučená náprava:** Aktualizovat vendored `libexif` na aktuální upstream verzi (`>= 0.6.24` / `0.6.25`), nebo nahradit čtení EXIF metadat systémovým rozhraním Windows Imaging Component (`IWICMetadataQueryReader`), které PictView již pro dekódování obrázků používá. Odstranit `/FORCE:MULTIPLE /IGNORE:4006` z `exif_base.props`.

---
## 4. Vysoké zranitelnosti v produkční aplikaci a pluginech (High — priorita P1)

---

### TC-SEC-007 — Path Traversal a zápis libovolného souboru přes SFTP `ViewFile`
- **Závažnost:** High | **Stav:** `sftp=on` + jádro | **CWE:** CWE-22
- **Lokace:**
  - [src/plugins/sftp/fs.cpp](file:///D:/Projects/tandemcommander/src/plugins/sftp/fs.cpp#L1210-L1224) (`CPluginFSInterface::ViewFile`)
  - [src/plugins/sftp/listing.cpp](file:///D:/Projects/tandemcommander/src/plugins/sftp/listing.cpp#L102-L109) (`CSFTPListingData::FillFileData`)
  - [src/plugins/sftp/session.cpp](file:///D:/Projects/tandemcommander/src/plugins/sftp/session.cpp#L1414-L1423) (`CSFTPSession::ListDir`)
  - [src/cache.cpp](file:///D:/Projects/tandemcommander/src/cache.cpp#L556-L568) (`CCacheDirData::GetName`)
- **Technický rozbor a příčina:**
  Při listování vzdáleného SFTP adresáře (`ListDir`) jsou odmítnuty pouze přesné názvy `"."` a `".."`; `FillFileData` volá jen `SanitizeUTF8`, čímž v `file.Name` ponechává znaky `\`, `/`, `:` i `..`. Zatímco stahování (`operats.cpp:1053`) volá `SanitizeLocalName()` a FTP `ViewFile` (`src/plugins/ftp/fs5.cpp:395`) volá `SalMakeValidFileNameComponent()`, **SFTP `ViewFile` (`sftp/fs.cpp:1210`) předává neošetřený `file.Name` přímo do `AllocFileNameInCache`**. Jádrová disk cache (`src/cache.cpp:568`) provede bez validace `strcpy(tmpFullName + PathLength, tmpName)` a `ViewFile` (ř. 1224) otevře výslednou cestu přes `CreateFileW(..., CREATE_ALWAYS, ...)`.
- **Bezpečnostní dopad:** Stisknutí `F3` (prohlížení) nad položkou na nedůvěryhodném nebo kompromitovaném SFTP serveru umožní vzdálenému serveru zapsat nebo přepsat libovolný soubor v uživatelském profilu mimo cache složku.
- **Doporučená náprava:** V `src/plugins/sftp/fs.cpp:1210` předat do `AllocFileNameInCache` název sanitizovaný přes `SanitizeLocalName` / `SalMakeValidFileNameComponent`, a v `src/cache.cpp:556` přidat centrální obrannou kontrolu odmítající `tmpName` obsahující `\`, `/`, `:` nebo `..`.

---

### TC-SEC-008 — Obejití kontroly nedůvěryhodného Git repozitáře přes velikost písmen hooků na Windows
- **Závažnost:** High | **Stav:** `gitclient=on` | **CWE:** CWE-178, CWE-863
- **Lokace:**
  - [src/common/salgitrules.h](file:///D:/Projects/tandemcommander/src/common/salgitrules.h#L283-L299) (`SalGitIsHookFile`)
  - [src/plugins/gitclient/gcgit.cpp](file:///D:/Projects/tandemcommander/src/plugins/gitclient/gcgit.cpp#L511-L551), [gcgit.cpp](file:///D:/Projects/tandemcommander/src/plugins/gitclient/gcgit.cpp#L640) (`GcListHooks`, `GcTrustScan`)
- **Technický rozbor a příčina:**
  Před otevřením repozitáře provádí Git Client bezpečnostní sken `GcTrustScan`, který má odhalit nebezpečnou konfiguraci a hooky a nabídnout režim Safe Mode (`-c core.hooksPath=NUL`). Funkce `SalGitIsHookFile()` však porovnává `stem` **case-sensitive** (`if (stem == k)`) vůči seznamu malými písmeny (`"post-checkout"`, `"pre-commit"`, `"reference-transaction"` atd.). Na Windows NTFS je souborový systém case-insensitive a Git for Windows spustí i hook s velkými písmeny (např. `.git/hooks/Post-Checkout`), který však `SalGitIsHookFile()` ignoruje (`false`).
- **Bezpečnostní dopad:** Nedůvěryhodný repozitář obsahující hook se smíšenou velikostí písmen projde `GcTrustScan` bez jediného varování a otevře se jako důvěryhodný bez blokace hooků.
- **Doporučená náprava:** Na začátku `SalGitIsHookFile()` převést vstup přes `SalGitLower(h)` před kontrolou přípony `.sample` i seznamu `known[]`; navíc zvážit hlášení jakéhokoli běžného ne-`.sample` souboru v adresáři hooků a kontrolu reparse pointů na samotné složce hooků.

---

### TC-SEC-009 — Obejití ověření SSH host key přes nevázaný příznak `TrustHostKeyOnce`
- **Závažnost:** High | **Stav:** `sftp=on` | **CWE:** CWE-295, CWE-367
- **Lokace:**
  - [src/plugins/sftp/session.cpp](file:///D:/Projects/tandemcommander/src/plugins/sftp/session.cpp#L697-L703) (`CSFTPSession::EvaluateHostKey`)
  - [src/plugins/sftp/session.cpp](file:///D:/Projects/tandemcommander/src/plugins/sftp/session.cpp#L1133-L1171) (`CSFTPSession::Connect`)
- **Technický rozbor a příčina:**
  Při neznámém nebo změněném host key přeruší worker vlákno spojení, UI zobrazí potvrzovací dialog a `Connect()` následně navazuje nové TCP + SSH spojení v další iteraci (až `MAX_ROUNDS = 5`). Pokud uživatel potvrdí klíč (`IDB_HOSTKEY_ONCE` nebo i `IDB_HOSTKEY_TRUST`), nastaví řádek 1169 booleovský příznak `TrustHostKeyOnce = TRUE`, který **není vázán na konkrétní veřejný klíč (`HostKeyInfo.KeyB64`)**. V dalších pokusech o připojení (včetně opakování po zadání hesla či passphrase) pak `EvaluateHostKey()` na řádku 697 bez jakékoli kontroly shody klíče tiše přijme jakýkoli klíč představený protistranou.
- **Bezpečnostní dopad:** Aktivní síťový útočník (MITM) nebo nesoulad dual-stack připojení může při prvním kole předložit legitimní otisk klíče (který uživatel ověří a schválí) a v navazujícím kole spojení podvrhnout jiný klíč, který klient bez varování přijme a odešle nad ním přihlašovací údaje.
- **Doporučená náprava:** Nahradit `BOOL TrustHostKeyOnce` uložením přesného schváleného `AcceptedHostKeyB64` (nastavovat pouze pro `IDB_HOSTKEY_ONCE`, nikoli pro `IDB_HOSTKEY_TRUST`, který je již v `trustStore`), a v `EvaluateHostKey()` akceptovat pouze při přesné shodě `strcmp(keyB64, AcceptedHostKeyB64) == 0`.

---

### TC-SEC-010 — FTP Command (CRLF) Injection a NUL truncace přes `%XX` dekódování
- **Závažnost:** High | **Stav:** `ftp=on` | **CWE:** CWE-93, CWE-74
- **Lokace:**
  - [src/plugins/ftp/ftputils.cpp](file:///D:/Projects/tandemcommander/src/plugins/ftp/ftputils.cpp#L1274-L1298) (`FTPConvertHexEscapeSequences`)
  - [src/plugins/ftp/ctrlcon2.cpp](file:///D:/Projects/tandemcommander/src/plugins/ftp/ctrlcon2.cpp#L44-L220) (`PrepareFTPCommand`)
  - [src/plugins/ftp/ftp2.cpp](file:///D:/Projects/tandemcommander/src/plugins/ftp/ftp2.cpp#L1612-L1699) (`PrepareNextScriptCmd`)
  - [src/plugins/ftp/sockets.cpp](file:///D:/Projects/tandemcommander/src/plugins/ftp/sockets.cpp#L1300-L1302) (`CSocket::HTTP11SendRequest`)
- **Technický rozbor a příčina:**
  Volba `Config.ConvertHexEscSeq` je ve výchozím nastavení zapnuta (`ftp3.cpp:579`). Funkce `FTPConvertHexEscapeSequences()` dekóduje bez omezení všechny `%XX` sekvence včetně `%0D` (`\r`), `%0A` (`\n`) a `%00` (`\0`). Následné funkce `PrepareFTPCommand()`, `PrepareNextScriptCmd()` i `HTTP11SendRequest()` formátují uživatelské jméno, heslo, hostitele, cesty a názvy souborů přímo do řídicího FTP kanálu či HTTP `CONNECT` požadavku bez kontroly na `\r` a `\n`.
- **Bezpečnostní dopad:** Otevření upravené `ftp://` adresy nebo práce se vzdáleným názvem obsahujícím řídicí znaky umožňuje injektovat libovolné FTP příkazy (`DELE`, `RNFR`/`RNTO`, `SITE`, `PORT`) nebo rozbít HTTP `CONNECT` hlavičky při průchodu přes HTTP proxy; dekódování `%00` navíc předčasně uřízne řetězec.
- **Doporučená náprava:** V `FTPConvertHexEscapeSequences()` odmítnout nebo přeskočit dekódování `%00`, `%0D`, `%0A` (a znaků `< 0x20`) a ve funkcích `PrepareFTPCommand`, `PrepareNextScriptCmd` a `HTTP11SendRequest` přísně odmítnout (fail closed) každý parametr obsahující `\r`, `\n` nebo NUL.

---

### TC-SEC-011 — Cross-Privilege sdílená paměť, obejití UIPI a přetečení v `CTaskList` a `SalShExtSharedMem`
- **Závažnost:** High | **Stav:** `prod` (jádro) | **CWE:** CWE-269, CWE-732, CWE-787
- **Lokace:**
  - [src/tasklist.cpp](file:///D:/Projects/tandemcommander/src/tasklist.cpp#L110-L199), [tasklist.cpp](file:///D:/Projects/tandemcommander/src/tasklist.cpp#L210-L228), [tasklist.cpp](file:///D:/Projects/tandemcommander/src/tasklist.cpp#L273-L309), [tasklist.cpp](file:///D:/Projects/tandemcommander/src/tasklist.cpp#L525-L539)
  - [src/salshlib.cpp](file:///D:/Projects/tandemcommander/src/salshlib.cpp#L55-L82)
- **Technický rozbor a příčina:**
  1. `CTaskList::Init()` a `InitSalShLib()` vytvářejí objekty sdílené paměti, mutexy a události (`TandemCommander01ProcessList*`, `SalShExtSharedMem`, `SalShExtDoPasteEvent`) pomocí `CreateAccessableSecurityAttributes(..., GENERIC_ALL, ...)`, což uděluje přístup `Everyone` bez oddělení podle Integrity Level (SACL).
  2. Příjemce ve vlákně `FControlThread` (`tasklist.cpp:110-199`) neověřuje identitu, SID ani úroveň integrity odesílatele před provedením příkazů `TASKLIST_TODO_TERMINATE` (`TerminateProcess`), `TASKLIST_TODO_BREAK` (`RaiseBreakException`) nebo `TASKLIST_TODO_ACTIVATE` (injekce `CCommandLineParams`). Kontroly integrity jsou pouze na straně odesílatele (`ActivateRunningInstance`), což lze přímým zápisem do sdílené paměti obejít.
  3. `CTaskList::GetItems()` (`tasklist.cpp:531-532`) kopíruje `ProcessList->ItemsCount * sizeof(CProcessListItem)` přes `memcpy` **bez omezení na `MAX_TL_ITEMS` (500)** (totéž u smyček na řádcích 429, 485, 573, 631).
  4. Libovolný neprivilegovaný proces v relaci může přepsat `SalShExtSharedMemView->TargetPath` a signalizovat `SalShExtDoPasteEvent`, čímž přesměruje operaci vložení z elevované instance.
- **Bezpečnostní dopad:** Proces s nižší úrovní integrity (Medium/Low IL) ve stejné uživatelské relaci může ukončit, shodit, ovládat nebo vyvolat přetečení paměti v **elevované (Administrator)** instanci Tandem Commanderu, případně přesměrovat cíl vkládání souborů.
- **Doporučená náprava:** Přesunout IPC objekty `CTaskList` a `SalShExt` do soukromého jmenného prostoru uživatele (`salcfglock.h`, feature 473) s rozlišením úrovně integrity v názvu/SACL, nahradit `Everyone` explicitním uživatelským SID, vždy omezit `ProcessList->ItemsCount <= MAX_TL_ITEMS`, ověřovat velikost namapované oblasti přes `VirtualQuery` a garantovat NUL-terminaci všech řetězců ze sdílené paměti.

---

### TC-SEC-012 — Načítání nepodepsaných nativních DLL z `HKCU` (`.spl`, `.slg` bez `LOAD_LIBRARY_AS_DATAFILE`) a `HKCR` (`shexreg.c`)
- **Závažnost:** High | **Stav:** `prod` (jádro) | **CWE:** CWE-427, CWE-22, CWE-345
- **Lokace:**
  - [src/plugins1.cpp](file:///D:/Projects/tandemcommander/src/plugins1.cpp#L1849-L1850), [plugins1.cpp](file:///D:/Projects/tandemcommander/src/plugins1.cpp#L1876-L1877), [plugins1.cpp](file:///D:/Projects/tandemcommander/src/plugins1.cpp#L2278-L2300) (`CPluginData::InitDLL`)
  - [src/salamdr1.cpp](file:///D:/Projects/tandemcommander/src/salamdr1.cpp#L4282-L4283), [salamdr1.cpp](file:///D:/Projects/tandemcommander/src/salamdr1.cpp#L4340-L4344), [salamdr1.cpp](file:///D:/Projects/tandemcommander/src/salamdr1.cpp#L4658-L4677)
  - [src/shexreg.c](file:///D:/Projects/tandemcommander/src/shexreg.c#L422-L435), [shexreg.c](file:///D:/Projects/tandemcommander/src/shexreg.c#L481-L492)
  - [src/common/salfileio.cpp](file:///D:/Projects/tandemcommander/src/common/salfileio.cpp#L256-L269)
- **Technický rozbor a příčina:**
  1. **`.spl` pluginy (`plugins1.cpp:2278-2300`):** `CPluginData::InitDLL` načítá `DLLName` z uživatelsky zapisovatelného `HKCU` (nebo portable `settings\tandemcommander.reg`). Přijímá absolutní cesty (`C:\...`), UNC cesty (`\\server\share\...`) i relativní cesty obsahující `..` bez omezení na instalační složku a bez ověření Authenticode podpisu. `DllMain` se spustí dříve, než se ověří kompatibilita pluginu.
  2. **`.slg` jazykové moduly (`salamdr1.cpp:4340-4342`, `plugins1.cpp:1850, 1877`):** `Configuration.SLGName` a `LastSLGName` jsou čteny z `HKCU` bez odmítnutí `\`/`/`/`..` a načítány přes `LoadLibraryW` jako spustitelný obraz (spustí `DllMain`), ačkoli jde o čistě datové/zdrojové DLL (`<NoEntryPoint>true</NoEntryPoint>`).
  3. **`shexreg.c:481-489` (podmíněno přítomností `utils\salextx64.dll`):** V základním instalátoru není `salext*.dll` dodáván (křížově ověřeno v `salamdr1.cpp:4662` a `architecture/13-enterprise-readiness.md:55`), ale pokud soubor existuje, `SECRegisterToRegistry()` otevírá `HKEY_CLASSES_ROOT\CLSID\{...}\InProcServer32` (který i v elevovaném procesu upřednostňuje `HKCU\Software\Classes` před `HKLM`) a na přečtenou cestu volá `LoadLibrary`.
- **Bezpečnostní dopad:** Umožňuje lokální eskalaci privilegií (Medium-to-High UAC při elevovaném spuštění), obejití podnikových allowlistů (AppLocker/WDAC důvěřujících podepsanému `tandemcommander.exe`) a spuštění libovolného nativního kódu přes import `.reg` konfigurace nebo sdílenou přenosnou edici.
- **Doporučená náprava:**
  1. Načítat všechny `.slg` výhradně s příznaky `LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE` a validovat `SLGName` jako holý název souboru bez oddělovačů cest a `..`.
  2. Omezit načítání `.spl` na kanonizovanou cestu uvnitř `<install_dir>\plugins\` (ověřeno přes `GetFinalPathNameByHandleW` nad otevřeným handlem proti TOCTOU) a doplnit ověření Authenticode podpisu (znovupoužití logiky z `updinstall.cpp`).
  3. V `shexreg.c` číst při elevaci výhradně `HKLM\Software\Classes` a nevolat `LoadLibrary` na cestu načtenou z registru.

---

### TC-SEC-013 — Chybějící ochrana pořadí vyhledávání DLL (`SetDefaultDllDirectories` / `/DEPENDENTLOADFLAG`) a dynamický CWD
- **Závažnost:** High | **Stav:** `prod` (jádro i pomocné exe) | **CWE:** CWE-427
- **Lokace:**
  - [src/vcxproj/sal_base.props](file:///D:/Projects/tandemcommander/src/vcxproj/sal_base.props#L28) (`<DelayLoadDLLs>winhttp.dll;wintrust.dll;bcrypt.dll;...</DelayLoadDLLs>`)
  - [src/salamdr1.cpp](file:///D:/Projects/tandemcommander/src/salamdr1.cpp#L108), [salamdr1.cpp](file:///D:/Projects/tandemcommander/src/salamdr1.cpp#L129-L149), [salamdr1.cpp](file:///D:/Projects/tandemcommander/src/salamdr1.cpp#L2478)
  - [src/mapi.cpp](file:///D:/Projects/tandemcommander/src/mapi.cpp#L28-L34) (`mapi32.dll`, `msoemapi.dll`), [src/shiconov.cpp](file:///D:/Projects/tandemcommander/src/shiconov.cpp#L1204) (`cldapi.dll`), [src/drivelst.cpp](file:///D:/Projects/tandemcommander/src/drivelst.cpp#L757) (`CREDUI.DLL`), [src/shellsup.cpp](file:///D:/Projects/tandemcommander/src/shellsup.cpp#L1426) (`aclui.dll`)
  - Změny aktuálního adresáře procesu (`SetCurrentDirectory`): [src/fileswn3.cpp](file:///D:/Projects/tandemcommander/src/fileswn3.cpp#L157), `fileswn6.cpp`, `fileswn7.cpp`
- **Technický rozbor a příčina:**
  Na rozdíl od `tcgitaskpass.exe` (PE hlavička ověřena: `DependentLoadFlags = 0x0800`) nemá `tandemcommander.exe` (`DependentLoadFlags = 0x0000`) ani ostatní pomocné `.exe` nastaven `/DEPENDENTLOADFLAG:0x800` a nevolá na startu `SetDefaultDllDirectories()` ani `SetDllDirectoryW(L"")`. Současně se aktuální pracovní adresář procesu průběžně přepíná do prohlížených složek. Systémové DLL mimo seznam KnownDLLs (včetně bezpečnostně kritických delay-loaded `wintrust.dll`, `winhttp.dll`, `bcrypt.dll`, a dále `cldapi.dll`, `mapi32.dll`, neexistující historické `msoemapi.dll`, `CREDUI.DLL`) jsou načítány holým názvem bez `LOAD_LIBRARY_SEARCH_SYSTEM32`.
- **Bezpečnostní dopad:** Zvláště v přenosné edici (často rozbalené ve složce `Downloads` či na sdíleném disku) nebo při procházení nedůvěryhodného adresáře/SMB sdílení hrozí DLL hijacking — podvržení `wintrust.dll` či `bcrypt.dll` navíc narušuje ověřování podpisů aktualizací.
- **Doporučená náprava:** Na začátku `MyEntryPoint()` volat `SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32)` a `SetDllDirectoryW(L"")`, nastavit delay-load hook vynucující `LOAD_LIBRARY_SEARCH_SYSTEM32` pro systémové DLL (a `/DEPENDENTLOADFLAG:0x800` tam, kde je slučitelný s app-local VC++ runtime), převést všechna holá systémová `LoadLibrary` na `LoadLibraryExW(..., LOAD_LIBRARY_SEARCH_SYSTEM32)` a odstranit neexistující fallback `msoemapi.dll`.

---

### TC-SEC-014 — Nešíření Mark of the Web (`Zone.Identifier`) při rozbalování archivů a stahování
- **Závažnost:** High | **Stav:** `prod` (všechny archivní a síťové pluginy) | **CWE:** CWE-829, CWE-345
- **Lokace:** [architecture/13-enterprise-readiness.md](file:///D:/Projects/tandemcommander/architecture/13-enterprise-readiness.md#L535-L544), [src/fileswn6.cpp](file:///D:/Projects/tandemcommander/src/fileswn6.cpp#L1898) (ověřeno: žádné použití `IZoneIdentifier` ani `IAttachmentExecute` v celém repozitáři)
- **Technický rozbor a příčina:**
  Při rozbalování souborů z archivů stažených z internetu (ZIP, 7z, TAR, CAB, ISO) ani při jejich otevírání přímo z archivu přes diskovou cache se nepřenáší NTFS Alternate Data Stream `Zone.Identifier` (Mark of the Web). Stejně tak soubory stažené přes FTP/SFTP nezískávají příznak zóny.
- **Bezpečnostní dopad:** Rozbalené dokumenty a spustitelné soubory tiše obcházejí Windows SmartScreen, Microsoft Office Protected View a podnikové GPO politiky blokující makra ze souborů z internetu (na rozdíl od Průzkumníka Windows, 7-Zipu 22.00+ a WinRARu).
- **Doporučená náprava:** Přenášet `Zone.Identifier` zdrojového archivu (přes `IZoneIdentifier` nebo přímé čtení/zápis ADS) na každý rozbalený i do cache extrahovaný soubor jako výchozí chování, s možností podnikové konfigurace.

---

### TC-SEC-015 — Přetečení na zásobníku, globální OOB zápis, signed-char čtení a `/GS-` v `salopen.exe`
- **Závažnost:** High | **Stav:** `utils` (konfigurace `Utils (Release)`) | **CWE:** CWE-121, CWE-787, CWE-125
- **Lokace:**
  - [src/salopen/salopen.cpp](file:///D:/Projects/tandemcommander/src/salopen/salopen.cpp#L54), [salopen.cpp](file:///D:/Projects/tandemcommander/src/salopen/salopen.cpp#L66), [salopen.cpp](file:///D:/Projects/tandemcommander/src/salopen/salopen.cpp#L74-L99), [salopen.cpp](file:///D:/Projects/tandemcommander/src/salopen/salopen.cpp#L198-L209), [salopen.cpp](file:///D:/Projects/tandemcommander/src/salopen/salopen.cpp#L751-L760)
  - [src/vcxproj/salopen/salopen_base.props](file:///D:/Projects/tandemcommander/src/vcxproj/salopen/salopen_base.props#L17) (`<BufferSecurityCheck>false</BufferSecurityCheck>`)
- **Technický rozbor a příčina:**
  1. `GetShellFolder` kopíruje až 460bajtové `FileName`/`defDir` (`MAX_PATH + 200`) do zásobníkového `char root[MAX_PATH]` (260 B) přes neomezené `lstrcpy`/`my_memcpy`.
  2. Řádek 757 používá chybnou podmínku `d - FileName < sizeof(FileName) + 1`, což dovoluje zapsat až 2 bajty za konec globálního pole `FileName`.
  3. Řádky 54 a 66 indexují 256bajtovou tabulku `LowerCase[*s1++]` znaménkovým `char` (záporné indexy u ne-ASCII bajtů).
  4. `salopen_base.props:17` navíc vypíná `/GS` stack cookie.
- **Bezpečnostní dopad:** Zpracování dlouhé cesty (> 259 znaků) nebo poškozené sdílené paměti způsobí poškození zásobníku bez ochrany `/GS`.
- **Doporučená náprava:** Opravit mez na `sizeof(FileName) - 1`, nahradit `root[MAX_PATH]` bezpečnými širokými buffery, přetypovat indexy na `(unsigned char)` a zapnout `/GS` + CFG (nebo vyřadit zastaralý `salopen.exe`, pokud již není potřeba).

---

### TC-SEC-016 — Celočíselná přetečení, podtečení haldy a dělení nulou v parseru ISZ (`uniso`)
- **Závažnost:** High | **Stav:** `uniso=on` | **CWE:** CWE-190, CWE-122, CWE-125, CWE-369
- **Lokace:** [src/plugins/uniso/isz.cpp](file:///D:/Projects/tandemcommander/src/plugins/uniso/isz.cpp#L90-L151), [src/plugins/uniso/BlockedFile.cpp](file:///D:/Projects/tandemcommander/src/plugins/uniso/BlockedFile.cpp#L46-L158)
- **Technický rozbor a příčina:**
  `isz.cpp:91, 99` provádějí neověřené 32bitové násobení `nBlocks * sizeof(BlockInfo)` a `nBlocks * header.ptr_len` před `malloc` a čtením tabulky. Při `nBlocks == 0` zapíše řádek 147 do `pBlocks[-1].outSize` (podtečení haldy). `header.ptr_len` není omezen na `1..4`, řádek 137 dělí `header.sect_size` bez kontroly nuly a `BlockedFile.cpp` nezastropovává velikosti bloků `outSize`/`inSize`.
- **Bezpečnostní dopad:** Otevření poškozeného `.isz` obrazu vede k poškození haldy, čtení/zápisu mimo meze nebo pádu na dělení nulou.
- **Doporučená náprava:** Ověřit `nBlocks > 0`, `1 <= ptr_len <= 4`, `sect_size > 0`, rozumný horní limit `block_size` (např. `<= 64 MiB`), používat 64bitovou kontrolovanou aritmetiku a ověřit rozsah tabulky proti velikosti souboru.

---

### TC-SEC-017 — Paměťové chyby v RPM vieweru a CPIO parseru a chybějící filtr ADS/teček v `tar`
- **Závažnost:** High | **Stav:** `tar=on` | **CWE:** CWE-125, CWE-191, CWE-122, CWE-73
- **Lokace:**
  - [src/plugins/tar/rpm/rpmview.cpp](file:///D:/Projects/tandemcommander/src/plugins/tar/rpm/rpmview.cpp#L732-L806), [rpmview.cpp](file:///D:/Projects/tandemcommander/src/plugins/tar/rpm/rpmview.cpp#L848-L945) (`RPMReadHeader`, `PrintIndexEntry`)
  - [src/plugins/tar/untar.cpp](file:///D:/Projects/tandemcommander/src/plugins/tar/untar.cpp#L2563-L2599) (`ReadCpioName`), [untar.cpp](file:///D:/Projects/tandemcommander/src/plugins/tar/untar.cpp#L1075-L1109) (`WriteOutData`)
  - [src/common/saltarlink.h](file:///D:/Projects/tandemcommander/src/common/saltarlink.h#L47-L94) (`SalTarNormalizeNameU8`)
- **Technický rozbor a příčina:**
  1. **RPM Viewer (`rpmview.cpp`):** Neomezená alokace `IndexCount`/`SectionSize`; `long j = SectionSize` (znaménkový 32bit) při hodnotě `>= 0x80000000` přeskočí čtení a ponechá neinicializovanou paměť; `PrintIndexEntry` vůbec neověřuje `index.Offset` a `index.Count` proti `SectionSize` a čte cizí paměť haldy přímo do výstupu prohlížeče.
  2. **CPIO Name Underflow (`untar.cpp:2563-2599`):** `ReadCpioName` odmítá `namesize > 10000`, ale neodmítá `namesize == 0`. Pak vyhodnotí `buffer[namesize - 1]` (`0xFFFFFFFF` na x64 -> masivní OOB čtení; případně `strcpy` do 0bajtové alokace).
  3. **Chybějící filtr NTFS ADS a koncových teček (`saltarlink.h`):** Na rozdíl od `SalArcCleanItemPath` neodstraňuje `SalTarNormalizeNameU8` dvojtečky (`:`), zakázané znaky Windows, koncové tečky/mezery ani rezervovaná jména zařízení; při použití `\\?\` cest tak TAR/CPIO archiv může vytvářet NTFS ADS proudy i problematické názvy.
- **Bezpečnostní dopad:** Únik obsahu haldy nebo pád při prohlížení `.rpm`/`.cpio` archivů; vytváření skrytých NTFS ADS proudů při rozbalování TAR.
- **Doporučená náprava:** Zavést striktní kontroly `offset + count * elemSize <= SectionSize` a limity velikosti v `rpmview.cpp`; odmítnout `namesize == 0` a nahradit `strcpy` za `memcpy` v `ReadCpioName`; aplikovat `SalArcCleanItemName()` na každou komponentu normalizované cesty v `tar`.

---

### TC-SEC-018 — Unsigned podtečení, OOB čtení záznamů a chyba v `GetMemoField` v `dbviewer` (DBF)
- **Závažnost:** High | **Stav:** `dbviewer=on` | **CWE:** CWE-122, CWE-125, CWE-191
- **Lokace:**
  - [src/plugins/dbviewer/dbflib/dbflib.cpp](file:///D:/Projects/tandemcommander/src/plugins/dbviewer/dbflib/dbflib.cpp#L220-L275), [dbflib.cpp](file:///D:/Projects/tandemcommander/src/plugins/dbviewer/dbflib/dbflib.cpp#L601-L657)
  - [src/plugins/dbviewer/parser.cpp](file:///D:/Projects/tandemcommander/src/plugins/dbviewer/parser.cpp#L580-L625) (`CParserInterfaceDBF::GetCellText`)
- **Technický rozbor a příčina:**
  *(Pozn.: Bylo ověřeno, že `dbviewer` parsuje pouze DBF a CSV a nepoužívá SQLite ani SQL dotazy.)* V DBF parseru však řádky `dbflib.cpp:220, 274` počítají `(fhdr.header_length - sizeof(DBFFILE_HDR) - 1) / sizeof(DBFFILE_FIELD)` bez kontroly `header_length >= sizeof(HDR) + 1` (unsigned wraparound). Dále kumulativní ofset `pos += fields[i].len` není kontrolován proti `hdr.recordSize`, takže `GetCellText()` čte za konec haldového bufferu `Record` a zobrazuje sousední data z haldy. Latentně pak `GetMemoField` (ř. 601–657) nesnižuje `bufSize`, přetéká výstupní buffer a chybně dekrementuje ukazatel `*dataSize--` místo `(*dataSize)--`.
- **Bezpečnostní dopad:** Otevření upraveného `.dbf` souboru může odhalit sousední obsah haldy v tabulce prohlížeče nebo způsobit pád aplikace.
- **Doporučená náprava:** Ověřit minimální `header_length`, kontrolovat `pos + fields[i].len <= hdr.recordSize` pro každé pole (včetně pevných 8bajtových polí `DBF_FTYPE_DATE`) a opravit `GetMemoField`.

---

### TC-SEC-019 — Neověřené ofsety/RVA, debug smyčka 28x DoS a OOB čtení v `peviewer`
- **Závažnost:** High | **Stav:** `peviewer=on` | **CWE:** CWE-125, CWE-190, CWE-400
- **Lokace:**
  - [src/plugins/peviewer/pefile.cpp](file:///D:/Projects/tandemcommander/src/plugins/peviewer/pefile.cpp#L104-L152), [pefile.cpp](file:///D:/Projects/tandemcommander/src/plugins/peviewer/pefile.cpp#L272), [pefile.cpp](file:///D:/Projects/tandemcommander/src/plugins/peviewer/pefile.cpp#L1005-L1058)
  - [src/plugins/peviewer/dump_res.cpp](file:///D:/Projects/tandemcommander/src/plugins/peviewer/dump_res.cpp#L10-L16), [dump_res.cpp](file:///D:/Projects/tandemcommander/src/plugins/peviewer/dump_res.cpp#L115-L245)
  - [src/plugins/peviewer/BinaryReader.h](file:///D:/Projects/tandemcommander/src/plugins/peviewer/BinaryReader.h#L162-L167)
- **Technický rozbor a příčina:**
  Ačkoli hlavní dump obaluje SEH handler (`__except`), chybí explicitní kontrola ofsetů a RVA proti `fileSize`: `ImageDirectoryOffset` přetypovává `PointerToRawData` na znaménkový `int` (záporné posuny před `lpFile`), `DumpResDirectory` parametr `fileSize` ignoruje (pokud ofset dopadne do jiné namapované paměti procesu, SEH se nevyvolá a cizí paměť se vypíše do prohlížeče), `CDebugDirectoryDumper` (ř. 1008) používá v `.debug` fallbacku syrovou bajtovou velikost `Size` místo `Size / sizeof(IMAGE_DEBUG_DIRECTORY)` (28x násobení iterací -> multigigabajtový dočasný výstup), konstruktor `CPEFile` (ř. 272) čte mimo SEH handler a `BinaryReader::TryReadUntil` (ř. 167) čte `*p` při `p == m_pMax` (1B OOB read).
- **Bezpečnostní dopad:** Prohlížení poškozené či podezřelé binárky (`.exe`/`.dll`) může vypsat okolní namapovanou paměť procesu, shodit aplikaci nebo vyčerpat disk/CPU.
- **Doporučená náprava:** Zavést explicitní unsigned 64bitovou kontrolu hranic (`offset <= fileSize && size <= fileSize - offset`) pro všechny hlavičky, sekce, zdroje a debug tabulky; v `.debug` dělit `sizeof(IMAGE_DEBUG_DIRECTORY)` se stropem; v `BinaryReader.h:167` doplnit `p < m_pMax`.

---

### TC-SEC-020 — Přetečení pevných bufferů cest a mezera v escapování uvozovek při exportu v `regedt`
- **Závažnost:** High | **Stav:** `regedt=on` | **CWE:** CWE-120, CWE-787, CWE-88
- **Lokace:**
  - [src/plugins/regedt/regedt.h](file:///D:/Projects/tandemcommander/src/plugins/regedt/regedt.h#L260) & [src/plugins/regedt/fs.cpp](file:///D:/Projects/tandemcommander/src/plugins/regedt/fs.cpp#L169-L174), [fs.cpp](file:///D:/Projects/tandemcommander/src/plugins/regedt/fs.cpp#L457) (`CTopIndexMem::Push`)
  - [src/plugins/regedt/fs3.cpp](file:///D:/Projects/tandemcommander/src/plugins/regedt/fs3.cpp#L1104) & [src/plugins/regedt/fs5.cpp](file:///D:/Projects/tandemcommander/src/plugins/regedt/fs5.cpp#L2051)
  - [src/plugins/regedt/export.cpp](file:///D:/Projects/tandemcommander/src/plugins/regedt/export.cpp#L121), [export.cpp](file:///D:/Projects/tandemcommander/src/plugins/regedt/export.cpp#L137) (`ExportKey`)
- **Technický rozbor a příčina:**
  1. `CTopIndexMem::Path` má pevnou délku `MAX_PATH` (260 `WCHAR`), zatímco `ExecuteOnFS` (`fs.cpp:457`) předává `backupPath[MAX_FULL_KEYNAME]` (545 `WCHAR`) do `wcscpy(Path, path)` (`fs.cpp:174`) — hluboká cesta v registru přepíše sousední členské proměnné objektu.
  2. `fs3.cpp:1104` a `fs5.cpp:2051` zapíší do `WCHAR path[MAX_FULL_KEYNAME]` prefix délky `len` a poté předají do `GetCurrentPathW(path + len, MAX_FULL_KEYNAME)` celkovou kapacitu místo `MAX_FULL_KEYNAME - len` (přetečení zásobníku až o `len` znaků).
  3. `export.cpp:121, 137` skládají příkazový řádek pro `reg.exe EXPORT "%s" "%s"` a `regedit.exe /e "%s"` bez escapování uvozovek `"` a koncových zpětných lomítek `\` — přičemž názvy klíčů registru Windows legálně smějí obsahovat znak `"`.
- **Bezpečnostní dopad:** Poškození paměti zásobníku/objektu při procházení či vyhledávání hlubokých klíčů registru; injekce argumentů do `reg.exe`/`regedit.exe` u klíčů obsahujících uvozovky.
- **Doporučená náprava:** Zvětšit `CTopIndexMem::Path` na `MAX_FULL_KEYNAME` s `wcscpy_s`, opravit kapacitu v `fs3.cpp`/`fs5.cpp` na `MAX_FULL_KEYNAME - len` a v `export.cpp` escapovat argumenty dle pravidel `CommandLineToArgvW` (nebo generovat `.reg` přímo v procesu).

---

### TC-SEC-021 — Zastaralé dodávané knihovny `zlib 1.2.11` a `SQLite 3.28.0` (`/GS-`)
- **Závažnost:** High | **Stav:** `prod` (`tandemcommander.exe` + `utils\sqlite.dll`) | **CWE:** CWE-1104, CWE-787
- **Lokace:**
  - [src/common/dep/zlib/zlib.h](file:///D:/Projects/tandemcommander/src/common/dep/zlib/zlib.h#L40) (`1.2.11`), [deflate.c](file:///D:/Projects/tandemcommander/src/common/dep/zlib/deflate.c#L329-L341)
  - [src/common/dep/sqlite/sqlite3.c](file:///D:/Projects/tandemcommander/src/common/dep/sqlite/sqlite3.c#L1165-L1167) (`3.28.0`), [src/vcxproj/sqlite/sqlite_base.props](file:///D:/Projects/tandemcommander/src/vcxproj/sqlite/sqlite_base.props#L18)
- **Technický rozbor a příčina:**
  *(Pozn.: `bzip2` již bylo nedávno úspěšně aktualizováno na `1.0.8` ve feature 471 — ověřeno.)* Nadále však zůstávají zastaralé dvě klíčové dodávané knihovny:
  - **`zlib 1.2.11` (2017):** Přímo v `deflate.c:329-341` bylo potvrzeno zranitelné překrytí bufferů pro **CVE-2018-25032** (heap corruption v `deflate`); dále postiženo **CVE-2022-37434** (fixed v 1.2.13).
  - **`SQLite 3.28.0` (2019):** 7 let stará verze s 30+ známými CVE (CVE-2020-13630..13632, CVE-2022-35737, CVE-2023-7104, CVE-2025-6965 aj.), navíc kompilovaná s explicitně vypnutým `/GS-` (`sqlite_base.props:18`). Aktuální expozice je zmírněna tím, že `utils\sqlite.dll` slouží pouze ke čtení lokální databáze Google Drive (`shiconov.cpp`), nicméně představuje zásadní nález pro podnikový SBOM/CVE audit.
- **Doporučená náprava:** Aktualizovat `zlib` na `1.3.1+`, aktualizovat `SQLite` na `3.49+` (nebo `sqlite.dll` vyřadit, pokud starý formát Google Drive již není potřeba) a okamžitě odstranit `<BufferSecurityCheck>false</BufferSecurityCheck>` ze `sqlite_base.props`.

---

### TC-SEC-022 — Vypnuté `/GS-` a chybějící CFG na dodávaných a pomocných binárkách
- **Závažnost:** High | **Stav:** `prod` (`fcremote.exe`, `sqlite.dll`) + `utils` (`salext*`, `salopen`, `sfx7zip`, `selfextr`) | **CWE:** CWE-693, CWE-121
- **Lokace:**
  - [src/plugins/filecomp/vcxproj/fcremote/fcremote_base.props](file:///D:/Projects/tandemcommander/src/plugins/filecomp/vcxproj/fcremote/fcremote_base.props#L13-L29)
  - [src/vcxproj/sqlite/sqlite_base.props](file:///D:/Projects/tandemcommander/src/vcxproj/sqlite/sqlite_base.props#L18)
  - [src/vcxproj/shellext/shellext_base.props](file:///D:/Projects/tandemcommander/src/vcxproj/shellext/shellext_base.props#L20-L28), [src/vcxproj/salopen/salopen_base.props](file:///D:/Projects/tandemcommander/src/vcxproj/salopen/salopen_base.props#L17-L25)
  - [src/plugins/zip/vcxproj/selfextr/selfextr.vcxproj](file:///D:/Projects/tandemcommander/src/plugins/zip/vcxproj/selfextr/selfextr.vcxproj#L90-L180), [src/vcxproj/sfx7zip/sfx7zip.vcxproj](file:///D:/Projects/tandemcommander/src/vcxproj/sfx7zip/sfx7zip.vcxproj#L63-L84)
- **Technický rozbor a příčina:**
  Kontrola zkompilovaných PE hlaviček v `build\tandemcommander\Release_x64\` potvrdila, že dodávaný `plugins\filecomp\fcremote.exe` nemá Load Config, `/GS` ani `GUARD_CF` (kvůli `TcNoControlFlowGuard=true`, `BufferSecurityCheck=false` a `IgnoreAllDefaultLibraries=true`). Obdobně `salextx64/x86.dll`, `salopen.exe`, `selfextr` a `sfx7zip` vypínají `/GS` a standardní CRT (čímž znefunkčňují CFG); `selfextr` a `sfx7zip` navíc vypínají i ASLR a SafeSEH.
- **Doporučená náprava:** Povolit `/GS` na `sqlite.dll`; přilinkovat standardní CRT a zapnout `/GS` + `/guard:cf` na `fcremote.exe`, `salext*.dll`, `salopen.exe`, `selfextr` a `sfx7zip` (a zapnout ASLR + SafeSEH na x86 SFX nástrojích).

---

### TC-SEC-023 — Zakompilovaný legacy OpenSSL 1.0.x FTPS loader s vážnými TLS a paměťovými chybami
- **Závažnost:** High | **Stav:** `ftp=on` (dormantní — aktivuje se, pokud uživatel nebo prostředí dodá `utils\libeay32.dll`/`ssleay32.dll`) | **CWE:** CWE-1104, CWE-327, CWE-476, CWE-908
- **Lokace:**
  - [src/plugins/ftp/openssl/opensslv.h](file:///D:/Projects/tandemcommander/src/plugins/ftp/openssl/opensslv.h#L28-L32) (`OpenSSL 1.0.1c`, 2012)
  - [src/plugins/ftp/ssl.cpp](file:///D:/Projects/tandemcommander/src/plugins/ftp/ssl.cpp#L222), [ssl.cpp](file:///D:/Projects/tandemcommander/src/plugins/ftp/ssl.cpp#L257-L264), [ssl.cpp](file:///D:/Projects/tandemcommander/src/plugins/ftp/ssl.cpp#L482-L489), [ssl.cpp](file:///D:/Projects/tandemcommander/src/plugins/ftp/ssl.cpp#L560-L591), [ssl.cpp](file:///D:/Projects/tandemcommander/src/plugins/ftp/ssl.cpp#L803-L845)
  - [src/plugins/ftp/datacon1.cpp](file:///D:/Projects/tandemcommander/src/plugins/ftp/datacon1.cpp#L127-L130)
- **Technický rozbor a příčina:**
  Přestože `PRIVACY.md` uvádí, že FTPS není v této verzi dostupné, kód `ssl.cpp` zůstává zkompilován uvnitř `ftp.spl` a při vložení EOL OpenSSL 1.0.x DLL do `utils\` se aktivuje s kritickými vadami: používá `SSLv23_client_method()` bez zakázání SSLv2, SSLv3, TLS 1.0, TLS 1.1 a slabých/anonymních šifer; seje `RAND_seed` hodnotou `GetTickCount()`; dereferencuje `peerCert` a `p7->d.sign` bez kontroly `NULL` (pád u anonymní šifry); na datovém kanálu je `HostAddress == NULL` (`datacon1.cpp:129`), takže `CheckCertificate` ověřuje hostname proti **neinicializovanému poli `WCHAR PeerName[128]` na zásobníku**; a při `Socket > 0xFFFFFFFF` záměrně provede zápis do `NULL`.
- **Doporučená náprava:** Buď legacy OpenSSL 1.0.x loader zcela odstranit (v souladu s `PRIVACY.md`), nebo implementovat moderní FTPS přes Windows Schannel (SSPI) / OpenSSL 3.x s vynucením TLS 1.2+ a korektní validací certifikátu i hostname na řídicím i datovém kanálu.

---

### TC-SEC-024 — Neaktivní a legacy komponenty s vysokým rizikem při případném zapnutí (`automation`, `setup/remove`, `sfx7zip`)
- **Závažnost:** High *(dormantní — `automation=off` v `plugins.cfg`; `setup/remove` a `sfx7zip` jsou nahrazeny Inno Setupem, ale zůstávají v `salamand.sln`)* | **CWE:** CWE-94, CWE-427, CWE-377, CWE-367, CWE-22
- **Lokace:**
  - `automation`: [src/plugins/automation/scriptlist.cpp](file:///D:/Projects/tandemcommander/src/plugins/automation/scriptlist.cpp#L117-L161), [scriptlist.cpp](file:///D:/Projects/tandemcommander/src/plugins/automation/scriptlist.cpp#L276-L328), [scriptlist.cpp](file:///D:/Projects/tandemcommander/src/plugins/automation/scriptlist.cpp#L894-L923), [automationplug.cpp](file:///D:/Projects/tandemcommander/src/plugins/automation/automationplug.cpp#L64-L75), [automationplug.cpp](file:///D:/Projects/tandemcommander/src/plugins/automation/automationplug.cpp#L588-L595)
  - `setup/remove`: [src/setup/remove/remove.c](file:///D:/Projects/tandemcommander/src/setup/remove/remove.c#L1356), [remove.c](file:///D:/Projects/tandemcommander/src/setup/remove/remove.c#L1438-L1515), [remove.c](file:///D:/Projects/tandemcommander/src/setup/remove/remove.c#L1592)
  - `sfx7zip`: [src/sfx7zip/install.c](file:///D:/Projects/tandemcommander/src/sfx7zip/install.c#L571-L576), [src/sfx7zip/7zip.c](file:///D:/Projects/tandemcommander/src/sfx7zip/7zip.c#L285-L322), [7zip.c](file:///D:/Projects/tandemcommander/src/sfx7zip/7zip.c#L415-L431)
- **Technický rozbor a příčina:**
  1. **`automation` (`off`):** Instanciuje libovolné Active Scripting enginy in-process bez `IObjectSafety`/`IInternetHostSecurityManager` (plný přístup k COM/WScript.Shell), spouští aktuálně vybraný soubor bez potvrzení a kontroly MotW, ve výchozím nastavení načítá skripty ze sdílené složky `$[AllUsersProfile]` (riziko LPE při elevovaném spuštění) a obsahuje chyby v `LoadOleStringFromFile` (32bit overflow/signed `cbSize`) a rekurzi přes reparse pointy v `FillContainer`.
  2. **`setup/remove` (`Utils`):** Elevovaný uninstaller vytváří předvídatelný soubor `%TEMP%\rmb1.bat` (`uUnique = 1`), formátuje do 300bajtového bufferu (stack overflow) a spouští `cmd.exe /C` v nízké prioritě (široké TOCTOU okno pro lokální eskalaci privilegií); navíc chybně ověřuje členství v Admins bez `SE_GROUP_ENABLED`.
  3. **`sfx7zip` (`Utils`):** Používá LZMA SDK 4.40 (2006), vytváří dočasnou složku přes delete+`CreateDirectory` (TOCTOU), nekontroluje Zip-Slip (`..`/absolutní cesty) v `7zip.c:285-431` a má vypnuté `/GS`, ASLR i SafeSEH.
- **Doporučená náprava:** Ponechat `automation=off` (před případným zapnutím kompletně přepracovat bezpečnostní model) a odstranit zastaralé projekty `setup/remove` a `sfx7zip` ze solution, pokud jsou plně nahrazeny Inno Setupem.

---
## 5. Vysoké zranitelnosti v CI/CD, vývojářských nástrojích a hygieně repozitáře (High — DevSecOps)

> Tyto nálezy se netýkají přímo koncové binárky `tandemcommander.exe`, ale ohrožují **bezpečnost dodavatelského řetězce (supply chain), podpisového prostředí správce a vývojářské pracovní stanice**.

---

### TC-SEC-025 — Neověřené stažení a spuštění `%TEMP%\wingetcreate.exe` s oprávněným GitHub PAT
- **Závažnost:** High | **Stav:** `ci/dev` | **CWE:** CWE-494, CWE-377
- **Lokace:**
  - [tools/winget/publish.ps1](file:///D:/Projects/tandemcommander/tools/winget/publish.ps1#L82), [publish.ps1](file:///D:/Projects/tandemcommander/tools/winget/publish.ps1#L340-L369)
  - [.github/workflows/winget-publish.yml](file:///D:/Projects/tandemcommander/.github/workflows/winget-publish.yml#L6), [winget-publish.yml](file:///D:/Projects/tandemcommander/.github/workflows/winget-publish.yml#L58), [winget-publish.yml](file:///D:/Projects/tandemcommander/.github/workflows/winget-publish.yml#L84-L101)
- **Technický rozbor a příčina:**
  Pokud `wingetcreate` není na `PATH`, skript `publish.ps1` stáhne přes plovoucí URL `https://aka.ms/wingetcreate/latest` spustitelný soubor do `%TEMP%\wingetcreate.exe` — anebo na lokálním stroji **slepě znovu použije již existující `%TEMP%\wingetcreate.exe`** — bez jakéhokoli ověření SHA-256 otisku nebo Authenticode podpisu Microsoftu. Následně tento soubor spustí s proměnnou prostředí `WINGET_CREATE_GITHUB_TOKEN`, do níž předá klasický GitHub PAT (`secrets.WINGET_PAT`) s rozsáhlými právy **`public_repo` + `workflow`**. (Stejný skript přitom správně ověřuje podpis vlastního instalátoru Tandem Commanderu.)
- **Bezpečnostní dopad:** Podvržení souboru v `%TEMP%` na vývojářské stanici nebo kompromitace přesměrování/upstream artefaktu vede k libovolnému spuštění kódu a kompromitaci `WINGET_PAT` s právem zápisu do všech veřejných repozitářů i jejich CI workflows.
- **Doporučená náprava:** Zafixovat konkrétní verzi `microsoft/winget-create`, před každým spuštěním ověřit **SHA-256 hash i platný Authenticode podpis** řetězený na Microsoft Root CA, stahovat do čerstvé soukromé dočasné složky, omezit `winget-publish.yml` pomocí chráněného GitHub Environment (`release`) a nahradit klasický PAT vyhrazeným bot účtem pouze pro fork `winget-pkgs`.

---

### TC-SEC-026 — Bezpečnostní mezery v GitHub Actions (`pull_request_target`, auto-label bypass, `clang -E` disclosure, `synchronize` bypass, `@master`)
- **Závažnost:** High | **Stav:** `ci/dev` | **CWE:** CWE-829, CWE-200, CWE-693, CWE-78
- **Lokace:**
  - [.github/workflows/pr-comments-guard.yml](file:///D:/Projects/tandemcommander/.github/workflows/pr-comments-guard.yml#L3-L5), [pr-comments-guard.yml](file:///D:/Projects/tandemcommander/.github/workflows/pr-comments-guard.yml#L59-L75), [pr-comments-guard.yml](file:///D:/Projects/tandemcommander/.github/workflows/pr-comments-guard.yml#L126-L163), [pr-comments-guard.yml](file:///D:/Projects/tandemcommander/.github/workflows/pr-comments-guard.yml#L277-L290), [pr-comments-guard.yml](file:///D:/Projects/tandemcommander/.github/workflows/pr-comments-guard.yml#L324-L339)
  - [.github/workflows/auto-label-author.yml](file:///D:/Projects/tandemcommander/.github/workflows/auto-label-author.yml#L3-L28), [auto-label-author.yml](file:///D:/Projects/tandemcommander/.github/workflows/auto-label-author.yml#L54-L58)
  - [.github/workflows/pr-msbuild.yml](file:///D:/Projects/tandemcommander/.github/workflows/pr-msbuild.yml#L38-L51), [pr-msbuild.yml](file:///D:/Projects/tandemcommander/.github/workflows/pr-msbuild.yml#L84)
- **Technický rozbor a příčina:**
  1. **Porušený předpoklad `pull_request_target`:** `pr-comments-guard.yml` odůvodňuje `pull_request_target` + `allow-unsafe-pr-checkout: true` ručním štítkováním správcem, avšak `auto-label-author.yml` přidává štítek `"comments translation"` automaticky podle měnitelných uživatelských jmen. Navíc jakýkoli další push (`synchronize`) již běží bez nového schválení.
  2. **Obejití kontroly pouze-komentářů (`synchronize`):** Řádky `160-163` při události `synchronize` porovnávají pouze `$beforeSha..$afterSha` (poslední push) místo `$mergeBase..HEAD`, takže neautorizovaná změna C++ kódu v prvním commitu následovaná komentářovým commitem projde zeleně.
  3. **Expozice souborů runneru přes `clang -E`:** Spuštění `clang.exe -E` nad soubory z PR a tisk diffu do veřejného logu umožňuje přes `#include` vypsat obsah souborů čitelných na runneru.
  4. **Přímá interpolace a nepinované akce:** Řádky `126-127, 155-157` interpolují `${{ github.event.pull_request.base.ref }}` přímo do PowerShell řetězce; všechny akce v 5 workflows používají měnitelné tagy, včetně `ammaraskar/msvc-problem-matcher@master` (`pr-msbuild.yml:51`); `actions/checkout` v `pr-msbuild.yml` a `winget-publish.yml` postrádá `persist-credentials: false`.
- **Doporučená náprava:** Přepnout `pr-comments-guard.yml` na běžný `on: pull_request`, vždy porovnávat `$mergeBase..HEAD`, předávat všechny `github.event.*` hodnoty přes `env:`, zafixovat všechny GitHub Actions na plný 40znakový commit SHA a všude nastavit `persist-credentials: false`.

---

### TC-SEC-027 — Nevalidovaná URL předávaná do `rundll32.exe url.dll,FileProtocolHandler` v `tools/backlog-app`
- **Závažnost:** High | **Stav:** `ci/dev` | **CWE:** CWE-78, CWE-20, CWE-362
- **Lokace:** [tools/backlog-app/packages/server/src/main.ts](file:///D:/Projects/tandemcommander/tools/backlog-app/packages/server/src/main.ts#L65-L165) (`openBrowser`, `askInstance`, `main`)
- **Technický rozbor a příčina:**
  Ještě **před** zavoláním `state.restrictToOwner()` (ř. 165) čte `main()` soubor `instance.json` a volá `POST /api/instance/boot` na `127.0.0.1:<instance.port>`. Odpověď JSON `{ url }` vrací `askInstance()` (ř. 106) bez jakékoli kontroly schématu, hostitele, portu či cesty a `main()` ji ihned předává do:
  `rundll32.exe url.dll,FileProtocolHandler <url>` (ř. 68), což je obálka kolem `ShellExecute`, která spustí i `file:///`, lokální spustitelný soubor, UNC cestu či nebezpečný protokol.
- **Bezpečnostní dopad:** Na sdíleném stroji nebo při obsazení portu po pádu předchozí instance (`instance.json` zůstane na disku) může lokální proces odpovědět vlastní cestou/URI a dosáhnout spuštění libovolného programu pod účtem vývojáře.
- **Doporučená náprava:** Zavolat `state.restrictToOwner()` před čtením `instance.json`, ověřit vlastníka PID z `instance.json` a v `askInstance()` striktně validovat vrácenou URL přes `new URL()` (`protocol === "http:"`, `hostname === "127.0.0.1"`, `port === String(port)`, `pathname === "/"`, pouze validní parametr `boot`).

---

### TC-SEC-028 — Autonomní spouštění `--permission-mode bypassPermissions` na podpisové stanici nad externími GitHub issues
- **Závažnost:** High | **Stav:** `ci/dev` | **CWE:** CWE-250, CWE-74
- **Lokace:** [tools/backlog/loop.py](file:///D:/Projects/tandemcommander/tools/backlog/loop.py#L1028-L1029), [loop.py](file:///D:/Projects/tandemcommander/tools/backlog/loop.py#L1485-L1486)
- **Technický rozbor a příčina:**
  Autonomní smyčka `loop.py` i režim `--auto-triage` nad položkami v `Inbox` spouštějí Claude CLI s příznakem `--permission-mode bypassPermissions` na **téže pracovní stanici**, kde je v `Cert:\CurrentUser\My` nainstalován certifikát pro podepisování release binárek (`tools/codesign/codesign.cfg`), GitHub CLI přihlášení a `temp/deepl_key.txt`.
- **Bezpečnostní dopad:** Pokud veřejný GitHub issue importovaný do backlogu obsahuje nepřímou prompt injection a projde autonomním zpracováním s `bypassPermissions`, může ovlivnit spouštění libovolných příkazů s právy správce repozitáře (včetně přístupu ke klíčům a build skriptům).
- **Doporučená náprava:** Odstranit `bypassPermissions` z `--auto-triage` (stačí omezené read-only nástroje + `bin/backlog.sh`), izolovat autonomní smyčky do odděleného účtu/VM/kontejneru bez přístupu k podpisovému certifikátu a API klíčům, a vyžadovat lidské schválení před zařazením položek ze zdroje `github#*` do automatického běhu.

---

### TC-SEC-029 — Živý DeepL API klíč uvnitř pracovního stromu repozitáře s právy `Authenticated Users:(M)`
- **Závažnost:** High | **Stav:** `ci/dev` (repo hygiena — **není** trackován v Gitu, je v `.gitignore:1`) | **CWE:** CWE-312, CWE-732, CWE-538
- **Lokace:** `temp/deepl_key.txt` (untracked/gitignored), výchozí cesta v [tools/translate/deepl.py](file:///D:/Projects/tandemcommander/tools/translate/deepl.py#L66-L76)
- **Technický rozbor a příčina:**
  *(Ověřeno přes `git ls-files` a `git log --all`: soubor nebyl nikdy commitnut do Gitu.)* Skript `tools/translate/deepl.py` však napevno hledá klíč v `REPO_ROOT / "temp" / "deepl_key.txt"` bez podpory proměnné prostředí či Windows Credential Manageru. Kontrola NTFS ACL (`icacls`) potvrdila, že soubor dědí široká oprávnění kořenové složky: **`NT AUTHORITY\Authenticated Users:(I)(M)`** (čtení i zápis všemi přihlášenými uživateli) a `BUILTIN\Users:(I)(RX)`. Současně leží uvnitř `REPO_ROOT`, kde jej může přečíst jakýkoli lokální AI agent s nástrojem `Read`.
- **Doporučená náprava:** Přesunout klíč mimo repozitář (Windows Credential Manager / DPAPI, proměnná `DEEPL_AUTH_KEY`, nebo soubor v `%LOCALAPPDATA%` s ACL omezeným čistě na vlastníka), upravit `tools/translate/deepl.py`, odstranit `temp/deepl_key.txt` a zvážit rotaci klíče.

---

## 6. Střední zranitelnosti v produkčním kódu, architektuře a nástrojích (Medium — priorita P2)

### TC-SEC-030 — FTP Passive Mode (`PASV`) IP Spoofing / Interní SSRF a Port-Scan Bounce
- **Závažnost:** Medium | **Stav:** `ftp=on` | **CWE:** CWE-918
- **Lokace:** [src/plugins/ftp/ctrlcon4.cpp](file:///D:/Projects/tandemcommander/src/plugins/ftp/ctrlcon4.cpp#L399-L404), [ctrlcon5.cpp](file:///D:/Projects/tandemcommander/src/plugins/ftp/ctrlcon5.cpp#L135-L140), [datacon1.cpp](file:///D:/Projects/tandemcommander/src/plugins/ftp/datacon1.cpp#L66-L132)
- **Rozbor:** Klient po `PASV` bez ověření připojí datový soket na libovolnou IP adresu a port vrácený v odpovědi `227` — neověřuje shodu s IP řídicího spojení ani neblokuje `127.0.0.0/8`, `169.254.0.0/16` či RFC 1918 při spojení s veřejným serverem. Při selhání `PASV` navíc tiše přechází do aktivního režimu (`PORT`).
- **Náprava:** Ve výchozím nastavení ignorovat IP adresu v odpovědi `227` a připojit datový kanál k IP adrese řídicího spojení (jako `curl` / FileZilla), případně vyžadovat explicitní potvrzení při rozdílné či privátní IP.

### TC-SEC-031 — Slabá KDF Master Passwordu (1 000 iterací PBKDF2-SHA1), výchozí obfuskace bez DPAPI a export hesel
- **Závažnost:** Medium | **Stav:** `prod` | **CWE:** CWE-916, CWE-312, CWE-327, CWE-338
- **Lokace:** [src/pwdmngr.cpp](file:///D:/Projects/tandemcommander/src/pwdmngr.cpp#L50-L183), [pwdmngr.cpp](file:///D:/Projects/tandemcommander/src/pwdmngr.cpp#L681-L700), [pwdmngr.cpp](file:///D:/Projects/tandemcommander/src/pwdmngr.cpp#L1146-L1160), [src/common/dep/crypt/fileenc.h](file:///D:/Projects/tandemcommander/src/common/dep/crypt/fileenc.h#L59), [src/salamdr2.cpp](file:///D:/Projects/tandemcommander/src/salamdr2.cpp#L3050-L3089)
- **Rozbor:**
  1. Bez Master Passwordu (výchozí stav) jsou uložená hesla FTP/SFTP/proxy pouze obfuskována statickou tabulkou `ScrambleTable[256]` (triviálně reverzibilní — na rozdíl od Git Clientu se nepoužívá DPAPI).
  2. S Master Passwordem se používá pouze **1 000 iterací PBKDF2-HMAC-SHA1** (`KEYING_ITERATIONS = 1000`) a `IsPasswordSecure` akceptuje 6znakové heslo.
  3. `ExportConfiguration` (`salamdr2.cpp:3069`) exportuje uložená hesla do `.reg` souboru bez upozornění/vynechání.
  4. `FillBufferWithRandomData` při selhání `SalGenRandom` potichu spadá zpět k `srand(time ^ pid)`/`rand()`, a `CPasswordManager::Load` ponechává při selhání `GetValue` neinicializovaný objekt `MasterPasswordVerifier`.
- **Náprava:** V instalované edici bez Master Passwordu chránit hesla přes Windows DPAPI (`CryptProtectData`); zavést verzovaný formát V2 s PBKDF2-HMAC-SHA256 (>= 600 000 iterací) nebo Argon2id + AES-256-GCM (CNG); ve výchozím exportu konfigurace hesla neexportovat; při selhání CSPRNG selhat bezpečně (fail closed) a správně uvolnit `MasterPasswordVerifier` při chybě načtení.

### TC-SEC-032 — Neúplné a optimalizátorem odstranitelné mazání tajemství v paměti + únik `Authorization: Basic` v HTTP proxy
- **Závažnost:** Medium | **Stav:** `prod` (`pwdmngr`, `crypt`, `ftp`, `sftp`, `gitclient`) | **CWE:** CWE-14, CWE-226, CWE-200
- **Lokace:** [src/pwdmngr.cpp](file:///D:/Projects/tandemcommander/src/pwdmngr.cpp#L130), [pwdmngr.cpp](file:///D:/Projects/tandemcommander/src/pwdmngr.cpp#L667-L673), [pwdmngr.cpp](file:///D:/Projects/tandemcommander/src/pwdmngr.cpp#L755), [pwdmngr.cpp](file:///D:/Projects/tandemcommander/src/pwdmngr.cpp#L819-L851), [src/common/dep/crypt/fileenc.c](file:///D:/Projects/tandemcommander/src/common/dep/crypt/fileenc.c#L82-L115), [src/plugins/ftp/sockets.cpp](file:///D:/Projects/tandemcommander/src/plugins/ftp/sockets.cpp#L1283-L1303), [src/plugins/sftp/dialogs.cpp](file:///D:/Projects/tandemcommander/src/plugins/sftp/dialogs.cpp#L885-L886), [src/plugins/gitclient/gcprocess.cpp](file:///D:/Projects/tandemcommander/src/plugins/gitclient/gcprocess.cpp#L1068-L1091)
- **Rozbor:** `PlainMasterPassword`, `OldPlainMasterPassword`, `scrambledPassword` a odvozené klíče `kbuf` v `fileenc.c`/`pwd2key.c` nejsou před uvolněním nulovány; na mnoha místech se používá běžné `memset(..., 0, ...)` před `free()` (které MSVC `/O2 /GL` může odstranit) nebo jen `[0] = 0`. V `ftp/sockets.cpp:1295` navíc `HTTP11SendRequest` posílá přihlašovací údaje k proxy v hlavičce `Authorization: Basic` i `Proxy-Authorization: Basic` a používá 500bajtový `login[500]` pro kombinaci `USER + PASSWORD`, která může přesáhnout 500 B.
- **Náprava:** Nahradit všechny `memset` / `[0] = 0` na tajemstvích za `SecureZeroMemory`, nulovat `PlainMasterPassword`/`kbuf`/`CSalAES`/chybové cesty `gcprocess.cpp`, zvážit `CryptProtectMemory` a v `HTTP11SendRequest` posílat výhradně `Proxy-Authorization: Basic` s dostatečně velkým bufferem.

### TC-SEC-033 — Průchod raw HTML v `mdview`: DNS/preconnect úniky, link clickjacking bez status baru a `<iframe srcdoc>`
- **Závažnost:** Medium | **Stav:** `mdview=on` | **CWE:** CWE-1021, CWE-200, CWE-79
- **Lokace:** [src/plugins/mdview/htmlgen.cpp](file:///D:/Projects/tandemcommander/src/plugins/mdview/htmlgen.cpp#L685-L716), [htmlgen.cpp](file:///D:/Projects/tandemcommander/src/plugins/mdview/htmlgen.cpp#L1026-L1027), [src/common/webhost/webhost.cpp](file:///D:/Projects/tandemcommander/src/common/webhost/webhost.cpp#L268-L271), [webhost.cpp](file:///D:/Projects/tandemcommander/src/common/webhost/webhost.cpp#L367), [src/plugins/mdview/viewer.cpp](file:///D:/Projects/tandemcommander/src/plugins/mdview/viewer.cpp#L1385-L1467)
- **Rozbor:** Ačkoli `mdview` spolehlivě blokuje spouštění JavaScriptu (`IsScriptEnabled(FALSE)`), přímý průchod surového HTML způsobuje tři konkrétní slabiny:
  1. `<link rel="dns-prefetch">` a `<link rel="preconnect">` v Blinku pracují na vrstvě síťových hintů mimo `WebResourceRequested` a nejsou blokovány CSP `default-src 'none'` — otevření `.md` souboru tak může tiše vyslat DNS dotaz / TCP preconnect na cizí doménu.
  2. V kombinaci s `style-src 'self' 'unsafe-inline'` a vypnutým stavovým řádkem (`put_IsStatusBarEnabled(FALSE)`) lze v dokumentu vizuálně zamaskovat odkaz nebo překrýt dokument neviditelným `<a>` bez jakéhokoli náhledu cílové URL před kliknutím (které vyvolá `ShellExecuteW` pro `http`/`https`/`mailto`, nebo otevře lokální `.md` přes relativní `..`, jež `viewer.cpp:1408` neodmítá).
  3. `<iframe srcdoc>` umožňuje přes HTML entity obejít textovou kontrolu `http-equiv` v `AppendRawHtml` (a `webhost.cpp` neregistruje `FrameNavigationStarting`).
- **Náprava:** Zavést přísný allowlist HTML sanitizer (odstranit minimálně `<link>`, `<meta>`, `<iframe>`, `<style>`, `<object>`, `<embed>`, `<base>`, `<form>` a nebezpečné inline styly), zobrazovat nativní náhled cílové URL při najetí myší (nebo zapnout stavový řádek / potvrzení externích odkazů), blokovat `..` v relativních `.md` odkazech (`viewer.cpp:1408`) a v `webhost.cpp` zachytávat `FrameNavigationStarting`.

### TC-SEC-034 — Kvadratická složitost `O(N * R)` a neomezený `codeBuf` ve zvýrazňování kódu v `mdview` (CPU DoS)
- **Závažnost:** Medium | **Stav:** `mdview=on` | **CWE:** CWE-407, CWE-400
- **Lokace:** [src/plugins/mdview/htmlgen.cpp](file:///D:/Projects/tandemcommander/src/plugins/mdview/htmlgen.cpp#L192), [htmlgen.cpp](file:///D:/Projects/tandemcommander/src/plugins/mdview/htmlgen.cpp#L408-L429), [htmlgen.cpp](file:///D:/Projects/tandemcommander/src/plugins/mdview/htmlgen.cpp#L732-L738)
- **Rozbor:** `EmitCodeBlock()` prochází pro každý znak kódu lineárně celý vektor již seřazených rozsahů `runs` (`O(N * R)`), přičemž `Over(g)` nezahrnuje velikost `g.codeBuf`. Velký blok kódu (stovky KB až 19 MB) v rozpoznaném jazyce zablokuje vlákno prohlížeče na 100 % CPU.
- **Náprava:** Přepsat `EmitCodeBlock()` na jeden lineární průchod `O(N + R)` nad seřazeným `runs`, započítat `g.codeBuf.size()` do `Over(g)` a omezit zvýrazňování nad rozumnou velikostí bloku (např. 512 KB).

### TC-SEC-035 — Chyba dereference ukazatele `GetLengthSid(psidEveryone)` v `salamdr6.cpp` a `shellext.c`
- **Závažnost:** Medium | **Stav:** `prod` + `utils` | **CWE:** CWE-704, CWE-125, CWE-276
- **Lokace:** [src/salamdr6.cpp](file:///D:/Projects/tandemcommander/src/salamdr6.cpp#L2299-L2316), [src/shellext/shellext.c](file:///D:/Projects/tandemcommander/src/shellext/shellext.c#L53-L70)
- **Rozbor:** Funkce `CreateAccessableSecurityAttributes` předává `psidEveryone` typu `PSID*` místo `*psidEveryone` do `GetLengthSid(psidEveryone)`. API tak čte bajty ukazatele na zásobníku jako strukturu `SID` (nedeterministická velikost alokace ACL podle ASLR — buď selže `AddAccessAllowedAce` s tichým pádem na výchozí DACL, nebo alokuje zbytečně velký blok).
- **Náprava:** Opravit na `GetLengthSid(*psidEveryone)` — ideálně však celou funkci nahradit nejmenšími oprávněními dle `TC-SEC-011`.

### TC-SEC-036 — NULL DACL, libovolné `DuplicateHandle`, integer overflow a OOB offset v `tserver.exe` a `trace.cpp`
- **Závažnost:** Medium | **Stav:** `utils` (`tserver.exe`) + Debug/Trace runtime | **CWE:** CWE-732, CWE-190, CWE-125
- **Lokace:** [src/tserver/tserver.cpp](file:///D:/Projects/tandemcommander/src/tserver/tserver.cpp#L107-L121), [tserver.cpp](file:///D:/Projects/tandemcommander/src/tserver/tserver.cpp#L275-L285), [tserver.cpp](file:///D:/Projects/tandemcommander/src/tserver/tserver.cpp#L373-L386), [tserver.cpp](file:///D:/Projects/tandemcommander/src/tserver/tserver.cpp#L587-L596), [src/common/trace.cpp](file:///D:/Projects/tandemcommander/src/common/trace.cpp#L527-L535)
- **Rozbor:** Všechny IPC objekty Trace Serveru používají NULL DACL (`SetSecurityDescriptorDacl(..., TRUE, 0, FALSE)`), `ConnectingThreadF` volá `OpenProcess(PROCESS_DUP_HANDLE)` + `DuplicateHandle` na základě hodnot z této sdílené paměti, `pipeData.MessageSize` může způsobit 32bitové přetečení/podtečení (`MessageSize - 1` při 0) a `pipeData.MessageTextOffset` není ověřen proti `MessageSize` (čtení libovolné paměti v `tserver.exe`).
- **Náprava:** Odstranit NULL DACL (použít oprávnění aktuálního uživatele), zastropovat `MessageSize`, používat `size_t` a ověřit `MessageTextOffset < MessageSize` i NUL-terminaci řetězců.

### TC-SEC-037 — Out-of-bounds NUL zápis v `shellext/copyhook.c` uvnitř `explorer.exe` + `/GS-`
- **Závažnost:** Medium | **Stav:** `utils` (pokud je `salextx64.dll` nasazen) | **CWE:** CWE-787
- **Lokace:** [src/shellext/copyhook.c](file:///D:/Projects/tandemcommander/src/shellext/copyhook.c#L214-L219), [copyhook.c](file:///D:/Projects/tandemcommander/src/shellext/copyhook.c#L319-L324), [src/vcxproj/shellext/shellext_base.props](file:///D:/Projects/tandemcommander/src/vcxproj/shellext/shellext_base.props#L20)
- **Rozbor:** `lstrcpyn` ořízne `TargetPath` na `MAX_PATH`, ale následující řádek zapíše NUL na index `(s - pszDestFile) + 1` spočítaný z **neoříznuté** délky `pszDestFile`, což při dlouhé cestě zapisuje za konec pole `TargetPath[MAX_PATH]` uvnitř procesu `explorer.exe`.
- **Náprava:** Hledat poslední zpětné lomítko až nad oříznutým `TargetPath` (nebo bezpečně selhat při délce `>= MAX_PATH`) a zapnout `/GS` v `shellext_base.props`.

### TC-SEC-038 — Argument injection u `Rar.exe` (chybí `--`) a přehlédnuté stack overflows v `pack2.cpp`
- **Závažnost:** Medium | **Stav:** `prod` (externí archivátory) | **CWE:** CWE-88, CWE-121
- **Lokace:** [src/pack2.cpp](file:///D:/Projects/tandemcommander/src/pack2.cpp#L36), [pack2.cpp](file:///D:/Projects/tandemcommander/src/pack2.cpp#L415-L420), [pack2.cpp](file:///D:/Projects/tandemcommander/src/pack2.cpp#L782-L788)
- **Rozbor:** Šablona příkazu pro mazání v RAR předává `"$(ArchiveFileName)"` bez oddělovače `--` (název archivu začínající `-` nebo `@` může být interpretován jako přepínač/listfile pro `Rar.exe`). Dále oprava stack overflow z feature 186 v `pack1.cpp` vynechala identické bloky `char buffer[1000]; strcpy(buffer, cmdLine);` (kde `cmdLine` má 1 040 B) v `pack2.cpp:417-418` a `784-786`.
- **Náprava:** Doplnit `--` před `$(ArchiveFileName)` a v `pack2.cpp` předávat `cmdLine` přímo bez kopírování do `buffer[1000]`.

### TC-SEC-039 — Expozice výpisů paměti zásobníku/registrů a citlivých cest v plaintextových crash reportech
- **Závažnost:** Medium | **Stav:** `prod` | **CWE:** CWE-209, CWE-532
- **Lokace:** [src/bugreprt.cpp](file:///D:/Projects/tandemcommander/src/bugreprt.cpp#L735-L868), [bugreprt.cpp](file:///D:/Projects/tandemcommander/src/bugreprt.cpp#L1428-L1531)
- **Rozbor:** Při pádu (včetně vzdáleně vyvolaného přes `TASKLIST_TODO_BREAK`) zapisuje `PrintBugReport` do `%LOCALAPPDATA%\Tandem Commander\TC*.TXT` (nebo na USB v portable režimu) surové 28bajtové výpisy dereferencované paměti ze všech registrů a slotů zásobníku, úplné cesty v panelech i záznamy call-stacku. Při sdílení reportu na GitHub Issues tak mohou uniknout interní cesty nebo zůstatková citlivá data z paměti (viz `TC-SEC-032`).
- **Náprava:** Výpis surové paměti zásobníku/registrů (`Stack & Memory Dump`) ve výchozím nastavení vypnout (ponechat jen backtrace modul+ofset) a v dialogu výrazně upozornit na kontrolu osobních údajů před sdílením.

### TC-SEC-040 — Mezery v prosazování Windows politik (`CSystemPolicies`) a absence centrální podnikové politiky
- **Závažnost:** Medium | **Stav:** `prod` | **CWE:** CWE-863, CWE-636
- **Lokace:** [src/salamdr5.cpp](file:///D:/Projects/tandemcommander/src/salamdr5.cpp#L1453-L1542), [src/updcheck.cpp](file:///D:/Projects/tandemcommander/src/updcheck.cpp#L28-L29), [src/updinstall.cpp](file:///D:/Projects/tandemcommander/src/updinstall.cpp#L1393)
- **Rozbor:**
  1. `CSystemPolicies` čte Explorer politiky jen z `HKCU` (ignoruje `HKLM`) a jen při startu; při selhání načtení `RestrictRun`/`DisallowRun` selhává **fail-open** (`RestrictRun = 0`); `GetMyCanRun()` porovnává jen podřetězec za posledním `\` celého příkazu (argumenty za názvem programu tak `DisallowRun` obejdou); `NoViewOnDrive` je zakomentováno a `DisableCMD` se nečte.
  2. Zatím neexistuje podniková vrstva `HKLM\SOFTWARE\Policies\Tandem Commander` (např. pro centrální vypnutí auto-updateru na spravovaných stanicích/RDS) a parametr `--updatetest` je přítomen i v Release buildech.
- **Náprava:** Realizovat návrh z `architecture/13-enterprise-readiness.md` (číst `HKLM`+`HKCU`, fail-closed u allowlistů, parsovat spustitelný soubor přes `CommandLineToArgvW`, implementovat `NoViewOnDrive`/`DisableCMD` a centrální `Software\Policies\Tandem Commander`, omezit `--updatetest`).

### TC-SEC-041 — Mezery v prosazování nové politiky `DisableRegistryTools` v `regedt` (větev `474`)
- **Závažnost:** Medium | **Stav:** `regedt=on` (commity `9996c6bd`, `c2e33e6a`) | **CWE:** CWE-863, CWE-367
- **Lokace:** [src/plugins/regedt/utils.cpp](file:///D:/Projects/tandemcommander/src/plugins/regedt/utils.cpp#L625-L678), [fs.cpp](file:///D:/Projects/tandemcommander/src/plugins/regedt/fs.cpp#L406), [fs3.cpp](file:///D:/Projects/tandemcommander/src/plugins/regedt/fs3.cpp#L142-L1260), [chmon.cpp](file:///D:/Projects/tandemcommander/src/plugins/regedt/chmon.cpp#L61), [finddlg2.cpp](file:///D:/Projects/tandemcommander/src/plugins/regedt/finddlg2.cpp#L949)
- **Rozbor:** Jádro pravidel v `src/common/salregtoolspolicy.h` je napsáno čistě a správně kombinuje `HKCU` i `HKLM`. Zůstávají však čtyři vedlejší mezery:
  1. Na rozdíl od `ExportKey` (`export.cpp:25`) neověřují `EditValue`, `EditNewFile`, `QuickRename`, `CreateDir` a `Delete` politiku znovu těsně před samotným zápisem do registru (post-dialog TOCTOU, pokud se GPO aplikuje při otevřeném dialogu).
  2. Vlákno `CChangeMonitorThread` (`chmon.cpp:61`) po přechodu do blokovaného stavu dál otevírá klíče pro `RegNotifyChangeKeyValue`.
  3. `ReadRegToolsPolicy` neuvádí `KEY_WOW64_64KEY` (defenzivně důležité pro 32bitové buildy).
  4. Drobný bug: `finddlg2.cpp:949` otevírá `hKey` bez odpovídajícího `RegCloseKey(hKey)` (únik handle).
- **Náprava:** Znovu ověřovat `RefuseIfRegistryToolsBlocked` těsně před každým modifikačním Win32 voláním, zastavit `CChangeMonitorThread` při blokaci, přidat `KEY_WOW64_64KEY` a zavřít `hKey` v `finddlg2.cpp`.

### TC-SEC-042 — 32bitová celočíselná přetečení v `pictview/wicengine.cpp`
- **Závažnost:** Medium | **Stav:** `pictview=on` | **CWE:** CWE-190
- **Lokace:** [src/plugins/pictview/wicengine.cpp](file:///D:/Projects/tandemcommander/src/plugins/pictview/wicengine.cpp#L420-L431), [wicengine.cpp](file:///D:/Projects/tandemcommander/src/plugins/pictview/wicengine.cpp#L736-L743)
- **Rozbor:** `TryReducedDecode` počítá `UINT size = stride * h` ve 32bitové aritmetice před `malloc(size)`; `OpenFromCallbacks` zdvojnásobuje kapacitu `DWORD newCap = cap * 2` bez kontroly přetečení (při 2 GiB přeteče na `0` a `realloc(buf, 0)` paměť uvolní).
- **Náprava:** Použít kontrolovanou 64bitovou aritmetiku (`SizeTMult` / `ULONGLONG`) a nastavit explicitní horní limity rozměrů a velikosti bufferu.

### TC-SEC-043 — Neomezené alokace a DoS smyčky v `uniso` (`nrg.cpp`, `xdvdfs.cpp`, `hfs.cpp`)
- **Závažnost:** Medium | **Stav:** `uniso=on` | **CWE:** CWE-770, CWE-835
- **Lokace:** [src/plugins/uniso/nrg.cpp](file:///D:/Projects/tandemcommander/src/plugins/uniso/nrg.cpp#L226), [src/plugins/uniso/xdvdfs.cpp](file:///D:/Projects/tandemcommander/src/plugins/uniso/xdvdfs.cpp#L256), [src/plugins/uniso/hfs.cpp](file:///D:/Projects/tandemcommander/src/plugins/uniso/hfs.cpp#L133-L161), [hfs.cpp](file:///D:/Projects/tandemcommander/src/plugins/uniso/hfs.cpp#L870-L923)
- **Rozbor:** `nrg.cpp:226` (`readETNF`) nebylo pokryto nedávným NRG hardeningem (`SalNrgChunkFits`); `xdvdfs.cpp:256` a `hfs.cpp:870` alokují podle neomezené velikosti z hlavičky; `hfs.cpp:133-161` dovoluje `SectorSize == 0` a `nPartitions == 0xFFFFFFFF` (až 4 miliardy iterací čtení sektoru 0).
- **Náprava:** Aplikovat `SalNrgChunkFits`, `SAL_ISO_DIR_MAX_LENGTH` / limity alokací a v `CHFS::Open` vyžadovat `SectorSize >= 512` a `nPartitions <= 1024`.

### TC-SEC-044 — Chybějící moderní kompilátorové/linkerové mitigace (`/CETCOMPAT`, `/SDL`, `/Qspectre`, `/ZH:SHA_256`)
- **Závažnost:** Medium | **Stav:** `prod` (100 % vlastních binárek) | **CWE:** CWE-693
- **Lokace:** [src/Directory.Build.targets](file:///D:/Projects/tandemcommander/src/Directory.Build.targets#L71-L78), [src/vcxproj/sal_base.props](file:///D:/Projects/tandemcommander/src/vcxproj/sal_base.props#L16-L19), [src/plugins/shared/vcxproj/plugin_base.props](file:///D:/Projects/tandemcommander/src/plugins/shared/vcxproj/plugin_base.props#L15-L32)
- **Rozbor:** Kontrola PE hlaviček v `Release_x64` potvrdila, že žádná z vlastních binárek nemá `/CETCOMPAT` (hardwarový shadow stack na Windows 11 x64), `/SDL` je zapnuto jen na `tcgitaskpass`, `tserver` a `translator`, a `/Qspectre` i `/ZH:SHA_256` chybí v celém repozitáři. `HighEntropyVA` a `DataExecutionPrevention` nejsou explicitně deklarovány v XML.
- **Náprava:** Centrálně přidat `<CETCompat>true</CETCompat>`, `<HighEntropyVA>true</HighEntropyVA>`, `<DataExecutionPrevention>true</DataExecutionPrevention>` a `/ZH:SHA_256` do `src/Directory.Build.targets` pro Release a postupně zapínat `/SDL` na jádru a parser pluginech.

### TC-SEC-045 — Slabiny v ověřování Authenticode podpisů (revokace, SHA-1 pin, katalogové podpisy, HTTP TSA)
- **Závažnost:** Medium | **Stav:** `prod` + `ci/dev` | **CWE:** CWE-347, CWE-295, CWE-328, CWE-319
- **Lokace:** [src/updinstall.cpp](file:///D:/Projects/tandemcommander/src/updinstall.cpp#L527-L549), [src/common/salupdinstall.h](file:///D:/Projects/tandemcommander/src/common/salupdinstall.h#L200-L239), [tools/codesign/sign_release.ps1](file:///D:/Projects/tandemcommander/tools/codesign/sign_release.ps1#L58), [sign_release.ps1](file:///D:/Projects/tandemcommander/tools/codesign/sign_release.ps1#L124-L190), [tools/codesign/codesign.cfg](file:///D:/Projects/tandemcommander/tools/codesign/codesign.cfg#L12-L13)
- **Rozbor:**
  1. Auto-updater (`updinstall.cpp:527, 531`) vypíná kontrolu revokace (`WTD_REVOKE_NONE` / `WTD_REVOCATION_CHECK_NONE`) — kompromitovaný a odvolaný podpisový certifikát tak zůstává důvěryhodný i při tiché aktualizaci (`sulAutomatic`), a pinuje certifikát přes SHA-1 místo SHA-256 (`CERT_SHA256_HASH_PROP_ID`).
  2. `sign_release.ps1:158-167` u katalogově podepsaných souborů čte vložený certifikát přes `X509Certificate::CreateFromSignedFile` bez ověření samotného vloženého podpisu a vyhodnocuje volný regex `O=Microsoft Corporation` (navíc řádek 185 vyjímá jakýkoli Microsoftem podepsaný soubor mimo seznam VC++ runtime); nikde se neověřuje přítomnost `TimeStamperCertificate`.
  3. `codesign.cfg:13` používá časové razítko přes nešifrovaný `http://time.certum.pl`.
- **Náprava:** Přejít na SHA-256 pinning, zvážit kontrolu revokace (`WTD_REVOKE_WHOLECHAIN`), zpřísnit výjimku Microsoft runtime v `sign_release.ps1` (pouze `$RuntimeNamePattern` + ověřený Microsoft Root CA + kontrola `TimeStamperCertificate`) a přepnout TSA na `https://`.

### TC-SEC-046 — Zastaralé pomocné vendored knihovny (`PNGLite 0.1.17` heap overflow, `NanoSVG`, Info-ZIP 1995–2002)
- **Závažnost:** Medium | **Stav:** `prod` | **CWE:** CWE-1104, CWE-787
- **Lokace:** [src/common/dep/pnglite/pnglite.c](file:///D:/Projects/tandemcommander/src/common/dep/pnglite/pnglite.c#L494-L516), [src/common/dep/nanosvg/nanosvg.h](file:///D:/Projects/tandemcommander/src/common/dep/nanosvg/nanosvg.h#L2), [src/plugins/zip/explode.cpp](file:///D:/Projects/tandemcommander/src/plugins/zip/explode.cpp#L22-L38)
- **Rozbor:** `pnglite 0.1.17` (opuštěno 2007) má v `png_write_idats` přetečení na haldě (alokuje `size`, ale zapisuje až `size + 8` bajtů včetně hlavičky a CRC bez `compressBound`) a nekontroluje přetečení `width * height * bpp`; `nanosvg` (2013–2014) má známé parser CVE (aktuálně naštěstí použito jen na důvěryhodné interní ikony); dekompresory v `zip.spl`/`tar.spl` vycházejí z 25+ let starého Info-ZIP.
- **Náprava:** Nahradit `pnglite` systémovým WIC (již linkováno) nebo opravit alokaci na `compressBound(size) + 8`, zvážit migraci starých Info-ZIP kodeků na `zlib 1.3.1+` / `7za.dll`.

### TC-SEC-047 — Chybějící `SalArcCleanItemPath` v neaktivních archivních pluginech (`unchm`, `unrar`, `unmime`, `unole`)
- **Závažnost:** Medium *(neaktivní: `off` v `plugins.cfg`)* | **CWE:** CWE-22
- **Lokace:** `src/plugins/unchm/chmfile.cpp:273`, `src/plugins/unrar/unrar.cpp:1600`, `src/plugins/unmime/decoder.cpp:684`, `src/plugins/unole/unole2.cpp:434`
- **Rozbor:** Ani jeden z těchto 4 vypnutých pluginů neaplikuje `SalArcCleanItemPath` a umožnil by path traversal při případném zapnutí (`unchm` navíc obsahuje `chmlib 0.3` z roku 2002).
- **Náprava:** Podmínit jakékoli budoucí zapnutí integrací `SalArcCleanItemPath()` (a u `unchm` výměnou `chmlib`).

### TC-SEC-048 — Střední nálezy ve vývojářském toolingu (`backlog-app` prompt injection, `run_on_hidden_desktop.ps1`, `.gitignore`)
- **Závažnost:** Medium | **Stav:** `ci/dev` | **CWE:** CWE-74, CWE-78, CWE-538
- **Lokace:**
  - [tools/backlog-app/packages/server/src/chat/service.ts](file:///D:/Projects/tandemcommander/tools/backlog-app/packages/server/src/chat/service.ts#L95), [service.ts](file:///D:/Projects/tandemcommander/tools/backlog-app/packages/server/src/chat/service.ts#L165-L261) & [ai/runner.ts](file:///D:/Projects/tandemcommander/tools/backlog-app/packages/server/src/ai/runner.ts#L112-L184)
  - [tools/run_on_hidden_desktop.ps1](file:///D:/Projects/tandemcommander/tools/run_on_hidden_desktop.ps1#L27), [run_on_hidden_desktop.ps1](file:///D:/Projects/tandemcommander/tools/run_on_hidden_desktop.ps1#L71-L77)
  - [.gitignore](file:///D:/Projects/tandemcommander/.gitignore#L1-L50)
- **Rozbor:**
  1. `backlog-app` předává neověřené texty z GitHub issues do `claude -p --tools Read,Grep,Glob` bez pravidel blokujících čtení `temp/**`, `.env*` či souborů mimo repozitář, a režim `Auto-apply` zapisuje návrhy přímo do `desc.md`.
  2. `tools/run_on_hidden_desktop.ps1:73` skládá `cmd.exe /d /s /c "... > "$Log" 2>&1"` zřetězením řetězců (command injection přes metaznaky v `$Log`), volá `CreateDesktopW` s výchozím DACL a na řádku 27 má poškozené řídicí znaky.
  3. `.gitignore` neobsahuje `.env*`, `*.pem`, `*.key`, `*.pfx`, `.claude/settings.local.json`, `.claude/worktrees/` (spoléhá na lokální globální gitignore na stroji správce).
- **Náprava:** Přidat explicitní deny pravidla pro citlivé cesty a vypnout Auto-apply u položek `github#*`; v `run_on_hidden_desktop.ps1` přesměrovat stdout/stderr přímo přes `STARTUPINFO` handle bez `cmd.exe /c`; doplnit ochranné vzory do `.gitignore`.

---
## 7. Nízké a informační nálezy (Low / Info — priorita P3)

| ID | Závažnost | Komponenta | CWE | Popis problému a doporučená náprava | Lokace |
|---|---|---|---|---|---|
| **TC-SEC-049** | Low | `mdview` (`remotefetch.cpp`) | CWE-918, CWE-400, CWE-757 | Synchronní blokování UI vlákna bez `WinHttpSetTimeouts`, automatické přesměrování (blind SSRF na loopback/intranet po souhlasu uživatele), chybějící explicitní `WINHTTP_OPTION_SECURE_PROTOCOLS` (TLS 1.2+) a kontrola schématu `http`/`https`, alokace `out.resize` před kontrolou 32 MB limitu. **Náprava:** Nastavit timeouty, zakázat/validovat redirecty, vynutit TLS 1.2+ a kontrolovat limit před `resize`. | [src/plugins/mdview/remotefetch.cpp](file:///D:/Projects/tandemcommander/src/plugins/mdview/remotefetch.cpp#L24-L104) |
| **TC-SEC-050** | Low | `webhost` (`webhost.cpp`) | CWE-693 | Chybí CSP hlavička na dedicated workeru (`codeview/worker.js` podle CSP3 nedědí CSP rodičovského dokumentu), chybí `X-Content-Type-Options: nosniff`, `NavigationStarting:404` používá prefix-match `doc.html` (propustí `doc.html/foo` -> blank 403), chybí `put_AllowExternalDrop(FALSE)` a `FrameNavigationStarting`, `AssertLockdown` je jen `#ifdef _DEBUG`. **Náprava:** Posílat `kCspScripted` i pro `worker.js`, přidat `nosniff`, zpřísnit shodu URL, zaregistrovat `FrameNavigationStarting` + `AllowExternalDrop(FALSE)` a ověřovat kritická nastavení i v Release (fail closed). | [src/common/webhost/webhost.cpp](file:///D:/Projects/tandemcommander/src/common/webhost/webhost.cpp#L292-L404) |
| **TC-SEC-051** | Low | `codeview` (WebMessage) | CWE-20 | `CvParsePageMessage` parsuje JSON podřetězcem bez strukturálního sledování a `OnPageMessage` zapisuje až 4 MB do schránky (`copyText`) bez ověření, že host vyžádal `CM_EDIT_COPY`. **Náprava:** Vázat `copyText` na nedávný požadavek hostitele a použít jednoduchý jednoprůchodový JSON tokenizer. | [src/plugins/codeview/webglue.cpp](file:///D:/Projects/tandemcommander/src/plugins/codeview/webglue.cpp#L362-L512), [viewer.cpp](file:///D:/Projects/tandemcommander/src/plugins/codeview/viewer.cpp#L1126-L1132) |
| **TC-SEC-052** | Low | Portable Mode (`portstore`) | CWE-377, CWE-276 | `SessionDirW` (`%TEMP%\TandemCommander-portable-<hash>`) v přenosném režimu má deterministický název bez SID uživatele a dědí ACL z `%TEMP%` (kolize/únik cache na sdílených systémech s centrálním `%TEMP%`); portable `.exe` má identický `ProductName`/`OriginalFilename` jako instalovaná edice (ztěžuje rozlišení v AppLocker/WDAC). **Náprava:** Přidat hash SID do scope a vytvořit složku s owner+SYSTEM DACL (vzor feature 473). | [src/portstore.cpp](file:///D:/Projects/tandemcommander/src/portstore.cpp#L804-L842), [src/common/salportscope.h](file:///D:/Projects/tandemcommander/src/common/salportscope.h#L49-L109) |
| **TC-SEC-053** | Low | `reglib` (`regparse.cpp`) | CWE-476, CWE-125 | `SeparateStr` může vrátit `NULL` (dereference `!*s` na ř. 293); `ConvertIfNeeded:546` čte 36 `WCHAR` při `size >= 2` (heap OOB read na krátkých souborech); hodnota před hlavičkou `[Key]` předá `hKey == NULL`. **Náprava:** Kontrola `s == NULL`, `size >= sizeof(WCHAR) * 37` a `hKey != NULL`. | [src/reglib/src/regparse.cpp](file:///D:/Projects/tandemcommander/src/reglib/src/regparse.cpp#L291-L297), [regparse.cpp](file:///D:/Projects/tandemcommander/src/reglib/src/regparse.cpp#L546-L548) |
| **TC-SEC-054** | Low | Core (`salamdr1`, `salamdr3`, `salbatchtext`, `bugreprt`) | CWE-121, CWE-427, CWE-78, CWE-125 | (1) `MyRTCErrorFunc` alokuje `_alloca(numErrors)` v bajtech místo `numErrors * sizeof(int)`; (2) `StartNotepad` spouští holé `notepad.exe` s `bInheritHandles = TRUE`; (3) `SalGetTempFileName` seje 12bitovým `GetTickCount()`, spadá do `System32` bez `%TEMP%` a nemaskuje `randNum++` (`& 0xFFFF`); (4) `SalBatchValueRefused` neodmítá `\r`/`\n` (riziko při expanzi `$[VAR]` v `.bat`); (5) `GetModuleVersion` kontroluje jen `+4` místo `sizeof(VS_FIXEDFILEINFO)`. | [src/salamdr1.cpp](file:///D:/Projects/tandemcommander/src/salamdr1.cpp#L3527), [salamdr1.cpp](file:///D:/Projects/tandemcommander/src/salamdr1.cpp#L3629-L3633), [src/salamdr3.cpp](file:///D:/Projects/tandemcommander/src/salamdr3.cpp#L260-L308), [src/common/salbatchtext.h](file:///D:/Projects/tandemcommander/src/common/salbatchtext.h#L269-L280), [src/bugreprt.cpp](file:///D:/Projects/tandemcommander/src/bugreprt.cpp#L125-L139) |
| **TC-SEC-055** | Low | `gitclient` (hardening) | CWE-328, CWE-863 | `SalGitTrustHash` používá ne-kryptografický 32bitový FNV-1a; `SalGitIsProgramKey` neobsahuje `core.worktree`, `merge.guitool`, `diff.guitool`; `GcCloneDialog` spouští `git clone` s `-C parentDir` a `--recurse-submodules` ve výchozím stavu zapnutým. **Náprava:** Přepnout trust hash na SHA-256, doplnit 3 klíče do `SalGitIsProgramKey`, spouštět `clone` z `GcSystemFolder()` s `-c protocol.ext.allow=never`. | [src/common/salgitrules.h](file:///D:/Projects/tandemcommander/src/common/salgitrules.h#L236-L256), [salgitrules.h](file:///D:/Projects/tandemcommander/src/common/salgitrules.h#L333-L357), [src/plugins/gitclient/gcdialogs.cpp](file:///D:/Projects/tandemcommander/src/plugins/gitclient/gcdialogs.cpp#L572) |
| **TC-SEC-056** | Low | `tar` (LZW) | CWE-131, CWE-20 | `memset(PrefixTab, 0, 256)` nuluje jen 128 položek `unsigned short` místo `256 * sizeof(unsigned short)`; chybí kontrola `MaxBitsNumber < 9`. | [src/plugins/tar/compress/uncompress.cpp](file:///D:/Projects/tandemcommander/src/plugins/tar/compress/uncompress.cpp#L52), [uncompress.cpp](file:///D:/Projects/tandemcommander/src/plugins/tar/compress/uncompress.cpp#L93), [uncompress.cpp](file:///D:/Projects/tandemcommander/src/plugins/tar/compress/uncompress.cpp#L227) |
| **TC-SEC-057** | Low | Core (F3/F4 temp extrakce) | CWE-120 | Neověřené `memcpy(tmpPath, name, backSlash - name)` do pevného `char tmpPath[MAX_PATH]` u UTF-8 cest (riziko přetečení zásobníku při dlouhém `%TEMP%`). **Náprava:** Použít `U8_MAX_PATH` a kontrolu délky před `memcpy`. | [src/fileswn5.cpp](file:///D:/Projects/tandemcommander/src/fileswn5.cpp#L910-L913), [src/fileswn6.cpp](file:///D:/Projects/tandemcommander/src/fileswn6.cpp#L3775-L3778) |
| **TC-SEC-058** | Low | Core Crypto / Updater (drobné) | CWE-208, CWE-427 | Porovnání 10bajtových HMAC tagů v `pwdmngr.cpp:817, 990, 1015, 1057` používá `memcmp` místo konstantního času; `UpdiLaunch` (`updinstall.cpp:806`) předává adresář `Updates` jako CWD instalátoru místo `System32`. | [src/pwdmngr.cpp](file:///D:/Projects/tandemcommander/src/pwdmngr.cpp#L817), [src/updinstall.cpp](file:///D:/Projects/tandemcommander/src/updinstall.cpp#L806) |
| **TC-SEC-059** | Low | `tools/backlog-app` (drobné) | CWE-346, CWE-601 | Chat SSE cesta `/api/items/<slug>/chat/stream` chybí ve `STREAM_PATH` (`gate/rules.ts:33`, přeskakuje kontrolu `Origin`/`Sec-Fetch-Site`, kryto Bearer tokenem); `markdown.tsx:66` označuje protocol-relative `//evil.example` jako interní odkaz; `bootCodes` mapa bez horního limitu. | [tools/backlog-app/packages/server/src/gate/rules.ts](file:///D:/Projects/tandemcommander/tools/backlog-app/packages/server/src/gate/rules.ts#L33), [markdown.tsx](file:///D:/Projects/tandemcommander/tools/backlog-app/packages/web/src/components/markdown.tsx#L66-L73) |
| **TC-SEC-060** | Low | Build, Release & Inno Setup skripty | CWE-22, CWE-377, CWE-693, CWE-59 | (1) `tools/release/release.py:1382-1401` rozbaluje ZIP pro ověření bez kontroly `..` (Zip Slip) a neověřuje otisk podpisového certifikátu vůči `codesign.cfg`; (2) `build_setup.cmd:106` interpoluje `timestamp_url` (validované jen `^https?://`) z předvídatelného `%TEMP%\tc_signprofile.txt` do ISCC `/Stcsign=`; (3) `publish.ps1` nezakazuje kombinaci `-SkipSignatureCheck -Submit`; (4) `pr-msbuild.yml` testuje jen Debug buildy bez `Release|x64` a Python bezpečnostních kontrol; (5) `tandemcommander.iss:142-179` volá elevované `DeleteFile` bez kontroly reparse pointu. | [tools/release/release.py](file:///D:/Projects/tandemcommander/tools/release/release.py#L1376-L1402), [setup/build_setup.cmd](file:///D:/Projects/tandemcommander/setup/build_setup.cmd#L80-L113), [setup/tandemcommander.iss](file:///D:/Projects/tandemcommander/setup/tandemcommander.iss#L142-L188) |
| **TC-SEC-061** | Info | Neaktivní / repo hygiena | CWE-362, CWE-404, CWE-200 | (1) `mmviewer=off`: statický buffer a chybějící `fclose` v `exporthtml.cpp:278, 451`; (2) mrtvé vendored stromy (`fmt 10.1.1`, `unchm/chmlib 0.3`, `sfx7zip` LZMA 4.40); (3) v Gitu jsou omylem trackovány soubory `probe.obj` a `True` v kořeni repozitáře. | [src/plugins/mmviewer/exporthtml.cpp](file:///D:/Projects/tandemcommander/src/plugins/mmviewer/exporthtml.cpp#L278), `probe.obj`, `True` |

---

## 8. Inventář vendored závislostí a matice kompilátorových mitigací

### 8.1 Inventář všech vendored knihoven třetích stran

| Knihovna | Umístění | Zjištěná verze | Dodávána v Release x64? | Bezpečnostní hodnocení / CVE |
|---|---|---|---|---|
| **7-Zip (`7za`)** | `src/plugins/7zip/7za/` | **26.03** (2026-09-03) | **Ano** (`plugins/7zip/7za.dll`) | Aktuální, ověřena SHA-256 při importu. |
| **bzip2** | `src/common/dep/bzip2/` | **1.0.8** (2019-07-13) | **Ano** (`tandemcommander.exe`, `tar.spl`) | Aktuální; CVE-2019-12900 již opraveno (feature 471). |
| **libssh2** | `src/common/dep/libssh2/` | **1.11.1** (WinCNG backend) | **Ano** (`plugins/sftp/sftp.spl`) | Aktuální release (obsahuje Terrapin mitigaci `kex-strict`); kompilováno na `WarningLevel=Level1`. |
| **md4c** | `src/common/dep/md4c/` | **0.5.x** (2026 snapshot) | **Ano** (`plugins/mdview/mdview.spl`) | Aktuální; bez známých otevřených CVE. |
| **WebView2 SDK** | `src/common/dep/webview2/` | **1.0.4078.44** | **Ano** (`mdview.spl`, `codeview.spl`) | Aktuální; běhové prostředí spravuje Windows 11. |
| **Shiki + Oniguruma** | `src/plugins/codeview/web/shiki/` | **shiki 4.4.3**, **vscode-oniguruma 1.7.0** | **Ano** (`codeview.spl`) | Aktuální a pinované (`tools/codeview/pins.json`). |
| **libexif** | `src/plugins/pictview/exif/libexif/` | **~0.6.17–0.6.19** (2008–2009) | **Ano** (`plugins/pictview/exif.dll`) | **CRITICAL (`TC-SEC-006`):** 15+ známých CVE na přetečení paměti při parsování EXIF v obrázcích. |
| **zlib** | `src/common/dep/zlib/` | **1.2.11** (2017-01-15) | **Ano** (`tandemcommander.exe`) | **HIGH (`TC-SEC-021`):** Zranitelná na **CVE-2018-25032** a **CVE-2022-37434**. Upgradovat na 1.3.1+. |
| **SQLite** | `src/common/dep/sqlite/` | **3.28.0** (2019-04-16) | **Ano** (`utils/sqlite.dll`) | **HIGH (`TC-SEC-021`):** 30+ CVE (2019–2025) + kompilováno s **`/GS-`**. |
| **OpenSSL (hlavičky/ABI)** | `src/plugins/ftp/openssl/` | **1.0.1c** (2012-05-10) | **Ne** (uživatelské DLL) | **HIGH (`TC-SEC-023`):** Vyžaduje EOL OpenSSL 1.0.x; chybí zákaz SSLv2–TLS 1.1. |
| **PNGLite** | `src/common/dep/pnglite/` | **0.1.17** (2007) | **Ano** (`tandemcommander.exe`) | **MEDIUM (`TC-SEC-046`):** Opuštěno 2007; potvrzený heap overflow v `png_write_idats`. |
| **NanoSVG** | `src/common/dep/nanosvg/` | **2013–2014** | **Ano** (`tandemcommander.exe`, `gitclient.spl`) | **MEDIUM (`TC-SEC-046`):** Neudržováno (CVE-2022-45403, CVE-2023-29992); aktuálně jen interní ikony. |
| **Gladman AES / PBKDF2** | `src/common/dep/crypt/` | **2003-01-24** | **Ano** (`tandemcommander.exe`, `zip.spl`) | **MEDIUM (`TC-SEC-031`/`032`):** 1 000 iterací PBKDF2-SHA1, nenulovaný `kbuf`, T-table AES. |
| **Info-ZIP kodeky** | `src/plugins/zip/`, `tar/gzip/` | **UnZip 5.20–5.50** (1995–2002) | **Ano** (`zip.spl`, `tar.spl`) | **CRITICAL/MED (`TC-SEC-004`/`046`):** Zastaralý Unshrink bez kontrol mezí. |
| **EZB ISZ SDK** | `src/plugins/uniso/isz.cpp` | **2002–2006** | **Ano** (`uniso.spl`) | **HIGH (`TC-SEC-016`):** Neověřená 32bit násobení před `malloc`. |
| **LibTomCrypt** | `src/plugins/checksum/tomcrypt/` | **1.17** (2007) | **Ano** (jen `sha256.cpp`/`sha512.cpp`) | Nízké riziko (kompilovány pouze hashovací funkce SHA-2). |
| **MSVC C++ Runtime** | VS2022 redist | **v143** | **Ano** (app-local) | Podepsáno Microsoftem; PE ověřeno HEVA, ASLR, NX, CFG, GS, CET. |
| **LZMA SDK / CHMLIB / fmt / WIL** | `sfx7zip/`, `unchm/`, `dep/fmt/`, `dep/wil/` | `4.40` (2006) / `0.3` (2002) / `10.1.1` / fork | **Ne** (`off` / `Utils` / nepoužito) | `sfx7zip` a `chmlib` jsou vysoké riziko, pokud by byly zapnuty; `fmt` je nepoužívaný strom. |

### 8.2 Matice kompilátorových a linkerových mitigací (`Release x64` — ověřeno proti PE hlavičkám)

| Cíl / Komponenta | Dodáváno? | `/GS` | `/guard:cf` (CFG) | `/DYNAMICBASE` | `/HIGHENTROPYVA` | `/NXCOMPAT` | `/CETCOMPAT` | `/SDL` | `/Qspectre` | `/DEPENDENTLOADFLAG` |
|---|---|---|---|---|---|---|---|---|---|---|
| **Jádro (`tandemcommander.exe`)** | **Ano** | Ano | **Ano** | **Ano** | Implicit. (PE: Ano) | Implicit. (PE: Ano) | **NE** | **NE** | **NE** | **NE (`0x0`)** |
| **Standardní pluginy (22 `.spl`)** | **Ano** | Ano | **Ano** | **Ano** | Implicit. (PE: Ano) | Implicit. (PE: Ano) | **NE** | **NE** | **NE** | N/A (DLL) |
| **7-Zip (`7za.dll`)** | **Ano** | Ano | **Ano** | **Ano** | Implicit. (PE: Ano) | Implicit. (PE: Ano) | **NE** | **NE** | **NE** | N/A (DLL) |
| **PictView EXIF (`exif.dll`)** | **Ano** | Ano | **Ano** | **Ano** | Implicit. (PE: Ano) | Implicit. (PE: Ano) | **NE** | **NE** | **NE** | N/A (DLL) |
| **SQLite (`utils\sqlite.dll`)** | **Ano** | **NE (`/GS-`)** | **Ano** | **Ano** | Implicit. (PE: Ano) | Implicit. (PE: Ano) | **NE** | **NE** | **NE** | N/A (DLL) |
| **Git Askpass (`tcgitaskpass.exe`)** | **Ano** | Ano | **Ano** | **Ano** | Implicit. (PE: Ano) | Implicit. (PE: Ano) | **NE** | **ANO** | **NE** | **ANO (`0x800`)** |
| **FileComp Remote (`fcremote.exe`)** | **Ano** | **NE (`/GS-`)** | **NE** | **Ano** | Implicit. (PE: Ano) | Implicit. (PE: Ano) | **NE** | **NE** | **NE** | **NE** |
| **ShellExt (`salextx64/x86.dll`)** | Utils | **NE (`/GS-`)** | **Chybí (no CRT)** | **Ano** | Implicit. (x64) | Implicit. | **NE** | **NE** | **NE** | N/A (DLL) |
| **SalOpen (`salopen.exe`)** | Utils | **NE (`/GS-`)** | **Chybí (no CRT)** | **Ano** | Implicit. (x64) | Implicit. | **NE** | **NE** | **NE** | **NE** |
| **Sfx7zip & ZIP SelfExtr (x86)** | Utils / Sub | **NE (`/GS-`)** | **Chybí (no CRT)** | **NE** | N/A | Implicit. | **NE** | **NE** | **NE** | **NE** |

---
## 9. Verifikace `PRIVACY.md` a přehled ověřených pozitivních kontrol

Pro vyvážené zhodnocení je nezbytné zdůraznit silné obranné mechanismy, které byly během auditu přímo ověřeny ve zdrojovém kódu:

1. **Shoda se soukromím (`PRIVACY.md`):** Ověřeno, že aplikace neobsahuje žádnou telemetrii, analytiku ani skrytou síťovou komunikaci. Automatické síťové požadavky provádí výhradně volitelná kontrola aktualizací (`updcheck.cpp` / `updinstall.cpp` s pevným User-Agentem, bez cookies, bez autentizace a bez odesílání verze či ID stroje) a případný uživatelem zapnutý Git background fetch. Jedinou drobnou výhradou vůči textu `PRIVACY.md` je zakompilovaný dormantní OpenSSL 1.0.x loader v `ftp.spl` (`TC-SEC-023`).
2. **Architektura WebView2 (`webhost.cpp`, `mdview`, `codeview`):** Centralizovaný host bez `SetVirtualHostNameToFolderMapping` a bez `AddHostObjectToScript`, čisté spouštěcí argumenty Chromium, `mdview` se zcela vypnutým JavaScriptem, `codeview` vykreslující text výhradně přes `textContent`/`createTextNode` (žádné `innerHTML`/`eval`), `check_webview_settings.py` vynucující pravidla při každém buildu a nulový výskyt zastaralých ActiveX/MSHTML prohlížečů.
3. **Auto-updater (`updcheck.cpp`, `updinstall.cpp`, `salupdinstall.h`):** URL vydání i artefaktů jsou vždy skládány z přísně parsovaných numerických ID (nikdy nekopírovány z JSON), vynuceno TLS 1.2+, povoleny pouze 2 přesměrovávací domény GitHubu, ověřen SHA-256 digest + Authenticode + pinovaný podpisový certifikát + `ProductVersion` nad drženým file handlem děděným přes `PROC_THREAD_ATTRIBUTE_HANDLE_LIST` (eliminace TOCTOU mezi ověřením a spuštěním).
4. **Git Client — přihlašovací údaje a askpass IPC (`gccred.cpp`, `tcgitaskpass.cpp`, `gcprocess.cpp`):** Vzorová Windows bezpečnostní architektura — DPAPI šifrování s owner-only DACL, named pipe s `PIPE_REJECT_REMOTE_CLIENTS` + `FILE_FLAG_FIRST_PIPE_INSTANCE` + Mandatory Integrity Label SACL + vzájemným ověřením PID/SID/job objektu, `SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32)`, `/DEPENDENTLOADFLAG:0x800`, `/SDL`, scrubbing `GIT_CONFIG_*` proměnných a konzistentní používání `--end-of-options` / `--`.
5. **Bezpečnost v `7zip` a ochrana proti symlinkům:** `7zip` důsledně volá `SalArcCleanItemPath()` při listování i rozbalování a odmítá symlinky/hardlinky; v celém projektu nevytváří žádný archivní plugin `CreateSymbolicLinkW` ani `CreateHardLinkW`. Jádro používá fail-closed práci s reparse pointy (`salreparse.h`), atomické nahrazování souborů (`salsafereplace.h`) a `SalGenRandom` nad `BCryptGenRandom` (`salrandom.h`).
6. **Nedávná bezpečnostní vylepšení (features 263, 471, 472, 473, 474):** Uzamčení `.reg` importu výhradně na vlastní klíč konfigurace, aktualizace `bzip2` na 1.0.8, přesun víceuživatelských mutexů do SID-vázaného privátního jmenného prostoru (`salcfglock.h`), implementace `DisableRegistryTools` a přísná brána `tools/backlog-app` (`127.0.0.1`, Host/Origin/Bearer kontrola, `shell: false`, ACL nad `.git/tandem-backlog-app`).

---

## 10. Prioritizovaná implementační roadmapa náprav

| Fáze | Cíl | Dotčené nálezy | Klíčové kroky |
|---|---|---|---|
| **P0 — Okamžitě (před dalším vydáním)** | Uzavřít aktivní Critical chyby a okamžitá rizika dodavatelského řetězce | `TC-SEC-001` až `TC-SEC-006`, `TC-SEC-025`, `TC-SEC-027`, `TC-SEC-029` | Zapojit `SalArcCleanItemPath` do `zip` a `uncab` (+ ověřit containment); opravit meze v `uniso/dmg.cpp`, `zip/unshrink.cpp` a `undelete` (`ntfs.h`/`dataruns.h`/`fat.h`/`exfat.h`); upgradovat nebo nahradit `libexif` v `exif.dll`; ověřit SHA-256 + podpis `wingetcreate.exe`; validovat `url` v `backlog-app/main.ts` před `rundll32.exe`; přesunout `temp/deepl_key.txt` mimo repozitář a upravit ACL. |
| **P1 — Krátkodobě (další minor/patch release)** | Odstranit High chyby v síti, IPC, DLL loading, parserech a CI/CD | `TC-SEC-007` až `TC-SEC-023`, `TC-SEC-026`, `TC-SEC-028` | Sanitizovat `file.Name` v SFTP `ViewFile` i v `cache.cpp`; opravit case-sensitivity v `SalGitIsHookFile`; navázat `TrustHostKeyOnce` na `KeyB64`; blokovat CRLF/NUL v FTP; izolovat `CTaskList`/`SalShExtSharedMem` podle uživatele a IL + omezit `ItemsCount`; načítat `.slg` jako `LOAD_LIBRARY_AS_DATAFILE`, omezit `.spl` na instalační složku + podpis; přidat `SetDefaultDllDirectories`/`/DEPENDENTLOADFLAG`; zavést přenos MotW (`Zone.Identifier`); opravit parsery (`uniso/isz`, `tar` RPM/CPIO/ADS, `dbviewer`, `peviewer`, `regedt`); upgradovat `zlib` a `SQLite` + odstranit `/GS-`; přepnout `pr-comments-guard.yml` na `pull_request`, SHA-pinovat Actions a oddělit autonomní `loop.py` od podpisové stanice. |
| **P2 — Střednědobě (podniková připravenost a kryptografie)** | Posílit kryptografii, WebView2, build hardening a GPO politiky | `TC-SEC-030` až `TC-SEC-048` | Zavést DPAPI pro uložená hesla bez Master Passwordu + V2 KDF (PBKDF2-SHA256 / Argon2id) + `SecureZeroMemory` všude; ignorovat IP v FTP `PASV`; zavést HTML allowlist sanitizer + `O(N+R)` highlighter v `mdview`; doplnit `/CETCOMPAT`, `/ZH:SHA_256` a `/SDL`; opravit `GetLengthSid(*psidEveryone)`, `pack2.cpp`, `regedt` post-dialog TOCTOU, `pictview` WIC, `uniso` limity, `pnglite`; realizovat centrální `Software\Policies\Tandem Commander` a dokončit `CSystemPolicies`; zpřísnit ověřování podpisů v `sign_release.ps1` a `updinstall.cpp`. |
| **P3 — Průběžná údržba (defense-in-depth)** | Dočistit drobné okrajové chyby a technický dluh | `TC-SEC-049` až `TC-SEC-061` | Hardening `webhost.cpp` (worker CSP, `nosniff`, `FrameNavigationStarting`, `AllowExternalDrop`), `remotefetch.cpp`, `reglib`, `salbatchtext`, `gitclient` SHA-256 trust hash, `fileswn5/6.cpp`, `release.py`, odstranit mrtvé legacy projekty (`sfx7zip`, `setup/remove`, `fmt`, `probe.obj`, `True`). |

---

## 11. Celkový dojem z projektu

Když se člověk ponoří do téměř dvoutisícového C++ repozitáře s pětadvacetiletou historií, čeká obvykle směs obtížně udržovatelného legacy kódu, křehkého buildu a ad-hoc záplat. **Tandem Commander mě v tomto směru upřímně a velmi příjemně překvapil.**

Největší dojem na mě dělá **disciplína a inženýrská kultura**, se kterou je celý projekt vedený. Není to žádný nahodilý fork — od specifikací a smluv (`specs/`), přes systematickou historii změn (`FEATURE-HISTORY.md`), čistě oddělená hlavičková pravidla v `src/common/` krytá více než dvaceti tisíci unit testy (`saltests`), až po automatické build-time hlídače (`check_encoding.py`, `check_webview_settings.py`, `check_update_pin.py`, `check_portable_regsites.py`) je z každého koutu repozitáře vidět promyšlený řád. Obzvlášť oceňuji i způsob, jakým jsou navrženy moderní komponenty — architektura WebView2 v `webhost.cpp`, izolace Git askpassu v `tcgitaskpass.cpp`, verifikace aktualizací v `updinstall.cpp` i čerstvá práce na privátních namespace zámcích (473) a politikách (474) dosahují úrovně, kterou často nemají ani velké komerční desktopové aplikace. Stejně sympatická je otevřenost a férovost v `PRIVACY.md` — projekt si na nic nehraje, neposílá žádnou telemetrii a přesně popisuje, co dělá.

Zároveň ale tahle hloubková analýza přesně ukázala hlavní napětí celého projektu, které je pro modernizaci takto velkého dědictví typické: **vedle špičkově zabezpečených nových částí stále žijí staré, původní bloky z éry Open/Altap Salamanderu**, na které moderní bezpečnostní síto ještě nedosáhlo. Právě odtud pochází drtivá většina našich kritických a vysokých nálezů — zatímco `7zip` už používá vzorný `SalArcCleanItemPath()`, `zip` a `uncab` vedle něj zůstaly bez filtru `..`; zatímco `bzip2` se nedávno povýšilo na 1.0.8, `exif.dll` si tiše nese sedmnáct let starý `libexif`; a zatímco `tcgitaskpass.exe` má vzorné `/DEPENDENTLOADFLAG` i `/SDL`, hlavní `tandemcommander.exe` a staré parsery (`dmg`, `unshrink`, `undelete`, `rpm`, `dbf`, `peviewer`) na stejnou péči teprve čekají. Překvapivě zajímavé byly i drobné, ale reálné chyby v novějším kódu (jako zapomenutá sanitizace v SFTP `ViewFile`, case-sensitive porovnání Git hooků na Windows nebo nevázaný `TrustHostKeyOnce`), které krásně dokazují, jak velkou hodnotu má nezávislý bezpečnostní audit i nad velmi kvalitním procesem.

Celkově mám z Tandem Commanderu **skvělý pocit**: má jasnou vizi, silné technické základy, výjimečně čistou dokumentaci a zjevně autora, kterému záleží na detailech i bezpečnosti dat uživatelů. Pokud se podaří v nejbližších krocích vyčistit identifikované „ostrovy starého rizika“ (zejména Zip-Slip v `zip`/`uncab`, `libexif`, SFTP/Git/FTP okrajové chyby, `undelete`/`uniso` parsery, DLL search order + MotW a pár věcí v CI/toolingu), má Tandem Commander nakročeno stát se nejen důstojným nástupcem Altap Salamanderu, ale i **jedním z nejlépe zabezpečených a nejtransparentnějších souborových manažerů pro Windows vůbec**.
