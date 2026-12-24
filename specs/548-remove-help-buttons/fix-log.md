# Fix log: 548 no Help buttons and commands without a manual

Backlog item `help-buttons-lead-nowhere-because-no-manual-is-shipped`. Old build = 13c1d0fb1 (kept outside the repository while the
run lasted).

## Measurement before

`probe/help548_probe.ps1` on the old build (`probe/result_before.txt`): 41 rows FAIL. Every Help button of the opened dialogs, F1 in
each of them, F1 in the internal viewer, PictView, DB Viewer and File Comparator, and the commands 2210 - 2213 open the box *Help Error: Unable to find
help file*. A stored tool bar with 52 and 53 shows both buttons and stores them again. `tools/check_help_ways.py` over the old
sources: 344 places. Compiled dialogs in all shipped languages: 909 with a Help button.

## Decisions

- The maintainer's decisions 1 and 2 are followed; 3 is about the procedure (the limits of the batch say the same).
- The plug-in interface keeps every member (`contracts/help-services.md`); a call without a help file answers FALSE without a box. A
  plug-in that installs its own help file in `help\<language>` opens it as before.
- FTP, *it is not secure* next to the password (dialogs 560 and 920): the words are a warning, so they stay, as a plain text.
- The tool bar: 52 and 53 are retired entries, as older ones are. The stored text is not rewritten at the start; the numbers leave it
  when the bar is stored again.
- The labels *Help* / *CtxHelp* of the bar of function keys have not been shown since 019: nothing to change.

## Measurement after

| What | Result |
|---|---|
| probe, English (`result_after.txt`), Czech dark (`result_after_czech_dark.txt`), German (`result_after_german.txt`) | each PASS 65, FAIL 0, NOT DRIVEN 7; the registry restored and compared |
| NOT DRIVEN | 7002, 7006, 7008, 7013, 7022 - 7024: these plug-ins have no configuration window |
| `probe/dlgdiff548.py` old tree / new tree (`result_dlgdiff.txt`) | 154 modules, 2,315 dialogs: 909 lost only the Help button, 57 intended differences (listed in the script), 0 findings |
| the same, old tree / old tree (negative control) | 909 findings |
| plug-ins of the old build under the new program (`result_oldplugins.txt`) | they load and work; their Help button and F1 open nothing. The FAIL rows are their button, which is in their own files |
| the same with a help file `<plug-in>.chm` in `help\english` (`result_oldplugins_chm.txt`) | the program gives the file to HTML Help, as before (the stand-in file, one of Windows, has no such topic: *Unable to launch HtmlHelp*) |
| switched-off plug-ins (automation, checkver, demomenu, demoplug, demoview, mmviewer, nethood) | compile |
| pictures of all windows, English light and Czech dark | looked at: rows even, no gap, nothing clipped (the EXIF window was not among them, review 2). Not stored: they show the maintainer's FTP bookmarks and folders |

F1 in the probe is WM_KEYDOWN, WM_KEYUP and WM_KEYF1 (0x4D), from which Windows makes WM_HELP as of the real key; the old build
answers it with the box, so the row can fail.

## Checks

`build.cmd full`: BUILD SUCCEEDED; `check_help_ways`: TOTAL 0, 21 marked places; `test_check_help_ways.py`: OK (each kind of place is
refused); encoding guard TOTAL 0; `check_iconset.py` 0 problems; `saltests`: 777626 checks, 0 failed.

## Translations

Modules salamand, 7zip, checksum, dbviewer, filecomp, ftp, pictview, regedt, renamer, undelete, zip in 8 languages: two-stage refresh.
Only entries of the Help buttons, menus and links went; two texts changed (`IDS_REGEXPHELP` of regedt, review 1, and `IDS_USRMNUTOOLONGCMDORARGS`, without its last sentence; the
translators' words are pinned). Pins with the note `_feature_548` in `translations/ui-overrides.json`: that text, `#&Help` (filecomp),
`#DPI%` (pictview, Spanish). DeepL got 240 characters. `translate.slt --verify`: byte-exact.

## Findings fixed on the way

1. **`translator.exe` did not compile from scratch since 546** (severity 5; the server's build was red): `src/common/winlib.cpp` called
   `SalDialogTitleFromTemplate`, which only the program has. Guarded by `INSIDE_SALAMANDER`. Built from scratch in an own folder; the
   198 language modules made by it are the same as those of the old tool, byte for byte (one differs by the sum of its changed `.slt`).
2. **A stale `translator.exe` hid it** (4): `src/vcxproj/build_langs.ps1` built the tool only when it was missing. It now asks MSBuild
   every time (0.5 s when nothing changed), fails the build with the errors, and makes a language module again when the tool is newer.
3. The compatibility-mode box spoke about the Help menu for something that is not there (2): sentence gone.
4. PictView: a layout call counted controls that no longer are there (3): counts corrected with the button.
5. *Make File List*: the link "line hints" was cut in Czech, Slovak, French, Spanish and Romanian (3; 41 units for up to 24 letters).
   It has the width of the other hint links (84) and the same right edge.
6. The pictures *HelpContents* and *WhatIsThis* of the icon sets had no user any more: removed, `check_iconset.py` 0 problems (83
   buttons with a picture, 93 + 93 files; the count in `saltests` too).
7. French: the command *Find Now* of the Find window was called *Sommaire de l'aide* (contents of the help) (3): *Rechercher maintenant*.

## Attempts

- Path-buffer check refused the build: the renamed function had its old name in `tools/path_buffers.tsv`. Corrected.
- Probe: the row BAR first read the value after the copies had ended without storing the bar; it now switches the bar off and on. The
  row *comparator* compared one file with itself; two files are selected now. The guard for a foreign copy ignores the portable
  edition, which has settings of its own, and watches during the whole run.

## Review

**Round 1** (independent agent, refute-first): one MUST.

- MUST (3): `IDS_REGEXPHELP` of the Registry Editor sent the user to "Tandem Commander documentation". The sentence is gone in the
  English text and in 8 languages; row *Texts* of `places.md`.
- SHOULD (3): the check did not see `WC_BUTTON`, `L"Help"`, a menu item *Help Contents*, a help file named in a text, a help function
  taken as a pointer or by its name, and texts that send to a manual. All are found now, each with a test.
- NOTE (2): one line on stderr of MSBuild could have hidden the error of the translator build in `build_langs.ps1`: guarded as in the
  menu check of the same file.
- NOTE (2): `src/tserver` (a developer's tool in no build of the product) does not build, before and after the feature. Left.
- NOTE (1): "toolbars, and helps" in the language dialog: sends nobody anywhere. Left.

**Second opinion** (`codex`, read-only; `agy` was at its limit). Checked in the code:

- the reason of a mark was taken from a string of the code and from an empty `/* help way: */` (4): only a comment with a reason counts
  now; a `CONTROL` with the id 9, `0x0070` and `CreateWindow` with a button *Help* are found (3). Tests added.
- "an incremental build keeps old language modules" and "a language or a plug-in that is off has old translations": true, and the rule
  of the project since 007 / 517 (`build.cmd full` makes the modules, a language that is switched on is refreshed). Not changed.
- Task List, *Refresh* and *Close* moved to the bottom of the column (2): meant so, *Close* ends with the list as *Help* did.

**Round 2** (independent agent, refute-first): one MUST of severity 3; nothing above it, so it is the last round.

- MUST (3): the EXIF window of PictView had a hole of one button between *Highlight* and *Copy*. *Highlight* is a check box drawn as a
  button (`BS_PUSHLIKE`), the script of the placement and the comparison saw only push buttons. Moved in the template and the 8
  translations. `dlgdiff548.py` now knows such controls and reports every even row that got a hole: 9 findings (one per language) before
  the correction, 0 after; the Database Viewer's *CSV Options* is a group of its own at the left (listed as intended).
- NOTE (1): the number of old places after the check was extended: 344. Corrected.
- NOTE (1): the text rule of the check may refuse a harmless sentence ("see ... may help"); a mark with a reason answers it. Left.
- Resizing of the Pack auto-configuration, the Registry Editor's Find, EXIF, DB Viewer *Fields* and others was driven by the reviewer: the
  distances stay. The FTP operation window was only read (it needs a server).
