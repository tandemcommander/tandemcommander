---
title: Captions, check box texts and column names of plug-ins are taken only in the code page
type: improvement
status: new
severity: 3
area: plugin-api
source: measure:527
who: agent
created: 2026-12-22
updated: 2026-12-22
verified: -
effort: M
feature: -
related: [plug-in-interface-does-not-say-that-column-names-are-code]
depends-on: []
reason: -
---

# Captions, check box texts and column names of plug-ins are taken only in the code page

## Problem

Feature 527 gave UTF-8 and UTF-16 variants to the services that return a text or a path. A smaller group of places where a plug-in hands a text of its own to the program still takes it only in the system code page: the titles of the file error and question dialogs, the check box and hint text of the message box, the caption of the wait window, the names and descriptions of panel columns and the text of an empty panel. Their dialogs and buttons loaded by the code-page `LoadStr` are the same case. With a language whose letters are not in the code page of the computer (for example Russian texts on a Czech Windows) these texts show `?`.

## Evidence

At bb074222f, `src/plugins/shared/`, the comment `// encoding:` at each: `spl_gen.h` `MSGBOXEX_PARAMS::CheckBoxText`, `DialogError` and `DialogQuestion` (`title`), `CreateSafeWaitWindow` (`caption`), `LoadStr`; `spl_com.h` `CColumn` (`Name`, `Description`), `InsertColumn`, `SetColumnName`; `spl_fs.h` `GetNoItemsInPanelText`. Seen by the window probe of feature 527 with patched languages (`specs/527-plugin-utf8-services/probe/result_gui_after.txt`): the title `Fil? C?mparat?r C?nfigurati?n`, the labels `Targ?t path:`, `L?w?r cas?` keep a `?` where the texts of the new services are right. All eight shipped languages fit the code page of their own Windows, so a user sees it only with a language foreign to the system.

## Expected

Each place takes UTF-8 as well (a new method, or UTF-8 recognised and other text read as code page, as `Text` and `Caption` of the message box already are), older plug-ins keep working, and the shipped plug-ins hand over `LoadStrU8` texts; the window probe of feature 527 shows no `?` in them.

## Log

- 2026-12-22 — created (source measure:527)
