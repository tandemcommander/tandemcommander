# Fix log - 543

Backlog item `probe-captures-committed-by-earlier-features-may-show-the`. HEAD at the start: 86b166f4f, Windows 11 26300.

## Measured before any change

**What a picture shows on the hidden desktop** (`probe/result_before_methods.txt`, numbers only). A window's surface starts as a copy
of the real screen; the pixels nobody paints keep it:

| Window | window DC | client DC | PrintWindow 0 / 2 | CopyFromScreen |
|---|---|---|---|---|
| paints all | title bar 6,189 colours, client its own 1 | own | own | fails, black |
| paints nothing | client 59,823 colours | 59,823 | 59,823 / 59,823 | fails, black |
| paints nothing, surface filled grey first | 1 | 1 | 1 / 1 | - |
| the same, then made larger | 53,485 | 53,485 | 53,485 | - |

So the item's "capture with PrintWindow only" is **not enough**: PrintWindow returns the screen too where the window did not paint.
In later runs a grown window's new area was black instead (`control grown` rows); either way the grey mark in the frame is gone.

**All pictures of the repository** (FR-001). 3,007 different image files in all local and remote branches and tags (2,656 in the tree of
86b166f4f, 2,995 in the history of `origin/main`), 9,761 tracked paths. Method: frame statistics (about 121 flagged), the number of
colours against other captures of the same name and size, then all 2,171 distinct groups looked at on contact sheets. Found:

| Pictures | What shows | Where | Done |
|---|---|---|---|
| 14 files, 8 different: `captures_after8/hotkey_*` of 511 | the real screen (wallpaper) in the frame | history of `main`, commit ad3b4d4b7, tag v0.6.1; masked in the tree since 610c4816c | decision |
| 12 `captures_before/*-window-surface__*` of 512 | the real screen in the frame | commit 0e4a088bd, only in three local `worktree-agent-*` branches | decision |
| 6 main windows of 032, 033, 034 | the maintainer's real folders; those of 033 the project folders with names of customers | tree and history | masked |
| 2 of 039, 3 of 071 | a strip of the window behind the dialog | tree and history | masked |
| 2 of 458 | the SID of the Windows account | tree and history | masked (review 1) |
| 64 of 512 (desktop listing 16, recent pictures 32, volumes 16) | private names | tree and history | masked |

Not masked, listed in the decision: pictures the maintainer attached (FR-003). Kept as harmless: the hot paths "Downloads" and
"Filmy", the tab names "Tandem", "Filmy", "AI", drive letters and free space, `C:\Users\pavel` in fixture paths (it is in many texts too).
The 14 files of 511 are the only pictures of the real screen itself in the history of `main`. Whether the pictures of 512 before its
branch was rewritten are still on GitHub is open: 512's closing report says the branch was never pushed, the release checklist item
says it was pushed and deleted. Not checked (the run sends nothing out); the decision item has the command.

**The other probes named by the item**: 071 and 081 used `CopyFromScreen` (081 committed no such picture); 404, 405, 413, 423 and
458 use `GetDC(0)` only to measure a text - no pixel is read, their pictures come from PrintWindow and are clean. Found beyond the
item: 120, 376 (client DC), 511, 512 (window DC), 514, and three capture libraries that later probes load (124, 416, 449).

## What was done

- `tools/probe_capture.ps1` / `.cs`: the shared helper. It fills the surface grey, lets the window repaint, and takes the frame's grey
  as the mark that the surface is still the prepared one; anything it cannot guarantee is refused with a reason.
- 071, 081, 120, 376, 511, 512 (three scripts), 514, the libraries of 124, 416, 449 and the regression suite take every picture from it.
- `tools/check_probe_captures.py` in `build.cmd`; `tools/probe_captures.tsv` holds the 34 older scripts (80 places), it can only fall.
- 77 pictures masked by `probe/mask543.py` (`masks543.tsv`), each distinct picture looked at before and after.
- Rules in `CLAUDE.md`, stop-rules §2.7, `tools/README.md`.

## Attempts and corrections

1. The first test probe reported "refused" for a fully painted window: the first window of a process started hidden stays hidden. The
   helper was right, the probe opens a throw-away window first.
2. `probe_capture.ps1` had a `param()` block: dot-sourcing it would have overwritten a caller's `$Path` and `$Mode`. Arguments are now
   read only when it runs as a script.
3. The guard's exception for prose (`PrintWindow(0)`) also let `GetDC(0)` through - found by its own test, narrowed.

4. Live runs of the 511 probe showed `the window is gone` in Dark: the core's popup menus close by themselves about 0.4 s after opening
   on the hidden desktop (measured in 511 already), and the helper's first form took longer than the old capture. The helper now makes
   no needless copy (`Ready`), says why it refused (`TcProbeCapture.Refusal`), and the 511 / 512 probes open the popup again.

## Checks

| Check | Result |
|---|---|
| `probe/capture543_probe.ps1` on the hidden desktop | 0 failed rows, 4 runs in a row with the final helper (`probe/result_after.txt`); its control rows without the helper show the leak; the helper of review 3 fails 6 rows of it, that of review 1 fails 20 |
| memory (review 4) | the test: commit 27.3 GB before, 29.3 at the highest, 27.3 after; 600 pictures: + 0.3 GB, back afterwards, 0 refused |
| 511 `-Only pvonly` and 376 `-Rounds 1` with the final helper | 0 FAIL each, registry identical |
| 511 probe, `-Only pvonly` and `-Only dlg`, both themes | `ROWS: 0 FAIL` twice; 22 and 54 pictures, `--images` 0 to look at; looked at; registry restored, identical |
| 376 probe, `-Rounds 2` | 14 rows, 0 FAIL; 411 and 409 samples in 4 s, one per 10 ms (6.5 ms before the feature, about 16 ms with the first helper); the flash it looks for lasted 300 ms, so about 30 samples of it |
| 418 `measure_tabs.ps1` | both themes captured with flag 0, registry restored, identical |
| 081 probe, the same build as both sides, registry saved around it | PASS, 984x741, 0 pixels differ; picture looked at |
| 120 probe, `-Only hist-*` | 6 PASS, 0 FAIL |
| 514 probe, `--only map`, portable Debug build | 9 PASS, 0 FAIL |
| 460 probe (library of 449) | 0 FAIL, 1 NOT DRIVEN (a click, as before) |
| 409 `comparedirs_shot.ps1` (library of 124) | 4 PASS |
| 512 `diag512_paint`, page General, Dark | all rows; content 6,111 as before (6,091), time to content in the window DC 54 ms (37 - 53 stored). The time through PrintWindow, 224 ms (37 - 43 stored), is not the helper: a plain `PrintWindow(h, dc, 2)` took 265 ms then, `DwmFlush` 250 ms - Windows composed the screen about four times a second |
| 512 probes, `dark512_core -Only viewer`, `dark512_plugins -Only codeview`, Dark | 29 + 26 pictures, 0 NOT DRIVEN, looked at: what the window does not paint is grey, the frame included |
| the converted scripts and `tools/regression/native.cs` | parse and compile, 0 bad; 376 and 418 (library of 416, flag 0) run live after review 1; 081, 120, 514, diag512 and the libraries of 124 and 449 after review 2. Not run: 071 (written for a folder of drive E that is gone) and the regression suite (Windows Sandbox, 20 minutes a state) |
| `tools/test_check_probe_captures.py` | 12 tests OK |
| `tools/check_probe_captures.py` | 0 findings; 34 old scripts, 80 places; runs inside `build.cmd` |
| `probe/mask543.py --check` | 77 pictures, 0 findings |
| attachments | `git diff main -- '*attachments*'` empty |
| `tools/check_encoding.py --strict` | TOTAL: 0 |
| `build.cmd` | BUILD SUCCEEDED |

The trial pictures of these runs were deleted, none is committed. `saltests` not needed: no program source changed.

## Findings fixed on the way

- 120 and 376 read the client DC, and the capture libraries of 124, 416 and 449 (loaded by later probes) took window pictures the unsafe
  way; the item did not name them. All use the helper now (severity 4).
- The published history, three local branches and the maintainer's attachments: decision item
  `published-history-holds-private-pictures`.

## Review

**Review 1** (independent, refute-first): 3 MUST, 3 SHOULD, 3 NOTE. The helper let no foreign pixel through in any attack (layered,
resizing, custom frames, over 4,400 pictures). All confirmed here before the fix.

| Finding | What was done |
|---|---|
| M1 `Window(h, 0)` / `RenderedClient(h, 0)` refused every window with a title bar: Windows draws a classic frame into the surface and removes the mark; callers of the 416 library and 449 lost their picture | the mark is checked before, only the size after; 18 new rows (four windows, twice each, both methods; a window resized every 15 ms: 201 pictures with flag 0, 21 with flag 2, 0 foreign pixels) |
| M2 the decision item: 14 files of 511, not 8; the push of branch 512 contradicts the records; the customer names of 033 not named | item rewritten, each point checked in Git and by eye |
| M3 the guard took a closing `"""` for an opening one and skipped the code after it | docstrings are found with `ast`, every other string is scanned; tests for the layout. Nothing in the tree had been hidden |
| S1 067's volume picture, the SID in 2 pictures of 458 | 067 is the maintainer's own: listed; 458 masked; the SID in text logs listed (option C) |
| S2 the 376 probe sampled three times slower | the helper reads the frame and the wanted area only; probe run again (above) |
| S3 `*out = GetWindowDC(h)`, `import os, mss`, `&PrintWindow`, `EntryPoint = @"..."`, `.sh .tsx .cxx`, `build` / `dist` under `specs/` | seen now, with tests |
| N1 the reason of a refusal on a worker thread was lost | one reason for the process; 512's plug-in probe prints it |
| N2 some callers end with an exception on a refused picture | left: loud, and no wrong picture is saved |
| N3 the run's scratch folder with extracted pictures | deleted at the end of the run |

**Review 2** (independent, refute-first): 2 MUST, 1 SHOULD, 6 NOTE; the findings of review 1 resolved.

| Finding | What was done |
|---|---|
| M1 the first fill of a `WS_CLIPCHILDREN` window can leave out a child that paints nothing (seen beside a popup that changes its size while it paints), `FillRect` succeeds and the frame is grey: the child showed the screen | reproduced as the first rows of the probe: 3 of 3 runs leak (9,790 colours) before, 0 of 7 after. The surface is read back and filled again until every pixel was seen grey once; not reached = the mark is taken away and the picture refused |
| M2 081 did not load the helper: it stopped at the first picture | loaded, run live (above). The build guard now refuses a script that names the helper and loads it neither itself nor through a library |
| S1 the control rows failed on a uniform screen | such a control is NOT DRIVEN, not PASS or FAIL, and counted |
| N3 empty client area without a reason; N4 right-to-left windows measured from the wrong edge; N5 `GetMethod("PrintWindow")`, `desktopCapturer`; N6 the table above | fixed |
| N1 thread objects wait for the garbage collector; N2 a window that paints its own frame is checked by its size only | left: no leak was found by 500 and 493 pictures |

**Review 3** (independent, refute-first): 1 MUST, 1 SHOULD, 3 NOTE; the findings of review 2 resolved.

| Finding | What was done |
|---|---|
| M1 the read-back of review 2 refused every maximized window and every window over the edge of the screen: a DC paints nothing there | pixels outside of the monitors are not asked to be grey and are painted grey in every picture (they keep older content, seen with a window moved over the bottom edge); a window that moves while its picture is taken is refused. 12 new rows: maximized, over the left and over the bottom edge, all four methods, 3 runs, 0 failed |
| S1 the load check of the guard matched names inside other names (`lib.ps1` in `fix_probe_lib.ps1`) and missed 120, 376 and four more | only dot-source statements count, whole file names, variables and chains of libraries followed, comments ignored; a test takes the load line away from every converted script and expects the finding |
| N1 the read-back also closed a leak of windows with a region | kept |
| N2 a surface made again between two passes at the same size | not produced in 1,100 pictures; left |
| N3 the scratch files of the run | deleted at the end of the run |

**Review 4** (independent, refute-first): 1 MUST (severity 4), 1 SHOULD (severity 4), 4 NOTE; the findings of review 3 resolved.

| Finding | What was done |
|---|---|
| M1 the grey mark survives when a window grows downwards while its side and bottom borders are off the screen or taken away by the program: the new part was not prepared | the mark counts only when the frame was read in every row and column on a monitor. Row "title bar only, grown": fails in all four methods with the helper of review 3, passes now. The first form of these rows (a window wider than the screen) passed with the old helper too and was replaced |
| S1 the test's window that changes its size while it paints had no end. The reviewer's own script left it running and Windows kept the surfaces: the computer's memory was used up (100 of 101 GB) until the process was ended | the first fix (a time limit on `Invalidate`) did not work, because growing asks for the next paint by itself: measured, 60 GB in two minutes before the process was ended. Now the window changes its size only when asked, 2 s at most, and the child process ends after 90 s |
| N1 grown rows could not tell black from the screen | the rows demand the grey of the helper |
| N2 two libraries of one name in the guard | the one beside the script counts; test added |
| N3 `Window` on a child outside of its parent gives black there | left: nothing foreign |
| N4 the leak appears after the first `GetWindowDC` | note only |

Found while the fixes were measured, and fixed:

- A frameless window that grew and shrank back between the check and the copy has its old size and a new surface: with the helper of
  review 3, 1 of 91 pictures showed the screen (72,338 colours). The window's events are watched now; 0 in 4 runs.
- `RenderedClient` cut the client area out with a size read after the picture: a strip of the window's own border could get into it
  (2 colours; not the screen). Cut out while the window is watched.
- Whole menus came out grey in 2 to 6 rows of the 511 probe, with the helper of review 3 as well: `PrintWindow` gives the last picture
  Windows composed, which was still the one of before the repaint. Such a picture is taken again; 511 has 0 FAIL in 3 runs since.

**No review 5.** The fixes of review 4 and the three above were tested as written here but **not reviewed again**: on 2026-12-23 at 20:44
the maintainer decided to close the feature now (passed on by the supervising session of the batch).

## Known limits

- A window that changes its size all the time gives few pictures (0 to 10 in 2.5 s with flag 2); the rest is refused.
- A menu that closes itself while its picture is taken gives none; the 511 and 512 probes open it again.
- Not run with the final helper: 081, 120, 409, 418, 460, 512, 514 (run with the helper of reviews 1 to 3); never run: 071 and the
  regression suite (see *Checks*).
- A picture that is wholly grey means the window painted nothing: look at every picture before committing it.
