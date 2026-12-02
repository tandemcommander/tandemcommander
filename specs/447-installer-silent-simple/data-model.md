# Data model: 447 installer-silent-simple

No stored data changes. The one "model" is the installer's decision of the install mode, fixed by
Inno Setup (research R4) and documented here as the table the probe and the documentation follow.

## Install mode decision (`PrivilegesRequired=admin`, `PrivilegesRequiredOverridesAllowed=dialog`, `UsePreviousPrivileges=yes`)

| Command line | Previous installation (`<AppId>_is1`) | Interactive run | Silent run with `/SUPPRESSMSGBOXES` | Silent run without `/SUPPRESSMSGBOXES` |
|---|---|---|---|---|
| `/CURRENTUSER` | any | per user, no elevation | per user, no elevation | per user, no elevation |
| `/ALLUSERS` | any | per machine, elevation | per machine, elevation (UAC prompt unless already elevated) | same |
| none | only HKLM | per machine, elevation | per machine, elevation | per machine, elevation |
| none | only HKCU | per user, no elevation | per user, no elevation | per user, no elevation |
| none | none | install-mode dialog ("all users" recommended) | per machine, elevation | **install-mode dialog is shown** (not unattended) |
| none | both | install-mode dialog | per machine (compiled default) | **install-mode dialog is shown** |

- A switch opposite to an existing installation makes a **second, separate installation** in that
  mode (spec Clarifications).
- "Elevation" from a non-elevated session is a UAC prompt; an unattended per-machine install is
  started from an elevated session.

## Wizard pages (interactive)

| Run | Pages, in order |
|---|---|
| Fresh install | [install-mode dialog unless a switch] -> Select Destination Location -> Select Additional Tasks (*Install*) -> Installing -> Finished |
| Update | Select Additional Tasks (*Install*) -> Installing -> Finished |

Removed: License Agreement, Disclaimer, Ready to Install.
