# Closing report - 553-7zip-2606

Backlog item: update-the-7-zip-engine-from-26-03-to-26-06 - Update the 7-Zip engine from 26.03 to 26.06 (three releases fix vulnerabilities)
Outcome: closed

## What changed

- `src/plugins/7zip/7za/`: the subset of 7-Zip 26.06 (66 of 527 files changed), archive SHA-256
  `a4e374c8f864f51df48c2cfd0e1413ec3b2ea030deae852d6a655402ebb61ac4`; the patch of `C/Threads.c` kept. `TC-PATCHES.md` has the version and the steps of an upgrade.
- 26.06 is named in `doc/third_party.txt`, `README.md`, `architecture/02, 04, 09, 12, 13`; `tools/check_vendored_versions.py` (run by the build) compares 12 places.
- `CHANGELOG.md` entry. No text, setting or interface of the plug-in changed.

## Measurements (before / after, commands)

| | 26.03 | 26.06 |
|---|---|---|
| `run_engine_probe.py`, Debug and Release | 0 failed | 0 failed |
| listing 10,000 entries, Release / Debug | 0.018 / 0.031 s | 0.018 / 0.028 s |
| read error in a RAR with PPMd | the reading's error, no crash | the same |
| 600 damaged archives | - | no crash, the same answers as 26.03 |

The fixed defect of the RAR decoder is undefined behaviour in the source; it did not show as a crash in our build, and nothing claims it did.

## Checks

Encoding guard TOTAL: 0; `build.cmd full` BUILD SUCCEEDED; saltests 778877 checks, 0 failed; version check TOTAL: 0, its 5 tests OK. GUI probes on the
hidden desktop: `rar553_probe.ps1` PASS 8, 204 PASS 4, 176 PASS 4, 119 PASS 8 (5 NOT DRIVEN), 093 PASS 29, no FAIL. Release: the engine was measured by
the driver, not in the program's windows.

## Reviews (findings and what was done)

One, without a MUST; 2 SHOULD and 5 NOTE, all corrected (`fix-log.md`, *Review*).

## Owed to a person

Nothing. The prepared 0.7.0 tree (`Release_x64`, signed on 2026-12-25) still has the engine 26.03; the update is in the next build.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The version check did not know 7-Zip.
- `Restore-Reg` of the shared probe library did not finish below PowerShell 7.

## New Inbox items (slug - title)

None.
