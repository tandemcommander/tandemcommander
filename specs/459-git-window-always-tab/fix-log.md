# Fix log - 459 Git Client: the window always has a tab

Backlog item `git-client-window-always-has-a-tab` (decided by the maintainer in conversation on
2026-12-09; five binding decisions, spec *Maintainer decisions*).

## Measurement before (at a479276a)

The GUI probe written for the item (`probe/probe459.ps1`) first refused to run: the maintainer's
installed `tandemcommander.exe` was running (the probe shares the registry key). The measurement
was taken from the code, then on a build of a479276a once the program was closed (below).

Code (research R1, R6):

- `CGcFrame::ClosePage` - with no repository tab `SalGitPageCloseTarget` = -1 → `ShowNoRepoView()`:
  the empty window (no tab, the start panel, heading "No repository is open.").
- `CGcFrame::CloseTab` - the last tab without a page → the empty window.
- `CGcFrame::CreateFrame` - until a request ends, no tab and no page: the empty window.
- `CmdEnabled(CM_NEWTAB)` - always TRUE; `CM_NEWTAB` → `ShowPage(nullptr)` keeps an existing
  page's folder line.
- `SalGitPagePlace` - with the page present every other route appends a tab (452 FR-008): a page
  that is the only tab would stay beside the first repository.
- `SaveOpenTabs` / `WM_DESTROY` - the saved open tabs are the tabs restored so far; the restores
  run asynchronously after `CreateFrame` (finding F1 below).

## Decisions applied (spec *Clarifications*)

All five maintainer decisions are binding and followed. Autonomous answers: the page shows its own
heading and hint everywhere (the empty window's two strings removed); a page that is the only tab
is the window's empty state for every route (a restore only without a folder line); the lone
page's close is the window's ordinary `WM_CLOSE`; "+" / Ctrl+T on the active page do nothing (no
beep); tabs still being restored stay saved.

## Changes

- `src/common/salgitpage.h`: `SalGitPagePlace(..., tabs, pageHasFolder)` - the lone page is the
  empty state; `SalGitNewTabOn`; the comment of `SalGitPageCloseTarget` (-1 = the window closes).
- `src/saltests/git452_tests.inc`: the 452 checks with the new arguments; `TestGitLonePage459`
  (9 checks, with negative controls for a page beside tabs and for no page).
- `gcframe.cpp`: `CreateFrame` shows the page before any request (`ShowPage(nullptr)`); restores
  recorded in `PendingRestores`; `OpenPathDone` forgets a restore whatever its outcome;
  `SaveOpenTabs` keeps the pending ones; `ClosePage` posts `WM_CLOSE` when no tab would remain
  (the page stays until the close happens); `CloseTab` shows the page for the last tab;
  `UpdateTabs` sets `TabStrip.PlusOff` and the probe properties `TcGit.PlusOff`, `TcGit.Tabs`.
- `gcsignin.cpp`: the question queue is a lazily created `thread_local` pointer (finding F2).
- `gcdialogs.cpp`: `GcAddRepoTab`, `GcActivateOpenTab` pass the tab count and the page's folder.
- `gccommands.cpp`: `CM_NEWTAB` shows the page with an empty folder.
- `gcchrome.cpp`: `CmdEnabled(CM_NEWTAB)` = `SalGitNewTabOn(PageActive())`; the start panel's
  heading and hint are the page's.
- `gcwidgets.h/.cpp`: `CGcTabs::PlusOff` - "+" drawn disabled, no hover, the click ignored, the
  tooltip `IDS_L_TAB_NEW_OPEN`.
- `gitclient.rh2`, `lang/lang.rc2`: `IDS_L_TAB_NEW_OPEN` 2411 "A New Tab is already open" added;
  `IDS_L_WELCOME` 2421, `IDS_L_WELCOMEHINT` 2422 removed (bundle 2416-2431 keeps other strings).

## Findings fixed on the way

- **F1 (severity 4) - a close during the start's restore lost the saved tabs.** `SaveOpenTabs`
  wrote only the tabs restored so far; a close of the window before the asynchronous restores
  ended saved a shorter list and the next start lost the rest. Reachable before with Alt+F4 in
  that second; with this feature one Esc on the page shown for a folder closes the window during
  the restore. Fixed by `PendingRestores` (spec FR-008). Test: probe row START-RESTORE-CLOSE
  (FAIL on the build of a479276a: the reopened window had 3 tabs and the page - the close did not
  happen while the page was shown; PASS after).
- **F2 (severity 2) - "Detected memory leaks!" at the exit after a new plugins.ver.** The debug
  build reported two blocks of 16 bytes at every exit of a session that processed a new
  `plugins.ver` (the first start after an install or a build; the probes always hit it because the
  restored registry holds an older `Plugins.ver Version (x64)`). Measured: no leak without
  `plugins.ver`; the leak with a `plugins.ver` of only its header line; the same on the build of
  a479276a once the runtime data of a full build was copied next to it - not caused by 459. An
  allocation hook in a scratch copy (`_CrtSetAllocHook`, stack by dbghelp) named both blocks:
  `std::deque<CGcSignInRequest*>` constructor, ``dynamic initializer for 'GcSiQueue'``, run by
  `__dyn_tls_init` - the `static thread_local std::deque` of `gcsignin.cpp` (457) is built by the
  DLL's TLS callback in every thread that starts while the plug-in is loaded, and the debug CRT's
  container proxy of a thread that ends without the DLL's detach is never freed. Fixed: a
  `thread_local` pointer (constant-initialized, no TLS callback), created at the first question,
  deleted by `GcSignInWindowDestroyed` (the pattern of `GcDiffWnds`, `gcdiffwnd.cpp`). Release builds
  were not affected (no container proxy). Test: probe rows LEAKS / EXIT of probe459 and probe452.

## Checks

- Encoding guard: `python tools/check_encoding.py --strict` → `TOTAL: 0 finding(s)`.
- `build.cmd` → `BUILD SUCCEEDED`.
- `saltests` → `657542 checks, 0 failed` (with `TestGitLonePage459`).
- `build.cmd full` (after the translations) → `BUILD SUCCEEDED`.

## Probe runs

All on the hidden desktop (`tools/run_on_hidden_desktop.ps1`), the maintainer's installed program
closed (they closed it during the run); the registry restored identical (SHA-256 checked) after
each run.

- **Before** (`probe/result_before.txt`, build of a479276a, its own build folder in the scratchpad):
  11 FAIL, 6 PASS (OPEN, NOTREPO-START, START-REPO, LEAKS, EXIT, BUGREPORTS - its build folder had
  no `plugins.ver` then, so F2 did not show), 2 NOT DRIVEN - the
  empty window after the last tab, "+" and New Tab always on, the page beside the first repository,
  Esc / Ctrl+W on the lone page not closing the window, the page keeping its folder line after "+",
  the strip's close leaving the empty window, the saved tabs lost when closed during the restore.
- **After, run 1** (first version of the probe): 11 PASS, 5 FAIL, 2 NOT DRIVEN.
  - LONE-ESC: the window closed as required; the row read `TcGit.Tabs` = 1 after a tab closed
    behind the page - the property was set only by `UpdateStatusBar`, which that path does not
    call. Seam fixed: `UpdateTabs` sets it too.
  - START-RESTORE, START-REPO: no tab was restored - the probe wrote `OpenTabs` into the registry
    while the program ran; the configuration lives in the program (the registry is its saved copy,
    written at the window's close). Probe fixed: the saved tabs are made by opening them and
    closing the window.
  - LEAKS / EXIT: finding F2.
- **After, final** (`probe/result_after.txt`): **17 PASS, 0 FAIL, 2 NOT DRIVEN** (START-NOPATH: the
  plug-in menu of the main window; MOUSE-PAINT: hover and tooltip need an input desktop - both a
  person's check in the release checklist item).
- **Regression 452** (`probe/regress452.txt`, `probe452.ps1` updated by T014): 35 PASS, 0 FAIL,
  LEAKS / EXIT PASS. `inventory.py`: 142 commands, 54 shortcuts, 0 failures.
- **Regression 457 sign-in** (`probe/regress457_signin.txt`, because of F2's change in
  `gcsignin.cpp`): 21 rows, 2 FAIL (Q4 cancel, Q6 refused: no failure view found). The build of
  a479276a fails the same rows (and one more): not caused by 459. It passed in 458's regression
  record of 2026-12-08 18:16, before 458's review rounds 16-17. Severity 6 if the product is at
  fault - Inbox item `git-client-no-failure-view-after-a-cancelled-or-refused-sign`
  (`measure:459`). The rows that use the queue changed by F2 (Q3 prompt, Q5 remember, Q6's second
  question, Q7 store mode pull) pass.

## Translations (stop-rules §2.13)

- Entries: new `IDS_L_TAB_NEW_OPEN` (2411); removed `IDS_L_WELCOME` (2421), `IDS_L_WELCOMEHINT`
  (2422); no changed English. The string bundle 2416-2431 keeps other strings (no re-key).
- `build_langs.cmd --export-templates --module gitclient`; dry run: 1 unique gap, ~25 characters
  in each of the 8 languages; merge `--formality prefer_more --budget 2400`: 200 DeepL characters,
  0 validation failures; 0 controls re-laid out.
- Read back: cs "Nová karta je již otevřena", sk "Nová karta je už otvorená", fr "Un nouvel onglet
  est déjà ouvert", nl "Er is al een nieuw tabblad geopend", es "Ya hay una nueva pestaña
  abierta", hu "Már van megnyitva egy új lap", ro "O filă nouă este deja deschisă" - the module's
  terms. de "Ein neuer Tab ist bereits geöffnet" pinned to "Eine neue Registerkarte ist bereits
  geöffnet" (`translations/ui-overrides.json`, gitclient/german, note `_feature_459`): the module
  says "Neue Registerkarte". Merge again: the pin applied.
- `translate.slt --verify`: 306 files, round-trip byte-exact. `build.cmd full`: BUILD SUCCEEDED.

## Review

### Round 1 (independent agent, refute-first)

No MUST. Re-ran probe459 on the HEAD build: 17 PASS, 0 FAIL, 2 NOT DRIVEN; saltests 657,542 / 0.
Negative control of F1 (its own copy, the pending-restores loop of `SaveOpenTabs` disabled): only
START-RESTORE-CLOSE fails (0 tabs reopened instead of 2) - the row proves F1. Negative control of F2
built but not run (the maintainer started the installed program at 16:43; probes refuse then).

- **SHOULD-1 (severity 3, fixed)**: Esc on the page that is the only tab closed the window while a
  failed clone's result was shown and not acknowledged (451 contract S11: Esc never dismisses a
  run's result); before 459 the same Esc closed only the page. Reproduced by the reviewer with a
  row added to probe452 (`window alive after Esc False`). Fixed in `gccommands.cpp` `CM_ESCAPE`:
  with no repository tab and `ShownRun()` set, Esc does nothing; Ctrl+W and the tab's close button
  stay explicit closes. Test: new row ESC-RESULT in `probe452.ps1` (after EMPTY-STRIP's failed
  clone) - **NOT DRIVEN yet**: the installed program ran again when the fix was built.
- **NOTE 1 (fixed)**: `CreateFrame` showed the window before `ShowPage(nullptr)` - the first paint
  had no tab for milliseconds (SC-002). The page is now shown before `ShowWindow`.
- NOTE 2 (pre-existing 452 race, accepted): a restored tab whose discovery ends before the panel's
  repository takes index 0 and the panel's repository comes after it (still active). Not a defect
  of this item; the order of the strip at start follows the discoveries' timing as in 452.
- NOTE 3 (accepted, the maintainer's decision 2): the lone page's close posts `WM_CLOSE`; a
  repository result already queued may add a tab just before the window closes (it is saved in
  `OpenTabs`, nothing lost); Esc while a discovery from the page runs closes the window and drops
  that result.
- NOTE 4 (accepted): MOUSE-PAINT stays NOT DRIVEN as a whole; the grayed "+" is visible in
  `probe/shots/last_tab_closed.png`, hover and tooltip remain the person's check.
- NOTE 5: `gitclient.rh2` gained a UTF-8 BOM (the convention of the other `.rh2` files; the full
  build and `slt --verify` passed).
- NOTE 6: the 457 sign-in rows Q4 / Q6 correctly attributed to the state before 459 (Inbox item).

After the fixes: `build.cmd` BUILD SUCCEEDED, saltests 657,542 / 0 failed, encoding guard 0.
Owed: probe452 (row ESC-RESULT) and probe459 on the fixed build - a line in the release checklist
item, runnable by an agent once the installed program is closed.
