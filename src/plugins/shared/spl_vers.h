// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

//****************************************************************************
//
// Copyright (c) 2023 Open Salamander Authors
//
// This is a part of the Open Salamander SDK library.
//
//****************************************************************************

// WARNING: cannot be replaced by "#pragma once" because it is included from .rc file and it seems resource compiler does not support "#pragma once"
#ifndef __SPL_VERS_H
#define __SPL_VERS_H

#if defined(APSTUDIO_INVOKED) && !defined(APSTUDIO_READONLY_SYMBOLS)
#error this file is not editable by Microsoft Visual C++
#endif //defined(APSTUDIO_INVOKED) && !defined(APSTUDIO_READONLY_SYMBOLS)

// conversion macros num->str
#define VERSINFO_xstr(s) VERSINFO_str(s)
#define VERSINFO_str(s) #s

// Copyright holder for everything authored in this project. The year-split rule
// (feature 032): years up to 2026 stay credited to "Open Salamander Authors",
// 2026 onward to the holder below. Defined here -- the one header every
// versinfo.rh2 and every standalone .rc carrying a notice already includes --
// so the holder changes in a single edit instead of in ~35 string literals.
// Always concatenate, never spell the name out: "... , © 2026 " VERSINFO_HOLDER_TANDEM
#define VERSINFO_HOLDER_TANDEM "Pavel Stupka"

// Tandem Commander versioning (feature 032): semantic version MAJOR.MINORA.MINORB,
// always three components ("0.1.0"), unlike the historical Salamander scheme
// where MINORB were hundredths appended without a dot (2.53) and a zero was dropped (5.0).
// Since feature 343 the numbers follow Semantic Versioning MAJOR.MINOR.PATCH (the rule:
// backlog/RELEASE.md, "Version numbering"); the configuration root does not depend on them.
#define VERSINFO_SALAMANDER_MAJOR 0
#define VERSINFO_SALAMANDER_MINORA 8
#define VERSINFO_SALAMANDER_MINORB 0

#define VERSINFO_SALAMANDER_VERSION VERSINFO_xstr(VERSINFO_SALAMANDER_MAJOR) "." VERSINFO_xstr(VERSINFO_SALAMANDER_MINORA) "." VERSINFO_xstr(VERSINFO_SALAMANDER_MINORB) VERSINFO_BETAVERSION_TXT
// the crash report name's version tag: dotted (feature 343) - digits run together are ambiguous
// once a component has two digits (0.1.10 and 0.11.0 both gave "0110")
#define VERSINFO_SAL_SHORT_VERSION VERSINFO_xstr(VERSINFO_SALAMANDER_MAJOR) "." VERSINFO_xstr(VERSINFO_SALAMANDER_MINORA) "." VERSINFO_xstr(VERSINFO_SALAMANDER_MINORB) VERSINFO_BETAVERSIONSHORT_TXT

#ifdef VERSINFO_MAJOR      // je definovane jen pokud se pouziva z pluginu
#if (VERSINFO_MINORB == 0) // nulu na setinach nepiseme 2.50 -> 2.5
#define VERSINFO_VERSION VERSINFO_xstr(VERSINFO_MAJOR) "." VERSINFO_xstr(VERSINFO_MINORA) VERSINFO_BETAVERSION_TXT
#define VERSINFO_VERSION_NO_PLATFORM VERSINFO_xstr(VERSINFO_MAJOR) "." VERSINFO_xstr(VERSINFO_MINORA) VERSINFO_BETAVERSION_TXT_NO_PLATFORM
#else
#define VERSINFO_VERSION VERSINFO_xstr(VERSINFO_MAJOR) "." VERSINFO_xstr(VERSINFO_MINORA) VERSINFO_xstr(VERSINFO_MINORB) VERSINFO_BETAVERSION_TXT
#define VERSINFO_VERSION_NO_PLATFORM VERSINFO_xstr(VERSINFO_MAJOR) "." VERSINFO_xstr(VERSINFO_MINORA) VERSINFO_xstr(VERSINFO_MINORB) VERSINFO_BETAVERSION_TXT_NO_PLATFORM
#endif
#endif

#ifdef _WIN64
#define SAL_VER_PLATFORM "x64"
#else // _WIN64
#define SAL_VER_PLATFORM "x86"
#endif // _WIN64

// VERSINFO_BUILDNUMBER:
//
// Slouzi ke snadnemu odliseni verzi vsech modulu mezi jednotlivymi verzemi
// Salamandera (jde o posledni komponentu cisla verze vsech pluginu a
// Salamandera). Zvysovat s kazdou verzi (IB, DB, PB, beta, release nebo i
// jen testovaci verze poslana jednomu uzivateli). Prehled ruznych typu verzi
// je v souboru doc\versions.txt. Vzdy zavest komentar s popisem, ke ktere
// verzi Salamandera patri nove pouzite cislo buildu.
//
// Prehled pouzitych hodnot VERSINFO_BUILDNUMBER:
// 9 - 2.5 beta 9
// 10 - 2.5 beta 10
// 11 - 2.5 beta 11
// 13 - 2.5 RC1
// 14 - 2.5 RC2
// 15 - 2.5 RC3
// 0 - 2.5
// 16 - 2.51
// 18 - 2.52 beta 1
// 29 - 2.52 beta 2
// 32 - 2.52
// 49 - 2.53 beta 1
// 57 - 2.53 beta 2
// 63 - 2.53
// 69 - 2.54
// 91 - 3.0 beta 1
// 97 - 3.0 beta 2
// 108 - 3.0 beta 3
// 114 - 3.0 beta 4
// 120 - 3.0
// 126 - 3.01
// 132 - 3.02
// 138 - 3.03
// 144 - 3.04
// 150 - 3.05
// 156 - 3.06
// 165 - 3.07
// 174 - 3.08
// 175 - 3.08 (SDK)
// 176 - 3.08 (CB176)
// 177 - 4.0 beta 1 (DB177)
// 178 - 4.0 beta 1 (CB178)
// 179 - 4.0 beta 1 (IB179)
// 180 - 4.0
// 181 - 4.0 (SDK)
// 182 - 4.0 (CB182)
// 183 - 5.0
// 184 - 5.0 development (UTF-8 names + long paths, feature 004);
//       carried over unchanged into Tandem Commander 0.1.0 (feature 032 rebrand)
// 185 - Tandem Commander 0.1.1 (SFTP private-key authentication and plugin
//       stability, contextual UI translations - feature 051; see CHANGELOG.md)
// 186 - Tandem Commander 0.1.2 (pre-release stability & security review,
//       SFTP connect/config dialogs, product-wide contextual UI translations -
//       features 052-056; see CHANGELOG.md)
// 187 - Tandem Commander 0.1.3 (Altap Salamander settings migration utility,
//       cloud sync badges/file icons/auto-refresh in non-ASCII paths,
//       sync-in-progress badge, pre-release stabilization review -
//       features 057-060; see CHANGELOG.md)
// 188 - Tandem Commander 0.1.4 (instant thumbnails in large folders + EXIF
//       rotation, delete-to-Recycle-Bin and clipboard/text-copy fixes on
//       non-ASCII paths/names, Tortoise overlay badges at scaled DPI -
//       features 061-064; see CHANGELOG.md)
// 189 - Tandem Commander 0.1.5 (product-wide encoding review and fixes -
//       accented names in Compare Directories, the command line, external
//       archivers, cloud drive entries, shortcuts, Explorer drops, volume
//       information and the remaining dialogs; unpaired-surrogate names;
//       instant Markdown viewing - features 065-069; see CHANGELOG.md)
// 190 - Tandem Commander 0.1.6 (Code Viewer plugin - syntax-highlighted F3
//       viewer for 200+ formats in 12 colour schemes; configurable Command
//       Shell - PowerShell, Windows Terminal, Git Bash or a custom program;
//       winget distribution - features 070-072; see CHANGELOG.md)
// 191 - Tandem Commander 0.1.7 (installer fix: silent installation works
//       at last - the AI disclaimer page aborted every /VERYSILENT and
//       /SILENT setup since feature 050, and that is what blocked the
//       winget submission; the application itself is unchanged from 0.1.6
//       - feature 072; see CHANGELOG.md)
// 192 - Tandem Commander 0.1.8 (panel tabs: a browser-style tab strip above
//       each panel's Directory Line, on by default, tabs restored at
//       start-up, one Appearance checkbox turns it off - feature 078; the
//       Visual C++ runtime ships with the product and start-up no longer
//       patches kernel32 - feature 077; the salmon.exe crash reporter is
//       removed - feature 079; an installer's request to close is answered
//       without prompts and the program restarts after the update - feature
//       080; the Markdown viewer runs on the shared WebView2 host - feature
//       081; small hardening - feature 075; see CHANGELOG.md)
// 193 - Tandem Commander 0.1.9 (new version check at start-up and in Help,
//       on by default - feature 123; RAR archives read by the 7zip plugin
//       on the 7-Zip 26.03 engine - feature 087; external archivers started
//       directly, the MS-DOS archivers removed - feature 084; plugin
//       interface 107 and updates with viewer windows open - features 088,
//       118, 121; privacy fixes - features 085, 086, 090; names compared by
//       the file system's rule and text outside the code page in dialogs,
//       passwords and plugins - features 092-094, 100-104, 116, 117; long
//       paths and archive data-loss fixes - features 095-099, 103, 105-115,
//       119, 120; see CHANGELOG.md)
// 194 - Tandem Commander 0.1.10 (the problems reported on GitHub after 0.1.9:
//       texts and names outside the code page in the Registry Editor, in
//       messages of the core and of the plugins - features 124, 127, 129,
//       130; shares of a server listed for \\server - features 125, 187,
//       193; the start on Windows 7 / 8.0 - feature 126; a shortcut opens
//       its target - features 128, 181, 182, 194, 219; a batch of plugin
//       defects - feature 131; PictView's Update Thumbnail works and cannot
//       damage a picture - features 132, 135, 142; PictView print and rename
//       - features 152, 179, 200, 202; SFTP: a directory not read whole is
//       an error, a move moves directories, nothing is replaced without a
//       question, a lost connection stops the operation, the key exchange
//       and a refused view - features 133, 138-140, 217, 220; FTP texts,
//       the log and UTF-8 servers - features 134, 136, 157, 216, 224; names
//       are never cut - features 137, 141, 149-151, 160, 163, 178, 183, 184,
//       214, 215, 222, 223, 225, 228, 240, 241; data loss: archives through
//       a re-pointed drive letter - features 144-146, a file replaced in one
//       step - features 173, 175, 176, links followed by a delete or a
//       change - features 197, 211-213, another file's short name - features
//       199, 201-206, 221, case-sensitive folders - features 158, 195, 196,
//       198, 230-232; closing windows - features 143, 147; Undelete names -
//       feature 148; Archive Update warning, clearer refusals - features
//       153, 155; texts in every language, menus, typed text - features 154,
//       156, 159, 161, 166, 169, 172, 174, 180, 185, 186, 188, 236, 237; the
//       start from a folder of another script - features 170, 171; ZIP count
//       and delete speed - features 164, 165; Control Flow Guard - feature
//       167; Registry Editor's Find - features 189-192; Renamer - features
//       207-210; crash report - feature 218; User Menu and Find - features
//       226, 229, 234, 235; %...% in a folder name - feature 238;
//       see CHANGELOG.md)
// 195 - Tandem Commander 0.2.0 (quick search anywhere in a name and
//       without accents - features 244, 313; settings import from Altap
//       Salamander and Open Salamander, plugin interface 108 - feature 245;
//       settings under the version-free key Settings, SemVer versions -
//       feature 343; panel tabs page and browser-like keys - feature 312;
//       Markdown Viewer page width - feature 314; Code Viewer conversion
//       tables - feature 262; PictView Exif rotation - feature 267; network
//       drive names, icons and reconnection - features 246, 264; the way up
//       from a share root and the share list sign-in - features 284, 285;
//       Desktop view headers (GitHub) - feature 248; disc images: safe and
//       real names, deep trees, crafted NRG images, Unpack keeps an image
//       not extracted whole - features 322, 326-340; TAR, cpio and rpm:
//       PAX and GNU long names, hard links - features 306, 308-310, 321,
//       325; Registry Editor: moves and links that deleted keys, Find -
//       features 257, 278, 287, 292, 294, 296, 297; FTP uploads that
//       replaced files, names per server, long paths - features 269, 277,
//       288, 303, 323, 341; SFTP upload-only folders - features 258, 279;
//       names differing only in case - features 252, 261, 271, 273, 290;
//       links in Change Attributes and archives - features 249, 253, 272;
//       typed text refused, never cut - features 251, 270, 291, 298, 299,
//       311, 315; long names in archives, dialogs and the User Menu -
//       features 259, 260, 274-276, 280, 286, 304, 305; Pack and Unpack
//       names with spaces, dots and colons - features 316-319; ZIP replaced
//       in one step - feature 320; names outside the code page: drives,
//       labels, subst, masks, menus, Renamer - features 254, 256, 283, 289,
//       300, 301; damaged or foreign configuration - features 250, 263,
//       268; a file left as salNNN - feature 281; low-memory crashes -
//       features 293, 295; File Comparator close - feature 266; Undelete
//       warning - feature 324; see CHANGELOG.md)
// 196 - Tandem Commander 0.3.0 (the program updates itself: download,
//       check and install, the level in the new-version window, install at
//       once with a restart - features 420-422; Fluent 2 icons for the
//       program and its plug-ins - features 416, 417; panel tabs: rounded
//       look, move to the other panel, drag to the first place, Dark theme
//       layout, a switch that asks a question (GitHub) - features 404,
//       405, 413, 418; WSL: switch-back freeze, share list, Change Drive
//       items - features 372-374; clipboard check without waiting -
//       feature 375; quick search opens a folder without a flash - feature
//       376; Shift+F6 renames in place - feature 346; disc images: later
//       sessions kept by Unpack, damaged NRG, CloneCD, UDF, ISO 9660 and
//       Xbox images, Video CD Form 2 files, files of 4 GiB and more, UDF
//       2.50 from Windows - features 349-370, 377, 378, 400-403; TAR, cpio
//       and rpm: long names, names "." and ".." - features 393-396; CAB
//       unpaired surrogates - feature 381; archive folders typed in
//       another case - features 382, 383; ZIP through a symbolic link -
//       feature 399; FTP uploads and panels under several names, users and
//       ports, z/VM names - features 345, 347, 348, 384, 385, 410; Registry
//       Editor: long paths, View of text, HKCR moves, link loops - features
//       380, 387, 390, 391, 406; the Documents folder whole - feature 386;
//       Renamer and folder links - feature 388; long names in the User Menu
//       and Change Icon - feature 389; refused filter edit - feature 392;
//       hex Find and viewer Find text - features 397, 398; Find sort order
//       (GitHub) - feature 407; Markdown Viewer code copy (GitHub) -
//       feature 408; mask hints link (GitHub) - feature 409;
//       see CHANGELOG.md)
// 197 - Tandem Commander 0.4.0 (a portable edition: no installation,
//       settings next to the program, build.cmd portable / dist, plugin
//       interface 109 - feature 428; Dark theme: PictView and File
//       Comparator toolbars, status bar and chrome (GitHub) - feature 427;
//       a real Desktop drive item, Shell Folders, real folders of fld: as
//       disk paths (GitHub) - feature 425; Code Viewer and Markdown Viewer
//       per-monitor DPI aware (GitHub) - feature 424; square panel tabs by
//       default, Rounded kept - feature 423; see CHANGELOG.md)
// 198 - Tandem Commander 0.5.0 (the Git Client: a window for Git
//       repositories, a progress window with a safe Cancel, a New Tab
//       page, a safety audit, plugin interface 111 - features 449, 451,
//       452, 455; Git sign-in, a password store protected by Windows and
//       their audit - features 457, 458; the Git window always has a tab,
//       the sidebar's folds remembered, the progress window closed at once
//       on a clean success - features 459-461; the panel's Tree view
//       (Alt+1) - feature 454; the modern
//       Windows folder picker - feature 453; Code Viewer and Markdown Viewer
//       at once on a slow network, SmartScreen off (GitHub) - feature 450;
//       every licence text and notice in both packages - features 441, 456;
//       an installer with nothing to accept, unattended installation -
//       feature 447; no jump at start with panel tabs - feature 448; viewer
//       Find in a code page - feature 446; environment variables keep their
//       letters - feature 445; plug-in F-key hot keys - feature 444;
//       Registry Editor long keys, the portable check reads the plug-ins -
//       feature 443; update levels of an unpacked copy - feature 442;
//       PictView View Bitmap from Clipboard (GitHub) - feature 440; phones:
//       copy, move, delete, no hang (GitHub) - features 433, 434; Code Viewer
//       remembers its search term (GitHub), plugin interface 110 - feature
//       432; Rename in Place on the bottom bar (GitHub) - feature 431;
//       Markdown Viewer refresh (GitHub) - feature 430; see CHANGELOG.md)
// 199 - Tandem Commander 0.6.0 (Find's ignore list keeps a long folder path
//       whole - feature 469; long names in list edits and dialog fields
//       refused, never stored cut - feature 468; a new Master Password only
//       when every letter is kept - feature 467; a Git Client probe
//       independent of the tester's settings - feature 466; dialog texts
//       read whole or refused under every code page - feature 465; menus
//       whole and right under the Windows UTF-8 setting (GitHub) - feature
//       464; Git Client tabs: restored in order with the active one, New Tab
//       last, drag and drop with live movement - features 462, 463; see
//       CHANGELOG.md)
// 200 - Tandem Commander 0.6.1 (names in archives, images and deleted
//       items kept inside the target: .gz, tar, cpio, CAB, ZIP, an SFTP
//       file viewed, Undelete streams and items - features 477-479, 481,
//       491, 506; crafted archives and images no longer crash, hang or
//       corrupt memory: bzip2, DMG, old ZIP methods, .dbf, ISZ, Exif,
//       RPM and cpio, Undelete disk structures, Nero track tables -
//       features 471, 475, 480, 482, 484, 485, 488-490, 501; disc images:
//       kept after an incomplete unpack, Mac hard links, Nero audio track
//       names and index points, HFS+ files by their track, an image kept
//       when an earlier session is not listed - features 492, 499, 500,
//       502, 505, 509; SFTP: a double free, only the approved host key -
//       features 476, 487; named objects of the own account and session:
//       the start on a shared host, the list of running copies - features
//       473, 495; Registry Editor: the administrator's policy, a safe
//       Export, deep keys - features 474, 486, 494; Git Client: hook names
//       in any case, smooth progress, bounded command output, tags without
//       a message pushed, History of a background tab, Git LFS progress
//       and checkout - features 483, 503, 504, 507, 508, 510; Dark theme:
//       readable disabled menu items, PictView, one look across the
//       program, File Comparator's Colors page no longer crashes -
//       features 511-513; a first start without a language window -
//       feature 472; long panel filters - feature 498; viewers survive an
//       ended WebView2 helper - feature 497; see CHANGELOG.md)
// 201 - Tandem Commander 0.7.0 (no loss of data: the Recycle Bin and long
//       paths, names ending with a dot or a space, streams of a folder on a
//       move, Registry Editor keys - features 518, 523, 528, 539, 542, 545;
//       Simplified Chinese, Russian and Ukrainian, every text read and fitted,
//       the language list - features 549, 551; per-monitor scaling - feature
//       536; long paths in the core, the plug-ins, FTP and Batch Rename, plugin
//       interfaces 112 and 113 - features 516, 524, 525, 527-529; names and
//       texts outside the code page - features 517, 519-523, 526, 546; UTF-16
//       in the viewer, Find in any language - feature 530; SFTP: one-time
//       codes, saved passwords by Windows and AES-GCM, libssh2 fixes, keepalive
//       - features 531, 538, 541; Email by the default mail app - feature 544;
//       crashes: closing with an open menu or box, Disk Map, PictView -
//       features 514, 515, 537, 540; managed updates, no downgrade by the
//       installer - feature 534; zlib, SQLite, a security policy, release
//       hashes - features 532, 533, 535; a calmer Dark theme - feature 550; no
//       Help buttons, Change Directory - features 547, 548; see CHANGELOG.md)
// 202 - Tandem Commander 0.8.0 (no loss of data: Undelete after Retry, the
//       clean-up of a cancelled unpack, a server that stops answering -
//       feature 559; the Mark of the Web on unpacked files - features 554,
//       555, 557, 558; libraries only from known folders, CET and Spectre
//       protection, the list of third-party parts - feature 560; phones: a
//       large folder, F3, Enter, thumbnails, the next picture, plugin
//       interface 114 - features 562, 563; SFTP: encrypt-then-MAC - feature
//       564; Segoe UI and the text size of Windows - feature 570; no short
//       DOS names in commands of archivers, Short Name (8.3) - features 561,
//       567; the 7-Zip engine 26.06 - feature 553; Configuration: wider, no
//       flash in Dark - features 566, 569; dark titles of small windows -
//       feature 552; a message where there is no Tree view - feature 565; a
//       weekly CodeQL analysis - feature 568; a smaller icon in About; see
//       CHANGELOG.md)

// ! DULEZITE: nova cisla buildu je nutne zapsat do vetve "default", a pak
//             teprve do vedlejsi vetve (kompletni seznam je jen v "default" vetvi)
#define VERSINFO_BUILDNUMBER 202

// VERSINFO_BETAVERSION_TXT:
//
// Meni se s kazdym buildem, v pripade release verze bude VERSINFO_BETAVERSION_TXT="".
// Pokud vydavame specialni opravne beta verze typu 2.5 beta 9a, zvysime
// VERSINFO_BUILDNUMBER o jedna a dame VERSINFO_BETAVERSION_TXT==" beta 9a".
//
// VERSINFO_BETAVERSIONSHORT_TXT slouzi pro pojmenovani bug reportu, jde o co nejkratsi zapis

// priklady ("x86" je pro 32-bit verzi, "x64" pro 64-bit verzi, v nasledujicich prikladech jsou
// x86/x64 zamenne): " (x86)" (pro release verze), " beta 2 (x64)", " beta 2 (SDK x86)",
// " RC1 (x64)", " beta 2 (IB21 x86)", " beta 2 (DB21 x64)", " beta 2 (PB21 x86)"
#define VERSINFO_BETAVERSION_TXT " (" SAL_VER_PLATFORM ")"
#define VERSINFO_BETAVERSION_TXT_NO_PLATFORM "" // kopie radku vyse + smazat SAL_VER_PLATFORM + je-li zavorka prazdna, smazat ji + smazat nadbytecne mezery

// priklady (x86/x64 viz predchozi odstavec): "x86" (pro release verze), "B2x64", "B2SDKx86",
// "RC1x64", "B2IB21x86", "B2DB21x64", "B2PB21x86"
#define VERSINFO_BETAVERSIONSHORT_TXT SAL_VER_PLATFORM

// LAST_VERSION_OF_SALAMANDER:
//
// Podpora pro kontrolu aktualnosti verze Salamandera, kterou interni pluginy
// (distribuovane v jednom balicku se Salamanderem) provadi behem entry-pointu
// (SalamanderPluginEntry) viz metoda CSalamanderPluginEntryAbstract::GetVersion()
// (v spl_base.h). Slouzi hlavne pro jednoduchost: interni plugin muze volat
// jakoukoliv metodu z rozhrani Salamandera, protoze po kontrole na posledni
// verzi Salamandera ma jistotu, ze ji Salamander obsahuje (hrozi mu jen load
// do novejsi verze Salamandera, ktery tyto metody musi tez obsahovat).
//
// Pouziva se i opacne: aby mel interni plugin jistotu, ze mu Salamander bude
// volat vsechny metody (vcetne nejnovejsich), vraci tuto verzi, jako verzi,
// pro kterou byl plugin postaven (viz export pluginu SalamanderPluginGetReqVer).
//
// Pokud nektery plugin vraci z SalamanderPluginGetReqVer nizsi verzi nez
// LAST_VERSION_OF_SALAMANDER (pro zpetnou kompatibilitu se starsimi verzemi
// Salamandera), mel by pridat export SalamanderPluginGetSDKVer a vracet z nej
// LAST_VERSION_OF_SALAMANDER (verze SDK pouzita pro stavbu pluginu), aby mohl
// Salamander (napr. aktualni nebo novejsi) pouzivat i metody pluginu, ktere
// ve verzi vracene z SalamanderPluginGetReqVer jeste nebyly.
//
// Pri zmenach v rozhrani je potreba dodrzet postup uvedeny v doc\how_to_change.txt.
//
// Prehled pouzitych hodnot LAST_VERSION_OF_SALAMANDER:
//   1  - 1.6 beta 4 + 5
//   2  - 1.6 beta 6
//   3  - 1.6 beta 7
//   4  - 2.0
//   5  - 2.5 beta 1
//   6  - 2.5 beta 2
//   7  - 2.5 beta 3
//   8  - 2.5 beta 4
//   9  - 2.5 beta 5
//   10 - 2.5 beta 6
//   11 - 2.5 beta 7
//   12 - 2.5 beta 8
//   13 - 2.5 beta 9
//   14 - 2.5 beta 10
//   15 - 2.5 beta 10a
//   16 - 2.5 beta 11
//   17 - 2.5 beta 12 (jen interni, pustili jsme misto ni RC1)
//   18 - 2.5 RC1
//   19 - 2.5 RC2
//   20 - 2.5 RC3
//   21 - 2.5
//   22 - 2.51
//   23 - 2.52 beta 1 (POZOR: nekompatibilni SDK s predchozimi a dalsimi verzemi)
//   29 - 2.52 beta 2
//   31 - 2.52
//   39 - 2.53 beta 1 + 2.53 beta 1a
//   41 - 2.53 beta 2
//   43 - 2.53
//   45 - 2.54
//   54 - 3.0 beta 1
//   56 - 3.0 beta 2
//   60 - 3.0 beta 3
//   62 - 3.0 beta 4
//   64 - 3.0
//   66 - 3.01
//   68 - 3.02
//   70 - 3.03
//   72 - 3.04
//   74 - 3.05
//   76 - 3.06
//   79 - 3.07
//   81 - 3.08
// ! DULEZITE: vsechny verze z VC2008 musi byt < 100, vsechny verze z VC2019 musi byt >= 100,
//             nova cisla verzi je nutne zapsat do vetve "default", a pak
//             teprve do vedlejsi vetve (kompletni seznam je jen v "default" vetvi)
//   101 - 4.0 beta 1 (DB177)
//   102 - 4.0
//   103 - 5.0
//   104 - 5.0 build 184: UTF-8 names + long paths (ABI break in CFileData::NameLen,
//         see specs/004-long-paths-unicode/contracts/plugin-interface-vnext.md);
//         plugins built for <= 103 are refused at load, rebuild against this SDK,
//         third-party migration guide: doc\plugin-vnext-migration.md
//   105 - 0.1.0 build 184: theme services for plugin UI (feature 036): 6 methods
//         appended at the end of CSalamanderGeneralAbstract (IsDarkThemeActive,
//         GetThemeSysColor(Brush), ThemeApplyToDialog/ToTopLevel,
//         ThemeHandleCtlColor); pure vtable append - plugins built for 104
//         keep loading and running unchanged (they just stay light in Dark mode),
//         see specs/036-plugin-dark-theme/contracts/plugin-theme-api.md
//   106 - 0.1.0 build 184: dark mode stabilization (feature 049):
//         ThemeSubclassPropSheetFrame appended at the end of
//         CSalamanderGeneralAbstract (dark property-sheet frames for plugin
//         configuration dialogs); pure vtable append - plugins built for
//         104/105 keep loading and running unchanged, see
//         specs/049-dark-mode-stabilization/contracts/plugin-theme-api-v106.md
//   107 - 0.1.9 build 193 (feature 088): unattended close (an installer closes the
//         program through the Restart Manager, feature 080) made visible to
//         plugins - IsUnattendedClose and SetWindowClosesUnattended appended at
//         the end of CSalamanderGeneralAbstract; SAL_MAX_PATH_UTF8 defined in
//         spl_base.h and the buffer sizes of GetNextFileNameForViewer,
//         GetPreviousFileNameForViewer, SalSplitGeneralPath and
//         SalSplitWindowsPath documented as they have been since 104 (the
//         comments still said MAX_PATH). Pure vtable append - plugins built for
//         104-106 keep loading and running unchanged; for them the two viewer
//         file-name services deliver only names that fit MAX_PATH. See
//         specs/088-plugin-interface-107/contracts/plugin-api-v107.md
//   108 - 0.1.11 (feature 245): settings import from an older program (Altap
//         Salamander 2.5-4.0, Open Salamander 5.0) - SetPluginSettingsImport
//         appended at the end of CSalamanderPluginEntryAbstract, the classes
//         CPluginSettingsImportAbstract (implemented by a plugin) and
//         CSalamanderSettingsImportAbstract (implemented by the program) and the
//         SALIMPORT_* constants added. Pure vtable append - plugins built for
//         104-107 keep loading and running unchanged (the wizard offers their
//         settings only as a whole). See
//         specs/245-settings-import-salamander/contracts/plugin-api-v108.md
//   109 - after 0.3.0 (feature 428): the portable edition - IsPortableEdition,
//         GetUserDataFolderW (SALUSERDATA_WEBVIEW2, SALUSERDATA_LOCAL) and
//         GetInstanceScopeSuffix appended at the end of CSalamanderGeneralAbstract.
//         Pure vtable append - plugins built for 104-108 keep loading and running
//         unchanged (their configuration goes through the registry interface, which
//         the portable edition serves from its own store). See
//         specs/428-portable-build/contracts/plugin-api-109.md
//   110 - after 0.4.0 (feature 432): the viewer find state shared with plugin
//         viewers - GetViewerFindStateW and SetViewerFindStateW appended at the
//         end of CSalamanderGeneralAbstract, the SALVIEWERFIND_* constants added.
//         Pure vtable append - plugins built for 104-109 keep loading and running
//         unchanged. See specs/432-viewer-find-state/contracts/plugin-api-110.md
//   111 - after 0.4.0 (feature 449): ViewFileW, EditFileW, OpenCommandShellW,
//         CompareFilesW and GetIconSet appended at the end of
//         CSalamanderGeneralAbstract, the SAL_ICONSET_* constants added. Pure vtable
//         append - plugins built for 104-110 keep loading and running unchanged. See
//         specs/449-git-client-plugin/contracts/plugin-api-111.md
//   112 - after 0.6.1 (feature 527): UTF-8 and UTF-16 variants of the code-page
//         services appended at the end of CSalamanderGeneralAbstract
//         (GetTargetDirectoryU8, SafeGetOpenFileNameW, SafeGetSaveFileNameW,
//         PrintDiskSizeU8, PrintTimeLeftU8, ExpandPluralFilesDirsU8,
//         ExpandPluralBytesFilesDirsU8, EnumConversionTablesU8,
//         GetConversionTableU8, GetWindowsCodePageU8, RecognizeFileTypeU8,
//         EnumInstalledModulesU8, EnumSalamanderCommandsU8, GetSalamanderCommandU8,
//         GetGFNErrorTextU8, GetMenuItemHotKeyU8), GetLastErrorTextU8 at the end of
//         CSalamanderREGEXPSearchData, SetProgressU8 and SetProgress2U8 at the end of
//         CGUIProgressBarAbstract, SAL_SHORTTEXT_U8 added. The old services stay as
//         they are. Pure vtable append - plugins built for 104-111 keep loading and
//         running unchanged. See
//         specs/527-plugin-utf8-services/contracts/plugin-api-112.md
//   113 - after 0.6.1 (feature 528): paths longer than 259 bytes. A plug-in says
//         the size of the paths it works with - GetPathBufferSize at the end of
//         CPluginInterfaceForFSAbstract, GetArchivePathBufferSize at the end of
//         CPluginInterfaceForArchiverAbstract - and then gets methods that name the
//         size of their space (...Ex at the end of CPluginFSInterfaceAbstract and
//         CPluginInterfaceForFSAbstract). All of them have a body, so a plug-in that
//         is only rebuilt keeps the old limits. Pure vtable append - plugins built
//         for 104-112 keep loading and running unchanged. See
//         specs/528-plugin-long-paths/contracts/plugin-api-113.md
//   114 - after 0.7.0 (feature 562): thumbnails of the files of a plug-in's file
//         system - CanHaveThumbnail and LoadThumbnail at the end of
//         CPluginDataInterfaceAbstract. Both have a body, so a plug-in that is only
//         rebuilt shows icons as before. Pure vtable append - plugins built for
//         104-113 keep loading and running unchanged. See
//         specs/562-phone-view-thumbnails/contracts/plugin-api-114.md

#define LAST_VERSION_OF_SALAMANDER 114
#define REQUIRE_LAST_VERSION_OF_SALAMANDER "This plugin requires a newer version of Tandem Commander (" SAL_VER_PLATFORM "): plugin interface 114, first shipped in version 0.8.0."

#endif // __SPL_VERS_H
