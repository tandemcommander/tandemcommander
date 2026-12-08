# G2 before / after harness (the askpass channel)

- `chan458.cpp`: loads a **Debug** `gitclient.spl` stand-alone and drives the plug-in's own server
  through its Debug-only test exports `GcTest458Chan` (`gccred.cpp`: `GcCredServerEnsure`, `GcPipeSd`,
  the accept thread, `GcServeClient`, `GcHandleAskpass`, `GcSessionAllowed`, the R1-3 fault seam
  `failnext`) and `GcTest458Purge` (`gcframe.cpp`: `GcFrameDestroyDrain`); it plays the clients
  itself (the shape of `evidence/R1/r1.cpp`): a Low-IL and a Medium read-only open, 1000 stalled
  read-only clients, a normal client, an askpass client killed during its question, a Git window
  destroyed with a question queued. Build: `cl /nologo /EHsc /std:c++latest chan458.cpp advapi32.lib`.
- `run.sh`: `CH=<chan458.exe> W=<work folder> run.sh <plug-in folder> [label flood_low flood_med served
  restart allowed askwatch askwatch_notice purge]` (private Git environment; the `allowed` fixture
  repository is made in `W`). Review round 1 (V1-5): `askwatch` expects `job-running=0` (a password
  question whose client died ends the network run's job), `askwatch_notice` `job-running=1` (a notice
  ends nothing).
- R1-4 (the token's copies) and leftover L2 (no job) run through `../g4/seam.exe` (flag 32) and
  `../g4/fixture.sh t12`; L1 end to end: `fixture.sh t4`.
- `results.log`: before (the plug-in at `1ceb73d2` with the seams added - no behaviour change) and after.
