# Research - 474 Registry Editor and DisableRegistryTools

## R1 Meaning of the values
- Decision: 0 / absent = allowed; any non-zero = the plug-in is refused entirely.
- Rationale: the Group Policy setting *Prevent access to registry editing tools* (User Configuration >
  Administrative Templates > System) writes `DisableRegistryTools` under
  `HKCU\Software\Microsoft\Windows\CurrentVersion\Policies\System`; its option *Disable regedit from
  running silently?* chooses between 1 and 2. With either, Windows' Registry Editor does not open its
  window; they differ only in `regedit /s` (silent import) - public sources disagree which value is
  which. The plug-in has no silent mode, so both refuse everything. The item's guess ("2 refuses edits
  and imports") is not regedit's meaning.
- Alternatives: 2 = read-only browsing (rejected: not what Windows does; a user would browse a registry
  the administrator closed).

## R2 Hives
- Decision: user and machine keys, blocked when either is non-zero.
- Rationale: the policy is a user policy, but administrators also set it under HKLM; honouring a
  restriction from either never allows what one forbids (conservative). The program's own policy root
  and its HKLM-wins semantics are a separate decision (`enterprise-decide-policy-root-and-semantics`) and
  are not needed for a Windows policy.

## R3 Value forms
- Decision: `REG_DWORD` or a 4-byte `REG_BINARY`; anything else is ignored.
- Rationale: the form Windows' policy readers accept and the core's `CSystemPolicies` already reads.

## R4 When to read
- Decision: at every entry point (no cache).
- Rationale: two registry reads per user action are negligible; a Group Policy refresh during a session
  takes effect without a restart.

## R5 Probe seam
- Decision: Debug-only environment variables naming scratch keys under HKCU, one per hive role.
- Rationale: a standard user cannot write the policy keys; writing the real HKCU value would block the
  maintainer's own regedit. Precedent: `TC_PROBE_POLICIES_KEY` (445).

## R6 Driving the plug-in's commands on the hidden desktop
- Decision: plug-in hot keys stored in the plug-in's `Menu\<n>\HotKey` and sent as key messages to the
  panel (technique of `specs/444-plugin-fkey-hotkeys/probe/hk444_probe.ps1`); paths through Change
  Directory (technique of 380).
