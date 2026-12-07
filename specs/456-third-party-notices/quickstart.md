# Quickstart - validating 456

1. Unit tests and negative controls of the check:
   `python tools/test_check_third_party_notices.py` -> `OK`.
2. The check on the tree: `python tools/check_third_party_notices.py` -> `third-party notices: OK (...)`.
3. Regenerate the Code Viewer notices (needs npm and the network; only when the pins change):
   `python tools/codeview/build_notices.py` -> the file is unchanged (`git diff --exit-code doc/license`).
4. Build: `build.cmd` -> `BUILD SUCCEEDED` (runs both licence checks).
5. Packages: `build.cmd full release portable` -> the ZIP; list its `doc/license/` and resolve every
   reference of its `doc/third_party.txt` (SC-001).
6. Installer set: `specs/441-installer-licence-texts/probe/installer_licence_probe.ps1` on the
   hidden desktop (compiles a copy with its own AppId into `%TEMP%`, installs per user, compares
   with the ZIP list, uninstalls) -> 0 FAIL.
