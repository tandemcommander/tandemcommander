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

None outside the review findings (section *Review*).

## Review

### Second opinion (codex, read-only, on 28a42f604; input, every claim checked)

1. Shipped files missed by a case difference (`7zip` lists `..\fstreams.cpp`, the file is `FStreams.cpp`;
   `uniso` `blockedfile.cpp` / `BlockedFile.cpp`): **confirmed** - `shipped_plugin_sources` kept the
   project's spelling, the scan's path is the file system's. Fixed: the set is lower-cased and asked
   through `in_shipped`; `--self-test-plugins` gained the case `plugins/7zip/FStreams.cpp` (shipped).
2. `plugins.cfg` `dbviewer=ON` passes the build (`gen_plugins_filter.ps1` matches with PowerShell's
   case-insensitive `-match`, names may hold `-`) but `check_cp_calls.read_plugins_cfg` skipped the line
   - the plug-in left the guarded set of 521 and of this gate: **confirmed**. Fixed in
   `read_plugins_cfg` (any case, `-` in a name, names lower-cased; owners compared lower-cased);
   `check_cp_calls --self-test` gained the check (79 checks, 0 failed).
3. HFS+ label longer than before takes the listing's room: taken as **confirmed** in round 1 (wrongly -
   see round 2: before 522 such a name was the folder `\HFS\<name>`, the same room) as a regression of the first
   version - a name of 128..~245 bytes failed the old 128-byte conversion (part `\HFS`), the first version
   made it the label, leaving 255 - label bytes for every folder of the part (entries listed before would
   be left out). Fixed: `hfslabel.h` `HfsLabelAccepted` - the label keeps the old budget (name at most
   127 bytes) and the listing's limit; a longer name is refused whole, never cut. saltests cases incl. a
   negative control of the first version's rule (a 200-byte label).

### Round 1 (independent agent, refute-first, on 28a42f604)

- MUST M1 = codex 1 (reproduced: a sink line in `uniso/BlockedFile.cpp` was `[report only]`, exit 0).
  Fixed as above. Negative control after the fix: the same line -> `[shipped]`, `SHIPPED: 1`, exit 1;
  reverted.
- SHOULD S1: a missing `.vcxproj` of a shipped plug-in gave no problem (`project_sources` returns []).
  Fixed: a missing project file or one compiling no readable source is a problem (fails closed).
  Negative control: `dbviewer.vcxproj` moved away -> `problem: ... the project file of a shipped plug-in
  is missing`, exit 1; restored.
- SHOULD S2: the HFS+ label path had no real test - now `hfslabel.h` with saltests checks (above).
- NOTE N1: `rootName` uninitialised when `GetRootName`'s call-stack message formats it - fixed
  (`rootName[0] = 0` in `udfiso.cpp`). N2, N3: checked, nothing to do.
- `plugins.cfg` with `unmime=ON` (temporary) -> its 3 findings `[shipped]`, exit 1; restored.
- After: `--plugins --strict` SHIPPED 0 / TOTAL 10, exit 0; `--self-test-plugins` PASS (4 / 4);
  `check_cp_calls` OK; `.\build.cmd` BUILD SUCCEEDED (the gate passes); `saltests: 662260 checks, 0
  failed`; probe `-Label after` PASS 14, FAIL 0, registry restored and identical (a first re-run stopped
  in `Restore-Reg` at `Get-FileHash` - the hidden desktop's Windows PowerShell inherited PowerShell 7's
  module path; the import had run, the backup and the re-export were compared by hand: identical; the
  run repeated with the Windows PowerShell module path).

### Round 2 (independent agent, refute-first, on 938f4bc49) - no MUST

- Re-measured: main's tree with the new scripts SHIPPED 8 / exit 1, HEAD SHIPPED 0 / exit 0; 12 planted
  lines in shipped files (askpass helper, Renamer, UnISO, TAR) all `[shipped]`; `plugins.cfg`
  `dbviewer=ON` / `unmime=On` controls as expected; round-1 fixes M1, S1, N1 hold.
- SHOULD S1: the round-1 HFS+ premise was wrong. Before 522 a volume name that failed the 128-byte buffer
  left `bSkipRootParent` FALSE, so the root record was an entry and the part was `\HFS\<name>\...` -
  the same room as the label `\HFS (<name>)` (two bytes more). The round-1 budget of 127 bytes made a
  long name disappear (entries straight under `\HFS`). **Fixed**: `HfsLabelAccepted(pathLen, partLen)`
  = the folder part fits the listing's limit (the first version's rule); when it is refused, `udfiso.cpp`
  sets `HFS->bSkipRootParent = false` - the root stays an entry, exactly the state before 522 for a name
  that did not convert, so the name is never cut and never dropped. Spec clarification and edge case
  corrected; saltests cases rewritten (a 200-byte name is the label; the folder form is two bytes
  shorter; the limit boundary both ways). Not driven in the GUI: a long volume name changes the catalog
  key length, which `img522.py`'s byte patch cannot make; the refused branch restores the pre-522 state.
- SHOULD S2: the probe looked for a running copy only at the start. **Fixed**: `enc522_probe.ps1` uses
  `512-dark-program-wide/probe/tc512_foreign.ps1` (the portable edition does not share the key):
  refused at the start, `Assert-NoForeign` before every row and before the restore; a copy the probe did
  not start aborts it and leaves the key and the backup alone (counted as a failure).
- NOTE N1: `result_after.txt` predated round 1 - re-run after this round and committed (below).
- NOTE N2: `DbvSizeTextToW`'s fallback (number not found) uses the display text rule (CP_ACP), not `cp`;
  unreachable (mode 2 always holds `NumberToStr`'s text) and the caller passes CP_ACP - left.
- NOTE N3: `read_plugins_cfg` accepts a trailing comment the build rejects - only more lenient, left.
- After: `.\build.cmd` BUILD SUCCEEDED (gate passes); `saltests: 662259 checks, 0 failed`; `--strict`
  TOTAL 0; `--plugins --strict` SHIPPED 0 / TOTAL 10; `--self-test-plugins` PASS; probe `-Label after`
  -> `probe/result_after.txt` PASS 14, FAIL 0, registry restored and identical.

### Round 3 (independent agent, refute-first, on 5762172ce) - no MUST, no SHOULD

- Re-measured: HEAD SHIPPED 0 / TOTAL 10, exit 0; main's tree with the new scripts SHIPPED 8, exit 1;
  self-tests pass; of the 354 sources the shipped projects compile, the 43 read by neither scan are all
  vendored; saltests 662259 / 0 failed. The HFS+ refused-label path traced (`GetRootName`, the root
  record's class, listing, unpack, buffers): sound - it is the path a plain HFS+ track always takes.
- NOTEs (severity 1-3, the run closes - rule of 2026-12-20): N1 the `bSkipRootParent = false` line is
  not covered by a test (recorded above as not driven; the restored path is the `fsHFS` track's);
  N2 the label is 2 bytes longer than the pre-522 folder - an entry exactly at the listing limit under a
  128..248-byte volume name is now reported as left out; N3 CESU-8 pairs are kept as WTF-8 (by design,
  feature 381); N4 the gate adds about 4.3 s to every `build.cmd`. None goes to the Inbox (all at most
  severity 3 and inside the item's accepted design).
