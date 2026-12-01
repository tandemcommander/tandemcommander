# Closing report - 440-clipboard-bitmap-pictview
Backlog item: ctrl-shift-b-to-pictview - CTRL+SHIFT+B to PictView
Outcome: closed

## What changed

- `src/plugins/pictview/render1.cpp`: `CRendererWindow::PasteFromClipboard()` - the clipboard's
  `CF_BITMAP` (5 tries to open it, 20 ms apart) copied with `CopyImage` and opened through the
  capture / scan path `OpenFile(<Clipboard>, -1, hBmp)`; the clipboard is only read. A failure shows
  the existing "Could not open file <Clipboard>: <reason>" message and keeps the shown image.
  `CMD_PASTE` calls it; while a decode runs it is postponed (as `CMD_RELOAD`) and is on
  `ProgressProcedure`'s return list. `OpenFile`'s message moved unchanged into `ShowOpenError`.
  Flags `LoadCanceled` (a failed postponed paste reloads a load the engine canceled) and
  `PastePending` (no Exif turn of the decoded photo is posted behind a postponed paste)
  (`renderer.h`, `render2.cpp` `InitiatePageLoad`). Debug-only probe seam `TC_PROBE_PASTE_BITMAP`
  (`contracts/probe-seam.md`).
- `src/plugins/pictview/pictview.cpp`: the Edit menu's, the context menu's and the toolbar's Paste
  entries that feature 006 removed are back (existing strings, PictView's own toolbar strip).
- `src/plugins/pictview/wicengine.cpp`: comment on the stub `WicLoadFromClipboard` (no caller).
- No UI string, dialog or resource file changed: no `.slt` refresh.

## Measurements (before / after, commands)

- Before (HEAD c75c1737, by reading the chain key -> `CPlugins::HandleKeyDown` -> PictView's menu
  command -> viewer thread -> `CMD_PASTE` -> stub `WicLoadFromClipboard` = `PVC_UNSUP_FILE_TYPE`,
  ignored): an empty PictView window, no message. A probe may not write the clipboard; the hidden
  desktop cannot open it (error 5) and a private window station refused it as well.
- `powershell -File tools\run_on_hidden_desktop.ps1 ... pv440_probe.ps1`:
  - pre-440 `pictview.spl` (built from `main`'s sources): `paste-none` **FAIL** - no message, nothing
    (PASS 4 / FAIL 1 / NOT DRIVEN 1, `probe/result_before.txt`);
  - final: PASS 27 / FAIL 0 / NOT DRIVEN 1 (`probe/result_after_r6.txt`) - `paste-none` message and
    image kept, `paste-loading` no hang, `bad-file` message text unchanged, `seam-paste`
    `<Clipboard>` 200 x 100, `seam-turn-*` (Paste during an Exif-6 photo's decode at 8 delays)
    200 x 100, `seam-fail-*` (failing paste during the decode at 8 delays) photo kept, turned once;
  - negative controls: the turn skip disabled -> `seam-turn-50/100` FAIL (`<Clipboard> 100 x 200`,
    `probe/result_negctl_r5.txt`); review 6's control with the reload disabled ->
    `seam-fail-25..100` FAIL.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd` -> `BUILD SUCCEEDED` (Debug x64, `pictview.spl` 14:48:33); `.\build.cmd release`
  -> `BUILD SUCCEEDED` (Release `pictview.spl` 14:51:58: 0 hits for `TC_PROBE_PASTE_BITMAP`).
- saltests: not run - no change in the core or `src/common/`.
- Probes: `pv440_probe.ps1` 27 / 0 / 1; regressions `pv267_probe.ps1` 59 / 0 / 7 (twice, the second
  after the `LoadCanceled` change), `pv120_probe.ps1` 20 / 0 / 2 (run by the run and by review 3).
- clang-format: no new difference (18 pre-existing lines in `render1.cpp`, 10 in `pictview.cpp`).

## Reviews (findings and what was done)

Six refute-first reviews (fix-log *Review 1-6*):
1. MUST: Paste during a decode closed the image being decoded -> postponed; MUST: "Edit > Paste"
   did not exist -> the three entries restored, docs corrected.
2. MUST: the run's checklist rewrite garbled Czech text of other lines -> `main`'s file restored,
   lines appended only; the old garbling on `main` -> Inbox item.
3. SHOULD: a failed paste after a canceled load left the window blank -> guard (later shown dead).
4. SHOULD: review 3's guard never fired -> `LoadCanceled` flag.
5. MUST: the photo's Exif turn turned the pasted picture -> `PastePending`, proven with the new
   Debug seam rows and a failing negative control; SHOULD: the checklist line -> rewritten.
   The run continued after this third review with MUST findings - recorded in fix-log *Review 5*
   (each MUST new and fixable, none repeated; stop-rules §3 "a stop whose cause a different
   approach can remove is not a stop").
6. No MUST, no SHOULD; NOTE: more `seam-fail` delays -> done.

## Owed to a person (the lines added to the release checklist)

Two lines in `manual-checks-owed-before-the-next-release` *Steps* (feature 440): Ctrl+Shift+B with
a real screenshot (shown at its size, `<Clipboard>`, Save As, the clipboard still pastes
elsewhere); Paste in an open viewer by Edit > Paste, toolbar, context menu and Ctrl+V, grayed with
text only, Ctrl+V during a portrait phone photo's load, the Paste button in Default and Dark.
Also: answer and close GitHub issue #37 (draft in `specs/440-clipboard-bitmap-pictview/reply.md`);
add the CHANGELOG entry below (no `## [Unreleased]` section exists after the 0.4.0 release).

CHANGELOG entry (for the next version's section):

- **Ctrl+Shift+B (PictView's View Bitmap from Clipboard) opened an empty window** (feature 440) -
  it shows the picture on the clipboard (a Win+Shift+S or Print Screen screenshot, an image copied
  in a browser) in PictView again, titled `<Clipboard>`, ready for Save As; inside the viewer,
  Edit > Paste, the toolbar's and the context menu's Paste (back again) and Ctrl+V replace
  the shown image with it. The clipboard is only read. Limits: the picture is shown opaque; a
  clipboard holding only another format than a bitmap is not offered; a clipboard another program
  holds open gives "Could not open file <Clipboard>" and keeps the image.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- Review 3 / 4 / 5 SHOULDs (blank window after a failed paste following a canceled load; the
  checklist line) - fixed, see *Reviews*.
- `OpenFile`'s error message factored (`ShowOpenError`) so the paste reports with the same text.

## New Inbox items (slug - title)

- `release-checklist-line-of-feature-425-shows-a-garbled-czech` - Release checklist line of feature
  425 shows a garbled Czech folder name (review:440).
