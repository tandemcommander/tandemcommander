# Contract: the help services of the plug-in interface after 548

Nothing is removed or renumbered; `LAST_VERSION_OF_SALAMANDER` stays.

| Member | Behaviour |
|---|---|
| `CSalamanderGeneralAbstract::SetHelpFileName` | as before |
| `CSalamanderGeneralAbstract::OpenHtmlHelp` | the file is in the help folder: opens it, as before. Otherwise FALSE, no box, whatever `quiet` says |
| `CSalamanderGeneralAbstract::OpenHtmlHelpForSalamander` | FALSE, no box: the program has no manual |
| `MSGBOXEX_HELP`, `MSGBOXEX_PARAMS::HelpCallback` | as before |
| `CPluginInterfaceForMenuExtAbstract::HelpForMenuItem` | still in the interface, the program no longer calls it |
| `CGUIMenuBarAbstract::SetHelpMode` | as before |
| `winliblt` `SetupWinLibHelp`, `HelpID` | as before (source library of plug-ins) |

The headers and the library that declare these names for plug-ins are listed in `INTERFACE` of `tools/check_help_ways.py`; any other
place that needs one of them carries `// help way: <reason>`. The check refuses the rest.
