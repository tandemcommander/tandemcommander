# Quickstart - how to check 571

From the repository root:

1. `python tools/check_licence_files.py` -> OK, `LICENSE.txt` is GPL version 3.
2. `python specs/441-installer-licence-texts/probe/check_negatives.py` -> every variant as expected.
3. `git grep -niE "gplv2|gpl-2|gpl v2|version 2 or" -- ':!specs' ':!backlog' ':!release_notes' ':!tools/winget/manifests' | grep -v SPDX-License-Identifier`
   -> only history, licence texts and statements about the source files.
4. `python tools/check_third_party_notices.py`, `python tools/sbom/sbom.py check`, `python tools/test_translate_fit.py`,
   `python tools/release/test_release.py` -> pass.
5. `build.cmd full`, start the program, *Help > About*: version 3 or later. Git window > About: the same.
6. `git diff main -- LICENSE` -> nothing; no changed `SPDX-License-Identifier` line in `git diff main`.
