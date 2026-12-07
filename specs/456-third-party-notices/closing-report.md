# Closing report - 456-third-party-notices
Backlog item: the-third-party-notice-points-at-licence-texts-that-neither - The third-party notice points at licence texts that neither package carries
Outcome: closed

## What changed

- `doc/license/` (both packages take every `*.txt` there, feature 441): the Apache 2.0, MPL 2.0, Info-ZIP
  and MS-PL texts; the WebView2, md4c, libssh2 and bzip2 licences byte for byte; the generated
  `codeview_third_party.txt` (606,322 bytes) and `libssh2_file_notices.txt` (47,996 bytes).
- `doc/third_party.txt` rewritten for Tandem Commander: every reference is a file the packages carry;
  new or corrected entries for Info-ZIP derived codecs (ZIP, TAR), MD5 (RSA-derived), Allen diff, WTL,
  the VC++ runtime, the Code Viewer (bundled packages, engine, grammars, themes, MPL source statement),
  libssh2, bzip2 (both copies), Jan Patera (engine not included), and *Not part of these packages*.
- Generators `tools/codeview/build_notices.py` and `tools/build_vendored_notices.py`; check
  `tools/check_third_party_notices.py` run by `build.cmd`; tests `tools/test_check_third_party_notices.py`.
- `CHANGELOG.md` entry under `[Unreleased]`.

## Measurements (before / after, commands)

See `fix-log.md` *Measurement*, *Verification*, *Review*. The published 0.4.0 ZIP carried 10 licence
files; this build 19 (+ `iconsets\fluent\LICENSE-fluent.txt`). The check on the old notice: 3 findings
(the item's three defects); on round 1's notice: 13 findings (the embedded modules); now
`OK (249 Code Viewer assets, 22 file references)`.

## Checks (encoding guard, build, saltests, probes - with numbers)

- Encoding guard `TOTAL: 0`; `BL check` `TOTAL: 0`; tests 25 OK; `build_notices.py --check` and
  `build_vendored_notices.py --check` `equal`; `check_licence_files.py` 19 files.
- `.\build.cmd` and `.\build.cmd full release portable` `BUILD SUCCEEDED` (round-1 state; ZIP 648 files);
  ZIP audit: every reference resolves. Installer probe (441, hidden desktop) `-Label 456b`: 0 FAIL,
  `ZIP set 19, installed 19`, registry unchanged. saltests not run: no core or `src/common` code changed.
- Not rebuilt after round 2 (text-only change of the generated notice; the maintainer ended the run).

## Reviews (findings and what was done)

Round 1: 5 MUST (bundled npm packages, libssh2 file notices, MD5, Info-ZIP coverage, Jan Patera),
3 SHOULD, 3 NOTE - all fixed. Round 2: 1 MUST (13 embedded grammar modules) and 1 SHOULD (unshrink
licence) fixed; NOTE 2-5 left (low risk, listed in `fix-log.md`). The maintainer ended the loop after
round 2, so no third review ran.

## Owed to a person (the lines added to the release checklist)

None added. Two decision items for the maintainer (below and the WTL item).

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

The 7-Zip WzAes sentence (not compiled), WIL (not used by a shipped part), the fix-log M1 row.

## New Inbox items (slug - title)

- `decide-how-the-portables-plugin-may-ship-wtl-under-the` - decide how the Portables plugin may ship WTL under the Microsoft Public License
- `establish-the-licence-of-the-info-zip-derived-reduce-decoder` - Establish the licence of the Info-ZIP derived Reduce decoder and deflate code of the ZIP plugin
