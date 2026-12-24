---
title: Chinese, Russian and Ukrainian are complete, tested and switched on again
type: improvement
status: in-progress
severity: 4
area: translations
source: manual
who: agent
created: 2026-12-24
updated: 2026-12-24
verified: 2026-12-24 91f0775c1
effort: L
feature: 549
related: []
depends-on: []
reason: -
---

# Chinese, Russian and Ukrainian are complete, tested and switched on again

## Problem

Simplified Chinese, Russian and Ukrainian are `enabled = off` in `translations/languages.cfg`, so nobody can choose them. Feature 039 switched them off
because their letters were shown wrong in the menus. The cause is gone, but the languages have fallen behind the program in the meantime.

## Evidence

- `specs/039-language-build-policy/spec.md`: off until the rendering of the menus is fixed.
- Fixed since then: the menus by feature 464, the other texts of the core and of the 21 shipped plug-ins by feature 546. Its probe put a Cyrillic and a Chinese
  letter into the English modules and lost none; real modules of these three languages were not run.
- Counted at 13c1d0fb1 (lines of all files of a language, a rough measure): Czech 20,536 in 51 files, Russian 17,680 in 47, Chinese 17,680 in 47, Ukrainian
  16,992 in 41. `codeview` and `gitclient` are missing in all three; Ukrainian also lacks several plug-ins that are off in `plugins.cfg`.
- Their `origin`: Russian and Chinese `mixed`, Ukrainian `machine`.
- Texts longer than a buffer were found in these languages before: the PictView status bar (546, fixed), FTP `IDS_PROXYERRUSERPASSAUTHUNSUP` (546, shown up to
  a whole letter), see `specs/546-loadstr-ui-letters/fix-log.md`.
- DeepL, asked on 2026-12-24: 476,442 of 500,000 characters left. The gaps of the three languages should fit.
- Not measured: how many texts are missing, and how the dialogs look in these languages.

## Expected

- Every module that is built has all its texts in Chinese, Russian and Ukrainian: the gaps are filled by the project's translation tools (DeepL, two-stage refresh, pins in
  `translations/ui-overrides.json` where the machine is wrong), and the terms agree with the texts that people translated.
- The gaps are translated by DeepL; what its quota does not cover is translated three times, independently, by
  the run itself (Claude), `codex` and `agy`, and the best translation of each text is taken: right meaning in its place in the program, the terms of Windows and of
  the list of terms, natural wording, length. All three get the same input: the text, where it stands (menu, button, message) and the list of terms of the language;
  only texts of the program are sent out. They are asked in batches, several at a time. The chosen text passes the checks of a machine translation (placeholders,
  access keys, length). A helper at its limit or failing is left out for that batch and the run goes on with the others; the closing report says how many texts
  each source gave and which had fewer than three candidates. The quota running out never stops the run and leaves no English text behind without a record.
- The three languages are `enabled = on`; `build.cmd full` and `build.cmd full release` build them, and the language chooser offers them under their names.
- The program and each of the 21 shipped plug-ins are run in each of the three languages, under ANSI code page 1250 and 1252:
  menus, dialogs, messages, lists and
  status texts show their letters, with no `?` and no empty box; no text is cut or overlaps its neighbour, in both themes, at 100 % and at a higher scaling.
- Texts built with `%s` / `%d`, plural forms, access keys and shortcuts are right; no text overruns its buffer.
- Chinese uses a font that has its letters, also where the program chooses the font itself.
- What a language shows about its origin (not reviewed by people) stays true.
- What says how many languages ship is right everywhere (`README.md`, `CLAUDE.md`, the architecture documents, the installer where it lists languages).

## Decisions

- Simplified Chinese, Russian and Ukrainian are switched on again: the missing translations are filled by DeepL, the program and the 21 shipped plug-ins are gone through in each of them, and what is found is fixed in this item (2026-12-24)
- What DeepL does not cover is translated by Claude, codex and agy, always all three where possible, and the best translation is chosen (2026-12-24)
- A language that does not pass stays off, with the reason in the closing report; the others are switched on (2026-12-24)
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the same as every item planned with this batch (2026-12-24)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - the same as every item planned with this batch (2026-12-24)

## Log

- 2026-12-24 — created (source manual)
- 2026-12-24 — added to Decisions
- 2026-12-24 — moved to Next position 1
- 2026-12-24 — verified at 91f0775c1: measured at 91f0775c1: the three are enabled = off; 1,369 / 1,369 / 1,394 texts missing (57,214 / 57,214 / 57,597 characters)
- 2026-12-24 — run started, feature 549
