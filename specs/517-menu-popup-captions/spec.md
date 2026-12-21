# Feature Specification: Translated menus keep a caption per popup; string bundles need no re-key

**Feature Branch**: `517-menu-popup-captions`
**Created**: 2026-12-21
**Status**: Draft
**Input**: Backlog item `translated-menus-show-the-last-caption-on-every-popup` (Translation merge: menus get the last caption, bundles need a re-key), with the merged item `translate-merge-bundle-rekey`. From backlog item translated-menus-show-the-last-caption-on-every-popup.

## Clarifications

### Maintainer decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20) - not followed (procedure): a decision about how a run works is not followed by SKILL.md step 3.0; the same counts apply to this run anyway through the batch instructions of 2026-12-20 (CLAUDE.local.md)

### Session 2026-12-21

- Q: How is a popup identified across merges, when popups carry no id? → A: by its *anchor* - the id of the first command row that follows it in the menu - plus its rank among the popups that share that anchor (an outer popup and a submenu that opens it share the anchor; the outer one comes first). A popup inserted or removed elsewhere in the menu does not move the others; a popup whose first command changed becomes a gap (translated again) rather than receiving another popup's caption. A popup with no command after it uses the anchor "end". (autonomous run: conservative - the item's Approach allows "position in the menu or path of popups"; a pure position would hand a caption to the wrong popup after an insertion, the anchor never does)
- Q: How is a string-table row identified? → A: by its string id alone - a string id is unique in a module - so the section ordinal of its bundle no longer matters for matching; the provenance sidecar (`.origin`) keeps its key format and is read through the key the legacy row had, so a renumbered bundle keeps its provenance. (autonomous run: item - "by the id itself")
- Q: Where does the "translated menu repeats a caption that differs in English" check run? → A: in three places that share one rule: the merge (a finding makes it exit 1 after writing, so a pin can fix it), a stand-alone command over the committed translations of every registered language (also disabled ones), and the build of the language modules (`build_langs`), which fails on a finding. Captions are compared without their accelerator marker and case-insensitively. (autonomous run: item - "a check fails"; the build is where committed translations are consumed)
- Q: How are the damaged captions restored? → A: from `3945ecf7`, popup by popup in order, only where the English caption is the same then and now (it is in all 6 menus). An original that differs from its English is restored as a human translation. An original equal to its English is not a translation (the merge's own rule): the last popup keeps its current text (which is the translation of exactly that popup), every other such popup becomes a gap that the merge translates for an enabled language, and stays English (untranslated) for a disabled one - no DeepL characters are spent on a language that does not ship (039). (autonomous run: item Approach + rule 039)
- Q: Do disabled languages (russian, ukrainian, chinesesimplified) get repaired? → A: yes, their captions are restored from `3945ecf7` the same way and the stand-alone check covers them; only machine translation is not run for them. (autonomous run: item - "check every language, also those that are off")
- Q: Where does the stand-alone check get the English captions it compares against, and what if they are missing? → A: from the English templates exported from the build (`--templates`, default the build's template folder; the language-module build exports a fresh set itself); a module whose template is missing is an error (exit 2), never a pass. (autonomous run: conservative - fails closed)
- Q: What happens to the old shared popup key in `.origin` sidecars (`MENU:n:0`)? → A: it is dropped when the merge rewrites the sidecar; each popup gets its own key `MENU:<n>:#popup:<anchor>:<rank>`. The documentation that said a changed popup text cannot be targeted by an `.origin` key (stop-rules §2.13 step 2) is updated. (autonomous run: conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Translated menus can be told apart (Priority: P1)

A user running Tandem Commander in Czech (or any other translation) opens the internal viewer, File Comparator, Disk Map, the FTP log window or its script editor, or the ZIP self-extractor window. Each menu in the menu bar carries its own name ("Soubor", "Úpravy", "Zobrazení", "Nastavení", "Nápověda"), not "Nápověda" five times.

**Why this priority**: it is the visible defect; with identical captions the menus cannot be found.

**Independent Test**: export the built language modules back to text and read the popup captions of the 6 menus in every language; open the File Comparator in Czech.

**Acceptance Scenarios**:

1. **Given** the Czech language module, **When** the internal viewer opens, **Then** its 7 popups read "Soubor", "Jiné soubory", "Upravit", "Najít", "Zobrazit", "Možnosti", "Nápověda" (with their accelerators).
2. **Given** any of the 8 shipped translations, **When** any of the 6 affected menus is shown, **Then** no two popups whose English captions differ carry the same caption.
3. **Given** a disabled translation (russian, ukrainian, chinesesimplified), **When** its committed text is checked, **Then** its popups carry their original captions too.

---

### User Story 2 - The merge keeps them on every later run (Priority: P1)

A maintainer (or a run) refreshes a module's translations with the merge tool after adding a string. The popup captions stay as they are; the merge does not collapse them again.

**Why this priority**: without it the next refresh undoes the repair.

**Independent Test**: unit tests of the matcher on a fixture menu with several popups; a dry run of the merge over the repaired translations reports no popup gaps and a real merge leaves the popup rows unchanged.

**Acceptance Scenarios**:

1. **Given** a translated menu with distinct popup captions, **When** the merge runs, **Then** every popup keeps its own caption and its provenance.
2. **Given** a new popup inserted into an English menu, **When** the merge runs, **Then** only the new popup is a gap and every other popup keeps its caption.
3. **Given** the old matcher (negative control), **When** the same tests run, **Then** they fail.

---

### User Story 3 - A repeated caption is caught (Priority: P2)

Should a translated menu ever repeat one caption on popups whose English captions differ, the merge reports it and fails, the stand-alone check fails, and building the language modules fails, naming the language, module, menu and captions.

**Independent Test**: run the check on a fixture with a repeated caption (fails) and on the repaired translations (passes); run it on the translations of HEAD before the fix (fails for 66 menus).

**Acceptance Scenarios**:

1. **Given** a translated menu with two popups "&Nápověda" whose English is "&File" and "&Help", **When** the check runs, **Then** it fails and names them.
2. **Given** two popups with the same English caption and the same translation, **When** the check runs, **Then** it passes.

---

### User Story 4 - Removing a string bundle needs no manual re-key (Priority: P2)

A feature removes all strings of one 16-id bundle. The merge's dry run then reports only the genuinely new strings as gaps; the strings of the later bundles, whose section number shifted, keep their translations and their provenance.

**Independent Test**: unit test on a fixture whose template lacks a bundle the legacy file still has: zero gaps for the displaced rows, provenance carried, the removed rows reported as discarded. The old matcher fails it.

**Acceptance Scenarios**:

1. **Given** a legacy translation with bundles A, B, C and a template with A, C (C now has a lower section number), **When** the merge matches, **Then** every row of C is carried with its translation and its machine/human provenance, and B's rows are discarded.

### Edge Cases

- A popup immediately followed by a submenu popup (nested): both share the anchor; the rank separates them.
- A popup at the very end of a menu with no command after it: anchor "end".
- The same command id appearing after two different popups: the rank separates them.
- A popup whose English caption changed: treated like any changed English entry today (kept by id-equivalent identity; changing it is the existing `english_fallback` workflow, now addressable by the popup's own `.origin` key).
- A context menu's root popup (`POPUP ""`) is not exported by the Translator, so it is not a row.
- A menu where two popups legitimately have the same English caption: not reported.
- Overrides keyed `#<English text>` still match popups by their English text.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The merge MUST identify each menu popup by its own identity (anchor + rank, see Clarifications) in matching, in carrying a translation over, in gap detection and in the provenance sidecar - never by the shared id 0.
- **FR-002**: The merge MUST identify a string-table row by its string id, independent of the ordinal of its section; provenance MUST be read through the legacy row's own sidecar key so that a renumbered bundle keeps it; rows of a removed bundle are discarded.
- **FR-003**: The repaired translations MUST give every popup of the 6 affected menus (salamand 6010, filecomp 600, diskmap 109, ftp 1105 and 1109, zip 400) its own caption in all 8 enabled languages, restored from `3945ecf7` where it was a real translation and machine-translated (formal register) where the original was untranslated English; disabled languages get the restored originals without machine translation.
- **FR-004**: A check MUST fail when a translated menu gives two popups the same caption (ignoring the accelerator marker and case) while their English captions differ; it MUST run in the merge, as a stand-alone command over every registered language, and in the language-module build. The English captions come from the exported English templates; a missing template is an error, never a pass.
- **FR-005**: The built language modules MUST carry the restored captions (verified by exporting the built modules, not only by reading the committed text).
- **FR-006**: Everything else in the committed translations MUST stay as it is, apart from the layout drift the merge always produces (stop-rules §2.13); no human or machine text of any other entry changes.
- **FR-007**: The documentation of the translation tool and of the refresh procedure MUST describe the popup key and that a bundle removal needs no re-key; the standing rule of 084 ("removing whole bundles needs a re-key first") MUST be corrected.

### Key Entities

- **Popup identity**: menu section number, anchor (the id of the first command after the popup, or "end"), rank among popups with the same anchor.
- **String identity**: the string id within a module.
- **Provenance sidecar** (`.origin`): per entry `human` / `machine` / `english_fallback` / `skip`, keyed `<KIND>:<section>:<slot>`.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: 0 of the 66 menus (6 menus x 11 language folders) repeat a caption on popups with different English captions, measured on the committed text; 0 of the 48 in the built modules of the 8 shipped languages (before: 66 and 48).
- **SC-002**: A second merge over the repaired translations changes 0 popup rows and reports 0 popup gaps.
- **SC-003**: On a fixture where one bundle is removed, the matcher reports 0 gaps for the displaced rows (the old matcher: all of them).
- **SC-004**: The check fails on the translations of HEAD before the fix and passes after it.

## Assumptions

- Assumption (autonomous run): the English captions of the 6 menus are identical at `3945ecf7` and HEAD (measured), so restoring by popup order is exact.
- Assumption (autonomous run): string ids are unique within a module (the resource compiler enforces it); the matcher still keeps the first row if a file ever repeats one.
- Assumption (autonomous run): the user-visible check in the running program (opening a translated window) is owed to a person as a release-checklist line; the run proves the result on the built modules.
- The related item `translate-merge-keeps-a-stale-machine-translation-when-the` (a changed English keeps its old machine text) is not part of this feature.
