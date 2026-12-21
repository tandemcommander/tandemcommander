# Research - 517

## R1 Popup identity

- Decision: slot `#popup:<anchor>:<rank>`; anchor = `entry_id` of the first following row whose id is
  not 0 (or `end`), rank = number of earlier popups in the same section with the same anchor.
- Rationale: the `.slt` is flat (no nesting info), separators and context-menu roots (`POPUP ""`) are not
  exported. The anchor survives insertion or removal of other popups; when it changes the popup becomes a
  gap - never another popup's caption (conservative).
- Alternatives: ordinal position (moves captions after an insertion - rejected); English text (legacy
  files hold no English - impossible); path of popups (not recoverable from the flat file).

## R2 String identity

- Decision: match a STRINGTABLE row by `("STRINGTABLE", id)`; plan / output / `.origin` keys keep the
  template's `STRINGTABLE:<ordinal>:<id>`; provenance of a carried row is read with the legacy row's key.
- Rationale: string ids are unique per module (rc compiler); this removes the 084 re-key; `.origin`
  format and stop-rules §2.13 step 2 keys stay valid.
- Alternative: base id // 16 (084's script) - equivalent for matching but needs the bundle mapping;
  rejected as more complex.

## R3 `--redo-accelerators`

- Decision: the demotion moves into `match()` (parameter), applied to the provenance found through the
  legacy key; `load_origin` keeps only `--redo-machine`.
- Rationale: the old demotion computed template keys and would miss renumbered bundles.

## R4 The check

- Decision: `translate.menucheck`: per MENU section with 2+ popups, compare popup captions normalised
  (accelerator `&` removed, `&&` kept as `&`, casefold, stripped); a pair with equal translation and
  different normalised English is a finding. English from exported templates; missing template = exit 2.
  Same function used by the merge (exit 1 after writing) and by `build_langs.ps1` (build fails).
- Placement in the build: `build_langs.ps1` build mode exports a fresh template set into
  `<build>\tandemcommander\translator\menucheck-templates` (never the maintainer's templates folder)
  and runs the check over every registered language for the modules in scope.

## R5 Restoring the data

- Decision: one-off `probe/restore_popup_captions.py`: for all 11 language folders and the 5 modules,
  replace each popup row of a menu with 2+ popups by the `3945ecf7` caption at the same position
  (counts asserted equal; English verified equal then/now by reading the rc sources - recorded in
  fix-log), labelled `human`; an original equal to its English: the last popup keeps its current text
  and provenance, others become `english_fallback` (English text, state 0). It also migrates every
  `MENU:<n>:0` key of every `.origin` (single-popup menus keep their provenance under the new key).
  Then `translate.merge` (enabled languages, formal) translates the gaps; disabled languages keep
  English for them (no DeepL for off languages, 039).
