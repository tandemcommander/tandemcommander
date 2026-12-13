# Contract - the user namespace of Tandem Commander (feature 473)

Inter-process contract between copies of Tandem Commander built with feature 473 or later, of one user account (and the
feature's probe). Not part of the plug-in interface.

| Item | Value |
|---|---|
| Boundary descriptor name | `TandemCommanderUser` |
| Boundary SID | the process user's SID (`TokenUser`), nothing else |
| Namespace alias | `TandemCommander` |
| Namespace descriptor | `D:P(A;;GA;;;<user SID>)(A;;GA;;;SY)` |
| Object descriptor | the same |
| Configuration lock | mutex `TandemCommander\TandemCommanderLoadSaveRegistry` (portable edition: + its scope suffix), recursive per thread, bounded wait 20 s, then box |
| First-instance mark | mutex `TandemCommander\TandemCommanderFirstInstance`; the first copy creates it, later copies find it (`ERROR_ALREADY_EXISTS`) |
| Legacy-session mark | mutex `TandemCommander\TandemCommanderLegacyCfgSession`, held by a session that runs on the 0.1.x root; another start only checks it exists |
| Fallback (namespace unavailable) | `Local\TandemCommanderLoadSaveRegistry[suffix]`, `Local\TandemCommanderLegacyCfgSession` with the object descriptor; no first-instance mark - the copy is "not first" |
| Never used again | `Global\TandemCommanderLoadSaveRegistry_<SID>`, `Global\TandemCommanderFirstInstance_<SID>`, `Global\TandemCommanderLegacyCfgSession_<SID>` and their SID-less forms |

The box (`IDS_CFGLOCK_TIMEOUT`, before the language module the built-in English text):
`MessageBoxW`, buttons Retry (default) / Cancel, `MB_ICONWARNING | MB_TASKMODAL | MB_TOPMOST |
MB_SETFOREGROUND`, caption `Tandem Commander`.

After *Cancel* the section continues without the lock (the process then waits 1 s silently in each
later section until it obtains the lock again). A section that reads the configuration for the session
and was entered without the lock makes the session read-only (review 3): no save of the configuration
or of a plug-in's configuration for the rest of the session, and the notice `IDS_CFGREADONLY` once, when
the main window is free. A "Save In Progress" mark seen in such a section is the holder's running save,
never damage (review 2).
