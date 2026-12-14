# Quickstart - validating 480-zip-unshrink-bounds

1. Build: `.\build.cmd` -> `BUILD SUCCEEDED`.
2. Unit rules: `build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `saltests: <n> checks, 0 failed`;
   `TestUnshrink480` covers every refusal (guard zones intact), valid streams (round trip, old decoder,
   code sizes 9..13, partial clears) and the random campaign.
3. Measurement harness (old code): `specs/480-zip-unshrink-bounds/probe/before/` - see `fix-log.md`.
4. Probe archives: build `probe/mkshrink480.cpp`, run it into a folder under `%TEMP%`; `7z t` on the valid
   archives -> `Everything is Ok`, the crafted ones -> data errors.
5. GUI probe on the hidden desktop: `probe/zip480_probe.ps1` - the valid archive tests and extracts
   byte-identically; each crafted archive shows the data-error message, no crash, no hang.
6. Mutation pass: `probe/mutate480/` - no guard hit, no ASan report, no hang.
