# Research: 547

## R1 - Where the layout is changed

- **Decision**: at run time in `WM_INITDIALOG`, before `CCommonDialog::DialogProc`, which centres the dialog by its final size.
- **Rationale**: one dialog template stays, so no language file changes; every distance is measured from the controls, so languages and scaling follow.
- **Alternatives**: a second template (nine translations, two layouts to keep equal); the check box under the buttons (another look in the plug-in's panel).

## R2 - How far the buttons move

- **Decision**: by (bottom of the check box) - (lower bottom of the path field and the browse button); the buttons keep the distance they had from the row above.
- **Rationale**: moving them to the top of the check box would leave 3 px between the field and the buttons (measured: field ends at 52, box starts at 55, buttons 89).

## R3 - Hidden and disabled

- **Decision**: the hidden check box is disabled too.
- **Rationale**: Windows' dialog manager can still act on the access key of a hidden control that is enabled; Tab skips it in both cases.

## R4 - When the panel is asked

- **Decision**: at every opening in the loop of `ChangeDir`, not once before it.
- **Rationale**: the dialog comes back after a failed change; a change to a file system can leave the panel on a disk.

## R5 - Scaling

- **Decision**: Windows scales the open dialog itself (536: only dialogs that place controls *later* switch that off). Measured in Windows Sandbox: a start at 150 % and 200 %, and a change while the dialog is open.
