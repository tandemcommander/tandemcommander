# Quickstart - validating 521

1. `python tools/check_cp_calls.py` -> `check_cp_calls: OK (...)`, with report lines for the off
   plug-ins and the projects outside the shipped build.
2. `python tools/check_cp_calls.py --self-test` -> `0 failed`.
3. `python tools/check_cp_calls.py --list` -> core and plug-in exceptions, each with a reason.
4. `.\build.cmd` and `.\build.cmd full release` -> `BUILD SUCCEEDED` (no C4995).
5. `python tools/check_cp_calls.py --negative-control` and `--negative-control --config Release` ->
   core and Checksum: added call fails with C4995, marked call compiles.
6. Shell extension: `msbuild src\vcxproj\shellext\salextx64.vcxproj /p:Configuration=Release /p:Platform=x64`
   with `OPENSAL_BUILD_DIR` set to a scratch folder -> builds.
7. GUI probe `specs/521-plugin-cp-calls/probe/` on the hidden desktop -> all rows PASS.
