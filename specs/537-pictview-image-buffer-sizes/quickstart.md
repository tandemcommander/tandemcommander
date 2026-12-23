# Quickstart: checking feature 537

1. `build.cmd`, then `saltests.exe`: 0 failed (the rules of `salimagebuf.h`).
2. `probe\build.cmd <root> <root>\src\plugins\pictview\wicengine.cpp <out>` and `<out>\bufharness.exe`: every row PASS.
   With the engine source of b8b08e795 the three "reduced" rows above the limit FAIL.
3. `python probe\fixtures.py <out>\fix`, `bufharness.exe --file <out>\fix\*`: every file ends with a code, no crash.
4. `specs\120-pictview-leftovers\probe\pixharness\build_and_run.cmd`: exit code 0 (pictures unchanged).
5. `probe\pv537_probe.ps1` on the hidden desktop: a file claiming 40000 x 30000 points gives the usual message and
   Image Information says 4800000000 bytes.
