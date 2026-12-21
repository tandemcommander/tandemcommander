# Fix log - 522-plugin-encoding-strict

Backlog item `plugin-encoding-scan-strict-in-build` (with the merged `dbviewer-field-length-separator`,
`renamer-wtf8-names-shown-as-mojibake`, `uniso-hfs-names-lossy-surrogates`,
`uniso-joliet-file-names-wtf8-garbled`).

## Measurement at c8d37d8f4 (main, before the feature)

`python tools/check_encoding.py --plugins` -> `TOTAL: 18 finding(s)`, exit 0 (report only).
`build.cmd` runs `check_encoding.py --strict` (core) only.

Shipped plug-ins (plugins.cfg on), 8 findings:

| File:line | Rule | Verdict |
|---|---|---|
| dbviewer/dialogs.cpp:551 | utf8-to-legacy-sink | real (merged item) |
| renamer/preview.cpp:140 | strict-probe-rejects-wtf8 | real (merged item) |
| uniso/uniso.cpp:146 | strict-probe-rejects-wtf8 | real (merged item, Joliet file names) |
| uniso/hfs.cpp:325 | lossy-lenient-at-intake | real (merged item, HFS+ volume name) |
| uniso/hfs.cpp:566 | lossy-lenient-at-intake | real (merged item, HFS+ entry names) |
| tar/tardll.cpp:149 | strict-probe-rejects-wtf8 | real - open item `tar-wtf8-names-read-in-code-page`, fixed here (spec Clarifications) |
| gitclient/askpass/tcgitaskpass.cpp:43, :47 | lossy-lenient-at-intake | false positive (prompt, own pipe name / token, `get`/`store`/`erase`, image name vs `ssh.exe`) |

Off plug-ins, 10: automation 4, checkver 2, mmviewer 1, unmime 3 (each has a parked item).

## speckit-analyze

Run 1: no CRITICAL, no HIGH. MEDIUM C1 (FR-006 does not repeat the fail-closed rule of the
contract) and LOW I1 (DB Viewer probe row vs the assumption) accepted: the contract binds T016, the
probe records the row NOT DRIVEN if it cannot drive it.

## Reproduction before the fix (probe on the Debug build of the branch before any code change = main)

Fixtures: `probe/mkimg522.sh` (WSL xorriso, ASCII placeholders) + `probe/img522.py` (patch to the lone
surrogate; TAR with raw name bytes; FoxPro DBF with a 1024-byte character field).
`tools\run_on_hidden_desktop.ps1 ... enc522_probe.ps1 -Label before` -> `probe/result_before.txt`:
PASS 9, FAIL 5:

| Row | Before |
|---|---|
| U-HFS0 / U-JOLIET0 (controls, unpatched seeds) | PASS |
| U-HFS | FAIL - extracted `HFS (TC522H)/Lone\uFFFD.txt` |
| U-JOLIET | FAIL - extracted `a\u00ED\u00A0\u20AC\u00C4\u0164.txt` (whole name re-read in cp1250) |
| U-TAR | FAIL - the same garbled name for T1; `b\u00E9.txt`, `cp\u010D.txt` right |
| R-RENAMER | FAIL - preview old / new name `Lone\u00ED\u00A0\u20AC.txt` |
| D-DBVIEW | FAIL - length `1\u00C2\u00A0024 bytes` |

Measured on the way: DB Viewer shows a field length only for DBF tables - CSV columns carry
`FieldLen = -1` (`parser.cpp`), so the item's note "more common in CSV columns" does not hold; FoxPro
character fields reach 32 KB (the decimal byte is the high byte), which the fixture uses.
The xorriso ISO 9660 + HFS+ hybrids show "Cannot read sector #00000020." twice at the open - also the
unpatched control; recorded by feature 322 already, not this feature's subject (the HFS+ rows accept it).

## What changed

- `src/plugins/shared/splnameread.h` (new, header-only): `SplStoredNameIsU8` = NULL / ASCII / WTF-8
  (`SplIsWtf8`, feature 381).
- TAR `tardll.cpp` `ConvertNameToU8` and UnISO `uniso.cpp` `EnsureU8Name` use it (the strict probe is
  gone; the code-page branch is unchanged).
- UnISO `hfs.cpp`: `GetRootName` and `ListRecord` convert with `SplWToU8` (WTF-8, total).
  `hfs.h`: `HFS_ROOT_NAME_U8` = 3 * 255 + 1. `udfiso.cpp`: the volume name buffer is
  `HFS_ROOT_NAME_U8` bytes (it was 128: a long non-ASCII name failed and the part had no label),
  `partPath` holds `\HFS (` + a whole name + `)`; the label is used only when the folder part stays
  within `SAL_LISTING_PATH_MAX_BYTES` (else `\HFS`, as with no name) - refused, never cut.
- DB Viewer: `fieldlen.h` (new, header-only) `DbvSizeTextToW` - the `NumberToStr` text found inside the
  `PrintDiskSize` text is decoded as UTF-8, the words around it in the code page; `dialogs.cpp` hands the
  result to the list with `ListView_SetItemTextW`. No plug-in interface change, no new string.
- Renamer `preview.cpp`: `SplU8ToW` (WTF-8) first, the code-page fallback kept.
- Git Client askpass: two `encoding-check: allow lossy-lenient-at-intake` markers with the reason.
- `tools/check_encoding.py`: `--plugins --strict` (shipped set from `check_cp_calls.guarded_projects` /
  `project_sources`, problems fail closed, `[shipped]` / `[report only]` tags, `SHIPPED:` line) and
  `--self-test-plugins` (planted lines in memory: dbviewer -> shipped, unmime and
  shared/lukas/utildlg.cpp -> report only).
- `build.cmd`: runs `check_encoding.py --plugins --strict` after the core's scan; output only on failure.

## After

- `python tools/check_encoding.py --plugins --strict` -> `SHIPPED: 0`, `TOTAL: 10` (the off plug-ins),
  exit 0, 4.2 s. On main's tree (c8d37d8f4, the new script copied into a worktree): `SHIPPED: 8`,
  exit 1 - exactly the 8 rows of the table above.
- `--self-test-plugins` -> PASS (3 / 3).
- Negative control of the build: a planted `ListView_SetItemText(hwndList, 0, 0, (char*)fileName)` at
  the end of `dbviewer/dialogs.cpp` -> `build.cmd` exit 1, "Plug-in encoding guard FAILED", the line
  tagged `[shipped]`; the same line in `unmime/unmime.cpp` -> `[report only]`, exit 0. Both reverted.
- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd` -> BUILD SUCCEEDED; `saltests: 662253 checks, 0 failed` (new `TestEncoding522`).
- Mutation of `SplStoredNameIsU8` back to the strict probe -> `saltests: 3 failed` (the three WTF-8
  names, `enc522_tests.inc(23)`); reverted, rebuilt, 0 failed.
- Probe `-Label after` -> `probe/result_after.txt`: PASS 14, FAIL 0, NOT DRIVEN 0; registry restored and
  identical.
- `BL log tar-wtf8-names-read-in-code-page`: its site is changed by this feature (the run does not
  change the item's status).

## Findings fixed on the way

None so far.
