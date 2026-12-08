# Review round 3 harnesses (the GUI probe's defects and leftovers)

Build outputs and work folders stay in scratch, never in the repository. A **Debug** `gitclient.spl` is
needed (the test exports are `_DEBUG` only).

- `r3.cpp` (`cl /nologo /EHsc /MDd /std:c++latest r3.cpp`; `/MDd`: the plug-in's debug heap is the
  program's): `r3.exe <gitclient.spl> <op>`
  - `jobclass` (A): `GcTest458JobClass` (`gcops.cpp`) - the class of the Git run each step of a job gets
    (`GcJobStepRun`, the step loop of `GcRunJob`) for the two-step pull, a pull with its stash, a
    one-command pull, Pull LFS Content, a tag pushed, a merge tool (455 P1) and a commit;
    `step=` is the step's class (`GcMakeRunStep`), `run=` the run's (the credential session's refusal and
    `GcRun`'s cancel go by it).
  - `detect <ms>` (D): `GcTest458Detect` (`gcgit.cpp`) - one `GcDetectGit(true)` as Options' Detect Again
    runs it, timed; still running after `<ms>` = `hung=1`. Run it with `GIT_CONFIG_SYSTEM` naming the
    never-answering pipe of `../probe458/hangpipe.ps1` (Git for Windows reads the system configuration
    even for `git --version`).
  - `ownssh <git.exe>` (G): `GcTest458Chan` op `ownssh` (`gccred.cpp`) - Git's own ssh the session uses
    for that Git program (the ssh_config alias resolution needs it).
  - `leak` (E): the debug heap's blocks left after `LoadLibrary` + `FreeLibrary` of the plug-in (its
    static objects): a block left there is what a Debug Tandem Commander reports at its exit in the
    "Detected memory leaks!" box.
- `shim.cpp` (`cl /nologo /EHsc /std:c++latest /Fe:git.exe shim.cpp`, in a folder of its own): a Git
  program outside the Git for Windows folder, as Scoop's `shims\git.exe` - it runs the real `git.exe`
  (`SHIM_TARGET`, default `C:\Program Files\Git\cmd\git.exe`) with its arguments and handles.
- H: `../g5/fixture.sh <plug-in folder> <work folder> cfgscan` (`GcTest458SignIn` op `cfgscan`).
- `results.log`: the RESULT lines before (HEAD `c1e425fe` + the round's seams, no behaviour change) and
  after.
