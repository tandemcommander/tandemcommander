// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"
#include "salheapstr.h" // feature 183
#include "common/sallonglimits.h" // feature 524
#include "common/salexactpath.h"  // feature 542

#include "cfgdlg.h"
#include "zip.h"
#include "plugins.h"
#include "pack.h"
#include "shellib.h"
#include "common/salpacklist.h"

//
// ****************************************************************************
// Constants and global variables
// ****************************************************************************
//

// Table of archive definitions and how to handle them - modifying operations
// !!! WARNING: the row order is the archiver index (PACK7ZIPINDEX, PACKRARINDEX),
// see the note at PackBrowseTable in pack1.cpp
const SPackModifyTable PackModifyTable[] =
    {
        // [PACK7ZIPINDEX] 7-Zip console - no modifying operations, it is offered for
        // browsing and unpacking only (feature 084, research R5)
        {
            (TPackErrorTable*)&SevenZipErrors, TRUE,
            NULL, NULL, FALSE,
            NULL, NULL, PMT_EMPDIRS_DONOTDELETE,
            NULL, NULL, FALSE},
        // [PACKRARINDEX] RAR (WinRAR console, Rar.exe) - the list of files is UTF-16
        // (-scul, research R7a), -idq quiet, -y answers yes to every question
        {
            (TPackErrorTable*)&RARErrors, TRUE,
            "$(SourcePath)", "$(Rar32bitExecutable) a -scul -idq -y \"$(ArchiveFullName)\" -ap\"$(TargetPath)\" @\"$(ListUnicodeFullName)\"", TRUE,
            "$(ArchivePath)", "$(Rar32bitExecutable) d -scul -idq -y \"$(ArchiveFileName)\" @\"$(ListUnicodeFullName)\"", PMT_EMPDIRS_DELETE,
            "$(SourcePath)", "$(Rar32bitExecutable) m -scul -idq -y \"$(ArchiveFullName)\" -ap\"$(TargetPath)\" @\"$(ListUnicodeFullName)\"", FALSE}};

//
// ****************************************************************************
// Functions
// ****************************************************************************
//

//
// ****************************************************************************
// Functions for compression
//

//
// ****************************************************************************
// BOOL PackCompress(HWND parent, CFilesWindow *panel, const char *archiveFileName,
//                   const char *archiveRoot, BOOL move, const char *sourceDir,
//                   SalEnumSelection2 nextName, void *param)
//
//   Function for adding requested files to an archive.
//
//   RET: returns TRUE on success, FALSE on error
//        on error the callback function *PackErrorHandlerPtr is called
//   IN:  parent is the parent window of message boxes
//        panel is a pointer to the Salamander file panel
//        archiveFileName is the name of the archive to pack into
//        archiveRoot is the directory in the archive to pack into
//        move is TRUE if files are moved into the archive
//        sourceDir is the path from which the files are packed
//        nextName is a callback function that enumerates names to pack
//        param contains parameters for the enumeration function
//   OUT:

BOOL PackCompress(HWND parent, CFilesWindow* panel, const char* archiveFileName,
                  const char* archiveRoot, BOOL move, const char* sourceDir,
                  SalEnumSelection2 nextName, void* param)
{
    CALL_STACK_MESSAGE5("PackCompress(, , %s, %s, %d, %s, ,)", archiveFileName,
                        archiveRoot, move, sourceDir);
    // find the correct one according to the table
    int format = PackerFormatConfig.PackIsArchive(archiveFileName);
    // Did not find a supported archive - error
    if (format == 0)
        return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_ARCNAME_UNSUP);

    format--;
    if (!PackerFormatConfig.CanPack(format)) // feature 084: also when the packer program is missing
        return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_PACKER_UNSUP);
    int index = PackerFormatConfig.GetPackerIndex(format);

    // Is this not internal processing (DLL)?
    if (index < 0)
    {
        CPluginData* plugin = Plugins.Get(-index - 1);
        if (plugin == NULL || !plugin->SupportPanelEdit)
        {
            return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_ARCNAME_UNSUP);
        }
        return plugin->PackToArchive(panel, archiveFileName, archiveRoot, move,
                                     sourceDir, nextName, param);
    }
    if (!PackExternalInnerPathFits(parent, archiveRoot))
        return FALSE;

    const SPackModifyTable* modifyTable = ArchiverConfig.GetPackerConfigTable(index);
    if (modifyTable->CompressCommand == NULL) // feature 084: 7-Zip console only unpacks
        return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_PACKER_UNSUP);

    // determine whether we perform copy or move
    const char* compressCommand;
    const char* compressInitDir;
    if (!move)
    {
        compressCommand = modifyTable->CompressCommand;
        compressInitDir = modifyTable->CompressInitDir;
    }
    else
    {
        compressCommand = modifyTable->MoveCommand;
        compressInitDir = modifyTable->MoveInitDir;
        if (compressCommand == NULL)
        {
            BOOL ret = (*PackErrorHandlerPtr)(parent, IDS_PACKQRY_NOMOVE);
            if (ret)
            {
                compressCommand = modifyTable->CompressCommand;
                compressInitDir = modifyTable->CompressInitDir;
            }
            else
                return FALSE;
        }
    }

    //
    // If the archiver does not support packing into a directory, we must handle it
    //
    CSalMaxPathBuffer archiveRootPath;
    if (archiveRootPath == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }
    if (archiveRoot != NULL && *archiveRoot != '\0')
    {
        if (!PackPathFitsLongest(parent, archiveRoot, 0)) // feature 098: it was copied without a bound
            return FALSE;
        strcpy(archiveRootPath, archiveRoot);
        if (!modifyTable->CanPackToDir) // the archiver program does not support it
        {
            if ((*PackErrorHandlerPtr)(parent, IDS_PACKQRY_ARCPATH))
                strcpy(archiveRootPath, "\\"); // the user wants to ignore it
            else
                return FALSE; // the user will mind
        }
    }
    else
        strcpy(archiveRootPath, "\\");

    // and perform the actual packing
    return PackUniversalCompress(parent, compressCommand, modifyTable->ErrorTable,
                                 compressInitDir, TRUE, modifyTable->SupportLongNames, archiveFileName,
                                 sourceDir, archiveRootPath, nextName, param, modifyTable->NeedANSIListFile);
}

//
// ****************************************************************************
// BOOL PackUniversalCompress(HWND parent, const char *command, TPackErrorTable *const errorTable,
//                            const char *initDir, BOOL expandInitDir, const BOOL supportLongNames,
//                            const char *archiveFileName, const char *sourceDir,
//                            const char *archiveRoot, SalEnumSelection2 nextName,
//                            void *param, BOOL needANSIListFile)
//
//   Function for adding requested files to an archive. Unlike the previous one
//   it is more general and does not use configuration tables - it can be called
//   independently, everything is determined only by parameters
//
//   RET: returns TRUE on success, FALSE on error
//        on error the callback function *PackErrorHandlerPtr is called
//   IN:  parent is the parent window for message boxes
//        command is the command line used for packing into the archive
//        errorTable is a pointer to the table of archiver return codes, or NULL if it does not exist
//        initDir is the directory in which the program will be started
//        supportLongNames indicates whether the program supports the use of long names
//        archiveFileName is the name of the archive to pack into
//        sourceDir is the path from which the files are packed
//        archiveRoot is the directory in the archive to pack into
//        nextName is a callback function that enumerates names to pack
//        param contains parameters for the enumeration function
//        needANSIListFile is TRUE if the file list should be in ANSI (not OEM)
//   OUT:

BOOL PackUniversalCompress(HWND parent, const char* command, TPackErrorTable* const errorTable,
                           const char* initDir, BOOL expandInitDir, const BOOL supportLongNames,
                           const char* archiveFileName, const char* sourceDir,
                           const char* archiveRoot, SalEnumSelection2 nextName,
                           void* param, BOOL needANSIListFile)
{
    CALL_STACK_MESSAGE9("PackUniversalCompress(, %s, , %s, %d, %d, %s, %s, %s, , , %d)",
                        command, initDir, expandInitDir, supportLongNames, archiveFileName,
                        sourceDir, archiveRoot, needANSIListFile);

    // feature 097: an external archiver gets the name on its command line - a name it cannot take
    // is refused here, never cut; feature 524: by what the archiver takes (7-Zip: Windows' limit,
    // the rest 259 UTF-16 units), not by bytes
    if (!PackExternalArchiveNameFits(parent, archiveFileName, SalExternalArchiverUidOfCommand(command)) ||
        !PackExternalPathIsExact(parent, sourceDir)) // feature 542: also a command that names it itself
        return FALSE;
    // feature 098: the source folder becomes the archiver's working folder (the list names are
    // relative to it); feature 524: decided here by the folder Windows starts a program in - the
    // folder itself or its short form (never a folder above: the names are relative), before the
    // list file is written or anything is started; the buffers below are on the heap
    CSalMaxPathBuffer currentDir;
    if (currentDir.Get() == NULL)
        return FALSE;
    if (!expandInitDir && !PackFitWorkingDir(parent, initDir, currentDir, currentDir.Size(), FALSE))
        return FALSE;
    if (strlen(sourceDir) >= (size_t)currentDir.Size())
    {
        PackPathFitsLongest(parent, sourceDir, 0); // shows "The path specified is too long."
        return FALSE;
    }

    // feature 525: the path in the archive, the name of the list file and a name for its line; the
    // short form of the archive name (allocated before anything is started)
    CSalMaxPathBuffer rootPath;
    CSalMaxPathBuffer tmpListNameBuf;
    CSalMaxPathBuffer namecnv;
    CSalMaxPathBuffer DOSArchiveFileName;
    if (rootPath == NULL || tmpListNameBuf == NULL || namecnv == NULL || DOSArchiveFileName == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }

    //
    // We must adjust the directory in the archive to the required format
    //
    rootPath[0] = '\0';
    if (archiveRoot != NULL && *archiveRoot != '\0')
    {
        while (*archiveRoot == '\\')
            archiveRoot++;
        if (*archiveRoot != '\0')
        {
            if (!PackPathFitsLongest(parent, archiveRoot, 1)) // feature 098: "\\" + the path (it was unbounded)
                return FALSE;
            strcpy(rootPath, "\\");
            strcat(rootPath, archiveRoot);
            while (rootPath[0] != '\0' && rootPath[strlen(rootPath) - 1] == '\\')
                rootPath[strlen(rootPath) - 1] = '\0';
        }
    }
    // for 32-bit programs there will be empty quotes, for 16-bit we add a slash
    if (!supportLongNames && rootPath[0] == '\0')
    {
        rootPath[0] = '\\';
        rootPath[1] = '\0';
    }

    // the source folder as the names of the list belong to it: its "short" form when the archiver gets
    // short names (feature 524: on the heap)
    CSalMaxPathBuffer sourceShortName;
    if (sourceShortName.Get() == NULL)
        return FALSE;
    if (!supportLongNames)
    {
        if (!SalGetShortPathName(sourceDir, sourceShortName, sourceShortName.Size()))
        {
            char buffer[1000];
            strcpy(buffer, "GetShortPathName: ");
            strcat(buffer, GetErrorText(GetLastError()));
            return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_GENERAL, buffer);
        }
    }
    else
        strcpy(sourceShortName, sourceDir);

    //
    // In the %TEMP% directory a helper file will contain the list of files to pack
    //

    // Create the temporary file name
    if (!SalGetTempFileName(NULL, "PACK", tmpListNameBuf, TRUE, tmpListNameBuf.Size()))
    {
        char buffer[1000];
        strcpy(buffer, "SalGetTempFileName: ");
        strcat(buffer, GetErrorText(GetLastError()));
        return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_GENERAL, buffer);
    }

    // we have the file, now open it
    // feature 084: a command using $(ListUnicodeFullName) gets the list in UTF-16
    EPackListEncoding listEnc = PackGetListEncoding(command, needANSIListFile);
    FILE* listFile;
    // feature 069 (F-P1-06): the narrow CRT resolves the name through the ANSI
    // code page, so under a non-ASCII %TEMP% the list file could not be created
    // at all and the packer aborted with "cannot create the file list"
    WCHAR* tmpListNameW = SalU8ToWAlloc(tmpListNameBuf);
    listFile = tmpListNameW != NULL ? _wfopen(tmpListNameW, listEnc == PACKLIST_UNICODE ? L"wb" : L"w")
                                    : fopen(tmpListNameBuf, listEnc == PACKLIST_UNICODE ? "wb" : "w"); // legacy fallback
    if (tmpListNameW != NULL)
        free(tmpListNameW);
    if (listFile != NULL && listEnc == PACKLIST_UNICODE && fwrite("\xFF\xFE", 1, 2, listFile) != 2)
    {
        fclose(listFile);
        listFile = NULL;
    }
    if (listFile == NULL)
    {
        SalDeleteFile(tmpListNameBuf);
        return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_FILE);
    }

    // and we can fill it
    BOOL isDir;

    const char* name;
    int sourceDirUnits = SalUtf16UnitsU8(sourceShortName) + 1;
    int nameUnits;
    int errorOccured;
    // pick the name
    while ((name = nextName(parent, 1, NULL, &isDir, NULL, NULL, NULL, param, &errorOccured)) != NULL)
    {
        // feature 542: the archiver would pack - and with "move" delete - another item ('twin.' -> 'twin')
        if (SalRelPathWin32Alters(name, name + strlen(name)))
        {
            fclose(listFile);
            SalDeleteFile(tmpListNameBuf);
            CSalHeapString full;
            size_t sdl = strlen(sourceDir);
            full.Printf(sdl > 0 && sourceDir[sdl - 1] == '\\' ? "%s%s" : "%s\\%s", sourceDir, name);
            ShowShellNameRefused(parent, full.Size() > 0 ? full.Get() : name);
            return FALSE;
        }
        if (listEnc == PACKLIST_UNICODE) // UTF-8 names straight to UTF-16, nothing lost
        {
            if (!isDir && !PackWriteListLineW(listFile, name, NULL, NULL))
            {
                fclose(listFile);
                SalDeleteFile(tmpListNameBuf);
                return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_FILE);
            }
            continue;
        }
        if (supportLongNames)
        {
            nameUnits = SalUtf16UnitsU8(name);
            // feature 184: whole or refused (PackListName, pack1.cpp) - the CharToOem fallback
            // wrote an unbounded conversion into namecnv[MAX_PATH]
            // feature 526: a folder is not written to the list, its letters are no reason to refuse
            if (!isDir && !PackListName(name, listEnc, namecnv, namecnv.Size()))
            {
                DWORD nameErr = GetLastError();
                fclose(listFile);
                SalDeleteFile(tmpListNameBuf);
                return PackListNameError(parent, name, nameErr);
            }
        }
        else
        {
            // feature 561: the short form of the whole path, of it the part below the source folder. The
            // name alone was taken from the program's own current folder, and the full path came back
            CSalHeapString full;
            size_t sdl = strlen(sourceDir);
            full.Printf(sdl > 0 && sourceDir[sdl - 1] == '\\' ? "%s%s" : "%s\\%s", sourceDir, name);
            if (full.Size() == 0 || SalGetShortPathName(full.Get(), namecnv, namecnv.Size()) == 0)
            {
                // feature 183: on the heap - a strcat of a long relative name overran char[1000]
                DWORD err = full.Size() == 0 ? ERROR_NOT_ENOUGH_MEMORY : GetLastError();
                CSalHeapString buffer;
                buffer.Printf("File: %s, GetShortPathName: %s", name, GetErrorText(err));
                fclose(listFile);
                SalDeleteFile(tmpListNameBuf);
                return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_GENERAL, buffer.Size() > 0 ? buffer.Get() : name);
            }
            int folderBytes = 0;
            const char* below = name; // the long name, if the short path does not lie in the short folder
            if (SalPathIsWithinOrdinalCI(namecnv, sourceShortName, &folderBytes))
            {
                const char* s = namecnv + folderBytes;
                while (*s == '\\')
                    s++;
                if (*s != 0)
                    below = s;
            }
            nameUnits = SalUtf16UnitsU8(below);
            if (!isDir)
            {
                CSalHeapString shortName;
                BOOL copied = shortName.Copy(below);
                if (!copied || !PackListName(shortName.Get(), listEnc, namecnv, namecnv.Size())) // whole or refused
                {
                    DWORD nameErr = copied ? GetLastError() : ERROR_NOT_ENOUGH_MEMORY;
                    fclose(listFile);
                    SalDeleteFile(tmpListNameBuf);
                    return PackListNameError(parent, name, nameErr);
                }
            }
        }

        // check the length: an archiver takes a classic path - 259 UTF-16 units of the names it gets
        // (feature 525; was MAX_PATH bytes of the list's text; feature 561: the 80 bytes of a DOS
        // program are gone, such programs do not run on 64-bit Windows)
        if (sourceDirUnits + nameUnits > SAL_CLASSIC_PATH_MAX_UNITS)
        {
            fclose(listFile);
            SalDeleteFile(tmpListNameBuf);
            // feature 186: the path as UTF-8 (the source folder and the name as the core has them) -
            // it was the console code-page forms, shown as code page (wrong letters)
            CSalHeapString buffer;
            size_t sdl = strlen(sourceDir);
            buffer.Printf(sdl > 0 && sourceDir[sdl - 1] == '\\' ? "%s%s" : "%s\\%s", sourceDir, name);
            return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_PATH, buffer.Size() > 0 ? buffer.Get() : name);
        }

        // and put it into the list
        if (!isDir)
        {
            if (fprintf(listFile, "%s\n", namecnv.Get()) <= 0)
            {
                fclose(listFile);
                SalDeleteFile(tmpListNameBuf);
                return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_FILE);
            }
        }
    }
    // that's it
    fclose(listFile);

    // if an error occurred and the user decided to cancel the operation, end it
    if (errorOccured == SALENUM_CANCEL)
    {
        SalDeleteFile(tmpListNameBuf);
        return FALSE;
    }

    //
    // Now we will launch the external program for compression
    //
    // construct the command line (feature 524: on the heap, checked by Windows' 32,767 units below)
    CSalMaxPathBuffer cmdLine;
    if (cmdLine.Get() == NULL ||
        !PackExpandCmdLine(archiveFileName, rootPath, tmpListNameBuf, NULL,
                           command, cmdLine, cmdLine.Size()))
    {
        SalDeleteFile(tmpListNameBuf);
        return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_CMDLNERR);
    }

    // hack for RAR 4.x+ that dislikes "-ap""" when addressing the archive root; this cleanup works with older RAR too
    // see https://forum.altap.cz/viewtopic.php?f=2&t=5487
    if (*rootPath == 0 && strstr(command, "$(Rar32bitExecutable) ") == command)
    {
        char* pAP = strstr(cmdLine, "\" -ap\"\" @\"");
        if (pAP != NULL)
            memmove(pAP + 1, "         ", 7); // remove "-ap"" that causes issues with newer RAR
    }
    // hack for copying into a directory in RAR - it fails if the path begins with a backslash; it created e.g. \Test directory but Salam shows it as Test
    // https://forum.altap.cz/viewtopic.php?p=24586#p24586
    if (*rootPath == '\\' && strstr(command, "$(Rar32bitExecutable) ") == command)
    {
        char* pAP = strstr(cmdLine, "\" -ap\"\\");
        if (pAP != NULL)
            memmove(pAP + 6, pAP + 7, strlen(pAP + 7) + 1); // remove the leading backslash
    }

    // check if the command line is not too long
    if (!PackCmdLineFits(parent, cmdLine))
    {
        SalDeleteFile(tmpListNameBuf);
        return FALSE;
    }

    // construct the current directory (feature 524: on the heap; the folder Windows starts a
    // program in, the folder itself or its short form - the list names are relative to it)
    if (expandInitDir)
    {
        CSalMaxPathBuffer initDirBuf;
        if (initDirBuf.Get() == NULL ||
            !PackExpandInitDir(archiveFileName, sourceDir, rootPath, initDir, initDirBuf, initDirBuf.Size()))
        {
            SalDeleteFile(tmpListNameBuf);
            return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_IDIRERR);
        }
        if (!PackFitWorkingDir(parent, initDirBuf, currentDir, currentDir.Size(), FALSE))
        {
            SalDeleteFile(tmpListNameBuf);
            return FALSE;
        }
    }

    // back up the short archive file name, later we check whether the long name
    // survived -> if the short one remained, rename it back to the original long name
    if (!SalGetShortPathName(archiveFileName, DOSArchiveFileName, DOSArchiveFileName.Size()))
        DOSArchiveFileName[0] = 0;

    // and run the external program
    BOOL exec = PackExecute(parent, cmdLine, currentDir, errorTable);
    // meanwhile check whether the long name did not vanish -> if the short one
    // remained, rename it to the original long one
    if (DOSArchiveFileName[0] != 0 &&
        SalGetFileAttributes(archiveFileName) == 0xFFFFFFFF &&
        SalGetFileAttributes(DOSArchiveFileName) != 0xFFFFFFFF)
    {
        SalMoveFile(DOSArchiveFileName, archiveFileName); // if it fails, we don't care...
    }
    if (!exec)
    {
        SalDeleteFile(tmpListNameBuf);
        // feature 084: the user stopped the archiver - the archive may be half written
        if (PackLastRunCancelled)
            (*PackErrorHandlerPtr)(parent, IDS_PACKERR_CANCELLED_ARC, archiveFileName);
        return FALSE; // error message has already been displayed
    }

    // the file list is no longer needed
    SalDeleteFile(tmpListNameBuf);

    return TRUE;
}

//
// ****************************************************************************
// Functions for deleting from an archive
//

//
// ****************************************************************************
// BOOL PackDelFromArc(HWND parent, CFilesWindow *panel, const char *archiveFileName,
//                     CPluginDataInterfaceAbstract *pluginData,
//                     const char *archiveRoot, SalEnumSelection nextName,
//                     void *param)
//
//   Function for removing the requested files from an archive.
//
//   RET: returns TRUE on success, FALSE on error
//        on error the callback function *PackErrorHandlerPtr is called
//   IN:  parent is the parent window for message boxes
//        panel is a pointer to the Salamander file panel
//        archiveFileName is the name of the archive we delete from
//        archiveRoot is the directory in the archive we delete from
//        nextName is a callback function that enumerates names to delete
//        param contains parameters for the enumeration function
//   OUT:

BOOL PackDelFromArc(HWND parent, CFilesWindow* panel, const char* archiveFileName,
                    CPluginDataInterfaceAbstract* pluginData,
                    const char* archiveRoot, SalEnumSelection nextName,
                    void* param)
{
    CALL_STACK_MESSAGE3("PackDelFromArc(, , %s, , %s, , ,)", archiveFileName, archiveRoot);

    // find the correct one according to the table
    int format = PackerFormatConfig.PackIsArchive(archiveFileName);
    // Did not find a supported archive - error
    if (format == 0)
        return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_ARCNAME_UNSUP);

    format--;
    if (!PackerFormatConfig.CanPack(format)) // feature 084: also when the packer program is missing
        return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_PACKER_UNSUP);
    int index = PackerFormatConfig.GetPackerIndex(format);

    // Is this not internal processing (DLL)?
    if (index < 0)
    {
        CPluginData* plugin = Plugins.Get(-index - 1);
        if (plugin == NULL || !plugin->SupportPanelEdit)
        {
            return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_ARCNAME_UNSUP);
        }
        return plugin->DeleteFromArchive(panel, archiveFileName, pluginData, archiveRoot,
                                         nextName, param);
    }
    if (!PackExternalInnerPathFits(parent, archiveRoot))
        return FALSE;

    const SPackModifyTable* modifyTable = ArchiverConfig.GetPackerConfigTable(index);
    if (modifyTable->DeleteCommand == NULL) // feature 084: 7-Zip console only unpacks
        return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_PACKER_UNSUP);

    // feature 097: an external archiver gets the name on its command line - a name it cannot take
    // is refused here, never cut; feature 524: by what the archiver takes, not by bytes
    if (!PackExternalArchiveNameFits(parent, archiveFileName, SalExternalArchiverUidOfCommand(modifyTable->DeleteCommand)))
        return FALSE;
    // feature 084: a command using $(ListUnicodeFullName) gets the list in UTF-16
    EPackListEncoding listEnc = PackGetListEncoding(modifyTable->DeleteCommand, modifyTable->NeedANSIListFile);

    // feature 525: the path in the archive, the name of the list file, a name for its line and the
    // short form of the archive name
    CSalMaxPathBuffer rootPath;
    CSalMaxPathBuffer tmpListNameBuf;
    CSalMaxPathBuffer namecnv;
    CSalMaxPathBuffer DOSArchiveFileName;
    if (rootPath == NULL || tmpListNameBuf == NULL || namecnv == NULL || DOSArchiveFileName == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }

    //
    // We must adjust the directory in the archive to the required format
    //
    if (archiveRoot != NULL && *archiveRoot != '\0')
    {
        if (*archiveRoot == '\\')
            archiveRoot++;
        if (*archiveRoot == '\0')
            rootPath[0] = '\0';
        else
        {
            if (!PackPathFitsLongest(parent, archiveRoot, 1)) // feature 098: the path + "\\" (it was unbounded)
                return FALSE;
            strcpy(rootPath, archiveRoot);
            if (rootPath[strlen(rootPath) - 1] != '\\')
                strcat(rootPath, "\\");
        }
    }
    else
    {
        rootPath[0] = '\0';
    }

    //
    // in the %TEMP% directory a helper file will contain the list of files to delete
    //
    // buffer for the full name of the helper file
    if (!SalGetTempFileName(NULL, "PACK", tmpListNameBuf, TRUE, tmpListNameBuf.Size()))
    {
        char buffer[1000];
        strcpy(buffer, "SalGetTempFileName: ");
        strcat(buffer, GetErrorText(GetLastError()));
        return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_GENERAL, buffer);
    }

    // we have the file, now open it
    FILE* listFile;
    // feature 069 (F-P1-06): the narrow CRT resolves the name through the ANSI
    // code page, so under a non-ASCII %TEMP% the list file could not be created
    // at all and the packer aborted with "cannot create the file list"
    WCHAR* tmpListNameW = SalU8ToWAlloc(tmpListNameBuf);
    listFile = tmpListNameW != NULL ? _wfopen(tmpListNameW, listEnc == PACKLIST_UNICODE ? L"wb" : L"w")
                                    : fopen(tmpListNameBuf, listEnc == PACKLIST_UNICODE ? "wb" : "w"); // legacy fallback
    if (tmpListNameW != NULL)
        free(tmpListNameW);
    if (listFile != NULL && listEnc == PACKLIST_UNICODE && fwrite("\xFF\xFE", 1, 2, listFile) != 2)
    {
        fclose(listFile);
        listFile = NULL;
    }
    if (listFile == NULL)
    {
        SalDeleteFile(tmpListNameBuf);
        return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_FILE);
    }

    // and we can fill it
    BOOL isDir;
    const char* name;
    int errorOccured;
    // feature 069 (F-P1-05): see the note in pack1.cpp
    if (listEnc != PACKLIST_UNICODE)
    {
        if (!PackListName(rootPath, listEnc, namecnv, namecnv.Size()))
        {
            DWORD nameErr = GetLastError();
            fclose(listFile);
            SalDeleteFile(tmpListNameBuf);
            return PackListNameError(parent, rootPath.Get(), nameErr);
        }
        strcpy(rootPath, namecnv);
    }
    // pick the name
    while ((name = nextName(parent, 1, &isDir, NULL, NULL, param, &errorOccured)) != NULL)
    {
        if (listEnc == PACKLIST_UNICODE) // UTF-8 names straight to UTF-16, nothing lost
        {
            const char* suffix = NULL;
            BOOL write = !isDir;
            if (isDir && modifyTable->DelEmptyDir == PMT_EMPDIRS_DELETE)
                write = TRUE;
            if (isDir && modifyTable->DelEmptyDir == PMT_EMPDIRS_DELETEWITHASTERISK)
            {
                write = TRUE;
                suffix = "\\*";
            }
            if (write && !PackWriteListLineW(listFile, rootPath, name, suffix))
            {
                fclose(listFile);
                SalDeleteFile(tmpListNameBuf);
                return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_FILE);
            }
            continue;
        }
        if (!PackListName(name, listEnc, namecnv, namecnv.Size())) // feature 184: whole or refused
        {
            DWORD nameErr = GetLastError();
            fclose(listFile);
            SalDeleteFile(tmpListNameBuf);
            return PackListNameError(parent, name, nameErr);
        }
        // and put it into the list
        if (!isDir)
        {
            if (fprintf(listFile, "%s%s\n", rootPath.Get(), namecnv.Get()) <= 0)
            {
                fclose(listFile);
                SalDeleteFile(tmpListNameBuf);
                return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_FILE);
            }
        }
        else
        {
            if (modifyTable->DelEmptyDir == PMT_EMPDIRS_DELETE)
            {
                if (fprintf(listFile, "%s%s\n", rootPath.Get(), namecnv.Get()) <= 0)
                {
                    fclose(listFile);
                    SalDeleteFile(tmpListNameBuf);
                    return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_FILE);
                }
            }
            else
            {
                if (modifyTable->DelEmptyDir == PMT_EMPDIRS_DELETEWITHASTERISK)
                {
                    if (fprintf(listFile, "%s%s\\*\n", rootPath.Get(), namecnv.Get()) <= 0)
                    {
                        fclose(listFile);
                        SalDeleteFile(tmpListNameBuf);
                        return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_FILE);
                    }
                }
            }
        }
    }
    // that's it
    fclose(listFile);

    // if an error occurred and the user decided to cancel the operation, end it
    if (errorOccured == SALENUM_CANCEL)
    {
        SalDeleteFile(tmpListNameBuf);
        return FALSE;
    }

    //
    // Now we will launch the external program for deletion
    //
    // construct the command line (feature 524: on the heap, checked by Windows' 32,767 units below)
    CSalMaxPathBuffer cmdLine;
    if (cmdLine.Get() == NULL ||
        !PackExpandCmdLine(archiveFileName, NULL, tmpListNameBuf, NULL,
                           modifyTable->DeleteCommand, cmdLine, cmdLine.Size()))
    {
        SalDeleteFile(tmpListNameBuf);
        return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_CMDLNERR);
    }

    // check whether the command line is not too long
    if (!PackCmdLineFits(parent, cmdLine))
    {
        SalDeleteFile(tmpListNameBuf);
        return FALSE;
    }

    // construct the current directory (feature 524: on the heap; the folder Windows starts a
    // program in, the folder itself or its short form - the command may name the archive relative
    // to it, $(ArchiveFileName))
    CSalMaxPathBuffer initDirBuf, currentDir;
    if (initDirBuf.Get() == NULL || currentDir.Get() == NULL ||
        !PackExpandInitDir(archiveFileName, NULL, NULL, modifyTable->DeleteInitDir,
                           initDirBuf, initDirBuf.Size()))
    {
        SalDeleteFile(tmpListNameBuf);
        return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_IDIRERR);
    }
    if (!PackFitWorkingDir(parent, initDirBuf, currentDir, currentDir.Size(), FALSE))
    {
        SalDeleteFile(tmpListNameBuf);
        return FALSE;
    }

    // take the attributes in case we need them later
    DWORD fileAttrs = SalGetFileAttributes(archiveFileName);
    if (fileAttrs == 0xFFFFFFFF)
        fileAttrs = FILE_ATTRIBUTE_ARCHIVE;

    // back up the short archive file name, later we check whether the long name
    // survived -> if the short one remained, rename it back to the original long name
    if (!SalGetShortPathName(archiveFileName, DOSArchiveFileName, DOSArchiveFileName.Size()))
        DOSArchiveFileName[0] = 0;

    // and run the external program
    BOOL exec = PackExecute(NULL, cmdLine, currentDir, modifyTable->ErrorTable);
    // meanwhile, check whether the long name did not vanish -> if the short one
    // remained, rename it to the original long name
    if (DOSArchiveFileName[0] != 0 &&
        SalGetFileAttributes(archiveFileName) == 0xFFFFFFFF &&
        SalGetFileAttributes(DOSArchiveFileName) != 0xFFFFFFFF)
    {
        SalMoveFile(DOSArchiveFileName, archiveFileName); // if it fails, we don't care...
    }
    if (!exec)
    {
        SalDeleteFile(tmpListNameBuf);
        // feature 084: the user stopped the archiver - the archive may be half written
        if (PackLastRunCancelled)
            (*PackErrorHandlerPtr)(parent, IDS_PACKERR_CANCELLED_ARC, archiveFileName);
        return FALSE; // error message has already been displayed
    }

    // if deleting removed the archive, create a zero-length file
    // feature 069 (F-P1-06): archiveFileName is a UTF-8 panel path
    HANDLE tmpHandle = SalCreateFile(archiveFileName, GENERIC_READ, 0, NULL,
                                     OPEN_ALWAYS, fileAttrs, NULL);
    if (tmpHandle != INVALID_HANDLE_VALUE)
        HANDLES(CloseHandle(tmpHandle));

    // the file list is no longer needed
    SalDeleteFile(tmpListNameBuf);

    return TRUE;
}
