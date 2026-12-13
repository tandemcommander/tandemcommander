# Contract - DisableRegistryTools in the Registry Editor plug-in (feature 474)

## Rule (`src/common/salregtoolspolicy.h`)
- `SalRegToolsPolicyValue(type, data, size, &value)`: true only for `REG_DWORD` / `REG_BINARY` with size 4.
- `SalRegToolsPolicyBlocks(userHas, user, machineHas, machine)`: true when a present value is non-zero.

## Reads
- User: `HKCU\Software\Microsoft\Windows\CurrentVersion\Policies\System`, value `DisableRegistryTools`.
- Machine: `HKLM\Software\Microsoft\Windows\CurrentVersion\Policies\System`, same value.
- The real Windows user's keys also in the portable edition (a property of the account).

## Debug seam (Release never reads it)
- `TC_PROBE_REGTOOLS_USER_KEY=<subkey of HKCU>` stands in for the user key,
  `TC_PROBE_REGTOOLS_MACHINE_KEY=<subkey of HKCU>` for the machine key. When either is set, the real keys
  are not read and an unset variable means that hive is absent.

## Refusal
- Box text `IDS_REGTOOLSDISABLED` (regedt 1155), the plug-in's error title; no registry access, no window
  of the refused command, no file written. A path change into the plug-in's file system returns "no path
  accessible" (`ChangePath` FALSE).
