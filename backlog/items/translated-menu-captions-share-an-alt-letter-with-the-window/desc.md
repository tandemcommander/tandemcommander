---
title: Translated menu captions share an Alt letter with the window hosting the menu
type: bug
status: new
severity: 2
area: translations
source: review:517
who: agent
created: 2026-12-21
updated: 2026-12-21
verified: -
effort: S
feature: -
related: [translation-merge-accelerator-dedupe-treats-a-whole-menu-as]
depends-on: []
reason: -
---

# Translated menu captions share an Alt letter with the window hosting the menu

## Problem

In some translations, a menu-bar caption uses the same Alt letter as a control or accelerator of the
window that shows the menu. The control wins, and the menu caption's letter does nothing. The user
must use F10 or the arrows to reach that menu. English has no such clashes.

## Evidence

Found by review 4 of feature 517 (`specs/517-menu-popup-captions/fix-log.md`, *Review*), at ff384656:

- ZIP *Advanced self-extractor* dialog (`IDD_ADVANCEDSE`, DIALOG 146, with menu `IDM_SFXMENU`,
  MENU 400; loop `src/plugins/zip/dialogs2.cpp` `CAdvancedSEDialog`, `TranslateAccelerator` +
  `IsDialogMessage`, so control mnemonics win):
  - cs "&Soubor" vs "Zobrazit okno &souhrnu operace";
  - sk "&Súbor" vs "Zobraziť okno &súhrnu operácie";
  - de "&Datei" vs "Befehl ausführen oder &Dokument öffnen:";
  - de "&Anzeigen" vs "Benötigt &Administratorrechte";
  - es "&Fichero" vs "Sobreescribir &ficheros sin preguntar";
  - hu "&Fájl" vs "A &felhasználó módosíthatja a mappát";
  - hu "&Nézet" vs "Fő ö&nkitömörítő ablak rejtése";
  - nl "&Bestand" vs "&Beheerdersbevoegdheden vereist";
  - nl "&Tonen" vs "&Taal:".

  These are the original captions from 3945ecf7, which 517 restored. Before 517 every popup showed
  the last caption, so the menus could not be told apart at all.
- File Comparator (`src/plugins/filecomp/filecomp.rc` `IDA_ACCELS`, applied in `mainwnd.cpp`; Alt+D
  is `CM_CBACTIVATE`, Alt+J is `CM_NEXTDIFF`):
  - de "&Datei" (MENU 600) is restored by 517;
  - ro "A&jutor" is the same as on main.

## Expected

Each of these menu captions gets an Alt letter that is free in the window hosting the menu, pinned
per language in `translations/ui-overrides.json` (key `#<English>` under the module and language).
A check, or at least a recorded scan like review 4's, shows no menu-bar caption sharing a letter with
a control of the dialog that hosts it, or with the window's accelerator table, in any enabled language.

## Notes

- Severity 2: the commands stay reachable (F10, arrows); only a shortcut letter is lost.
- Related: `translation-merge-accelerator-dedupe-treats-a-whole-menu-as` (the dedupe works within a
  menu section and never sees the host dialog).

## Log

- 2026-12-21 — created (source review:517)
