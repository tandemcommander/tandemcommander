# Contract - probe seam of feature 445 (Debug builds only)

| Variable | Where | Effect |
|---|---|---|
| `TC_PROBE_POLICIES_KEY=<key under HKCU>` | `CSystemPolicies::LoadFromRegistry` (`src/salamdr5.cpp`), `#ifdef _DEBUG` | the key is read instead of `HKCU\Software\Microsoft\Windows\CurrentVersion\Policies\Explorer` (its values `RestrictRun` / `DisallowRun` and the subkeys of the same names, through the unchanged `LoadList` / `GetMyCanRun`). A value of 200 or more characters is ignored. |

Why: a standard user cannot write the real policy key (access denied, measured), and the probe must
drive the list loader and the check. Used by `specs/445-env-vars-wide/probe/env445_probe.ps1` (rows
`POLICY-*`, key `HKCU\Software\TC445Probe\Explorer`, created only when absent and removed afterwards).
Release builds do not contain the seam.
