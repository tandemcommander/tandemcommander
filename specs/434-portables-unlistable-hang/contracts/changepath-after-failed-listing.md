# Contract - ChangePath after a failed listing (Portables framework, feature 434)

No plug-in ABI change: this records how the Portables plug-in now honours the existing contract of
`CPluginFSInterfaceAbstract::ChangePath` (`src/plugins/shared/spl_fs.h`):

> shortens the path ... when the path cannot be listed (ListCurrentPath returns FALSE for it)

Core side (unchanged, `CFilesWindow::ChangeAndListPathOnFS`, `src/fileswn2.cpp`): after
`ListCurrentPath` returns FALSE it calls `GetCurrentPath` and `ChangePath` again with that path.

Plug-in side (`CFxPluginFSInterface`, `src/plugins/portables/fxfs.cpp`):

1. `ListCurrentPath` returns FALSE only when the folder could not be enumerated whole; it then records
   (path, HRESULT).
2. The next `ChangePath` consumes the record. Same path (canonical form, the plug-in's own comparison):
   - the error box `IDS_FX_CHANGEPATHERRORFMT` naming the folder and the error, once;
   - the path is cut by one component, `*pathWasCut` = TRUE when the caller asked for it, return TRUE;
   - nothing to cut: return FALSE.
3. Any other path, or no record: unchanged behaviour.

Guarantee: the core's loop ends after at most (path depth + 1) passes.
