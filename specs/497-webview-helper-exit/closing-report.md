# Closing report - 497-webview-helper-exit
Backlog item: a-webview2-helper-process-exit-closes-the-web-viewers-and - A WebView2 helper-process exit closes the web viewers and drops the keeper
Outcome: closed

## What changed

- `src/common/salwebprocfail.h` (new, pure, saltests `webprocfail497_tests.inc`): what a viewer and
  the warm keeper do with a WebView2 `ProcessFailed` kind. Helper kinds 4-9 (utility, sandbox
  helper, GPU, PPAPI plugin / broker, "unknown process") are ignored - the engine restarts them; a
  renderer that exited or hangs (kinds 1-3) reloads the page, at most 2 reloads in a row of
  failures each less than 60 s after the previous one (the third reports as before); a browser exit,
  an unreadable kind or one newer than the build is fatal as before. The keeper disarms only on
  those or on its own renderer.
- `src/common/webhost/webhost.cpp` / `webhost.h`: the host reads the kind and acts by the rule. A
  reload goes to the view's document: `Reload()` when the view shows it, else
  `Navigate(lastNavigateUrl)`, nothing when no document was asked for yet. New optional callback
  `OnPageReloading`; Debug-only probe seam (`TC_WEBHOST_PROBE_LOG`, compiled out of Release).
- `src/common/webhost/webkeeper.cpp`: the keeper posts its "died" message only when the rule says
  disarm.
- `src/plugins/codeview/viewer.cpp`: on a reload the page is not ready until it reports `ready`
  again; the status bar starts over (line 1, column 1, no find count).
- `src/plugins/mdview/viewer.cpp`: on a reload the scroll-keep sequence starts over.
- `architecture/11-webview2-integration.md` §2.3 *A failed engine process*, §2.4 keeper re-arm.

No UI string, resource, plugin interface or public claim changed.

## Measurements (before / after, commands)

Probe `specs/497-webview-helper-exit/probe/wvfail_probe.ps1` on the hidden desktop, own WebView2
user data folder, registry exported / imported / hash-checked:

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\497-webview-helper-exit\probe\result_<before|after>.txt -CommandLine "specs\497-webview-helper-exit\probe\run_wvfail.cmd <before|after> all"
```

- Before (`main` at 9b9d5d0f, `build\tandemcommander\Debug_x64_before497`): 33 rows, **24 FAIL** -
  ending the GPU, a utility or the renderer process showed "the web engine is not available",
  closed the viewer and disarmed the keeper; the browser-exit control and the registry row PASS.
- After: 39 rows, **0 FAIL** - GPU (Code, Markdown) and utility exits: no box, viewer stays, keeper
  armed; renderer exits: no box, the renderer comes back and the document completes after
  `reloading`; the third renderer kill in a row: the box as before; browser exit: unchanged.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: `TOTAL: 0 finding(s)`; `tools/check_webview_settings.py` OK.
- `build.cmd` (Debug x64): BUILD SUCCEEDED; `build.cmd release`: exit 0, the Release `codeview.spl`
  / `mdview.spl` hold 0 copies of the probe seam strings (Debug: 1 each).
- saltests: **659,634 checks, 0 failed**. Negative controls: the rule calling every kind fatal (as
  before 497) → 100 failed; the pre-review-1 fixed window → 17 failed.
- Probe 497: before 24 FAIL of 33, after 0 FAIL of 39 (`probe/result_before.txt`,
  `probe/result_after.txt`).
- Regression, the 081 probe (all scenarios, via `specs/450-prohlizec-souboru-pomaly/probe/regress450.ps1
  -English`): 24 PASS, 0 FAIL, registry identical (`probe/result_regress081_after.txt`).
- Not driven: an unresponsive renderer (no real input on the hidden desktop) - the rule's checks
  cover the decision.

## Reviews (findings and what was done)

- Review 1: no MUST. SHOULD - a fixed 60 s window let a page dying every 31 s reload for ever and a
  burst reload 4 times in 61 s → fixed (a row of failures, at most 2 reloads in a row; tests and a
  negative control). NOTE - seam strings built in Release → fixed (macro). Three NOTEs accepted
  (recorded in `fix-log.md`).
- Review 2: no MUST, no SHOULD. NOTE - a reload of `about:blank` when the renderer died before the
  first document → fixed (navigate to the asked-for document); NOTE - Code Viewer status bar kept the
  dead page's caret and find count → fixed; NOTE - stale wording → fixed; NOTE - painting after a
  GPU exit → owed to a person (below).
- Review 3: no MUST, no SHOULD, only severity 1-3 NOTEs (nothing more changed by the rule for such a
  round): a renderer dying during a Markdown rebuild reloads the older shown address and the next
  rebuild opens at the top once → Inbox item; the "nothing to reload" path counts a reload (no
  visible effect) → in the same item; the Release build was confirmed at closing.

## Owed to a person (the lines added to the release checklist)

- `manual-checks-owed-before-the-next-release`, *Steps*: end the GPU process of the engine in Task
  Manager while a Code Viewer and a Markdown Viewer are open on a real desktop - no box, both stay,
  the pages still draw and scroll, the next F3 opens at once (feature 497).
- The CHANGELOG entry below (`CHANGELOG.md` has no `## [Unreleased]` section; versions are the
  maintainer's):

```text
- **A WebView2 helper process that ended - the GPU process after a driver reset, a utility or
  network process - or a crashed page renderer closed the Code Viewer or Markdown Viewer with "the
  web engine is not available"** (feature 497). The viewers now stay open: an ended helper process
  is restarted by the engine, and a crashed or hung page is reloaded (at most twice in a row; a page
  that keeps crashing still reports as before). Only an exit of the engine itself still closes the
  viewer. The pre-started engine that makes the next viewer open at once survives these too.
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- Review findings fixed in the feature: the reload budget (review 1 SHOULD), the Release seam
  strings, the `about:blank` reload, the Code Viewer status after a reload (see *Reviews*).
- Probe development (recorded in `fix-log.md`): a negative control that did not fail (screenshot
  comparison) was dropped; registry restore made unconditional; an empty seam log handled.

## New Inbox items (slug - title)

- `a-renderer-reload-during-a-markdown-rebuild-opens-the-page` - A renderer reload during a Markdown
  rebuild opens the page at the top once
