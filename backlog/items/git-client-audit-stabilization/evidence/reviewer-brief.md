# Brief for every reviewer of the Git Client plug-in (Tandem Commander)

Repository: D:\Projects\tandemcommander (branch main, clean). Pure WinAPI C++20, MSVC.
Subject: the **Git Client plug-in** - `src/plugins/gitclient/*` (~27k lines) and its pure,
header-only rules in `src/common/salgit*.h` (salgitrules.h, salgitparse.h, salgitpatch.h,
salgitprogress.h, salgitgraph.h, salgitpage.h; tested by saltests in `src/tests/` or wherever
`grep -rl salgit src --include=*.cpp` finds them). It was built in features 449, 451, 452:
read their entries in `specs/FEATURE-HISTORY.md` (search `^- 449-`, `^- 451-`, `^- 452-`) and,
as needed, `specs/449-git-client-plugin/`, `specs/451-git-operation-progress/`,
`specs/452-git-client-new-tab-panel/` (spec.md, fix-log.md, contracts/). Project rules:
`CLAUDE.md` (Standing rules: UTF-8/WTF-8 names, never cut a path, never lose user data, plugin
rules, registry through SalCfgBaseKey, ...).

Goal of the whole exercise: **stabilization, not new features**. Find real defects: wrong
behaviour, crashes, hangs, leaks, races, data loss, security holes, violations of the standing
rules. Feature ideas / UX wishes are out of scope (existing backlog items cover many:
`backlog/items/git-client-*`).

## Rules
- **Do not edit, create or delete any file in D:\Projects\tandemcommander** (and no git
  commands that change state there: no checkout, stash, commit, worktree add into the repo
  folder). Scratch work goes into your own temp folder under %TEMP% (e.g.
  `%TEMP%\gcrev-<yourarea>\`). You MAY: read everything, run `git` read-only, write and compile
  small standalone C++ test programs against the header-only `src/common/salgit*.h` in your
  temp folder (MSVC: find vcvars via `"C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath`,
  then `VC\Auxiliary\Build\vcvars64.bat`; compile with `cl /std:c++latest /EHsc /utf-8 /I D:\Projects\tandemcommander\src\common ...`;
  some headers may need precomp-like includes - figure it out or skip), create throw-away git
  repositories under `C:\gcrev_<area>\` (NOT under %TEMP% or the user profile - the profile
  is itself a Git working tree), and run `git.exe` there to check how Git really behaves.
- Do **not** start tandemcommander.exe or any GUI, do not run `build.cmd`, do not touch the
  registry. Static analysis + experiments with git.exe + small compiled tests only.
- **Refute-first**: for every candidate finding, try to disprove it (is it reachable from a
  user action? is it guarded elsewhere? does git really behave so?). Report only what
  survives, and say how sure you are (CONFIRMED by experiment / by code trace, or PLAUSIBLE).
- Time box: about 60-75 minutes. Never wait on a single command longer than 5 minutes.
- Bash is Git Bash on Windows; PowerShell is also available.

## Report format (your final message - it is all the coordinator sees)
For each finding:
```
### F<n>: <one-line title>
Severity: 1-10 (10 = data loss / remote code execution / crash on a common path; 7-9 = crash,
  hang, leak, security hole, wrong result on a plausible path; 4-6 = wrong behaviour on an
  unusual path; 1-3 = cosmetic / hardening)
Confidence: CONFIRMED (how) | PLAUSIBLE
Where: file:line (function)
Defect: what is wrong
Reproduction: concrete steps / input / git setup -> wrong result
Fix: the smallest correct fix
Test: how to prove it (saltests check on a pure rule, a git fixture, or a GUI probe row)
```
Rank most severe first. End with a short list of areas you checked and found sound (so the
coordinator knows what was covered), and anything you could not check.
