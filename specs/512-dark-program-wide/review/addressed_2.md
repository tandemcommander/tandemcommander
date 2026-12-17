# Addressed report 2 - feature 512, the material of the fixed build (after2) and its gates

What changed since round 1 and how each finding was addressed is in `addressed_1.md` (per F-nn, with the
regression fixes of `ea5a9ab0` at its end). This report is about the material the checkers judge and the gates it
passed through before any check (maintainer rules 2, 4, 6 and the performance gate:
`review/maintainer-rules-content-first.md`).

## Material

| label | build | what |
|---|---|---|
| `probe/captures_before/` | HEAD0 `a3e853aa` | the screenshots the assessment (`reviewer_A/B/C.md`, `consolidated.md`) was made on |
| `probe/captures_before2/` | HEAD0 | the same windows captured again with the improved probes - the content and speed baseline |
| `probe/captures_after2/` | the fixed build (`ea5a9ab0`, built `build\tandemcommander\Debug_x64`) | the same probes, the same ids |

Every capture has `inventory/<id>__<theme>.tsv` (EnumChildWindows of the program's windows: level, class, id,
visible, text, rect) and a line in `inventory/perf.tsv` (median time of a synchronous repaint,
`RedrawWindow(... UPDATENOW)`). A capture's notes (`index.tsv` / `index_plugins.tsv`, column 7) say when the client
area was taken from the window DC because PrintWindow returned a stale frame on the hidden desktop.

Counts: core 162 Dark + 163 Default (10 NOT DRIVEN, as before2); plug-ins 479 index lines (17 NOT DRIVEN, as
before2). Registry restored identical after both runs.

## Gate `python probe/gate512.py before2 after2` -> `probe/captures_after2/gate.md`

787 pairs, every one with an inventory on both sides.

| gate | result | how it was settled |
|---|---|---|
| INVENTORY (a child window missing, hidden or with other text) | **0** | - |
| MISSING / NOT DRIVEN after, captured before | **0** / **0** | - |
| BLANK (edge density < 70 % of before2) | 4 | native plug-in popups in Default captured in the middle of their row-by-row paint; the `-surface` and `-wmprint` captures of the same popup are whole; HEAD0 gives the same partial first capture (`before` Code View, `plh0` MD View: the same edge counts). `fix-log.md`, *BLANK 4 of the after2 gate* |
| PERF (> +10 % and > 1 ms) | 88 | Dark core windows median +20 %, Default plug-in windows +15..+30 % (unchanged system paint) - the machine's load during that run. Proof run alternating HEAD0 / fixed / HEAD0 / fixed (Dark, 80 windows): fixed / HEAD0 = 0.88, the same build between two runs 0.75. Default core HEAD0 vs fixed back to back: 1.001. `fix-log.md`, *PERF gate of after2 and the alternating Dark runs* |

The per-pixel remaps in Dark paint paths, measured (`probe/remapbench/`): at most 0.3 ms per control in the Debug
build, 0.085 ms in Release (`fix-log.md`, *Cost of the per-pixel remaps*).

## Default theme

95 Default captures differ from before2. None is a code change, measured:
- keyboard-cue underlines and focus rectangles shown in after2: the session's last input was the keyboard (the
  maintainer works on the machine); HEAD0 shows the same under the same conditions (`captures_cueh0` vs
  `captures_cuefx`: 38 of 44 Configuration captures pixel-identical, the rest a stale OK / Cancel / Help strip,
  a size grip, a caret);
- the submenu arrow of a popup's last item (Edit > Advanced): the last BitBlt of the paint, present or missing by
  the moment of the capture on either build (HEAD0 `before2` Dark has it, `before` Dark does not);
- Edit > Paste enabled (clipboard), the internal viewer's caption (DWM), 1-unit ClearType shifts.
`fix-log.md`, *Material after2 - core*.

## Notes for the checkers

- Judge content first, with the inventories: a capture that looks blank or partial is compared with its
  `-surface` (window DC) sibling and with the inventory before it is called a regression or an artefact.
- `CHECK-config-*` rows "STILL glyphless" in `result_after2_core.txt` count accent-blue pixels; 341 / 686 on HEAD0,
  21 / 46 now - the accent is gone (F-09), the glyphs are there.
- F-32 (File Comparator right pane frame) and F-03's internal viewer row: judge from the window-DC (`-surface`)
  captures; a full-content PrintWindow keeps the light row there.
- Not driven (owed to a person): 150 % DPI (sheet tabs F-20, checkboxes, spins, viewer menus), spin hot state,
  push-button hover animation.
