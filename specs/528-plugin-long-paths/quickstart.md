# Quickstart - validating 528

1. `.\build.cmd` -> `BUILD SUCCEEDED`; `saltests.exe` -> `0 failed`; `python tools/check_encoding.py --strict` -> `TOTAL: 0`.
2. All probes run on the hidden desktop (`tools/run_on_hidden_desktop.ps1`) and restore the registry key.
   - Registry walk: probe 494 `-Only DEEP` -> 0 boxes (before: 25). Typed relative path: probe 380 `-Only LONG,CJK` -> the key opens.
   - Archives: `probe/` archive probe: members 300 / 1,000 / 5,000 deep in ZIP, 7z, TAR, CAB, ISO -> listed, viewed, unpacked, content compared.
   - Servers: SFTP and FTP on a local server, passive mode set, no listening socket of the program: folder 600 characters deep.
   - Focus: two registry values with the same first 259 bytes -> the right one is selected.
   - Old plug-ins: the 112 `regedt.spl` and `zip.spl` in the new program -> the same results as in the old one.
3. Contract: [contracts/plugin-api-113.md](contracts/plugin-api-113.md).
