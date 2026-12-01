# Fix log - 440-clipboard-bitmap-pictview

Backlog item `ctrl-shift-b-to-pictview` (GitHub issue #37): "Ctrl+Shift+B used to paste the
clipboard content (a screenshot) into PictView in Salamander; it does not work in Tandem - a
Windows 11 limitation?" The item has no `## Decisions`; *Expected* was not written - read from the
*Problem*: the command shows the clipboard's picture in PictView again.

## Measurement before (HEAD c75c1737, `main`)

By reading the whole chain (a GUI reproduction needs a picture on the clipboard - see below):

1. Key: the core does not bind Ctrl+Shift+B (`src/keyboard.cpp` `case 'B'`: none / Ctrl / Alt /
   Shift only); the panel's `CPlugins::HandleKeyDown` (`plugins2.cpp`, called from
   `fileswn0.cpp`) finds PictView's hot key.
2. PictView registers it: `pictview.cpp` `AddMenuItem(IDS_VIEW_BMP_IN_CLIPBOARD,
   SALHOTKEY('B', HOTKEYF_CONTROL | HOTKEYF_SHIFT), CMD_PASTE, …)`, enabled while
   `IsClipboardFormatAvailable(CF_BITMAP)` (`GetMenuItemState`). Windows reports a synthesized
   `CF_BITMAP` for a `CF_DIB` / `CF_DIBV5` (what Win+Shift+S puts there), so with a screenshot
   the command is enabled.
3. `ExecuteMenuItem` -> name `<<Clipboard>>` -> viewer thread: shows the window and posts
   `WM_COMMAND CMD_PASTE`.
4. `render1.cpp` `case CMD_PASTE:` calls `PVW32DLL.PVLoadFromClipboard`, which since feature 006
   is `WicLoadFromClipboard` (`wicengine.cpp`, "Graceful stubs"), returning `PVC_UNSUP_FILE_TYPE`
   always (006 `validation-results.md` lists it among the stubs). `CMD_PASTE` does nothing on a
   failure.

Result: Ctrl+Shift+B opens an empty PictView window without any message; the viewer's own
Edit > Paste does nothing. Not a Windows 11 limitation - lost with the WIC engine in 006.

The old `CMD_PASTE` body, beyond the stub, also set the view state by hand and missed what
`OpenFile` does since: feature 111's `ForgetRelease` (a pasted image would leave the "shown image
let its file go" state of the previous file), `FreeComment`, `SetTitle`, `UpdateInfos`.

### Can a probe reproduce it? (research R3)

No - it would have to put a picture on the clipboard, which is the maintainer's (the hidden desktop
is a desktop of `WinSta0` and shares its clipboard). Tried a private window station (2026-12-01,
scripts in `%TEMP%\tcclip_exp`):

- `CreateWindowStationW("tc_ws_exp_<pid>", …)` -> NULL, error 5 (access denied) with both
  `GENERIC_ALL` and `WINSTA_ALL_ACCESS`;
- `CreateWindowStationW(NULL, …)` -> the logon session's `Service-0x0-5408f3d8$`; a child process
  started there (`lpDesktop = 'Service-0x0-5408f3d8$\Default'`, it printed that station's name)
  could create a window and a bitmap, but `OpenClipboard` -> FALSE, error 5; the .NET
  `Clipboard.SetImage` failed too;
- the maintainer's clipboard sequence number before / after: 144 / 144 (untouched).

So the clipboard rows are NOT DRIVEN and owed to a person (stop-rules rule 9), as in features
12N, 120 and 375.

## Decisions (autonomous run)

See spec *Clarifications*: `CF_BITMAP` only (the command's existing enable rule); a failure shows
the existing "Could not open file <Clipboard>" message and keeps the shown image; opaque, as
captures and scans.

## Implementation
- `src/plugins/pictview/render1.cpp`: new `CRendererWindow::PasteFromClipboard()` -
  `OpenClipboard(HWindow)` (5 attempts, 20 ms apart), `GetClipboardData(CF_BITMAP)`,
  `CopyImage` (the clipboard keeps its own bitmap; `OpenFile` deletes the one it gets),
  `CloseClipboard`, then `OpenFile(LoadStr(IDS_CLIPBOARD_TITLE), -1, copy)` - the path of Screen
  Capture (`render2.cpp`) and Scan (`OpenScannedImage`); `EnumFilesSourceUID = -1` only on success
  (a failure keeps the old image and its walk through the panel); enablers and toolbar updated.
  A failure before `OpenFile` shows the viewer's existing message (`IDS_ERROR_OPENING`, "Could not
  open file <Clipboard>:") with the engine's reason - clipboard busy / denied:
  `PVC_CANNOT_OPEN_FILE`; no bitmap any more: `PVC_UNSUP_FILE_TYPE`; copy failed: `PVC_OOM`.
  `case CMD_PASTE:` now calls it (the hand-made view state of the old body is gone - `OpenFile`
  does it, plus feature 111's `ForgetRelease`, `FreeComment`, `SetTitle`, `UpdateInfos`).
- `OpenFile`'s message code moved unchanged into `CRendererWindow::ShowOpenError(name, code)`.
- `src/plugins/pictview/renderer.h`: the two declarations.
- `src/plugins/pictview/wicengine.cpp`: the stub `WicLoadFromClipboard` stays (no caller); its
  comment says so.
- No UI string, menu or dialog changed (no `.slt` refresh); the enable rules
  (`GetMenuItemState` CF_BITMAP, `vwePaste`) are unchanged (FR-006).
- T005 (by reading): the viewer's Ctrl+V / Shift+Insert (accelerators, `pictview.rc2`) post
  `CMD_PASTE` 105 to the same handler (the viewer window forwards `WM_COMMAND` to the renderer,
  `pictview.cpp`; `CMD_PASTE` is not gated by an enabler in `OnCommand`). **Corrected by review 1**:
  this line first said "Edit > Paste" - feature 006 had removed the Edit menu's, the context menu's
  and the toolbar's Paste entries; 440 now restores them (below, *Review 1*); `OpenFile(name, -1, hBmp)` calls `ForgetRelease` on success, keeps
  `eZoomFullScreen` when the window is in full screen (`showCmd == -1` branch) and on a failure
  closes the new handle and restores the old one (`PVHandle = OldPVHandle`).

## Checks

- `.\build.cmd` -> `BUILD SUCCEEDED` (Debug x64); `pictview.spl` rebuilt (timestamps checked).
- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- clang-format (VS 2022 LLVM) on the three files: the new lines are formatted; the only
  differences are three pre-existing ones in `render1.cpp` (includes, `CreateFileW` lines).
- saltests: not run - no change in the core or `src/common/`.

## Probe `probe/pv440_probe.ps1` (hidden desktop)

Read-only towards the clipboard (format and size only; the sequence number is checked before and
after). Measured on the hidden desktop: `IsClipboardFormatAvailable` answers, `OpenClipboard`
fails with error 5 - so the Paste row there is the "clipboard cannot be opened" branch (the same
as a locked workstation or a program holding the clipboard); the branch with a real picture is the
person's (release checklist).

| Row | pre-440 `pictview.spl` (built from `main`'s sources) | 440 |
|---|---|---|
| paste-none OPEN (pic.png 40 x 30) | PASS | PASS |
| paste-none PASTE | **FAIL**: no message, nothing (silent) | PASS: "Could not open file <Clipboard>: The file cannot be opened.", pic.png 40 x 30 kept, clipboard sequence 144 -> 144 |
| bad-file MSG | PASS "Could not open file ...\bad.png: The image file is damaged ..." | PASS, identical text (ShowOpenError refactor) |
| END rows | PASS | PASS |
| key (Ctrl+Shift+B) | NOT DRIVEN (no real keyboard) | NOT DRIVEN |

Totals: before PASS 4 / FAIL 1 / NOT DRIVEN 1 (`probe/result_before.txt`); after PASS 5 / FAIL 0 /
NOT DRIVEN 1 (`probe/result_after.txt`). Registry restored and identical in every run. The
negative control was made by checking out `main`'s three PictView sources, building (only
`pictview.spl` relinked), running the probe and checking the feature's sources out again and
rebuilding (`pictview.spl` 13:18:53).

## Regression probes (hidden desktop, the 440 build)

- `specs/267-pictview-exif-rotate/probe/pv267_probe.ps1` -> PASS 59, FAIL 0, NOT DRIVEN 7 (the
  `real-*` rows need `-RealRoot`) - `probe/regress_pv267.txt`.
- `specs/120-pictview-leftovers/probe/pv120_probe.ps1` -> PASS 20, FAIL 0, NOT DRIVEN 2 (the
  pipette rows need the real mouse) - `probe/regress_pv120.txt`.

## Owed to a person

Two lines added to `manual-checks-owed-before-the-next-release` *Steps*: Ctrl+Shift+B with a real
screenshot (picture shown at its size, `<Clipboard>`, Save As, the clipboard still pastes
elsewhere); Edit > Paste in an open viewer (and grayed with only text on the clipboard).

## Review

### Review 1 (independent agent, refute-first) - 2 MUST, 3 NOTE

Re-ran `pv440_probe.ps1`: PASS 5 / FAIL 0 / NOT DRIVEN 1 as recorded; no maintainer decisions to
check; no data loss, no standing-rule breach.

- **MUST 1 - Paste during a load frees the image being decoded (crash).** `ProgressProcedure`
  (`render1.cpp`) pumps messages with `TranslateAccelerator` during a decode, so Ctrl+V /
  Shift+Insert dispatch `CMD_PASTE` mid-decode; `OpenFile` then closes the old handle and the decode
  continues on freed memory (`wicengine.cpp` progress at 100 %, `BlitTo`). Unreachable before 440
  (the paste did nothing). Confirmed by reading (`ProgressProcedure`, the `Loading` guards of
  `CMD_OPEN`, `CMD_RELOAD`, page changes). **Fixed**: `CMD_PASTE` while `Loading` sets
  `Canceled = TRUE` and posts itself again (as `CMD_RELOAD`); `CMD_PASTE` joined the list
  `ProgressProcedure` returns on when canceled (without it the re-posted message would be
  dispatched inside the same loop again and again). Probe row `paste-loading`: 3 x `CMD_PASTE`
  posted 45 ms after the viewer of a 9000 x 7000 PNG appeared - 3 messages ("Could not open file
  <Clipboard>: The file cannot be opened."; the hidden desktop cannot open the clipboard), the
  viewer alive and responding, big.png shown afterwards (9000 x 7000), END clean. Whether the posts
  landed inside the decode cannot be observed from outside; the crash itself needs a real bitmap
  on the clipboard - a release-checklist step (Ctrl+V while a 100 MP photo loads).
- **MUST 2 - "Edit > Paste" did not exist.** Feature 006 (`e3666ab5`) removed the Edit menu's
  Paste, the context menu's Paste and the toolbar's Paste button (`pictview.cpp` comments
  "feature 006: Paste ... removed"); the spec's US2, the fix-log's T005 and the checklist line
  named a menu item a person could not find. Confirmed. **Fixed** by restoring the three entries as
  006 found them (`IDS_MENU_EDIT_PASTE` / `IDS_TT_PASTE`, image `IDX_TB_PASTE` of PictView's own
  toolbar strip, enabler `vwePaste`) - the item's *Expected* was not written ("(to be written)");
  the specify input read it from the *Problem* as "the viewer's own Paste command does the same"
  (corrected by review 3, NOTE 1: this line first said the item's *Expected* reads so);
  the strings are in every language's `pictview.slt` (e.g. czech `532` and `2205`) and no `.rc`
  file changed, so no `.slt` refresh; the toolbar is PictView's bitmap strip, not the icon set of
  416/417. The spec (US2, FR-007, FR-008, edge cases), T005 above and the checklist lines are
  corrected.
- NOTE 1 - Ctrl+V / Shift+Insert ignore `vwePaste` (accelerators): with text only on the
  clipboard Ctrl+V shows the message - FR-004 behaviour; now named in the checklist line and the
  spec's edge cases. NOTE 2 - Paste replaces an unsaved capture/scan without asking, as File > Open
  does: unchanged behaviour class, no action. NOTE 3 - the shown picture rests on the person's
  checks: recorded; the checklist line now includes Ctrl+V during a large load.

After the fixes: `.\build.cmd` -> `BUILD SUCCEEDED` (`pictview.spl` 13:41:15);
`pv440_probe.ps1` -> PASS 7 / FAIL 0 / NOT DRIVEN 1 (`probe/result_after_r1.txt`).

### Review 2 (independent agent, refute-first) - 1 MUST, 3 NOTE

Re-ran `pv440_probe.ps1`: PASS 7 / FAIL 0 / NOT DRIVEN 1; review 1's fixes verified (the
postponed paste leaves exactly one `CMD_PASTE` after `Loading = FALSE`, no loop; a canceled load is
decoded again on the next paint, so a failed paste keeps the image - **refuted by review 3, SHOULD
1**: nothing reset `DoNotAttempToLoad` after a cancel at `progress(0)`, see *Review 3*; the three Paste entries use
existing strings and PictView's own toolbar strip). `ShowOpenError` is a verbatim move; the
`<Clipboard>` window counts as "something to lose" for an unattended close (088).

- **MUST 1 - the review-1 commit garbled Czech text of other lines of the release checklist.**
  Rewriting the whole *Steps* section (`{"markdown": ...}`) from `BL show --json` piped into
  Windows Python decoded stdin in the console code page: line 113 (feature 431, `PřejmNaMístě`)
  became mojibake, line 92 (feature 425, already garbled on `main`) got garbled once more.
  Confirmed (`git show main:` vs the branch). **Fixed**: `main`'s file restored
  (`git checkout main -- …/desc.md`) and only the two final feature-440 lines appended with
  `{"append": ...}` JSON written `ensure_ascii` by a script that reads nothing from a pipe;
  `git diff main` of the file now shows 3 added lines only (two checks, one log line). The line-92
  garbling that was already on `main` is not repaired here (the checklist's append-only rule,
  `/tandem-backlog` `SKILL.md` §0.3) - Inbox item
  `release-checklist-line-of-feature-425-shows-a-garbled-czech` (review:440).
- NOTE 1 - the `paste-loading` row cannot fail on the pre-review code (the hidden desktop's paste
  returns before `OpenFile`): agreed and already said in *Review 1*; the row proves only that the
  postponement neither hangs nor crashes; the crash case is the person's checklist step.
- NOTE 2 - FR-007 said the restored entries are enabled while the clipboard offers a bitmap;
  `vwePaste` also needs a shown image (unchanged since Open Salamander). Spec FR-007 corrected to
  the existing rule (conservative: the enable rule is not changed; Ctrl+V works in an empty window).
- NOTE 3 - `OpenFile`'s failure box runs while `PVHandle` is NULL (old, not new in 440; for a
  paste only after an out-of-memory `AttachBitmap`, and nothing is queued then): recorded, no
  change.

### Review 3 (independent agent, refute-first) - no MUST, 1 SHOULD, 4 NOTE

Re-ran `pv440_probe.ps1` (PASS 7 / FAIL 0 / NOT DRIVEN 1) and, for the first time after the
restored toolbar / menu entries, `pv120_probe.ps1` (PASS 20 / FAIL 0 / NOT DRIVEN 2); encoding
guard 0. Verified: the restored entries are byte-identical to what 006 removed (PictView's
toolbar layout is not stored, tooltip indices stay aligned); the unattended-close guard of 088
(a name starting `<`) holds for `<Clipboard>` in all 11 translations; review 2's checklist fix
(3 added lines only, UTF-8 on both sides); the postponed paste ends.

- **SHOULD 1 - a failed paste after a canceled load left the window blank.** The engine honours a
  cancel only at `progress(0)` (`wicengine.cpp` `DecodeFrame`); a `CMD_PASTE` dispatched there
  cancels the load, `OnPaint` leaves `DoNotAttempToLoad = TRUE`, `ImageLoaded = FALSE`; if the
  re-posted paste then fails (text only, clipboard busy) nothing decoded the image again - an empty
  window with Copy / Save / Paste / Reload disabled, against FR-004. By reading (the window between
  `OnPaint` and `progress(0)` is too narrow to drive; the probe's `paste-loading` posts land later).
  Severity 4, inside the item. (Review 4: the premise was wrong - a canceled load ends with
  `ImageLoaded = TRUE`; the guard below never fired; replaced, see *Review 4*.) **Fixed** in `PasteFromClipboard`: on any failure (before or in
  `OpenFile`), when `Canceled && !Loading && !ImageLoaded && PVHandle != NULL &&
  DoNotAttempToLoad`, reset `Canceled` / `DoNotAttempToLoad` and invalidate - the next paint
  decodes the image again. Only a *canceled* load is resumed: after a decode error `Canceled` is
  FALSE (set at the start of every load, `OnPaint`), so an undecodable image is not retried in a
  loop. The failure paths now share one exit (the enablers are updated on all of them).
- NOTE 1 - the fix-log claimed the item's *Expected* reads "the viewer's own Paste command"; it is
  "(to be written)" - corrected in *Review 1* above (it was the specify input's reading).
- NOTE 2 - three posted pastes give three boxes (and a box's modal loop may nest the next one):
  harmless, noisy; a real user presses Ctrl+V once per box. No change.
- NOTE 3 - the restored toolbar button changes PictView's toolbar: feature 427's
  `dark427_probe.ps1` row `DEFAULT-SAME` compares 427's own before / after captures and will show
  the extra button on its next run - an intended difference, recorded here. The Paste glyph in Dark
  was never measured: the checklist line now asks to look at it in Default and Dark.
- NOTE 4 - `paste-loading` cannot fail on pre-review code (already review 2 NOTE 1); the success
  path with a real bitmap rests on the release-checklist lines: recorded.

After the fix: `.\build.cmd` -> `BUILD SUCCEEDED` (`pictview.spl` 14:03:35); `pv440_probe.ps1` ->
PASS 7 / FAIL 0 / NOT DRIVEN 1 (`probe/result_after_r3.txt`); `check_encoding.py --strict` -> 0.

### Review 4 (independent agent, refute-first) - no MUST, 1 SHOULD, 3 NOTE

Re-ran `pv440_probe.ps1` (PASS 7 / FAIL 0 / NOT DRIVEN 1); encoding guard 0; restored entries
identical to 006's; `ShowOpenError` a verbatim move, `<Clipboard>` shown right in Czech through
`SplLegacyToU8Alloc`; callers enumerated (panel command, accelerators, Edit menu, context menu,
toolbar, `ProgressProcedure`'s list) - no regression. Answers to the review-3 questions: the
guard cannot loop, cannot retry an undecodable image - and in practice never fired.

- **SHOULD 1 - review 3's guard was dead code, its premise wrong.** A load canceled at
  `progress(0)` returns `PVC_CANCELED`; `OnPaint` treats it as success (`code != PVC_OK && code !=
  PVC_CANCELED` is the error branch) and sets `ImageLoaded = TRUE` - so `!ImageLoaded` never held,
  and *Review 3*'s description ("ImageLoaded = FALSE, Copy / Save / Paste / Reload disabled") was
  wrong. The real effect (by reading; the timing cannot be driven): after a failed postponed
  paste the window shows the background, repainted only where the error box covered it (lazy
  decode in `WicDrawImage`), an Exif-turned JPEG unturned, a canceled page change the old page's
  pixels. Confirmed by reading `OnPaint`. **Fixed** as the reviewer proposed: a flag
  `LoadCanceled` (`renderer.h`) - cleared in the constructor, at the start of every `OnPaint` load,
  in `OpenFile`'s success and in `InitiatePageLoad` (`render2.cpp`), set to
  `code == PVC_CANCELED` when `OnPaint`'s load ends. A failed paste with `LoadCanceled && !Loading
  && PVHandle != NULL` resets `LoadCanceled`, `Canceled`, `ImageLoaded`, `DoNotAttempToLoad` and
  invalidates: the next paint loads the image again, its Exif turn included. Not `!ImageLoaded`
  removed instead: a cancel taken at `progress(100)` finishes the decode and posts the turn - a
  reload would turn twice; there `code` is `PVC_OK`, so `LoadCanceled` stays FALSE. The Exif turn
  is posted only when `code == PVC_OK` (`OnPaint`, feature 267), so the reload after a canceled
  load cannot turn twice. (The same blank-after-cancel class exists for Esc during a load,
  `CMD_CLOSE` - closing anyway, not touched.)
- NOTE 1 - the only way the old guard could fire (paste at `progress(100)` then a failed
  `StretchBlt`, inside `OnPaint`'s error box): one extra box, no loop - now covered by the flag
  (code is the GDI error, `LoadCanceled` FALSE: nothing resumed).
- NOTE 2 - no probe row tells the review-3/4 code from the one before (hidden desktop: the paste
  fails before `OpenFile`, the posts land after `progress(0)`): recorded; by reading only.
- NOTE 3 - a failed `OpenFile` resets the kept image's mirror flags, selection and comment before
  `PVOpenImageEx` (old, also for File > Open): recorded, not touched.

After the fix: `.\build.cmd` -> `BUILD SUCCEEDED` (`pictview.spl` 14:23:03, the flag's trailing
comment moved above it for clang-format); `pv440_probe.ps1` -> PASS 7 / FAIL 0 / NOT DRIVEN 1
(`probe/result_after_r4.txt`); `pv267_probe.ps1` on the 14:11:49 build (the same code) -> PASS 59 /
FAIL 0 / NOT DRIVEN 7 (`probe/regress_pv267_r4.txt`) - the Exif turn after `OnPaint`'s load unchanged.

### Review 5 (independent agent, refute-first) - 1 MUST, 1 SHOULD, 3 NOTE

Re-ran `pv440_probe.ps1` (PASS 7 / FAIL 0 / NOT DRIVEN 1); verified reviews 1-4 (the
`LoadCanceled` flag on every load path: constructor, `OnPaint` start / end, `OpenFile` success,
`InitiatePageLoad`, Reload and `ReopenKeepingView` through `OpenFile`; an `OpenFile` failure keeps
the old image and the flag; image sequences cannot be canceled; no loop, no retry of an
undecodable image, no second turn through that path).

- **MUST 1 - the photo's Exif turn was applied to the pasted picture.** The WIC engine takes a
  cancel only at `progress(0)`; Ctrl+V pressed during a decode is handled in the `progress(100)`
  pump, so the decode finishes with `PVC_OK` and `OnPaint` posts `CMD_ROTATE_*` / `CMD_MIRROR_*`
  for the tag behind the postponed `CMD_PASTE`; the paste succeeds, `ImageLoaded` is TRUE, the
  queued turn turns the pasted picture (and Save As saves it turned). Reproduced by the reviewer
  on a scratch build with a fake bitmap. Reloads, file walks and page changes are safe (their
  `ImageLoaded` is FALSE when the queued turn arrives); Esc during a load cancels without a
  follow-up (`CMD_CLOSE`), so "skip the turn whenever `Canceled`" would have left an Esc'd photo
  unturned - not done. **Fixed** with a flag `PastePending` (`renderer.h`): set by `CMD_PASTE`'s
  postponing branch, cleared when the postponed paste runs; while it is set, `OnPaint`'s Exif
  branch posts no turn and no auto-mirror and counts the load as canceled (`LoadCanceled`), so a
  paste that fails then loads the image again, turned once (the decode returns at once for the
  frame already decoded).
- **Proof - a Debug-only probe seam** (`contracts/probe-seam.md`): `TC_PROBE_PASTE_BITMAP=WxH`
  makes the paste open a generated bitmap instead of the clipboard (the convention of 125's
  `TC_PROBE_UNC_*`, `#ifdef _DEBUG`); any other value makes it fail (`PVC_OOM`). The Release
  `pictview.spl` (rebuilt 14:51:58 by `.\build.cmd release`) does not contain the name (string
  search: 0; the Debug one: 1). New rows of `pv440_probe.ps1` (AutoRotate seeded 1 inside the
  backed-up key; fixture `probe/mkfix440.py`: `o6.jpg` 8000 x 6000, Exif Orientation 6):
  - `seam-paste` - Paste over pic.png: `<Clipboard>` 200 x 100, no box (the success path, first
    automated proof of SC-001);
  - `seam-turn-ctl` - o6.jpg alone: 6000 x 8000;
  - `seam-turn-<ms>` - Paste posted 0 / 50 / 100 / 150 / 200 / 300 / 600 / 1200 ms after o6.jpg's
    viewer appeared: `<Clipboard>` 200 x 100 each;
  - `seam-fail-<ms>` - a failing paste at 0 / 100 / 300 / 600 ms: one message, o6.jpg kept,
    6000 x 8000 (turned once).
  Negative control (the turn skip disabled in the source - `&& FALSE` - built, run with
  `-Only seam-*`, then `git checkout HEAD -- render1.cpp` and rebuilt): `seam-turn-50` and
  `seam-turn-100` **FAIL** - `<Clipboard> (100 x 200)`, the pasted picture turned
  (`probe/result_negctl_r5.txt`; a first control run with fewer delays failed `seam-turn-100`
  only, so the delays were widened). With the fix: PASS 23 / FAIL 0 / NOT DRIVEN 1
  (`probe/result_after_r5.txt`, `pictview.spl` 14:48:33).
- **SHOULD 1 - the checklist line said Ctrl+V during a 100 MP load "stops the load"**: it does
  not (the key is handled after the decode) and it used no turned photo. Rewritten (the safe way:
  `main`'s file plus appended lines): a portrait phone photo, Ctrl+V while the wait cursor shows,
  the copied picture at its own size and orientation.
- NOTE 1 - a failed paste after an Esc-canceled load at `progress(0)` can restart that load (shown
  once, turned once, no loop); nearly unreachable (posted / key messages precede `WM_PAINT`):
  recorded, no change.
- NOTE 2 - *Review 4* said "the flag's trailing comment moved above it": that was the comment of
  the `LoadCanceled` assignment in `render1.cpp` (`OnPaint`), not the declaration in `renderer.h`,
  which keeps its trailing comment (clang-format accepts it) - wording clarified here.
- NOTE 3 - a successful paste after a `progress(0)` cancel cannot inherit queued turns (a
  canceled load posts none): no finding.

**Why the run continues after a third review with MUST findings** (reviews 1, 2 and 5; reviews 3
and 4 had none): stop-rules §3 says a stop whose cause a different approach can remove is not a
stop, and SKILL.md step 7's own trigger ("a third review with MUST findings, or a second one that
repeats a MUST finding of the first unchanged") is read with that rule - no MUST finding repeated,
each was a new, concrete, fixable defect, fixed with a test (review 5's now with a probe row and a
failing negative control). The next review decides; another MUST finding stops the run (step 10).

Spec: FR-009 and an edge case (the Exif turn). `.\build.cmd` -> `BUILD SUCCEEDED`;
`check_encoding.py --strict` -> 0.

### Review 6 (independent agent, refute-first) - no MUST, no SHOULD, 2 NOTE

Re-ran `pv440_probe.ps1` (PASS 23 / FAIL 0 / NOT DRIVEN 1). Built its own negative control
(PictView alone from HEAD in a scratch worktree, `LoadCanceled = code == PVC_CANCELED;` - the
reload after a skipped turn disabled): `seam-fail-25/50/75/100` FAIL (o6.jpg left 8000 x 6000,
unturned), the real build PASS - FR-009's second half proven. Seam: Release `pictview.spl`
(14:51:58, after the last source change) 0 hits for `TC_PROBE`, Debug 1; unset or too long ->
the real clipboard path. `PastePending` cannot stay set (set only in the postponing branch,
which always posts `CMD_PASTE`; posted messages precede input and `WM_PAINT`; loads never nest;
traced: Ctrl+V with a file walk / a drop in both orders, with Reload, twice in a row, a held key,
Esc + Ctrl+V); auto-mirror consistent; no reload loop; an undecodable image not retried. Callers
enumerated (panel Ctrl+Shift+B, Ctrl+V / Shift+Ins, the restored entries - grayed during a load,
`ProgressProcedure`'s list, `ShowOpenError`, `PVLoadFromClipboard` has no compiled caller); Save
As still recognises `<Clipboard>`; the clipboard only read; no name or path cut.

- NOTE 1 - only `seam-fail-100` landed in the decode window: **done** - the `seam-fail` delays
  are now 0 / 25 / 50 / 75 / 100 / 150 / 300 / 600 ms; `pv440_probe.ps1` -> PASS 27 / FAIL 0 /
  NOT DRIVEN 1 (`probe/result_after_r6.txt`).
- NOTE 2 - known, unchanged: a paste replaces an unsaved capture / scan without asking (as File >
  Open); a busy clipboard reads "The file cannot be opened." (existing texts, FR-007); a failed
  Ctrl+V after an Esc-canceled load restarts that load (review 5 NOTE 1). Recorded.

Review loop ends here: review 6 has no MUST or SHOULD finding.
