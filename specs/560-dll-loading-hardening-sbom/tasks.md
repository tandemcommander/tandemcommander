# Tasks: Safe DLL loading, binary hardening, SBOM and vulnerability check

**Input**: plan.md, research.md, data-model.md, contracts/ | Order: US1, US2 (one Release build proves both), US3, US4, polish

## Phase 1: Setup

- [X] T001 Measure at HEAD: planting probe, dumpbin of the Release tree, loader experiment (`fix-log.md`, `research.md`)
- [X] T002 Move the planting probe with its proxy generator into `specs/560-dll-loading-hardening-sbom/probe/`

## Phase 2: Foundational

- [X] T003 `src/common/saldllpath.h` (full path or not, separators) with `src/saltests/dll560_tests.inc`

## Phase 3: US1 - a planted library is not loaded (P1)

**Independent test**: `plant560_probe.py`: 0 planted libraries loaded, all 21 plug-ins loaded

- [X] T004 [US1] `src/salamdr1.cpp`: restrict the DLL directories first in `MyEntryPoint`; delay-load hook asking System32
- [X] T005 [US1] `src/common/salfileio.cpp`: plug-ins, language files, `sqlite.dll` by full path with the DLL's own folder
- [X] T006 [US1] Loads by name in the core: `src/salamdr1.cpp`, `src/mapi.cpp`, `src/shiconov.cpp`, `src/shellib.cpp`, `src/shellsup.cpp`, `src/shexreg.c`
- [X] T007 [P] [US1] Loads in the shipped plug-ins: 7zip, filecomp (+ fcremote), ftp, peviewer, pictview, regedt, renamer, undelete, zip, gitclient under `src/plugins/`
- [X] T008 [US1] `src/manifest_release.xml` + `src/salamand.rc2`; `/DEPENDENTLOADFLAG:0x800` in `src/Directory.Build.targets`
- [X] T009 [US1] `tools/check_dll_loads.py` + `tools/test_check_dll_loads.py`, called by `build.cmd`

## Phase 4: US2 - protections of every binary (P2)

**Independent test**: `check_binary_hardening.py` fails on the old tree, passes on the new one

- [X] T010 [US2] `/CETCOMPAT`, `/Qspectre` in `src/Directory.Build.targets`; `/GS` of `src/vcxproj/sqlite/sqlite_base.props`; ASLR of the 7-Zip language files
- [X] T011 [US2] `fcremote.exe` with the static runtime, `/GS`, CFG: `src/plugins/filecomp/vcxproj/fcremote/`, `src/plugins/filecomp/fcremote/`
- [X] T012 [US2] `tools/check_binary_hardening.py` + `tools/test_check_binary_hardening.py`, called by `build.cmd` for Release
- [X] T013 [US2] Release build (normal and portable) in a folder of its own; planting probe after; shadow stacks on in the running program; crash report still written
- [X] T014 [US1] `probe/helpers560_probe.py`: helper library or program of each plug-in (7-Zip, PictView, File Comparator, Git Client, FTP with a library in `utils`, viewers, Google Drive database); start without an installed runtime, from a folder outside the code page, from a substituted drive; a started program still finds a library in its current folder (FR-005)
- [X] T015 [US2] Speed of unpack and checksum before / after

## Phase 5: US3 - the parts of a release are known (P2)

**Independent test**: SBOM valid against the published schema; a changed version makes the build check fail

- [X] T016 [US3] Find the missing versions (md4c, NanoSVG, WIL, PNGLite, ISZ SDK, ...) and write `tools/sbom/components.json`
- [X] T017 [US3] `tools/sbom/sbom.py` `check`, `generate`, `verify` + `tools/sbom/test_sbom.py`, `tools/sbom/README.md`; `check` called by `build.cmd`
- [X] T018 [P] [US3] `doc/third_party.txt`: versions of md4c, PNGLite, NanoSVG, the Code Viewer's packages
- [X] T019 [US3] `tools/portable/dist_summary.py` / `build.cmd dist` make the SBOM; `tools/release/release.py` `artifacts` and `body` check and list it; tests; `backlog/RELEASE.md`, `.claude/skills/tandem-release/`

## Phase 6: US4 - a known vulnerability is noticed (P3)

**Independent test**: passes for the present versions, fails for zlib 1.2.11, fails without an answer

- [X] T020 [US4] `sbom.py cve` (NVD ranges, OSV) with stored answers in `tools/sbom/fixtures/`
- [X] T021 [US4] `.github/workflows/vulnerabilities.yml` (weekly, on a change of the list, by hand), actions pinned
- [X] T022 [US4] Run it for the present versions, assess every critical entry in `tools/sbom/components.json`

## Phase 7: Polish

- [ ] T023 `architecture/04-dependencies.md`, `13-enterprise-readiness.md`, `06-plugin-architecture.md` (note for plug-in authors), `CHANGELOG.md`, `specs/FEATURE-HISTORY.md`
- [ ] T024 All checks of the run (encoding guard, build, saltests, probes), independent review

Parallel: T007 with T005/T006; T018 with T017. MVP: US1.
