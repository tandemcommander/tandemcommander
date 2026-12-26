# Quickstart: checking the engine

1. `specs\087-7zip-2603-rar\probe\build_7zdrive.cmd` -> `built ...7zdrive.exe`.
2. `python specs/087-7zip-2603-rar/probe/run_engine_probe.py <7za.dll>` -> `0 failed`.
3. `python specs/553-7zip-2606/probe/engine553_probe.py <new 7za.dll> --old <26.03 7za.dll>` -> `0 failed`.
4. `python tools/check_vendored_versions.py` -> `TOTAL: 0`.

Engines are in `build\tandemcommander\<Config>_x64\plugins\7zip\7za.dll`; the 26.03 one is in the installed 0.6.1
or is built from a commit before this feature.
