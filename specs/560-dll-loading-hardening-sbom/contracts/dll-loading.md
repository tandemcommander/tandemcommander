# Contract: where libraries come from

| What | From |
|---|---|
| static imports of our x64 Release binaries | System32 (`/DEPENDENTLOADFLAG:0x800`) |
| `vcruntime140.dll`, `vcruntime140_1.dll`, `msvcp140.dll`, `concrt140.dll` | the program's folder: `<file>` entries of `src/manifest_release.xml` |
| delay-loaded libraries of the core | System32 (`__pfnDliNotifyHook2`) |
| the library of a mail program (Simple MAPI, `DLLPath`) | full path, `SAL_DLL_LOAD_OWN`: its imports from its own folder and System32, never PATH |
| everything `fcremote.exe` and `tcgitaskpass.exe` ask for | System32 (`SetDefaultDllDirectories` first in `WinMain`) |
| a library of Windows by name | `LoadLibraryExW(name, NULL, LOAD_LIBRARY_SEARCH_SYSTEM32)` |
| our own library, a plug-in, a language file | full path, `SAL_DLL_LOAD_OWN` (`saldllpath.h`): its own folder, System32, `AddDllDirectory` folders |
| a bare name asked for by a plug-in of others or by a library in the process | System32, `AddDllDirectory` folders; not the program's folder, the current folder or PATH |

For authors of plug-ins: libraries your plug-in imports are found in the plug-in's folder. Load another one by its full path.

The four runtime files must be there: without one of them the program does not start (0xC0000135), also when System32 has it - the manifest names the
one beside the program. The installer and the portable ZIP always hold them, and the build checks it (`tools/check_runtime_deps.py`).

A new runtime file shipped beside the program needs its line in `src/manifest_release.xml` (`tools/check_dll_loads.py` compares it with
`src/vcxproj/copy_vc_runtime.cmd`). A call that cannot say where to look is marked `// dll load: <reason>`.
