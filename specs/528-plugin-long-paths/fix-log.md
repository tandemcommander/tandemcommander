# Fix log - 528-plugin-long-paths

## Measured (before, ea4a42b4f, Debug x64)

- `specs/494-regedt-topindex-deep/probe/topindex494_probe.ps1 -Only DEEP`: boxes per step 3, 5, 5, 5, 5, 2 (25 in all).
- `specs/380-regedt-full-path-cut/probe/regpath380_probe.ps1 -Only LONG,CJK`: "Unable to finish operation because of too long path name." for both relative paths.
- `src/common/sallistingname.h`: a folder part over 255 bytes is refused by the archive listing.
- Focus name: 525 already keeps 779 bytes (`backup3[SAL_FIND_NAME_U8]`), still by `lstrcpyn`.

## Rules for the probes of this run

- FTP / SFTP against a local server: passive mode in the probe's private configuration, a check that the program has no
  listening socket, no firewall rule added or changed (request of the session watching the batch: 527's probe made
  Windows Defender Firewall ask on the maintainer's desktop).
- `git ls-remote` of the branch-name dry run hung for minutes: the number 528 was taken from the local branches and `specs/`.
