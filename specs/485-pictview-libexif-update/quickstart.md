# Quickstart - validating 485

Prerequisites: VS 2022 (x64 tools), Python 3, the public sample set
`git clone --depth 1 https://github.com/ianare/exif-samples.git %TEMP%\tc_libexif\samples`.

1. Build the harness against the tree and against a copy of the old library:
   `probe\build_harness.ps1 -ExifDir src\plugins\pictview\exif -Out %TEMP%\tc_libexif\out_new`
   (old: a `git worktree` / `git archive` of 26410254 as `-ExifDir`).
2. Crafted inputs: `python probe\make_cve_inputs.py %TEMP%\tc_libexif\inputs`, then
   `exif_asan_harness.exe file <each .exif / .jpg>` - old: ASan error / divide by zero for the three
   CVE inputs; new: `ok` for all.
3. Mutation run: `exif_asan_harness.exe fuzz seeds.txt <n> <seed>` - new: `done ..., no crash`.
4. Listing comparison: `python probe\compare_listings.py` (old vs new listing of the 91 photos) -
   no entry lost, numbers equal, differences explained.
5. `build.cmd`, `dumpbin /exports build\...\plugins\pictview\exif.dll` - ordinals @1-@8.
6. GUI: `probe\pv485_probe.ps1` on the hidden desktop (crafted photos' Exif window) - before: the
   program ends; after: the window opens. Regression: 132 `thumb132_probe.ps1`, 267
   `pv267_probe.ps1`.
