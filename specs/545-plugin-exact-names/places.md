# Every place that gives Windows, the shell or a program a path (FR-006)

Written by `python tools/check_plain_paths.py --list` at the end of feature 545; the check itself is the list that stays
current. *exact*: the call gets the exact form (`\\?\...`), so Windows takes the name as it is written. *literal*: a fixed
text of the program or NULL. *plain*: the plain path is right there, the reason stands as a mark in the source.

Total: 501 places - 339 exact, 145 plain, 17 literal.

## src/common

| Place | Call | Judged |
|---|---|---|
| `salfolderpick.h:201` | `GetFileAttributes(folder)` | plain - a folder Windows reads as another one was left out above |
| `salfolderpick.h:205` | `SHCreateItemFromParsingName(folder, NULL, IID_PPV_ARGS(&item))` | plain - a folder Windows reads as another one was left out above |
| `salportscope.h:57` | `CreateFile(dir)` | plain - the folder the program itself runs from |
| `salsafereplace.h:113` | `CreateFile(p)` | plain - the caller gives the exact form (OWN in tools/check_plain_paths.py) |
| `salsafereplace.h:138` | `GetFileAttributes(path)` | plain - the caller gives the exact form (OWN in tools/check_plain_paths.py) |
| `salsafereplace.h:201` | `FindFirstFile(name)` | plain - the caller gives the exact form (OWN in tools/check_plain_paths.py) |
| `salsafereplace.h:231` | `MoveFileEx(tempPath)` | plain - the caller gives the exact form (OWN in tools/check_plain_paths.py) |
| `salsafereplace.h:238` | `GetFileAttributes(targetPath)` | plain - the caller gives the exact form (OWN in tools/check_plain_paths.py) |
| `salsafereplace.h:242` | `SetFileAttributes(targetPath)` | plain - the caller gives the exact form (OWN in tools/check_plain_paths.py) |
| `salsafereplace.h:247` | `ReplaceFile(targetPath)` | plain - the caller gives the exact form (OWN in tools/check_plain_paths.py) |
| `salsafereplace.h:251` | `SalPathIsGone(targetPath)` | plain - the caller gives the exact form (OWN in tools/check_plain_paths.py) |
| `salsafereplace.h:252` | `SalPathIsGone(tempPath)` | plain - the caller gives the exact form |
| `salsafereplace.h:257` | `MoveFileEx(tempPath)` | plain - the caller gives the exact form (OWN in tools/check_plain_paths.py) |
| `salsafereplace.h:261` | `SalPathIsGone(targetPath)` | plain - the caller gives the exact form (OWN in tools/check_plain_paths.py) |
| `salsafereplace.h:262` | `SalPathIsGone(tempPath)` | plain - the caller gives the exact form |
| `salsafereplace.h:269` | `MoveFileEx(tempPath)` | plain - the caller gives the exact form (OWN in tools/check_plain_paths.py) |
| `salsafereplace.h:281` | `SetFileAttributes(targetPath)` | plain - the caller gives the exact form (OWN in tools/check_plain_paths.py) |
| `salsamefile.h:233` | `CreateFile(path)` | plain - the caller gives the exact form (OWN in tools/check_plain_paths.py) |
| `salsamefile.h:247` | `GetFileAttributesEx(path)` | plain - the caller gives the exact form (OWN in tools/check_plain_paths.py) |
| `salsamevolume.h:145` | `SalGetFileIdentity(w)` | plain - the callers of SalVolumeGuardForPaths give the exact form |
| `salu8letter.h:97` | `LoadLibraryEx(L"", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32)` | literal |
| `webhost/webhost.cpp:253` | `CreateFile(path)` | plain - the log of a test in a debug build |
| `webhost/webhost.cpp:779` | `CreateCoreWebView2EnvironmentWithOptions(NULL, userDataFolder.empty() ? NULL : userDataFolder.c_str(), optio...)` | plain - the program's own data folder (TcWebUserDataFolder) |
| `webhost/webkeeper.cpp:228` | `CreateCoreWebView2EnvironmentWithOptions(NULL, udf.empty() ? NULL : udf.c_str(), TcWebBuildEnvOptions().Get(...)` | plain - the program's own data folder (TcWebUserDataFolder) |

## src/plugins/7zip

| Place | Call | Judged |
|---|---|---|
| `7zclient.cpp:1144` | `SalReplaceTargetOfLink(wName)` | exact |
| `7zclient.cpp:1170` | `SalReplaceWithTemp(wTarget)` | exact |
| `7zip.cpp:377` | `CreateFile(wFileName)` | exact |
| `7zip.cpp:393` | `DeleteFile(wFileName)` | exact |
| `7zip.cpp:408` | `RemoveDirectory(wDirName)` | exact |
| `7zip.cpp:421` | `GetFileAttributes(wFileName)` | exact |
| `7zip.cpp:434` | `SetFileAttributes(wFileName)` | exact |

## src/plugins/checksum

| Place | Call | Judged |
|---|---|---|
| `dialogs.cpp:654` | `FindFirstFile(wPath)` | exact |
| `dialogs.cpp:878` | `FindFirstFile(wPath)` | exact |
| `dialogs.cpp:915` | `FindFirstFile(wPath)` | exact |
| `dialogs.cpp:1119` | `GetSaveFileName(&ofn)` | plain - a folder or name Windows reads as another one is not offered (above) |
| `dialogs.cpp:1125` | `GetSaveFileName(&ofn)` | plain - no name and no folder is given |
| `dialogs.cpp:1162` | `GetFileAttributes(wExact)` | exact |
| `dialogs.cpp:1203` | `_wfopen(wFileName)` | exact |
| `dialogs.cpp:1728` | `CreateFile(wName)` | exact |
| `dialogs.cpp:1963` | `GetFileAttributesEx(wPath)` | exact |
| `misc.cpp:110` | `CreateFile(wFileName)` | exact |

## src/plugins/codeview

| Place | Call | Judged |
|---|---|---|
| `intake.cpp:27` | `CreateFile(w)` | exact |

## src/plugins/dbviewer

| Place | Call | Judged |
|---|---|---|
| `csvlib/csvlib.cpp:180` | `_wfopen(wFilename)` | exact |
| `dbflib/dbflib.cpp:77` | `_wfopen(wname)` | exact |
| `parser.cpp:297` | `CreateFile(wPath)` | exact |
| `parser.cpp:923` | `_wfopen(wFileName)` | exact |
| `parser.cpp:1034` | `CreateFile(wPath)` | exact |

## src/plugins/diskmap

| Place | Call | Judged |
|---|---|---|
| `DiskMap/GUI.ShellMenu.h:82` | `ParseDisplayName(this->_hWnd, NULL, pszPath, NULL, &res, NULL)` | plain - the callers refuse a name Windows reads as another one |
| `DiskMap/TreeMap.FileData.CZDirectory.cpp:223` | `FindFirstFile(wPath)` | exact |
| `DiskMap/TreeMap.FileData.CZDirectory.cpp:303` | `GetCompressedFileSize(wFilePath)` | exact |
| `DiskMap/TreeMap.FileData.CZFile.h:35` | `SHGetFileInfo(wPath, 0, shfi, sizeof(*shfi), flags)` | plain - a name Windows reads as another one was left out above |
| `DiskMap/TreeMap.FileData.CZFile.h:40` | `GetFileAttributes(wExact)` | exact |
| `DiskMap/TreeMap.FileData.CZFile.h:46` | `SHGetFileInfo(name, dir ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL, shfi,...)` | plain - only the text of the name counts (SHGFI_USEFILEATTRIBUTES), no file is looked at |
| `DiskMap/TreeMap.FileData.CZRoot.h:160` | `GetDiskFreeSpace(wPath)` | exact |
| `DiskMap/TreeMap.Graphics.CCushionGraphics.h:57` | `CreateFile(filename)` | plain - the file of a cushion, no caller at present |

## src/plugins/filecomp

| Place | Call | Judged |
|---|---|---|
| `dialogs.cpp:329` | `GetOpenFileName(&ofn)` | plain - a folder or name Windows reads as another one is not offered (above) |
| `dialogs.cpp:341` | `GetOpenFileName(&ofn)` | plain - the user's Documents or Desktop, no name |
| `fcremote/fcremote.cpp:113` | `GetFullPathName(drive, 0, NULL, NULL)` | plain - only "X:" - the current folder of that drive |
| `fcremote/fcremote.cpp:116` | `GetFullPathName(drive, dsize, driveDir, NULL)` | plain - only "X:" - the current folder of that drive |
| `fcremote/fcremote.cpp:199` | `LoadLibraryEx(exe, NULL, LOAD_LIBRARY_AS_DATAFILE \| LOAD_LIBRARY_AS_IMAGE_RESOURCE)` | plain - the program's own executable, two folders above this one |
| `fcremote/fcremote.cpp:341` | `CreateProcess(sal, NULL, NULL, NULL, FALSE, CREATE_DEFAULT_ERROR_MODE \| NORMAL_PR...)` | plain - the program's own executable, two folders above this one |
| `fcremote/fcremote.cpp:427` | `LoadLibrary(L"")` | literal |
| `filecomp.cpp:256` | `LoadLibrary(L"")` | literal |
| `viewwnd3.cpp:172` | `CreateFile(wPath)` | exact |
| `worker.cpp:233` | `CreateFile(wName)` | exact |

## src/plugins/folders

| Place | Call | Judged |
|---|---|---|
| `fs1.cpp:137` | `CreateFile(file)` | plain - the log of a test in a debug build |
| `fs1.cpp:158` | `CreateFile(file)` | plain - the log of a test in a debug build |
| `fs2.cpp:441` | `ShellExecuteEx(&se)` | plain - the folder is given by its ID list, not by a path |

## src/plugins/ftp

| Place | Call | Judged |
|---|---|---|
| `dialogs4.cpp:512` | `LoadLibraryEx(L"", NULL, LOAD_LIBRARY_AS_DATAFILE)` | literal |
| `dialogs4.cpp:515` | `LoadLibraryEx(L"", NULL, LOAD_LIBRARY_AS_DATAFILE)` | literal |
| `dialogs5.cpp:56` | `LoadLibraryEx(L"", NULL, LOAD_LIBRARY_AS_DATAFILE)` | literal |
| `dialogs5.cpp:58` | `LoadLibraryEx(L"", NULL, LOAD_LIBRARY_AS_DATAFILE)` | literal |
| `fs4.cpp:671` | `LoadLibraryEx(L"", NULL, LOAD_LIBRARY_AS_DATAFILE)` | literal |
| `ftputils.cpp:3384` | `CreateFile(w)` | exact |
| `ftputils.cpp:3400` | `DeleteFile(w)` | exact |
| `ftputils.cpp:3415` | `SetFileAttributes(w)` | exact |
| `ftputils.cpp:3430` | `CreateDirectory(w)` | exact |
| `ftputils.cpp:3445` | `RemoveDirectory(w)` | exact |
| `ftputils.cpp:3460` | `FindFirstFile(w)` | exact |
| `ssl.cpp:175` | `LoadLibrary(w)` | plain - the OpenSSL library in the plug-in's own folder or a bare system name |

## src/plugins/gitclient

| Place | Call | Judged |
|---|---|---|
| `askpass/tcgitaskpass.cpp:133` | `CreateFile(name.c_str())` | plain - the name of a pipe made by the Git Client |
| `gccommands.cpp:81` | `CreateDirectory(GcExact(dir).c_str())` | exact |
| `gccommands.cpp:98` | `CreateDirectory(GcExact(dir).c_str())` | exact |
| `gccommands.cpp:103` | `SetFileAttributes(GcExact(file).c_str())` | exact |
| `gccommands.cpp:104` | `CreateFile(GcExact(file).c_str())` | exact |
| `gccommands.cpp:112` | `SetFileAttributes(GcExact(file).c_str())` | exact |
| `gccommands.cpp:151` | `GetVolumePathName(f.c_str())` | plain - names Windows reads as another one were refused above |
| `gccommands.cpp:163` | `SHQueryRecycleBin(v.c_str(), &info)` | plain - the root of a volume, its files were checked above |
| `gccommands.cpp:163` | `GetDriveType(v.c_str())` | plain - the root of a volume, its files were checked above |
| `gccommands.cpp:178` | `SHFileOperation(&op)` | plain - names Windows reads as another one were refused above |
| `gccommands.cpp:191` | `GetFileAttributes(GcExact(path).c_str())` | exact |
| `gccommands.cpp:223` | `GetFileAttributes(exact.c_str())` | exact |
| `gccommands.cpp:233` | `CreateFile(exact.c_str())` | exact |
| `gccommands.cpp:246` | `FindFirstFile(GcExact(p + L"").c_str())` | exact |
| `gccommands.cpp:265` | `SetFileAttributes(exact.c_str())` | exact |
| `gccommands.cpp:266` | `RemoveDirectory(exact.c_str())` | exact |
| `gccommands.cpp:266` | `DeleteFile(exact.c_str())` | exact |
| `gccommands.cpp:270` | `SetFileAttributes(exact.c_str())` | exact |
| `gccommands.cpp:281` | `CreateFile(GcExact(file).c_str())` | exact |
| `gccommands.cpp:876` | `CreateFile(GcExact(path).c_str())` | exact |
| `gccommands.cpp:1052` | `GetFileAttributes(GcExact(mh).c_str())` | exact |
| `gccommands.cpp:1747` | `ShellExecute(HWindow, L"", GcStr(id == CM_GITDOCS ? IDS_L_GITLINK : IDS_L_LFSLIN...)` | plain - a web address of the program |
| `gccommands.cpp:2087` | `ShellExecute(HWindow, L"", top.c_str(), NULL, NULL, SW_SHOWNORMAL)` | plain - a folder Windows reads as another one was refused above |
| `gccommands.cpp:2965` | `GetFileAttributesEx(GcExact(AbsPath(f.Path)).c_str())` | exact |
| `gccommands.cpp:3253` | `CreateDirectory(GcExact((repo->Paths.CommonDir.empty() ? repo->Paths.GitDir : repo-...)` | exact |
| `gcconfig.cpp:448` | `CreateDirectory(GcExact(dir).c_str())` | exact |
| `gcconfig.cpp:450` | `CreateDirectory(GcExact(dir).c_str())` | exact |
| `gcconfig.cpp:452` | `CreateDirectory(GcExact(dir).c_str())` | exact |
| `gcconfig.cpp:453` | `GetFileAttributes(GcExact(dir).c_str())` | exact |
| `gccred.cpp:189` | `CreateDirectory(GcExact(dir).c_str())` | exact |
| `gccred.cpp:257` | `CreateFile(GcExact(lp).c_str())` | exact |
| `gccred.cpp:295` | `GetFileAttributes(GcExact(lp).c_str())` | exact |
| `gccred.cpp:367` | `FindFirstFile(GcExact(path + L"").c_str())` | exact |
| `gccred.cpp:388` | `CreateFile(GcExact(file).c_str())` | exact |
| `gccred.cpp:399` | `GetVolumePathName(GcExact(file).c_str())` | exact |
| `gccred.cpp:401` | `GetVolumeInformation(root.data())` | plain - the root Windows gave for the exact path |
| `gccred.cpp:408` | `GetNamedSecurityInfo(GcExact(file).c_str())` | exact |
| `gccred.cpp:457` | `MoveFileEx(GcExact(c.second).c_str())` | exact |
| `gccred.cpp:478` | `SalReplaceWithTemp(GcExact(path).c_str())` | exact |
| `gccred.cpp:500` | `GetFileAttributesEx(GcExact(path).c_str())` | exact |
| `gccred.cpp:524` | `CreateFile(GcExact(path).c_str())` | exact |
| `gccred.cpp:596` | `FindFirstFile(GcExact(path + L"").c_str())` | exact |
| `gccred.cpp:607` | `DeleteFile(GcExact(dir + n).c_str())` | exact |
| `gccred.cpp:666` | `CreateFile(GcExact(temp).c_str())` | exact |
| `gccred.cpp:680` | `DeleteFile(GcExact(temp).c_str())` | exact |
| `gccred.cpp:686` | `GetFileAttributesEx(GcExact(path).c_str())` | exact |
| `gccred.cpp:687` | `SalReplaceWithTemp(GcExact(path).c_str())` | exact |
| `gccred.cpp:693` | `MoveFileEx(GcExact(temp).c_str())` | exact |
| `gccred.cpp:698` | `SalPathIsGone(GcExact(temp).c_str())` | exact |
| `gccred.cpp:701` | `SalReplaceWithTemp(GcExact(path).c_str())` | exact |
| `gccred.cpp:708` | `GetFileAttributes(GcExact(temp).c_str())` | exact |
| `gccred.cpp:710` | `CreateFile(GcExact(path).c_str())` | exact |
| `gccred.cpp:729` | `DeleteFile(GcExact(temp).c_str())` | exact |
| `gccred.cpp:729` | `SalPathIsGone(GcExact(temp).c_str())` | exact |
| `gccred.cpp:733` | `DeleteFile(GcExact(temp).c_str())` | exact |
| `gccred.cpp:733` | `SalPathIsGone(GcExact(temp).c_str())` | exact |
| `gccred.cpp:760` | `DeleteFile(GcExact(c.second).c_str())` | exact |
| `gccred.cpp:794` | `GetFileAttributes(GcExact(p).c_str())` | exact |
| `gccred.cpp:826` | `GetFileAttributesEx(GcExact(oldPath).c_str())` | exact |
| `gccred.cpp:827` | `MoveFileEx(GcExact(oldPath).c_str())` | exact |
| `gccred.cpp:847` | `DeleteFile(GcExact(c.second).c_str())` | exact |
| `gccred.cpp:978` | `MoveFileEx(GcExact(path).c_str())` | exact |
| `gccred.cpp:1594` | `GetFileAttributes(GcExact(ssh).c_str())` | exact |
| `gccred.cpp:1692` | `CreateProcess(ssh.c_str(), cmdBuf.data(), NULL, NULL, TRUE, CREATE_NO_WINDOW \| CR...)` | plain - the ssh of Git or of Windows, started in the system folder |
| `gccred.cpp:2502` | `GetFileAttributes(GcExact(r).c_str())` | exact |
| `gccred.cpp:2744` | `CreateProcess(exe.c_str(), b1.data(), NULL, NULL, FALSE, CREATE_SUSPENDED \| CREAT...)` | plain - test code, the Git of the test |
| `gccred.cpp:2765` | `CreateProcess(exe.c_str(), b2.data(), NULL, NULL, FALSE, CREATE_SUSPENDED \| CREAT...)` | plain - test code, the Git of the test |
| `gcdialogs.cpp:296` | `GetFullPathName(path.c_str(), 0, NULL, NULL)` | plain - such a name was left as it is above |
| `gcdialogs.cpp:301` | `GetFullPathName(path.c_str(), n, &full[0], NULL)` | plain - such a name was left as it is above |
| `gcdialogs.cpp:506` | `GetFileAttributes(GcExact(path).c_str())` | exact |
| `gcdialogs.cpp:512` | `FindFirstFile(GcExact(path + L"").c_str())` | exact |
| `gcdialogs.cpp:540` | `GetFileAttributes(GcExact(repos).c_str())` | exact |
| `gcdialogs.cpp:554` | `GetFileAttributes(GcExact(target).c_str())` | exact |
| `gcdialogs.cpp:565` | `SHFileOperation(&op)` | plain - the dialog refused a target Windows reads as another folder |
| `gcdialogs.cpp:567` | `GetFileAttributes(GcExact(target).c_str())` | exact |
| `gcdialogs.cpp:679` | `GetFileAttributes(GcExact(target).c_str())` | exact |
| `gcdiffwnd.cpp:856` | `CreateDirectory(GcExact(dir).c_str())` | exact |
| `gcdiffwnd.cpp:861` | `CreateDirectory(GcExact(dir).c_str())` | exact |
| `gcdiffwnd.cpp:869` | `SetFileAttributes(GcExact(file).c_str())` | exact |
| `gcdiffwnd.cpp:870` | `CreateFile(GcExact(file).c_str())` | exact |
| `gcdiffwnd.cpp:878` | `SetFileAttributes(GcExact(file).c_str())` | exact |
| `gcform.cpp:1110` | `GetFileAttributes(GcExact(s).c_str())` | exact |
| `gcform.cpp:1118` | `GetFileAttributes(GcExact(s).c_str())` | exact |
| `gcform.cpp:1122` | `SHCreateItemFromParsingName(s.c_str(), NULL, IID_PPV_ARGS(&item))` | plain - the loop above left out names Windows reads as another one |
| `gcframe.cpp:142` | `CreateFile(GcExact(f).c_str())` | exact |
| `gcframe.cpp:996` | `GetFileAttributes(GcExact(t).c_str())` | exact |
| `gcgit.cpp:21` | `GetFileAttributes(GcExact(p).c_str())` | exact |
| `gcgit.cpp:27` | `GetFileAttributes(GcExact(p).c_str())` | exact |
| `gcgit.cpp:259` | `SalGetFileIdentity(GcExact(path).c_str())` | exact |
| `gcgit.cpp:370` | `CreateFile(GcExact(gitdirFile).c_str())` | exact |
| `gcgit.cpp:431` | `CreateFile(GcExact(p).c_str())` | exact |
| `gcgit.cpp:492` | `CreateFile(GcExact(todo).c_str())` | exact |
| `gcgit.cpp:540` | `FindFirstFile(GcExact(pat).c_str())` | exact |
| `gcgit.cpp:568` | `GetFileAttributes(GcExact(cur).c_str())` | exact |
| `gcgit.cpp:679` | `GetFileAttributes(GcExact(dotGit).c_str())` | exact |
| `gcgit.cpp:726` | `FindFirstFile(GcExact(pat).c_str())` | exact |
| `gcgit.cpp:881` | `CreateFile(GcExact(p.TopLevel + L"").c_str())` | exact |
| `gcops.cpp:53` | `GetFileAttributes(GcExact(p).c_str())` | exact |
| `gcops.cpp:70` | `GetFileAttributes(GcExact(full).c_str())` | exact |
| `gcops.cpp:91` | `GetFileAttributes(GcExact(full + L"").c_str())` | exact |
| `gcops.cpp:106` | `GetFileAttributes(GcExact(d.first).c_str())` | exact |
| `gcops.cpp:107` | `GetFileAttributes(GcExact(d.first + L"").c_str())` | exact |
| `gcops.cpp:114` | `FindFirstFile(GcExact(d.first + L"").c_str())` | exact |
| `gcops.cpp:240` | `GetFileAttributes(full.c_str())` | exact |
| `gcops.cpp:499` | `GetFileAttributes(GcExact(p).c_str())` | exact |
| `gcops.cpp:989` | `CreateFile(GcExact(file).c_str())` | exact |
| `gcops.cpp:1006` | `GetFileAttributesEx(GcExact(file).c_str())` | exact |
| `gcops.cpp:1009` | `CreateFile(GcExact(file).c_str())` | exact |
| `gcops.cpp:1097` | `SalCreateTempNextTo(t.c_str())` | exact |
| `gcops.cpp:1112` | `GetFileAttributes(t.c_str())` | exact |
| `gcops.cpp:1113` | `SalReplaceWithTemp(t.c_str())` | exact |
| `gcops.cpp:1126` | `DeleteFile(GcExact(tmp).c_str())` | exact |
| `gcops.cpp:1217` | `GetFileAttributes(GcExact(top + GcW(SalGitToWindowsPath(f.second))).c_str())` | exact |
| `gcops.cpp:1258` | `DeleteFile(GcExact(b).c_str())` | exact |
| `gcops.cpp:1327` | `DeleteFile(GcExact(top + GcW(SalGitToWindowsPath(kv.first))).c_str())` | exact |
| `gcops.cpp:1524` | `DeleteFile(GcExact(file).c_str())` | exact |
| `gcops.cpp:1536` | `CreateFile(GcExact(file).c_str())` | exact |
| `gcops.cpp:1605` | `RemoveDirectory(GcExact(any).c_str())` | exact |
| `gcops.cpp:1607` | `FindFirstFile(GcExact(repos + L"").c_str())` | exact |
| `gcops.cpp:1613` | `DeleteFile(GcExact(repos + L"" + fd.cFileName + L"").c_str())` | exact |
| `gcops.cpp:1623` | `CreateFile(GcExact(dir + L"").c_str())` | exact |
| `gcprocess.cpp:500` | `GetFileAttributes(part.c_str())` | exact |
| `gcprocess.cpp:501` | `CreateDirectory(part.c_str())` | exact |
| `gcprocess.cpp:506` | `GetFileAttributes(GcExact(p).c_str())` | exact |
| `gcprocess.cpp:532` | `GetFileAttributes(GcExact(path).c_str())` | exact |
| `gcprocess.cpp:563` | `GetFullPathName(p.c_str(), 0, NULL, NULL)` | plain - asks on purpose for the name Windows makes of it (its exact form is then looked for: a |
| `gcprocess.cpp:566` | `GetFullPathName(p.c_str(), n, &full[0], NULL)` | plain - asks on purpose for the name Windows makes of it |
| `gcprocess.cpp:624` | `GetFileAttributes(GcExact(p).c_str())` | exact |
| `gcprocess.cpp:973` | `FindFirstFileEx(GcExact(folder + L"").c_str())` | exact |
| `gcprocess.cpp:1005` | `CreateFile(GcExact(path).c_str())` | exact |
| `gcprocess.cpp:1086` | `GetFileAttributes(p.c_str())` | exact |
| `gcprocess.cpp:1088` | `DeleteFile(p.c_str())` | exact |
| `gcprocess.cpp:1541` | `CreateProcess(exe.c_str(), cmdBuf.data(), NULL, NULL, TRUE, flags, env.data(), ru...)` | plain - the Git found on PATH; the working folder was judged by GcRunNamesOk |
| `gcprocess.cpp:2005` | `GetFileAttributes(GcExact(cloneTarget).c_str())` | exact |
| `gcprocess.cpp:2046` | `GetFileAttributes(GcExact(cloneTarget).c_str())` | exact |
| `gcprocess.cpp:2052` | `GetFileAttributes(GcExact(cloneTarget).c_str())` | exact |
| `gcprogress.cpp:750` | `LoadLibraryEx(L"", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32)` | literal |
| `gcsignin.cpp:864` | `GetFileAttributes(GcExact(p).c_str())` | exact |
| `gcsignin.cpp:876` | `GetFileAttributes(GcExact(hd + hp).c_str())` | exact |
| `gcsignin.cpp:1915` | `LoadLibraryEx(lang, NULL, LOAD_LIBRARY_AS_DATAFILE \| LOAD_LIBRARY_AS_IMAGE_RESOURCE)` | plain - test code, the language file of the test |
| `gcwatch.cpp:90` | `CreateFile(GcExact(dir).c_str())` | exact |
| `gcwidgets.cpp:45` | `CreateFile(GcExact(log).c_str())` | exact |
| `gitclient.cpp:260` | `GetFileAttributes(GcExact(r.Path).c_str())` | exact |

## src/plugins/mdview

| Place | Call | Judged |
|---|---|---|
| `viewer.cpp:281` | `CreateFile(wp)` | exact |
| `viewer.cpp:663` | `CreateFile(seam)` | plain - the log of a test in a debug build |
| `viewer.cpp:754` | `CreateFile(wext)` | exact |
| `viewer.cpp:961` | `GetShortPathName(full.c_str())` | exact |
| `viewer.cpp:965` | `GetShortPathName(full.c_str())` | exact |
| `viewer.cpp:975` | `CreateFile(dir.c_str())` | plain - the folder part of the exact form above |
| `viewer.cpp:1338` | `CreateFile(seam)` | plain - the log of a test in a debug build |
| `viewer.cpp:1360` | `CreateFile(nf.c_str())` | plain - the log of a test in a debug build |
| `viewer.cpp:1461` | `CreateFile(sf.c_str())` | plain - the log of a test in a debug build |
| `viewer.cpp:1472` | `ShellExecute(HWindow, L"", uri.c_str(), NULL, NULL, SW_SHOWNORMAL)` | plain - a web or mail address, never a file |
| `webglue.cpp:37` | `CreateFile(MakeExtPath(path).c_str())` | exact |
| `webglue.cpp:213` | `SHFileOperation(&op)` | plain - the plug-in's own folder of older versions, a fixed name |
| `webglue.cpp:235` | `GetFileAttributes(old.c_str())` | plain - the plug-in's own folder of older versions, a fixed name |

## src/plugins/peviewer

| Place | Call | Judged |
|---|---|---|
| `pefile.cpp:2526` | `LoadLibrary(L"")` | literal |
| `peviewer.cpp:299` | `CreateFile(wName)` | exact |
| `peviewer.cpp:421` | `_wfopen(wTempFileName)` | exact |
| `peviewer.cpp:425` | `DeleteFile(wTempFileName)` | exact |

## src/plugins/pictview

| Place | Call | Judged |
|---|---|---|
| `dialogs.cpp:1607` | `_wfopen(wFileName)` | exact |
| `dialogs.cpp:1881` | `GetFileAttributes(exact)` | exact |
| `pictview.cpp:509` | `GetShortPathName(wExt)` | exact |
| `pictview.cpp:511` | `GetShortPathName(wExt)` | exact |
| `pictview.cpp:1582` | `LoadLibrary(pathW)` | plain - the plug-in's own folder |
| `pvtwain.cpp:78` | `LoadLibrary(buff)` | plain - a library in the folder of Windows |
| `render1.cpp:272` | `GetOpenFileName(&ofn)` | plain - a folder or name Windows reads as another one is not offered (above) |
| `render1.cpp:278` | `GetOpenFileName(&ofn)` | plain - no name and no folder is given |
| `render1.cpp:2970` | `FindFirstFile(w)` | exact |
| `render1.cpp:3148` | `SalGetFileIdentity(wSrc)` | exact |
| `render1.cpp:3149` | `SalGetFileIdentity(wTgt)` | exact |
| `render1.cpp:3156` | `SalGetFileIdentity(wSrc)` | exact |
| `render1.cpp:3273` | `CreateFile(wPath)` | exact |
| `render1.cpp:3276` | `CreateFile(wTgtPath)` | exact |
| `render1.cpp:3303` | `GetFileAttributes(wTgtPath)` | exact |
| `render1.cpp:3313` | `MoveFileEx(wPath)` | exact |
| `render1.cpp:3326` | `SetFileAttributes(wTgtPath)` | exact |
| `render1.cpp:3470` | `SalGetFileIdentity(wShown)` | exact |
| `render1.cpp:3500` | `SalGetFileIdentity(w)` | exact |
| `render1.cpp:3825` | `GetFileAttributesEx(wDst)` | exact |
| `render1.cpp:3831` | `CopyFileEx(wSrc)` | exact |
| `render1.cpp:3841` | `SalGetFileIdentity(wSrc)` | exact |
| `render1.cpp:3841` | `SalGetFileIdentity(wDst)` | exact |
| `render1.cpp:3852` | `CreateFile(wSrc)` | exact |
| `render1.cpp:3858` | `CreateFile(wDst)` | exact |
| `render1.cpp:3870` | `SalCreateTempNextTo(wDst)` | exact |
| `render1.cpp:3877` | `CopyFileEx(wSrc)` | exact |
| `render1.cpp:3879` | `SalGetFileIdentity(wDst)` | exact |
| `render1.cpp:3883` | `SetFileAttributes(wTemp)` | exact |
| `render1.cpp:3887` | `SalReplaceWithTemp(wDst)` | exact |
| `render1.cpp:3904` | `SetFileAttributes(wTemp)` | exact |
| `render1.cpp:3905` | `DeleteFile(wTemp)` | exact |
| `render1.cpp:3966` | `SHFileOperation(&fo)` | plain - names Windows reads as other ones went to CopyExactFile above |
| `render1.cpp:3989` | `DeleteFile(wName)` | exact |
| `render1.cpp:3993` | `GetFileAttributes(wName)` | exact |
| `render1.cpp:3995` | `SetFileAttributes(wName)` | exact |
| `render1.cpp:3997` | `DeleteFile(wName)` | exact |
| `render1.cpp:4001` | `SetFileAttributes(wName)` | exact |
| `render1.cpp:4067` | `SHFileOperation(&fo)` | plain - names Windows reads as other ones went to DeleteExactFile above |
| `render2.cpp:413` | `CreateFile(log)` | plain - the dry-run log of the tests (seam of feature 111) |
| `render2.cpp:455` | `GetPrivateProfileString(ini)` | plain - the program's own settings folder |
| `render2.cpp:484` | `GetFileAttributes(ini)` | plain - the program's own settings folder |
| `render2.cpp:487` | `CreateFile(ini)` | plain - the program's own settings folder |
| `render2.cpp:497` | `WritePrivateProfileString(ini)` | plain - the program's own settings folder |
| `render2.cpp:555` | `CreateDirectory(file)` | plain - the program's own data folder |
| `render2.cpp:567` | `GetFileAttributes(wExt)` | exact |
| `saveas.cpp:732` | `GetSaveFileName(&w)` | plain - a folder or name Windows reads as another one is not offered (above) |
| `saveas.cpp:738` | `GetSaveFileName(&w)` | plain - no name and no folder is given |
| `saveas.cpp:1042` | `GetFileAttributesEx(wFileName)` | exact |
| `saveas.cpp:1176` | `SalGetFileIdentity(wShown)` | exact |
| `saveas.cpp:1176` | `SalGetFileIdentity(wPath)` | plain - the callers give the \\?\ form (exact) |
| `saveas.cpp:1269` | `SalCreateTempNextTo(wTarget)` | plain - the callers give the \\?\ form (exact) |
| `saveas.cpp:1316` | `SalReplaceWithTemp(wTarget)` | plain - the callers give the \\?\ form (exact) |
| `saveas.cpp:1337` | `DeleteFile(wTemp)` | exact |
| `thumbs.cpp:25` | `DeleteFile(w)` | exact |
| `thumbs.cpp:40` | `SalReplaceWithTemp(wTarget)` | exact |
| `thumbs.cpp:54` | `CreateFile(w)` | exact |
| `thumbs.cpp:94` | `CreateFile(w)` | exact |
| `thumbs.cpp:186` | `GetFileAttributes(w)` | exact |
| `thumbs.cpp:188` | `SetFileAttributes(w)` | exact |
| `thumbs.cpp:907` | `FindFirstFile(wFindName)` | exact |
| `thumbs.cpp:922` | `StgOpenStorage(wThumbsDb)` | exact |
| `thumbs.cpp:1084` | `CreateFile(wStreamName)` | plain - the exact form of the file with the name of its stream |
| `wicengine.cpp:391` | `GetFileAttributesEx(w)` | exact |
| `wicengine.cpp:395` | `CreateDecoderFromFilename(w)` | exact |

## src/plugins/portables

| Place | Call | Judged |
|---|---|---|
| `wpdfake.cpp:72` | `GetFileAttributes(buf)` | plain - the root folder of the tests' device |
| `wpdfake.cpp:112` | `GetFileAttributes(Full(rel).c_str())` | exact |
| `wpdfake.cpp:126` | `GetFileAttributes(Full(rel).c_str())` | exact |
| `wpdfake.cpp:318` | `DeleteFile(m_temp.c_str())` | plain - the constructor got the exact form (Full) |
| `wpdfake.cpp:360` | `MoveFileEx(m_temp.c_str())` | plain - the constructor got the exact form (Full) |
| `wpdfake.cpp:442` | `GetFileAttributesEx(Store().Full(rel).c_str())` | exact |
| `wpdfake.cpp:491` | `MoveFileEx(Store().Full(rel).c_str())` | exact |
| `wpdfake.cpp:522` | `GetFileAttributes(full.c_str())` | exact |
| `wpdfake.cpp:525` | `SHCreateStreamOnFileEx(full.c_str())` | exact |
| `wpdfake.cpp:591` | `FindFirstFile((Store().Full(rel) + L"").c_str())` | exact |
| `wpdfake.cpp:631` | `CreateDirectory(Store().Full(rel).c_str())` | exact |
| `wpdfake.cpp:651` | `CreateFile(temp.c_str())` | exact |
| `wpdfake.cpp:681` | `GetFileAttributes(full.c_str())` | exact |
| `wpdfake.cpp:686` | `RemoveDirectory(full.c_str())` | exact |
| `wpdfake.cpp:689` | `DeleteFile(full.c_str())` | exact |
| `wpdops.cpp:319` | `SalGetFileIdentity(path.c_str())` | plain - the callers give LongW, the exact form |
| `wpdops.cpp:337` | `SalGetFileIdentity(path.c_str())` | plain - the callers give LongW, the exact form |
| `wpdops.cpp:468` | `GetFileAttributesEx(lp.c_str())` | exact |
| `wpdops.cpp:513` | `SalCreateTempNextTo(lp.c_str())` | exact |
| `wpdops.cpp:521` | `CreateFile(lp.c_str())` | exact |
| `wpdops.cpp:586` | `DeleteFile(temp != nullptr ? temp : lp.c_str())` | exact |
| `wpdops.cpp:595` | `SalReplaceWithTemp(lp.c_str())` | exact |
| `wpdops.cpp:605` | `DeleteFile(temp)` | exact |
| `wpdops.cpp:717` | `GetFileAttributes(lp.c_str())` | exact |
| `wpdops.cpp:721` | `CreateDirectory(lp.c_str())` | exact |
| `wpdops.cpp:824` | `GetFileAttributesEx(lp.c_str())` | exact |
| `wpdops.cpp:861` | `CreateFile(lp.c_str())` | exact |
| `wpdops.cpp:1048` | `DeleteFile(lp.c_str())` | exact |
| `wpdops.cpp:1083` | `FindFirstFile(LongW(JoinW(path, L"")).c_str())` | exact |
| `wpdops.cpp:1190` | `RemoveDirectory(LongW(localPath).c_str())` | exact |
| `wpdops.cpp:1268` | `FindFirstFile(LongW(t.Path).c_str())` | exact |

## src/plugins/regedt

| Place | Call | Judged |
|---|---|---|
| `dialogs.cpp:818` | `CreateFile(tempFileW)` | exact |
| `dialogs.cpp:847` | `CreateFile(tempFileW)` | exact |
| `editor.cpp:205` | `GetShortPathName(w)` | plain - the Windows or the system folder |
| `editor.cpp:426` | `GetShortPathName(w)` | exact |
| `editor.cpp:513` | `CreateProcess(NULL, wCmdLine, NULL, NULL, FALSE, CREATE_DEFAULT_ERROR_MODE \| NORM...)` | plain - the command the user set; its folder was checked above |
| `export.cpp:29` | `GetFileAttributesEx(name)` | plain - the exact name SalCreateTempNextToW made |
| `export.cpp:77` | `CreateProcess(NULL, &line[0], NULL, NULL, FALSE, flags, env.empty() ? NULL : (LPV...)` | plain - reg.exe / regedit.exe by its full path; the file is in its exact form |
| `export.cpp:121` | `GetFullPathName(raw, 0, NULL, NULL)` | plain - a relative name Windows reads as another one was refused above |
| `export.cpp:124` | `GetFullPathName(raw, need, abs, NULL)` | plain - a relative name Windows reads as another one was refused above |
| `export.cpp:132` | `GetFileAttributes(full)` | exact |
| `export.cpp:238` | `GetFileAttributes(targetW)` | plain - ExportFullPathAlloc gave the exact form |
| `export.cpp:266` | `CreateFile(targetW)` | plain - ExportFullPathAlloc gave the exact form |
| `export.cpp:271` | `SalReplaceTargetOfLink(targetW)` | plain - ExportFullPathAlloc gave the exact form |
| `export.cpp:286` | `SalCreateTempNextTo(target)` | plain - ExportFullPathAlloc gave the exact form |
| `export.cpp:296` | `SalReplaceWithTemp(target)` | plain - ExportFullPathAlloc gave the exact form |
| `export.cpp:314` | `DeleteFile(tmp)` | exact |
| `finddlg2.cpp:769` | `LoadLibraryEx(L"", NULL, LOAD_LIBRARY_AS_DATAFILE)` | literal |
| `finddlg2.cpp:771` | `LoadLibraryEx(L"", NULL, LOAD_LIBRARY_AS_DATAFILE)` | literal |
| `fs3.cpp:404` | `CreateFile(tmpFileNameW)` | exact |
| `fs5.cpp:2120` | `ShellExecuteEx(&sei)` | plain - regedit.exe in the Windows folder |

## src/plugins/renamer

| Place | Call | Judged |
|---|---|---|
| `dialogs.cpp:26` | `SHGetFileInfo(systemDir, 0, &shi, sizeof(shi), SHGFI_SMALLICON \| SHGFI_ICON \| SHG...)` | plain - the system folder |
| `dialogs.cpp:66` | `LoadLibraryEx(L"", NULL, LOAD_LIBRARY_AS_DATAFILE)` | literal |
| `editor.cpp:205` | `GetShortPathName(w)` | plain - the Windows or the system folder |
| `editor.cpp:426` | `GetShortPathName(w)` | exact |
| `editor.cpp:511` | `CreateProcess(NULL, wCmdLine, NULL, NULL, FALSE, CREATE_DEFAULT_ERROR_MODE \| NORM...)` | plain - the command the user set; its folder was checked above |
| `rendlg.cpp:1185` | `FindFirstFile(wName)` | exact |
| `rendlg.cpp:1476` | `FindFirstFile(wPath)` | exact |
| `rendlg3.cpp:19` | `FindFirstFile(wTgt)` | exact |
| `rendlg3.cpp:195` | `SalGetFileIdentity(wSrc)` | exact |
| `rendlg3.cpp:196` | `SalGetFileIdentity(wTgt)` | exact |
| `rendlg3.cpp:202` | `SalGetFileIdentity(wSrc)` | exact |
| `rendlg3.cpp:405` | `FindFirstFile(wDirectory)` | exact |
| `rendlg3.cpp:683` | `SalGetFileIdentity(wTgt)` | exact |
| `rendlg4.cpp:213` | `CreateFile(wOutName)` | exact |
| `rendlg4.cpp:219` | `CreateFile(wErrName)` | exact |
| `rendlg4.cpp:281` | `CreateProcess(NULL, wCmdLine, NULL, NULL, TRUE, CREATE_DEFAULT_ERROR_MODE \| NORMA...)` | plain - the shell and the command of the user; its folder was checked above |
| `utils.cpp:174` | `CreateFile(w)` | exact |
| `utils.cpp:184` | `DeleteFile(w)` | exact |
| `utils.cpp:192` | `SetFileAttributes(w)` | exact |
| `utils.cpp:200` | `CreateDirectory(w)` | exact |
| `utils.cpp:362` | `RemoveDirectory(w)` | exact |
| `utils.cpp:373` | `FindFirstFile(wFile)` | exact |

## src/plugins/sftp

| Place | Call | Judged |
|---|---|---|
| `dialogs.cpp:1391` | `GetOpenFileName(&ofn)` | plain - a folder or name Windows reads as another one is not offered (above) |
| `fs.cpp:1339` | `CreateFile(wpath != NULL ? wpath : L"")` | exact |
| `keyload.cpp:20` | `CreateFile(w)` | exact |
| `operats.cpp:275` | `SalGetFileIdentity(wpath)` | plain - the callers give CLocalWidePath, the exact form |
| `operats.cpp:576` | `GetFileAttributesEx(wlocal)` | exact |
| `operats.cpp:578` | `GetFileAttributesEx(wlocal)` | exact |
| `operats.cpp:637` | `SalCreateTempNextTo(wlocal)` | exact |
| `operats.cpp:657` | `CreateFile(wlocal)` | exact |
| `operats.cpp:760` | `SalReplaceWithTemp(wlocal)` | exact |
| `operats.cpp:782` | `SalGetFileIdentity(wlocal)` | exact |
| `operats.cpp:787` | `DeleteFile(tempPath)` | exact |
| `operats.cpp:798` | `DeleteFile(wlocal)` | exact |
| `operats.cpp:844` | `GetFileAttributesEx(wlocal)` | exact |
| `operats.cpp:886` | `GetFileAttributes(wdir)` | exact |
| `operats.cpp:1659` | `DeleteFile(wlocal)` | plain - the callers give CLocalWidePath, the exact form |
| `operats.cpp:1678` | `CreateFile(wlocal)` | exact |
| `operats.cpp:1960` | `GetFileAttributes(wself)` | exact |
| `operats.cpp:1966` | `FindFirstFile(wself)` | exact |
| `operats.cpp:1988` | `FindFirstFile(CLocalWidePath(pattern.Get()))` | exact |
| `operats.cpp:1993` | `GetFileAttributes(wself)` | exact |
| `operats.cpp:2143` | `RemoveDirectory(wself)` | exact |
| `session.cpp:938` | `CreateFile(w)` | exact |
| `session.cpp:1072` | `GetFileAttributes(wKeyFile)` | exact |

## src/plugins/shared

| Place | Call | Judged |
|---|---|---|
| `lukas/resedit.cpp:75` | `CreateFile(pFileName)` | plain - the callers of BeginResourceUpdate give the exact form |
| `mhandles.cpp:1011` | `CreateFile(lpFileName)` | plain - given on as it came; the check judges the HANDLES() call |
| `mhandles.cpp:1665` | `CreateProcess(lpApplicationName, lpCommandLine, lpProcessAttributes, lpThreadAttr...)` | plain - given on as it came; the check judges the HANDLES() call |
| `mhandles.cpp:2090` | `FindFirstFile(lpFileName)` | plain - given on as it came; the check judges the HANDLES() call |
| `mhandles.cpp:2100` | `FindFirstFile(lpFileName)` | plain - given on as it came; the check judges the HANDLES() call |
| `mhandles.cpp:2114` | `CreateFile(lpFileName)` | plain - given on as it came; the check judges the HANDLES() call |
| `mhandles.cpp:2168` | `LoadLibrary(lpLibFileName)` | plain - given on as it came; the check judges the HANDLES() call |
| `mhandles.cpp:2179` | `LoadLibraryEx(lpLibFileName, hFile, dwFlags)` | plain - given on as it came; the check judges the HANDLES() call |
| `mhandles.cpp:2189` | `LoadLibrary(lpLibFileName)` | plain - given on as it came; the check judges the HANDLES() call |
| `mhandles.cpp:2198` | `LoadLibraryEx(lpLibFileName, hFile, dwFlags)` | plain - given on as it came; the check judges the HANDLES() call |
| `mhandles.cpp:2295` | `FindFirstChangeNotification(lpPathName)` | plain - given on as it came; the check judges the HANDLES() call |
| `splfiledlg.h:301` | `GetDriveType(root)` | plain - the root of a drive |
| `splfiledlg.h:314` | `CreateFile(name)` | plain - a folder Windows reads as another one was left out above |
| `splfiledlg.h:332` | `GetFileAttributes(name)` | plain - a folder Windows reads as another one was left out above |
| `splfiledlg.h:422` | `GetSaveFileName(&w)` | plain - a folder or name Windows reads as another one is not offered (above) |
| `splfiledlg.h:422` | `GetOpenFileName(&w)` | plain - a folder or name Windows reads as another one is not offered (above) |
| `splfiledlg.h:428` | `GetSaveFileName(&w)` | plain - no name and no folder is given |
| `splfiledlg.h:428` | `GetOpenFileName(&w)` | plain - no name and no folder is given |
| `splshortname.h:44` | `FindFirstFile(w)` | exact |

## src/plugins/tar

| Place | Call | Judged |
|---|---|---|
| `tardll.cpp:112` | `CreateFile(w)` | exact |
| `tardll.cpp:124` | `DeleteFile(w)` | exact |
| `tardll.cpp:134` | `SetFileAttributes(w)` | exact |
| `tardll.cpp:544` | `_wfopen(wTempFileName)` | exact |
| `untar.cpp:1542` | `CreateFile(sourceW)` | exact |
| `untar.cpp:1553` | `SalGetFileIdentity(extractedW)` | exact |

## src/plugins/uncab

| Place | Call | Judged |
|---|---|---|
| `uncab.cpp:162` | `DeleteFile(w)` | exact |
| `uncab.cpp:172` | `SetFileAttributes(w)` | exact |
| `uncab.cpp:1394` | `CreateFile(wFile)` | exact |

## src/plugins/undelete

| Place | Call | Judged |
|---|---|---|
| `fs2.cpp:274` | `SalVolumeGuardForPaths(w1)` | exact |
| `fs2.cpp:1191` | `CreateFile(pathW)` | exact |
| `fs2.cpp:1197` | `SetFileAttributes(pathW)` | exact |
| `fs2.cpp:1301` | `DeleteFile(pathW)` | exact |
| `fs2.cpp:1936` | `CreateFile(tmpFileNameW)` | exact |
| `fs2.cpp:2083` | `CreateFile(fileNameW)` | exact |
| `fs2.cpp:2289` | `_wfopen(pathW)` | exact |
| `fs2.cpp:2401` | `_wfopen(fileNameBufW)` | exact |
| `fs2.cpp:2488` | `CreateFile(volumeGuidW)` | plain - a volume GUID path, a device |
| `fs2.cpp:2558` | `CreateFile(fullPathW)` | exact |
| `fs2.cpp:2627` | `CreateFile(fullPathW)` | exact |
| `fs2.cpp:2679` | `CreateFile(fullPathW)` | exact |
| `library/os.cpp:105` | `GetVolumeNameForVolumeMountPoint(mpW)` | exact |
| `library/os.cpp:224` | `GetDiskFreeSpaceEx(dirW)` | exact |
| `library/os.cpp:305` | `GetVolumePathName(pathW)` | exact |
| `library/os.cpp:340` | `GetDriveType(rootW)` | exact |
| `library/os.cpp:355` | `SHGetFileInfo(rootW, 0, &fi, sizeof(fi), SHGFI_DISPLAYNAME)` | plain - the exact form of a name Windows would alter; the shell then gives nothing |
| `library/os.cpp:383` | `GetVolumeInformation(rootW)` | exact |
| `library/os.cpp:415` | `CreateFile(fileNameW)` | exact |
| `library/os.cpp:439` | `SHGetFileInfo(pathW, 0, &shi, sizeof(shi), SHGFI_ICON \| SHGFI_SHELLICONSIZE \| (la...)` | plain - the exact form of a name Windows would alter; the shell then gives nothing |
| `library/os.h:149` | `LoadLibraryEx(L"", NULL, LOAD_LIBRARY_AS_DATAFILE)` | literal |
| `library/os.h:446` | `CreateFile(L"")` | literal |
| `library/os.h:498` | `CreateFile(tsz)` | plain - the device of a drive letter |
| `library/volenum.cpp:55` | `GetDiskFreeSpace(w)` | exact |
| `library/volenum.cpp:85` | `CreateFile(L"")` | literal |
| `restore.cpp:161` | `CreateFile(pathW)` | exact |
| `restore.cpp:298` | `FindFirstFile(w)` | exact |
| `restore.cpp:383` | `FindFirstFile(srcpathW)` | exact |
| `restore.cpp:498` | `CreateFile(dstpathW)` | exact |
| `restore.cpp:505` | `SetFileAttributes(dstpathW)` | exact |
| `restore.cpp:511` | `DeleteFile(dstpathW)` | exact |
| `restore.cpp:609` | `SetFileAttributes(dstpathW)` | exact |

## src/plugins/uniso

| Place | Call | Judged |
|---|---|---|
| `img.cpp:316` | `_wfopen(wFileName)` | exact |
| `isoimage.cpp:2334` | `GetFileAttributes(wTarget)` | exact |
| `isoimage.cpp:2337` | `SalGetFileIdentity(wTarget)` | exact |
| `isoimage.cpp:2362` | `SalGetFileIdentity(wTarget)` | exact |
| `uniso.cpp:115` | `CreateFile(w)` | exact |
| `uniso.cpp:127` | `DeleteFile(w)` | exact |
| `uniso.cpp:139` | `SetFileAttributes(w)` | exact |
| `uniso.cpp:1036` | `_wfopen(wTempFileName)` | exact |

## src/plugins/zip

| Place | Call | Judged |
|---|---|---|
| `add.cpp:557` | `SalGetFileIdentity(w)` | exact |
| `add.cpp:561` | `DeleteFile(w)` | exact |
| `add.cpp:1110` | `SalReplaceWithTemp(wZip)` | exact |
| `add.cpp:1118` | `CreateFile(wZip)` | exact |
| `add.cpp:1174` | `SalReplaceTargetOfLink(wZip)` | exact |
| `add.cpp:1183` | `GetFileAttributes(wTargetExt)` | exact |
| `add.cpp:2971` | `SalGetFileIdentity(w)` | exact |
| `add.cpp:3078` | `SalGetFileIdentity(w)` | exact |
| `add.cpp:3091` | `SalGetFileIdentity(ws)` | exact |
| `chicon.cpp:31` | `CreateFile(w)` | exact |
| `chicon.cpp:49` | `LoadLibraryEx(w, NULL, LOAD_LIBRARY_AS_DATAFILE)` | plain - a name Windows reads as another one was refused above |
| `chicon.cpp:59` | `CreateFile(iconFile)` | plain - the code-page tool zip2sfx, not the plug-in |
| `chicon.cpp:66` | `LoadLibraryEx(iconFile, NULL, LOAD_LIBRARY_AS_DATAFILE)` | plain - the code-page tool zip2sfx, not the plug-in |
| `common.cpp:198` | `CreateFile(w)` | exact |
| `common.cpp:211` | `DeleteFile(w)` | exact |
| `common.cpp:222` | `MoveFile(wOld)` | exact |
| `common.cpp:242` | `SetFileAttributes(w)` | exact |
| `common.cpp:255` | `RemoveDirectory(w)` | exact |
| `common.cpp:278` | `SetCurrentDirectory(w)` | plain - a folder Windows reads as another one was refused above |
| `common.cpp:291` | `FindFirstFile(w)` | exact |
| `common.cpp:311` | `LoadLibraryEx(w, NULL, flags)` | plain - a name Windows reads as another one was refused above |
| `common.cpp:322` | `ExtractIconEx(w, index, iconLarge, iconSmall, 1)` | plain - a name Windows reads as another one is left out here |
| `common.cpp:2225` | `GetDriveType(pathRoot)` | plain - the root of a drive |
| `dialogs2.cpp:550` | `LoadLibrary(L"")` | literal |
| `prevsfx.cpp:92` | `ShellExecute(hWnd, L"", link, NULL, NULL, SW_SHOWNORMAL)` | plain - the web address of the self-extractor text |

## src/shellext

| Place | Call | Judged |
|---|---|---|
| `copyhook.c:266` | `GetShortPathName(fakeDirName)` | plain - the empty folder in TEMP the program made itself (its own name) |
| `copyhook.c:270` | `GetShortPathName(srcFile)` | plain - only compared with that folder; another one never matches it |
| `ctxmenu.c:33` | `GetFileAttributes(fileNameCopy)` | plain - code that is not built (ENABLE_SH_MENU_EXT) |
| `ctxmenu.c:38` | `GetFileAttributes(fileName)` | plain - code that is not built (ENABLE_SH_MENU_EXT) |
| `shellext.c:171` | `CreateFile(SHEXT_LOG_FILENAME)` | plain - the log of a test build (SHEXT_LOG_ENABLED) |

## src/shexreg.c

| Place | Call | Judged |
|---|---|---|
| `:430` | `GetFileAttributes(fileName)` | plain - the shell extension's own library in the program's folder |
| `:452` | `LoadLibrary(name)` | plain - the shell extension's own library in the program's folder |
