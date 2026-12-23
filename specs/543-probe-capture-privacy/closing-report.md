# Closing report - 543-probe-capture-privacy
Backlog item: probe-captures-committed-by-earlier-features-may-show-the - Probe captures committed by earlier features may show the maintainer's screen
Outcome: closed

## What changed

- **One way to take a probe picture**: `tools/probe_capture.ps1` / `.cs` (contract in `contracts/probe-capture.md`). A pixel the window
  does not paint is grey in the picture, the frame included; a picture that cannot be guaranteed is not taken.
- **A build guard**, `tools/check_probe_captures.py` (tests beside it), refuses any other way in new scripts. 34 old scripts with 80 places
  are listed in `tools/probe_captures.tsv`.
- **Converted**: the probes of 071, 081, 120, 376, 511, 512 and 514, the libraries of 124, 416 and 449, the regression suite.
- **77 committed pictures masked** (`probe/mask543.py`, `probe/masks543.tsv`): what was behind the window, private folders and names.
- **Published history is not touched.** What it still holds and the options are in the decision item
  `published-history-holds-private-pictures`.
- Rules in `CLAUDE.md`, the stop rules of `/tandem-backlog-implement` and `tools/README.md`. Not visible to users: no changelog entry.

## Measurements

- An unpainted window on the hidden desktop: 59,823 colours of the real screen before, 1 (grey) with the helper.
- `probe/capture543_probe.ps1`: the helper of review 1 fails 20 rows, that of review 3 fails 6, the final one none in 4 runs.
- Memory: the test adds 2 GB for its run and gives them back; 600 pictures add 0.3 GB and give them back.

## Checks

- `build.cmd` BUILD SUCCEEDED; `check_encoding.py --strict` TOTAL: 0; `check_probe_captures.py` 0 findings, its 12 tests OK.
- With the final helper: 511 (menus of the viewer) and 376, 0 FAIL, registry identical. The other converted probes ran with earlier
  versions of it; 071 and the regression suite were not run (`fix-log.md`, *Checks* and *Known limits*).
- `saltests` not run: no program source changed.

## Reviews

Four independent reviews with 3, 2, 1 and 1 MUST findings, all fixed. **The fixes made after review 4, and three more found while they were
measured, were tested but not reviewed again**: the maintainer decided on 2026-12-23 to close the feature now (passed on by the
supervising session of the batch).

During review 4 a test window left running used up the computer's memory (100 of 101 GB); it was ended, nothing was lost that is known of,
and the test now limits itself.

## Owed to a person

- The decision item `published-history-holds-private-pictures`: whether published history is rewritten, and a look at GitHub for the
  deleted branch of 512 (the command is in the item; this run did not ask GitHub).

## Findings fixed on the way (severity 5 or less)

- 120, 376 and the libraries of 124, 416 and 449, which the item did not name, took pictures the unsafe way.

## New Inbox items

- published-history-holds-private-pictures - Published history still holds pictures of the real screen and of private folders
