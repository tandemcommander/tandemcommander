# Research

## R1 What the loader does (measured, Windows 11 26300, `%TEMP%\tc560\toy`)

| Case | Result |
|---|---|
| program with `/DEPENDENTLOADFLAG:0x800`, a needed library only beside it | does not start, 0xC0000135 |
| the same with `0xA00` (program folder + System32) | starts, but a planted `version.dll` beside it is loaded |
| `0x800` and `<file name="dep.dll"/>` in the program's manifest | starts; `dep.dll` from its folder, `version.dll` from System32 |
| plug-in with `0x800` that needs a library already loaded from the program's folder | loads |
| `SetDefaultDllDirectories(DEFAULT_DIRS)`, bare `winhttp.dll` planted beside the program | the planted one is loaded |
| `LOAD_LIBRARY_SEARCH_SYSTEM32`, also with `LOAD_LIBRARY_AS_DATAFILE` | the system one |
| `LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR` with a relative path | error 87 |
| `SetDllDirectoryW(L"")`, then a child process looks into its current folder | finds the library: not inherited |

**Decision**: `0x800` + manifest entries for the runtime; hook for delay-loaded libraries; explicit System32 for loads by name.
**Added during implementation**: the rules of the process are `SYSTEM32 | USER_DIRS`, not `DEFAULT_DIRS` as the item writes. With `DEFAULT_DIRS`
the planting probe still found 7 of the 32 libraries taken from the program's folder (bcrypt, cryptbase, cscapi, propsys, secur32, userenv, wtsapi32):
libraries of Windows load each other with the rules of the process, and `DEFAULT_DIRS` contains the program's folder. Without it: 0. The four runtime
files are in memory before any plug-in, so a plug-in that imports them still loads.
**Rejected**: `0xA00` (no protection of the program's folder, the only place measured as exposed); static C++ runtime in all modules (memory
passed between modules, size); delay-loading all system libraries.

The manifest entry must not be in the Debug program: the runtime is not beside it, and a shell extension of another maker that needs
`vcruntime140.dll` could not load it. Hence two manifests, compared by the guard.

## R2 Shadow stacks, Spectre

`/CETCOMPAT` is a promise of the linker's user: no code that changes return addresses. Checked: no assembler, fibers, `SetThreadContext` or
`RtlRestoreContext` in the built code. The computer of the build (Zen 3) has shadow stacks, so probes run with them on. Libraries of others in the
process run in compatibility mode. `/Qspectre` as a plain option needs no extra libraries (the MSBuild property `SpectreMitigation` does and
stops with MSB8040; they are not installed here); static runtime code in two small helper programs stays without it.

## R3 fcremote

No runtime, own `operator new`, own entry point. **Decision**: the static runtime with its normal entry point, as `tcgitaskpass.exe`: it brings the
load configuration, the cookie and the guard functions. **Rejected**: a hand-written load configuration.

## R4 Vulnerability source

NVD (API 2.0, no key: 5 requests in 30 s) knows the C libraries by CPE; OSV knows npm packages by name and version and gives GitHub's severity.
Asking NVD for one exact version returns also entries without a version range (29 for SQLite 3.55.0) and nothing useful for versions it does not
know, so the check asks for the product and evaluates the ranges itself (offline tests with stored answers).
Tried on 2026-12-28: for libssh2 1.11.1 NVD has **CVE-2026-55200, critical**; its correction 97acf3d is in our copy since feature 538 - the first
recorded assessment. zlib 1.2.11 has two critical ones: the negative control.

## R5 SBOM format

CycloneDX 1.6 JSON. No time stamp or random serial number of the run: the serial is a UUID made from the content, so the same list and version give
the same bytes and `release.py` can compare.
