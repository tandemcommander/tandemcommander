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
| 8 `captures_after8/hotkey_*` of 511 | the real screen in the frame | history of `main`, commit ad3b4d4b7, tag v0.6.1; masked in the tree since 610c4816c | decision |
| 12 `captures_before/*-window-surface__*` of 512 | the real screen in the frame | commit 0e4a088bd, only in three local `worktree-agent-*` branches | decision |
| 6 main windows of 032, 033, 034 | the maintainer's real folders | tree and history | masked |
| 2 of 039, 3 of 071 | a strip of the window behind the dialog | tree and history | masked |
| 64 of 512 (desktop listing 16, recent pictures 32, volumes 16) | private names | tree and history | masked |

Not masked, listed in the decision: pictures the maintainer attached (FR-003). Kept as harmless: the hot paths "Downloads" and
"Filmy", the tab names "Tandem", "Filmy", "AI", drive letters and free space, `C:\Users\pavel` in fixture paths (it is in many texts too).
The 8 of 511 are the only pictures of the real screen itself in the published history.

**The other probes named by the item**: 071 and 081 used `CopyFromScreen` (081 committed no such picture); 404, 405, 413, 423 and
458 use `GetDC(0)` only to measure a text - no pixel is read, their pictures come from PrintWindow and are clean. Found beyond the
item: 120, 376 (client DC), 511, 512 (window DC), 514, and three capture libraries that later probes load (124, 416, 449).

## What was done

- `tools/probe_capture.ps1` / `.cs`: the shared helper. It fills the surface grey, lets the window repaint, and takes the frame's grey
  as the mark that the surface is still the prepared one; anything it cannot guarantee is refused with a reason.
- 071, 081, 120, 376, 511, 512 (three scripts), 514, the libraries of 124, 416, 449 and the regression suite take every picture from it.
- `tools/check_probe_captures.py` in `build.cmd`; `tools/probe_captures.tsv` holds the 34 older scripts (80 places), it can only fall.
- 75 pictures masked by `probe/mask543.py` (`masks543.tsv`), each distinct picture looked at before and after.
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
| `probe/capture543_probe.ps1` on the hidden desktop | 0 failed rows (`probe/result_after.txt`); its control rows without the helper show the leak |
| 511 probe, `-Only pvonly` and `-Only dlg`, both themes | `ROWS: 0 FAIL` twice; 22 and 54 pictures, `--images` 0 to look at; looked at; registry restored, identical |
| 512 probes, `dark512_core -Only viewer`, `dark512_plugins -Only codeview`, Dark | 29 + 26 pictures, 0 NOT DRIVEN, looked at: what the window does not paint is grey (the client of Code View's window surface showed the real screen before) |
| the converted scripts and `tools/regression/native.cs` | parse and compile, 0 bad; 071, 081, 120, 376, 514, 124, 416, 449 and the regression suite were not run live |
| `tools/test_check_probe_captures.py` | 8 tests OK |
| `tools/check_probe_captures.py` | 0 findings; 34 old scripts, 80 places; runs inside `build.cmd` |
| `probe/mask543.py --check` | 75 pictures, 0 findings |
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
