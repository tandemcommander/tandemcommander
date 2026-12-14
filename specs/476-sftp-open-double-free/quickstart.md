# Quickstart - 476 validation

Prerequisites: VS2022 C++ tools, Python 3 with paramiko (`pip install paramiko`).

1. From the repository root (PowerShell): `cmd /c src\plugins\sftp\test\run_hostile_open.cmd`
   - Expected: 8 rows `PASS`, `TOTAL: 8 / 8 passed`, exit 0.
2. Negative control: copy `src\common\dep\libssh2` at the parent of the fix commit to a folder
   (`git worktree add <dir> <commit>`), then `cmd /c src\plugins\sftp\test\run_hostile_open.cmd <dir>\src\common\dep\libssh2`
   - Expected: rows `opendir okbad` and `open okbad` FAIL with
     `double-free: libssh2 freed <ptr>, which is not a live block of this session`; `TOTAL: 6 / 8`, exit 1.
3. `.\build.cmd` - `BUILD SUCCEEDED` (the sftp plug-in compiles the patched `sftp.c`).
