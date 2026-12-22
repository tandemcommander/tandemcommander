# Contract: managed installations and downgrades

1. The table of `data-model.md` is the default. It is decided in one place, `UpdiDecideNotifyOnly()` in `src/updinstall.cpp`.
2. **Policy** (item `policy-update-check-and-install`): a policy value replaces the default there, in both directions. The user's stored level never does.
3. **MSI** (items `msi-installer-build`, `msi-inno-coexistence-and-updater`): an MSI installation is notify only for everybody, administrators included. It is recognised before the `_is1` entry is read. No policy may switch self-installing on for it.
4. Notify only: no download, no plan, no installer start, no download link; the version, "the administrator installs it" and the release notes are shown.
5. **Installer**: an installed version of the same kind (all users / per user) that is higher than the installer's ends Setup with exit code `1` before any change. The log says `Feature 534: refused`. No window in a silent run. The same or a lower version installs.
6. Not a downgrade: the entry's program file is missing, or its version is not a number the installer can read.
