# Quickstart - feature 523

1. Build: `build.cmd full release` -> `build\tandemcommander\Release_x64\tandemcommander.exe`.
2. Run all four states (about 1-2 hours):
   `powershell -NoProfile -ExecutionPolicy Bypass -File tools\regression\run-regression.ps1`
   Expected: `summary.txt` lists every test in every state; exit code = FAIL rows.
3. One state, one group: `... run-regression.ps1 -States utf8-lpe0 -Tests view`.
4. Negative control (crash detection): unpack `build\tandemcommander-0.6.1-x64-portable.zip` to a folder and run
   `... -Build <that folder> -States cp1250-lpe1 -Tests view` -> the long-line view row is FAIL with a `crash:`
   reason; the same with the current build is PASS.
5. Negative control (disk): `... -Tests copy -Manifest <manifest with one added line>` -> `copy_*` FAIL `disk: MISSING=1`.
6. Host unchanged: the hash of `reg export HKCU\Software\Tandem Commander` and the clipboard text are the same
   before and after a run.
