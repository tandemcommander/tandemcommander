# Quickstart: checking feature 539

1. `build.cmd`, then `saltests.exe`: 0 failed (the rule of `saldirstreams.h`).
2. `build.cmd full release`, then
   `powershell -File specs\539-folder-streams-on-merge\probe\ads539_sbx.ps1 -Builds after=<Release_x64> -Out <folder>`:
   every row PASS. The rows are described at the top of `probe\ads539_in.ps1`; with the build of 6ba1117ac every merge
   row FAILs and the controls PASS.
3. By hand: `mkdir a\D b\D`, `echo x > a\D:s`, move `a\D` to `b`: `more < b\D:s` prints x.
