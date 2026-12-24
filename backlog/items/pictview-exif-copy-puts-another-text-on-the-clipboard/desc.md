---
title: PictView Exif Copy puts another text on the clipboard than the list shows
type: bug
status: new
severity: 3
area: pictview
source: review:546
who: agent
created: 2026-12-24
updated: 2026-12-24
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# PictView Exif Copy puts another text on the clipboard than the list shows

## Problem

In the Exif window of PictView the list shows a value of the picture (author, description) as UTF-8 when it is UTF-8, but the button *Copy* reads the same bytes in the code page of Windows. A picture whose author is stored in UTF-8 shows the right name in the list and a garbled one after it is pasted. Before feature 546 the list was garbled the same way; the values of the Windows (XP) tags differed already.

## Evidence

At 84b65defb, `src/plugins/pictview/dialogs.cpp`: `case IDC_IMGEXIF_COPY` (line 1710) calls `CopyTextToClipboard` with `Items[...].Value`, whose comment says "as the list shows it"; the list is filled by `SalListViewSetItemTextU8` and, for the XP tags, through `ConvertUTF8ToUCS2` (around line 1410). Found by reading in review 2 of feature 546, not driven (no clipboard on the hidden desktop).

## Expected

*Copy* puts exactly the text of the list on the clipboard, for ordinary and for XP tags: UTF-8 when the value is UTF-8, else the code page.

## Log

- 2026-12-24 — created (source review:546)
