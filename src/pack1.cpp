// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"

#include "dialogs.h"
#include "cfgdlg.h"
#include "mainwnd.h"
#include "plugins.h"
#include "fileswnd.h"
#include "zip.h"
#include "pack.h"
#include "common/salpacklist.h"
#include "sal7zlist.h" // feature 084
#include "salheapstr.h" // feature 098
#include "common/sallonglimits.h" // feature 524
#include "arcmark.h"              // feature 554

//
// ****************************************************************************
// Constants and global variables
// ****************************************************************************
//

// Pointer to the error handling function
BOOL(*PackErrorHandlerPtr)
(HWND parent, const WORD errNum, ...) = EmptyErrorHandler;

// Table of archive definitions and handling - non-modifying operations
// !!! WARNING: the row order is the archiver index (PACK7ZIPINDEX, PACKRARINDEX)
// stored in the "Archive Association" records; when changing it you must also
// change PackModifyTable, CArchiverConfig::AddDefault, PackACExtensions, the
// default custom packers/unpackers and the externalArchivers array inside
// CPlugins::FindViewEdit
const SPackBrowseTable PackBrowseTable[] =
    {
        // [PACK7ZIPINDEX] 7-Zip console (7z.exe) - browses and unpacks the formats no
        // plug-in handles (feature 084): the bare listing (-ba: no archive comment can
        // reach the parser, see sal7zlist.h) is read as UTF-8 (-sccUTF-8) and
        // the list of files is written as UTF-16 (-scsUTF-16LE; research R7a - 7-Zip
        // rejects 4-byte UTF-8 in a list file)
        {
            (TPackErrorTable*)&SevenZipErrors, TRUE,
            "$(ArchivePath)", "$(SevenZipExecutable) l -slt -ba -sccUTF-8 -scsUTF-8 -- \"$(ArchiveFullName)\"",
            Pack7zList,
            "$(TargetPath)", "$(SevenZipExecutable) x -y -sccUTF-8 -scsUTF-16LE \"$(ArchiveFullName)\" -o\"$(TargetPath)\" @\"$(ListUnicodeFullName)\"",
            "$(TargetPath)", "$(SevenZipExecutable) e -y -sccUTF-8 -scsUTF-8 \"$(ArchiveFullName)\" -o\"$(TargetPath)\" -- \"$(ExtractFullName)\"",
            FALSE},
        // [PACKRARINDEX] RAR (WinRAR console, Rar.exe) - packing only; RAR archives are
        // browsed and unpacked by the 7zip plug-in (feature 084)
        {
            (TPackErrorTable*)&RARErrors, TRUE,
            NULL, NULL, NULL,
            NULL, NULL,
            NULL, NULL,
            FALSE}};

//
// ****************************************************************************
// Functions
// ****************************************************************************
//

//
// ****************************************************************************
// Functions for listing archives
//

// context of Pack7zList
struct SPack7zListCtx
{
    CSalamanderDirectory* Dir;
    BOOL Reported; // an error was already shown to the user
};

// one item of the 7-Zip listing -> one panel entry (names stay UTF-8 end to end,
// so the whole listing is in one encoding - the defect feature 069 recorded for
// the OEM column parser cannot occur)
static BOOL Pack7zListItem(const CSal7zListItem* item, void* param)
{
    SPack7zListCtx* ctx = (SPack7zListCtx*)param;

    // separators to '\', a trailing separator means a directory
    char* path = (char*)malloc(item->PathLen + 1);
    if (path == NULL)
    {
        ctx->Reported = TRUE;
        (*PackErrorHandlerPtr)(NULL, IDS_PACKERR_NOMEM);
        return FALSE;
    }
    int len = 0;
    for (int i = 0; i < item->PathLen; i++)
    {
        char c = item->Path[i] == '/' ? '\\' : item->Path[i];
        if (c == '\\' && (len == 0 || path[len - 1] == '\\'))
            continue; // collapse repeated separators
        path[len++] = c;
    }
    BOOL isDir = item->IsDir;
    if (len > 0 && path[len - 1] == '\\')
    {
        len--;
        isDir = TRUE;
    }
    path[len] = 0;
    if (len == 0) // only separators - nothing to show
    {
        free(path);
        return TRUE;
    }

    // split into the directory part and the name
    char* name = strrchr(path, '\\');
    const char* dirPart = NULL;
    if (name != NULL)
    {
        *name++ = 0;
        dirPart = path;
    }
    else
        name = path;

    CFileData newfile;
    newfile.NameLen = (unsigned)strlen(name);
    newfile.Name = (char*)malloc(newfile.NameLen + 1);
    if (newfile.Name == NULL)
    {
        free(path);
        ctx->Reported = TRUE;
        (*PackErrorHandlerPtr)(NULL, IDS_PACKERR_NOMEM);
        return FALSE;
    }
    memcpy(newfile.Name, name, newfile.NameLen + 1);
    char* s = newfile.Name + newfile.NameLen;
    while (--s >= newfile.Name && *s != '.')
        ;
    newfile.Ext = s >= newfile.Name ? s + 1 : newfile.Name + newfile.NameLen; // ".cvspass" is an extension in Windows

    // the time 7-Zip prints is local time; without one the old default 1.1.1980 applies
    SYSTEMTIME t;
    if (item->HasDate)
        t = item->Modified;
    else
    {
        memset(&t, 0, sizeof(t));
        t.wYear = 1980;
        t.wMonth = 1;
        t.wDay = 1;
    }
    FILETIME lt;
    if (!SystemTimeToFileTime(&t, &lt) || !LocalFileTimeToFileTime(&lt, &newfile.LastWrite))
    {
        newfile.LastWrite.dwLowDateTime = 0;
        newfile.LastWrite.dwHighDateTime = 0;
    }

    newfile.Size.Set((DWORD)(item->Size & 0xFFFFFFFF), (DWORD)(item->Size >> 32));
    newfile.Attr = item->Attributes;
    newfile.Hidden = (item->Attributes & FILE_ATTRIBUTE_HIDDEN) != 0 ? 1 : 0;
    newfile.IsOffline = 0;
    newfile.DosName = NULL;
    newfile.PluginData = -1; // -1 just for now, ignored

    BOOL ok;
    if (!isDir)
    {
        newfile.IsLink = IsFileLink(newfile.Ext);
        ok = ctx->Dir->AddFile(dirPart, newfile, NULL);
    }
    else
    {
        newfile.Attr |= FILE_ATTRIBUTE_DIRECTORY;
        newfile.IsLink = 0;
        if (!Configuration.SortDirsByExt)
            newfile.Ext = newfile.Name + newfile.NameLen; // directories have no extension
        ok = ctx->Dir->AddDir(dirPart, newfile, NULL);
    }
    free(path);
    if (!ok)
    {
        // e.g. a name or path longer than the panel accepts: the whole listing
        // fails instead of showing a partial tree
        free(newfile.Name);
        ctx->Reported = TRUE;
        (*PackErrorHandlerPtr)(NULL, IDS_PACKERR_FDATA);
        return FALSE;
    }
    return TRUE;
}

//
// ****************************************************************************
// BOOL Pack7zList(const char *archiveFileName, const char *output, size_t outputLen,
//                 CSalamanderDirectory &dir)
//
//   Parser of the 7-Zip technical listing (7z l -slt), contract
//   specs/084-archiver-cleanup/contracts/7z-slt-listing.md
//
//   RET: TRUE on success, FALSE on error (already reported)

BOOL Pack7zList(const char* archiveFileName, const char* output, size_t outputLen,
                CSalamanderDirectory& dir)
{
    CALL_STACK_MESSAGE2("Pack7zList(%s, , ,)", archiveFileName);
    SPack7zListCtx ctx;
    ctx.Dir = &dir;
    ctx.Reported = FALSE;
    int errorLine = 0;
    int ret = SalParse7zTechList(output, outputLen, Pack7zListItem, &ctx, &errorLine);
    if (ret == SAL7Z_OK)
        return TRUE;
    if (ctx.Reported)
        return FALSE;
    TRACE_E("Pack7zList(): the 7-Zip listing was rejected, code " << ret << ", line " << errorLine);
    return (*PackErrorHandlerPtr)(NULL, IDS_PACKERR_PARSE);
}

//
// ****************************************************************************
// BOOL PackList(CFilesWindow *panel, const char *archiveFileName, CSalamanderDirectory &dir,
//               CPluginDataInterfaceAbstract *&pluginData, CPluginData *&plugin)
//
//   Function to obtain the contents of an archive.
//
//   RET: returns TRUE on success, FALSE on failure
//        on failure the callback function *PackErrorHandlerPtr is called
//   IN:  panel is Salamander's file panel
//        archiveFileName is the name of the archive file to be listed
//   OUT: dir is filled with archive data
//        pluginData is the interface to column data defined by the archiver plug-in
//        plugin is the plug-in record that performed ListArchive

// feature 555: the temporary folder in 'targetDir' for a program that unpacks into its working folder: a name of
// 2 characters ("~A") instead of 11 - its paths are longer than in the target itself by that name
static BOOL PackMakeShortTmpDir(const char* targetDir, char* buf, int bufSize)
{
    int len = (int)strlen(targetDir);
    if (len + 12 > bufSize)
    {
        SetLastError(ERROR_BUFFER_OVERFLOW);
        return FALSE;
    }
    strcpy(buf, targetDir);
    if (len > 0 && buf[len - 1] != '\\')
        buf[len++] = '\\';
    for (unsigned int num = GetTickCount() & 0xF; num < 0x10000; num++)
    {
        sprintf(buf + len, "~%X", num);
        if (SalCreateDirectory(buf, NULL))
            return TRUE;
        DWORD err = GetLastError();
        if (err != ERROR_FILE_EXISTS && err != ERROR_ALREADY_EXISTS)
        {
            TRACE_E("Unable to create the temporary folder " << buf << ": " << GetErrorText(err));
            SetLastError(err);
            return FALSE;
        }
    }
    return FALSE;
}

// feature 524: the temporary folder an external archiver extracts into, beside the target: the
// whole name in 'buf' (SAL_MAX_PATH_UTF8 bytes - it was MAX_PATH, so a target of more than 259 bytes
// failed); an archiver that does not take long paths ('archiverUID') gets it only when it fits the
// classic 259 units. FALSE after the failure is reported (nothing is left on disk). 'shortName': PackMakeShortTmpDir
static BOOL PackMakeExtractTmpDir(HWND parent, const char* targetDir, int archiverUID, char* buf, int bufSize,
                                  BOOL shortName = FALSE)
{
    if (shortName ? !PackMakeShortTmpDir(targetDir, buf, bufSize)
                  : !SalGetTempFileName(targetDir, "PACK", buf, FALSE, bufSize))
    {
        char buffer[1000];
        strcpy(buffer, "SalGetTempFileName: ");
        strcat(buffer, GetErrorText(GetLastError()));
        (*PackErrorHandlerPtr)(parent, IDS_PACKERR_GENERAL, buffer);
        return FALSE;
    }
    if (!SalExternalArchiverTakesLongPaths(archiverUID) && !SalPathFitsU8(buf, SAL_PATHFIT_CLASSIC))
    {
        SalRemoveDirectory(buf);
        SalMessageBox(parent != NULL ? parent : MainWindow->HWindow, LoadStrU8(IDS_TOOLONGPATH),
                      LoadStrU8(IDS_PACKERR_TITLE), MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
    return TRUE;
}

// feature 555: TRUE when nothing is in the folder 'dir' (or it cannot be read)
static BOOL PackIsEmptyDir(const char* dir)
{
    CSalHeapString mask;
    if (!mask.Printf("%s\\*", dir))
        return TRUE;
    WIN32_FIND_DATAW data;
    HANDLE find = SalFindFirstFile(mask.Text(), &data); // registers with HANDLES itself
    if (find == INVALID_HANDLE_VALUE)
        return TRUE;
    BOOL empty = TRUE;
    do
    {
        empty = data.cFileName[0] == 0 || wcscmp(data.cFileName, L".") == 0 || wcscmp(data.cFileName, L"..") == 0;
    } while (empty && SalFindNextFile(find, &data));
    HANDLES(FindClose(find));
    return empty;
}

BOOL PackList(CFilesWindow* panel, const char* archiveFileName, CSalamanderDirectory& dir,
              CPluginDataInterfaceAbstract*& pluginData, CPluginData*& plugin)
{
    CALL_STACK_MESSAGE2("PackList(, %s, , ,)", archiveFileName);
    // clean up just in case
    dir.Clear(NULL);
    dir.SetPathLimit(MAX_PATH); // feature 528: an archiver plug-in that takes more sets its own limit
    pluginData = NULL;
    plugin = NULL;

    // find the correct one according to the table
    int format = PackerFormatConfig.PackIsArchive(archiveFileName);
    // Supported archive not found - error
    if (format == 0)
        return (*PackErrorHandlerPtr)(NULL, IDS_PACKERR_ARCNAME_UNSUP);

    format--;
    int index = PackerFormatConfig.GetUnpackerIndex(format);

    // Is this not internal processing (DLL)?
    if (index < 0)
    {
        plugin = Plugins.Get(-index - 1);
        if (plugin == NULL || !plugin->SupportPanelView)
        {
            return (*PackErrorHandlerPtr)(NULL, IDS_PACKERR_ARCNAME_UNSUP);
        }
        return plugin->ListArchive(panel, archiveFileName, dir, pluginData);
    }

    //
    // We will run an external program with redirected output
    //
    // feature 097: an external archiver gets the name on its command line - a name it cannot take
    // is refused here, never cut; feature 524: by what the archiver takes (7-Zip: Windows' limit,
    // the rest 259 UTF-16 units), not by bytes
    const SPackBrowseTable* browseTable = ArchiverConfig.GetUnpackerConfigTable(index);
    if (browseTable->ListCommand == NULL || browseTable->ListParser == NULL)
        return (*PackErrorHandlerPtr)(NULL, IDS_PACKERR_ARCNAME_UNSUP); // this archiver cannot browse
    int archiverUID = SalExternalArchiverUidOfCommand(browseTable->ListCommand);
    if (!PackExternalArchiveNameFits(NULL, archiveFileName, archiverUID))
        return FALSE;

    // build the current directory (feature 524: on the heap, then the folder Windows starts a
    // program in - the program's own commands of an archiver that takes long paths give every path
    // absolute, so they may run in a folder above)
    CSalMaxPathBuffer initDirBuf, currentDir;
    if (initDirBuf.Get() == NULL || currentDir.Get() == NULL)
        return FALSE;
    if (!PackExpandInitDir(archiveFileName, NULL, NULL, browseTable->ListInitDir,
                           initDirBuf, initDirBuf.Size()))
        return (*PackErrorHandlerPtr)(NULL, IDS_PACKERR_IDIRERR);
    if (!PackFitWorkingDir(NULL, initDirBuf, currentDir, currentDir.Size(), SalExternalArchiverTakesLongPaths(archiverUID)))
        return FALSE;

    // build the command line (feature 084: the archiver itself, no helper program); feature 524: on
    // the heap, checked by Windows' 32,767 units
    CSalMaxPathBuffer cmdLine;
    if (cmdLine.Get() == NULL)
        return FALSE;
    if (!PackExpandCmdLine(archiveFileName, NULL, NULL, NULL, browseTable->ListCommand,
                           cmdLine, cmdLine.Size(), NULL))
        return (*PackErrorHandlerPtr)(NULL, IDS_PACKERR_CMDLNERR);
    if (!PackCmdLineFits(NULL, cmdLine))
        return FALSE;

    // check whether the command line is too long
    if (!browseTable->SupportLongNames && strlen(cmdLine) >= 128)
    {
        // feature 186: the whole command line (the handler composes on the heap) - lstrcpyn into
        // char[1000] could cut it inside a letter
        return (*PackErrorHandlerPtr)(NULL, IDS_PACKERR_CMDLNLEN, cmdLine.Get());
    }

    CPackOutput output;
    DWORD exitCode;
    EPackRunResult run = PackRunArchiver(NULL, cmdLine, currentDir, &output, &exitCode);
    if (run != PACKRUN_EXITED)
        return FALSE; // a failure was already reported, a cancel needs no message

    // Restore focus back to us
    SetForegroundWindow(MainWindow->HWindow);

    if (exitCode != 0)
        return PackReportExitCode(NULL, cmdLine, exitCode, browseTable->ErrorTable);

    // no output is not an error here: the bare 7-Zip listing of an empty archive is empty
    return browseTable->ListParser(archiveFileName, output.Data != NULL ? output.Data : "", output.Len, dir);
}

//
// ****************************************************************************
// Decompression functions
//

//
// ****************************************************************************
// BOOL PackUncompress(HWND parent, CFilesWindow *panel, const char *archiveFileName,
//                     CPluginDataInterfaceAbstract *pluginData,
//                     const char *targetDir, const char *archiveRoot,
//                     SalEnumSelection nextName, void *param)
//
//   Function for extracting requested files from an archive.
//
//   RET: returns TRUE on success, FALSE on error
//        on error the callback function *PackErrorHandlerPtr is called
//   IN:  parent is the parent window for message boxes
//        panel is a pointer to the Salamander file panel
//        archiveFileName is name of the archive we extract from
//        targetDir is the path where files are extracted
//        archiveRoot is the directory in the archive we extract from
//        nextName is the callback function for enumerating names to extract
//        param are the parameters for the enumeration function
//        pluginData is the interface for working with file/directory data specific to the plugin
//   OUT:

BOOL PackUncompress(HWND parent, CFilesWindow* panel, const char* archiveFileName,
                    CPluginDataInterfaceAbstract* pluginData,
                    const char* targetDir, const char* archiveRoot,
                    SalEnumSelection nextName, void* param)
{
    CALL_STACK_MESSAGE4("PackUncompress(, , %s, , %s, %s, ,)", archiveFileName, targetDir, archiveRoot);
    // find the correct one according to the table
    int format = PackerFormatConfig.PackIsArchive(archiveFileName);
    // Supported archive not found - error
    if (format == 0)
        return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_ARCNAME_UNSUP);

    format--;
    int index = PackerFormatConfig.GetUnpackerIndex(format);

    // Is this not internal processing (DLL)?
    if (index < 0)
    {
        CPluginData* plugin = Plugins.Get(-index - 1);
        if (plugin == NULL || !plugin->SupportPanelView)
        {
            return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_ARCNAME_UNSUP);
        }
        return plugin->UnpackArchive(panel, archiveFileName, pluginData, targetDir, archiveRoot, nextName, param);
    }
    if (!PackExternalInnerPathFits(parent, archiveRoot))
        return FALSE;
    const SPackBrowseTable* browseTable = ArchiverConfig.GetUnpackerConfigTable(index);

    return PackUniversalUncompress(parent, browseTable->UncompressCommand,
                                   browseTable->ErrorTable, browseTable->UncompressInitDir, TRUE, panel,
                                   browseTable->SupportLongNames, archiveFileName, targetDir,
                                   archiveRoot, nextName, param, browseTable->NeedANSIListFile, TRUE);
}

//
// ****************************************************************************
// BOOL PackUniversalUncompress(HWND parent, const char *command, TPackErrorTable *const errorTable,
//                              const char *initDir, BOOL expandInitDir, CFilesWindow *panel,
//                              const BOOL supportLongNames, const char *archiveFileName,
//                              const char *targetDir, const char *archiveRoot,
//                              SalEnumSelection nextName, void *param, BOOL needANSIListFile)
//
//   Function for extracting requested files from an archive. Unlike the previous
//   one it is more general, does not use configuration tables and can be called
//   standalone; everything is determined only by parameters
//
//   RET: returns TRUE on success, FALSE on error
//        on error the callback function *PackErrorHandlerPtr is called
//   IN:  parent is the parent for message boxes
//        command is the command line used for extraction
//        errorTable is a pointer to the return codes table or NULL if none exists
//        initDir is the directory in which the archiver should run
//        panel is a pointer to the Salamander file panel
//        supportLongNames indicates whether the archiver supports long names
//        archiveFileName is the name of the archive we unpack
//        targetDir is the path where files are extracted
//        archiveRoot is the path in the archive from which we are extracting, or NULL
//        nextName is the callback function enumerating files to extract
//        param are the parameters passed to the callback function
//        needANSIListFile is TRUE if the file list must be in ANSI (not OEM)
//   OUT:

BOOL PackUniversalUncompress(HWND parent, const char* command, TPackErrorTable* const errorTable,
                             const char* initDir, BOOL expandInitDir, CFilesWindow* panel,
                             const BOOL supportLongNames, const char* archiveFileName,
                             const char* targetDir, const char* archiveRoot,
                             SalEnumSelection nextName, void* param, BOOL needANSIListFile,
                             BOOL ownCommand, const char* userCommand)
{
    CALL_STACK_MESSAGE9("PackUniversalUncompress(, %s, , %s, %d, , %d, %s, %s, %s, , , %d)",
                        command, initDir, expandInitDir, supportLongNames, archiveFileName,
                        targetDir, archiveRoot, needANSIListFile);

    // feature 097: an external archiver gets the name on its command line - a name it cannot take
    // is refused here, never cut; feature 524: by what the archiver takes, not by bytes
    int archiverUID = SalExternalArchiverUidOfCommand(command);
    if (!PackExternalArchiveNameFits(parent, archiveFileName, archiverUID))
        return FALSE;

    // feature 525: the path in the archive (and its console code-page form), the name of the list
    // file and a name for its line
    CSalMaxPathBuffer rootPath;
    CSalMaxPathBuffer tmpListNameBuf;
    CSalMaxPathBuffer namecnv;
    if (rootPath == NULL || tmpListNameBuf == NULL || namecnv == NULL)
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
            strcat(rootPath, "\\");
        }
    }
    else
    {
        rootPath[0] = '\0';
    }

    //
    // Now it's time for the temporary extraction directory

    // Create the name of the temporary directory (feature 524: beside a target of any length)
    CSalMaxPathBuffer tmpDirNameBuf;
    if (tmpDirNameBuf.Get() == NULL)
        return FALSE;
    if (!PackMakeExtractTmpDir(parent, targetDir, archiverUID, tmpDirNameBuf, tmpDirNameBuf.Size(), userCommand != NULL))
        return FALSE;

    //
    // Now prepare a helper file with a list of files to extract in the %TEMP% directory
    //

    // Create the name of the temporary file
    if (!SalGetTempFileName(NULL, "PACK", tmpListNameBuf, TRUE, tmpListNameBuf.Size()))
    {
        char buffer[1000];
        strcpy(buffer, "SalGetTempFileName: ");
        strcat(buffer, GetErrorText(GetLastError()));
        SalRemoveDirectory(tmpDirNameBuf); // it stayed on the disk (feature 525)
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
        SalRemoveDirectory(tmpDirNameBuf);
        SalDeleteFile(tmpListNameBuf);
        return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_FILE);
    }

    // and we can fill it
    BOOL isDir;
    CQuadWord size;
    const char* name;
    CQuadWord totalSize(0, 0);
    int errorOccured;

    // feature 069 (F-P1-05): the names are UTF-8 (CFileData::Name); CharToOem read them as code-page
    // text and the archiver was given a name that does not exist. PackListName converts them to the
    // code page the archiver reads - exactly, or the operation is refused (feature 526)
    if (listEnc != PACKLIST_UNICODE)
    {
        if (!PackListName(rootPath, listEnc, namecnv, namecnv.Size()))
        {
            DWORD nameErr = GetLastError();
            fclose(listFile);
            SalDeleteFile(tmpListNameBuf);
            SalRemoveDirectory(tmpDirNameBuf);
            return PackListNameError(parent, rootPath.Get(), nameErr);
        }
        strcpy(rootPath, namecnv);
    }
    // pick the name
    while ((name = nextName(parent, 1, &isDir, &size, NULL, param, &errorOccured)) != NULL)
    {
        // sum the total size
        totalSize += size;
        if (listEnc == PACKLIST_UNICODE) // UTF-8 names straight to UTF-16, nothing lost
        {
            // the Unpack dialog's default mask "*.*" means every file, but 7-Zip reads
            // it as "names with an extension" - "*" means every file to 7-Zip and RAR alike
            if (rootPath[0] == 0 && strcmp(name, "*.*") == 0)
                name = "*";
            if (!isDir && !PackWriteListLineW(listFile, rootPath, name, NULL))
            {
                fclose(listFile);
                SalDeleteFile(tmpListNameBuf);
                SalRemoveDirectory(tmpDirNameBuf);
                return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_FILE);
            }
            continue;
        }
        // feature 184: whole or refused; a folder is not written to the list (feature 526)
        if (!isDir && !PackListName(name, listEnc, namecnv, namecnv.Size()))
        {
            DWORD nameErr = GetLastError();
            fclose(listFile);
            SalDeleteFile(tmpListNameBuf);
            SalRemoveDirectory(tmpDirNameBuf);
            return PackListNameError(parent, name, nameErr);
        }
        // put the name into the list
        if (!isDir)
        {
            if (fprintf(listFile, "%s%s\n", rootPath.Get(), namecnv.Get()) <= 0)
            {
                fclose(listFile);
                SalDeleteFile(tmpListNameBuf);
                SalRemoveDirectory(tmpDirNameBuf);
                return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_FILE);
            }
        }
    }
    // and that is it
    fclose(listFile);

    // if an error occurred and the user chose to cancel the operation, end the it +
    // also test for enough free disk space
    if (errorOccured == SALENUM_CANCEL ||
        !TestFreeSpace(parent, tmpDirNameBuf, totalSize, LoadStrU8(IDS_PACKERR_TITLE)))
    {
        SalDeleteFile(tmpListNameBuf);
        SalRemoveDirectory(tmpDirNameBuf);
        return FALSE;
    }

    //
    // Now we will run an external program to unpack
    //
    // build the command line (feature 524: on the heap, checked by Windows' 32,767 units)
    CSalMaxPathBuffer cmdLine;
    if (cmdLine.Get() == NULL ||
        !PackExpandCmdLine(archiveFileName, tmpDirNameBuf, tmpListNameBuf, NULL,
                           command, cmdLine, cmdLine.Size(), NULL))
    {
        SalDeleteFile(tmpListNameBuf);
        SalRemoveDirectory(tmpDirNameBuf);
        return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_CMDLNERR);
    }
    if (!PackCmdLineFits(parent, cmdLine))
    {
        SalDeleteFile(tmpListNameBuf);
        SalRemoveDirectory(tmpDirNameBuf);
        return FALSE;
    }

    // check if the command line is too long (feature 555: without what we added to it)
    size_t cmdLineLen = strlen(cmdLine);
    if (!supportLongNames && cmdLineLen >= 128 && userCommand != NULL)
    {
        CSalMaxPathBuffer userCmdLine;
        if (userCmdLine.Get() != NULL &&
            PackExpandCmdLine(archiveFileName, tmpDirNameBuf, tmpListNameBuf, NULL,
                              userCommand, userCmdLine, userCmdLine.Size(), NULL))
        {
            cmdLineLen = strlen(userCmdLine);
        }
    }
    if (!supportLongNames && cmdLineLen >= 128)
    {
        SalDeleteFile(tmpListNameBuf);
        SalRemoveDirectory(tmpDirNameBuf);
        // feature 186: the command line itself - a strcpy of up to PACK_CMDLINE_MAXLEN (1,040) bytes
        // into char[1000] overran the stack (the handler composes on the heap)
        return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_CMDLNLEN, cmdLine.Get());
    }

    // build the current directory (feature 524: on the heap, then the folder Windows starts a
    // program in; a folder above only for the program's own commands of an archiver that takes
    // long paths - they give every path absolute)
    CSalMaxPathBuffer initDirBuf, currentDir;
    if (initDirBuf.Get() == NULL || currentDir.Get() == NULL)
    {
        SalDeleteFile(tmpListNameBuf);
        SalRemoveDirectory(tmpDirNameBuf);
        return FALSE;
    }
    if (!expandInitDir)
    {
        if (strlen(initDir) < (size_t)initDirBuf.Size())
            strcpy(initDirBuf, initDir);
        else
        {
            SalDeleteFile(tmpListNameBuf);
            SalRemoveDirectory(tmpDirNameBuf);
            return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_IDIRERR);
        }
    }
    else
    {
        if (!PackExpandInitDir(archiveFileName, NULL, tmpDirNameBuf, initDir, initDirBuf, initDirBuf.Size()))
        {
            SalDeleteFile(tmpListNameBuf);
            SalRemoveDirectory(tmpDirNameBuf);
            return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_IDIRERR);
        }
    }
    if (!PackFitWorkingDir(parent, initDirBuf, currentDir, currentDir.Size(),
                           ownCommand && SalExternalArchiverTakesLongPaths(archiverUID)))
    {
        SalDeleteFile(tmpListNameBuf);
        SalRemoveDirectory(tmpDirNameBuf);
        return FALSE;
    }

    // and run the external program
    BOOL ran = PackExecute(NULL, cmdLine, currentDir, errorTable);
    // feature 555: a custom unpacker without $(TargetPath) that ended with an error code (many do for a mere
    // warning) or was cancelled: what it unpacked was in the target before feature 554 and gets there again
    if (!ran && (userCommand == NULL || PackIsEmptyDir(tmpDirNameBuf)))
    {
        SalDeleteFile(tmpListNameBuf);
        RemoveTemporaryDir(tmpDirNameBuf);
        return FALSE; // the error message has already been shown
    }
    // the file list is no longer needed
    SalDeleteFile(tmpListNameBuf);

    // feature 554: the archive's Mark of the Web, before the files are in the target folder
    MarkFilesOfArchive(archiveFileName, tmpDirNameBuf);

    // and now finally move the files where they belong
    // feature 098: on the heap - the temporary folder + the path in the archive (up to 258 bytes)
    // + "\*" passed a MAX_PATH buffer (strcat without a bound); SAL_MAX_PATH_UTF8 bytes in all, the
    // size MoveFiles takes
    CSalHeapString srcDirBuf;
    if (!srcDirBuf.Copy(tmpDirNameBuf, SAL_MAX_PATH_UTF8 - strlen(tmpDirNameBuf) - 1))
    {
        TRACE_E(LOW_MEMORY);
        RemoveTemporaryDir(tmpDirNameBuf);
        return FALSE;
    }
    char* srcDir = srcDirBuf.Get();
    if (*rootPath != '\0')
    {
        // locate the extracted subdirectory path - names of subdirectories may not match
        // because of the Czech characters and long names :-(
        char* r = rootPath;
        WIN32_FIND_DATA foundFile;
        WIN32_FIND_DATAW foundFileW; // feature 069 (F-P1-06)
        char foundNameU8[SAL_FIND_NAME_U8];
        char buffer[1000];
        while (1)
        {
            if (*r == 0)
                break;
            while (*r != 0 && *r != '\\')
                r++; // skip one level in the original rootPath
            while (*r == '\\')
                r++; // skip the backslash in the original rootPath
            strcat(srcDir, "\\*");

            // feature 069 (F-P1-06): srcDir is built from SalGetTempFileName output (UTF-8), so
            // the ANSI enumeration found nothing under a non-ASCII %TEMP%
            HANDLE found = SalFindFirstFile(srcDir, &foundFileW); // registers with HANDLES itself
            if (found == INVALID_HANDLE_VALUE)
            {
                strcpy(buffer, "FindFirstFile: ");

            _ERR:

                strcat(buffer, GetErrorText(GetLastError()));
                RemoveTemporaryDir(tmpDirNameBuf);
                return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_GENERAL, buffer);
            }
            SalConvertFindDataW(&foundFileW, &foundFile, foundNameU8, sizeof(foundNameU8), NULL, 0);
            while (foundNameU8[0] == 0 ||
                   strcmp(foundNameU8, ".") == 0 || // we ignore "." and ".."
                   strcmp(foundNameU8, "..") == 0)
            {
                if (!SalFindNextFile(found, &foundFileW))
                {
                    HANDLES(FindClose(found));
                    strcpy(buffer, "FindNextFile: ");
                    goto _ERR;
                }
                // the name must be re-converted for every record, or this test
                // keeps re-reading the first one
                SalConvertFindDataW(&foundFileW, &foundFile, foundNameU8, sizeof(foundNameU8), NULL, 0);
            }
            HANDLES(FindClose(found));

            if (foundFile.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            { // attach another subdirectory on the path
                srcDir[strlen(srcDir) - 1] = 0;
                if (strlen(srcDir) + strlen(foundNameU8) + 3 > (size_t)srcDirBuf.Size()) // feature 098 (+ "\*" next round)
                {
                    RemoveTemporaryDir(tmpDirNameBuf);
                    return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_PATH, srcDir);
                }
                strcat(srcDir, foundNameU8);
                // feature 249: a junction / directory symbolic link restored by the unpacker
                // (DeleteAsDirLink, fail closed, as 212 / 213) is never entered - MoveFiles below
                // moved the files of its TARGET into the target folder; the unpack is refused
                if ((foundFile.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && DeleteAsDirLink(srcDir))
                {
                    CSalHeapString text; // the path at any length (feature 098), never cut
                    text.Printf("%s: %s", srcDir, GetErrorText(ERROR_REPARSE_POINT_ENCOUNTERED));
                    RemoveTemporaryDir(tmpDirNameBuf); // the link removed as a link (feature 212)
                    return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_GENERAL, text.Text());
                }
            }
            else
            {
                TRACE_E("Unexpected error in PackUniversalUncompress().");
                RemoveTemporaryDir(tmpDirNameBuf);
                return FALSE;
            }
        }
    }
    if (!panel->MoveFiles(srcDir, targetDir, tmpDirNameBuf, archiveFileName))
    {
        RemoveTemporaryDir(tmpDirNameBuf);
        return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_MOVE);
    }

    RemoveTemporaryDir(tmpDirNameBuf);
    return ran;
}

//
// ****************************************************************************
// const char * WINAPI PackEnumMask(HWND parent, int enumFiles, BOOL *isDir, CQuadWord *size,
//                                  const CFileData **fileData, void *param, int *errorOccured)
//
//   Callback function for enumerating given masks
//
//   RET: Returns the mask currently processed or NULL when it is done
//   IN:  enumFiles is ignored
//        fileData is ignored (only initialized to NULL)
//        param is a pointer to a string of file masks separated by semicolon
//   OUT: isDir is always FALSE
//        size is always 0
//        the string of masks separated by semicolon is modified (";"->"\0" when separating masks, ";;"->";" with the trailing ";" removed)

const char* WINAPI PackEnumMask(HWND parent, int enumFiles, BOOL* isDir, CQuadWord* size,
                                const CFileData** fileData, void* param, int* errorOccured)
{
    CALL_STACK_MESSAGE2("PackEnumMask(%d, , ,)", enumFiles);
    if (errorOccured != NULL)
        *errorOccured = SALENUM_SUCCESS;
    // set unused variables
    if (isDir != NULL)
        *isDir = FALSE;
    if (size != NULL)
        *size = CQuadWord(0, 0);
    if (fileData != NULL)
        *fileData = NULL;

    // if there are no more masks return NULL - finished
    if (param == NULL || *(char**)param == NULL)
        return NULL;

    // drop a possible semicolon at the end of the string (shorten the string)
    char* ptr = *(char**)param + strlen(*(char**)param) - 1;
    char* endPtr = ptr;
    while (1)
    {
        while (ptr >= *(char**)param && *ptr == ';')
            ptr--;
        if (((endPtr - ptr) & 1) == 1)
            *endPtr-- = 0; // ignore ';' only if odd (even count will later be converted ";;"->";")
        if (endPtr >= *(char**)param && *endPtr <= ' ')
        {
            endPtr--;
            while (endPtr >= *(char**)param && *endPtr <= ' ')
                endPtr--; // ignore trailing white - spaces
            *(endPtr + 1) = 0;
            ptr = endPtr; // must try again to see if an odd ';' has to be skipped
        }
        else
            break;
    }
    // no mask left, there are only semicolons and white spaces (or nothing :-))
    if (endPtr < *(char**)param)
        return NULL;

    // otherwise find the last semicolon (only if their count is odd, otherwise ";;" will be replaced with ";") - before the last mask
    while (ptr >= *(char**)param)
    {
        if (*ptr == ';')
        {
            char* p = ptr - 1;
            while (p >= *(char**)param && *p == ';')
                p--;
            if (((ptr - p) & 1) == 1)
                break;
            else
                ptr = p;
        }
        else
            ptr--;
    }

    if (ptr < *(char**)param)
    {
        // if there is no semicolon left we have only one
        *(char**)param = NULL;
    }
    else
    {
        // cut off the last mask from the rest by placing zero instead of the found semicolon
        *ptr = '\0';
    }

    while (*(ptr + 1) != 0 && *(ptr + 1) <= ' ')
        ptr++; // skip white - spaces at the beginning of the mask
    char* s = ptr + 1;
    while (*s != 0)
    {
        if (*s == ';' && *(s + 1) == ';')
            memmove(s, s + 1, strlen(s + 1) + 1);
        s++;
    }
    // and return it
    return ptr + 1;
}

//
// ****************************************************************************
// BOOL PackUnpackOneFile(CFilesWindow *panel, const char *archiveFileName,
//                        CPluginDataInterfaceAbstract *pluginData, const char *nameInArchive,
//                        CFileData *fileData, const char *targetDir, const char *newFileName,
//                        BOOL *renamingNotSupported)
//
//   Function for extracting a single file from an archive (for the viewer).
//
//   RET: returns TRUE on success, FALSE on error
//        on error the callback function *PackErrorHandlerPtr is called
//   IN:  panel is the Salamander file panel
//        archiveFileName is the name of the archive from which we extract
//        nameInArchive is the name of the file we extract
//        fileData is a pointer to the CFileData structure of the extracted file
//        targetDir is the path where the file should be extracted
//        newFileName (if not NULL) is the new name of the extracted file (during extraction, the file
//          must be renamed from its original name to this new one)
//        renamingNotSupported (only if newFileName is not NULL) - set TRUE if the plugin
//          does not support renaming during extraction, Salamander will show an error
//   OUT:

BOOL PackUnpackOneFile(CFilesWindow* panel, const char* archiveFileName,
                       CPluginDataInterfaceAbstract* pluginData, const char* nameInArchive,
                       CFileData* fileData, const char* targetDir, const char* newFileName,
                       BOOL* renamingNotSupported)
{
    CALL_STACK_MESSAGE5("PackUnpackOneFile(, %s, , %s, , %s, %s, )",
                        archiveFileName, nameInArchive, targetDir, newFileName);

    // find the correct one according to the table
    int format = PackerFormatConfig.PackIsArchive(archiveFileName);
    // No supported archive found - error
    if (format == 0)
        return (*PackErrorHandlerPtr)(NULL, IDS_PACKERR_ARCNAME_UNSUP);

    format--;
    int index = PackerFormatConfig.GetUnpackerIndex(format);

    // Is this not internal processing (DLL)?
    if (index < 0)
    {
        CPluginData* plugin = Plugins.Get(-index - 1);
        if (plugin == NULL || !plugin->SupportPanelView)
        {
            return (*PackErrorHandlerPtr)(NULL, IDS_PACKERR_ARCNAME_UNSUP);
        }
        return plugin->UnpackOneFile(panel, archiveFileName, pluginData, nameInArchive,
                                     fileData, targetDir, newFileName, renamingNotSupported);
    }

    if (newFileName != NULL) // external archivers do not support renaming yet (we did not even check if they can)
    {
        return (*PackErrorHandlerPtr)(NULL, IDS_PACKERR_INVALIDNAME);
    }
    if (!PackExternalInnerPathFits(NULL, nameInArchive))
        return FALSE;

    // feature 097: an external archiver gets the name on its command line - a name it cannot take
    // is refused here, never cut; feature 524: by what the archiver takes, not by bytes
    const SPackBrowseTable* browseTable = ArchiverConfig.GetUnpackerConfigTable(index);
    int archiverUID = SalExternalArchiverUidOfCommand(browseTable->ExtractCommand);
    if (!PackExternalArchiveNameFits(NULL, archiveFileName, archiverUID))
        return FALSE;

    //
    // Create a temporary directory into which we unpack the file
    //

    // buffer for the full name of the temporary directory (feature 524: beside a target of any length)
    CSalMaxPathBuffer tmpDirNameBuf;
    if (tmpDirNameBuf.Get() == NULL)
        return FALSE;
    if (!PackMakeExtractTmpDir(NULL, targetDir, archiverUID, tmpDirNameBuf, tmpDirNameBuf.Size()))
        return FALSE;

    //
    // Now we will run an external program to unpack
    //

    // build the command line (feature 524: on the heap, checked by Windows' 32,767 units)
    CSalMaxPathBuffer cmdLine;
    if (cmdLine.Get() == NULL ||
        !PackExpandCmdLine(archiveFileName, tmpDirNameBuf, NULL, nameInArchive,
                           browseTable->ExtractCommand, cmdLine, cmdLine.Size(), NULL))
    {
        RemoveTemporaryDir(tmpDirNameBuf);
        return (*PackErrorHandlerPtr)(NULL, IDS_PACKERR_CMDLNERR);
    }
    if (!PackCmdLineFits(NULL, cmdLine))
    {
        RemoveTemporaryDir(tmpDirNameBuf);
        return FALSE;
    }

    // check whether the command line is too long
    if (!browseTable->SupportLongNames && strlen(cmdLine) >= 128)
    {
        RemoveTemporaryDir(tmpDirNameBuf);
        // feature 186: the command line itself (a strcpy into char[1000] overran the stack)
        return (*PackErrorHandlerPtr)(NULL, IDS_PACKERR_CMDLNLEN, cmdLine.Get());
    }

    // build the current directory (feature 524: on the heap, then the folder Windows starts a
    // program in - the program's own commands give every path absolute)
    CSalMaxPathBuffer initDirBuf, currentDir;
    if (initDirBuf.Get() == NULL || currentDir.Get() == NULL)
    {
        RemoveTemporaryDir(tmpDirNameBuf);
        return FALSE;
    }
    if (!PackExpandInitDir(archiveFileName, NULL, tmpDirNameBuf, browseTable->ExtractInitDir,
                           initDirBuf, initDirBuf.Size()))
    {
        RemoveTemporaryDir(tmpDirNameBuf);
        return (*PackErrorHandlerPtr)(NULL, IDS_PACKERR_IDIRERR);
    }
    if (!PackFitWorkingDir(NULL, initDirBuf, currentDir, currentDir.Size(), SalExternalArchiverTakesLongPaths(archiverUID)))
    {
        RemoveTemporaryDir(tmpDirNameBuf);
        return FALSE;
    }

    // and run the external program
    if (!PackExecute(NULL, cmdLine, currentDir, browseTable->ErrorTable))
    {
        RemoveTemporaryDir(tmpDirNameBuf);
        return FALSE; // the error message has already been shown
    }

    // feature 554: the archive's Mark of the Web, before the file is in the target folder
    MarkFilesOfArchive(archiveFileName, tmpDirNameBuf);

    // find the extracted file - the name may not match due to the Czech characters and long names :-(
    char* extractedFile = (char*)malloc(strlen(tmpDirNameBuf) + 2 + 1);
    WIN32_FIND_DATA foundFile;
    WIN32_FIND_DATAW foundFileW; // feature 069 (F-P1-06)
    char foundNameU8[SAL_FIND_NAME_U8];
    strcpy(extractedFile, tmpDirNameBuf);
    strcat(extractedFile, "\\*");
    // feature 069 (F-P1-06): extractedFile lives under the UTF-8 temp directory, and the name the
    // ANSI enumeration returned was then spliced into that UTF-8 path - the
    // strict SalMoveFile rejected the mixture and the extracted file never
    // reached the panel ("MoveFile: <error>")
    HANDLE found = SalFindFirstFile(extractedFile, &foundFileW); // registers with HANDLES itself
    if (found == INVALID_HANDLE_VALUE)
    {
        char buffer[1000];
        strcpy(buffer, "FindFirstFile: ");
        strcat(buffer, GetErrorText(GetLastError()));
        RemoveTemporaryDir(tmpDirNameBuf);
        free(extractedFile);
        return (*PackErrorHandlerPtr)(NULL, IDS_PACKERR_GENERAL, buffer);
    }
    free(extractedFile);
    SalConvertFindDataW(&foundFileW, &foundFile, foundNameU8, sizeof(foundNameU8), NULL, 0);
    while (foundNameU8[0] == 0 ||
           strcmp(foundNameU8, ".") == 0 || strcmp(foundNameU8, "..") == 0)
    {
        if (!SalFindNextFile(found, &foundFileW))
        {
            char buffer[1000];
            strcpy(buffer, "FindNextFile: ");
            strcat(buffer, GetErrorText(GetLastError()));
            HANDLES(FindClose(found));
            RemoveTemporaryDir(tmpDirNameBuf);
            return (*PackErrorHandlerPtr)(NULL, IDS_PACKERR_GENERAL, buffer);
        }
        // re-convert every record - see the note at the twin loop above
        SalConvertFindDataW(&foundFileW, &foundFile, foundNameU8, sizeof(foundNameU8), NULL, 0);
    }
    HANDLES(FindClose(found));

    // and finally move it where it belongs
    char* srcName = (char*)malloc(strlen(tmpDirNameBuf) + 1 + strlen(foundNameU8) + 1);
    strcpy(srcName, tmpDirNameBuf);
    strcat(srcName, "\\");
    strcat(srcName, foundNameU8);
    const char* onlyName = strrchr(nameInArchive, '\\');
    if (onlyName == NULL)
        onlyName = nameInArchive;
    char* destName = (char*)malloc(strlen(targetDir) + 1 + strlen(onlyName) + 1);
    strcpy(destName, targetDir);
    strcat(destName, "\\");
    strcat(destName, onlyName);
    if (!SalMoveFile(srcName, destName))
    {
        char buffer[1000];
        strcpy(buffer, "MoveFile: ");
        strcat(buffer, GetErrorText(GetLastError()));
        RemoveTemporaryDir(tmpDirNameBuf);
        free(srcName);
        free(destName);
        return (*PackErrorHandlerPtr)(NULL, IDS_PACKERR_GENERAL, buffer);
    }

    // and clean up
    free(srcName);
    free(destName);
    RemoveTemporaryDir(tmpDirNameBuf);
    return TRUE;
}

//
// ****************************************************************************
// PackListName (feature 184)
//
// A name for the line of an external archiver's list file: PACKLIST_OEM in the console code page,
// PACKLIST_ANSI in the Windows one, whole and exactly or not at all (SalPackListText). The lists cut a
// long name with lstrcpyn and wrote another file's name for one the code page cannot write; the ANSI
// list held the UTF-8 bytes (feature 526).
// On FALSE GetLastError() is the reason; PackListNameError reports it.

BOOL PackListNameError(HWND parent, const char* name, DWORD err)
{
    CSalHeapString text;
    if (err == ERROR_FILENAME_EXCED_RANGE || !text.Printf("%s: %s", name, GetErrorText(err)))
        return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_PATH, name);
    // Windows' own text: the letter does not exist in the code page
    return (*PackErrorHandlerPtr)(parent, IDS_PACKERR_GENERAL, text.Get());
}

BOOL PackListName(const char* name, int listEnc, char* out, int outSize)
{
    DWORD err = SalPackListText(name, listEnc == PACKLIST_OEM ? CP_OEMCP : CP_ACP, out, outSize);
    SetLastError(err);
    return err == ERROR_SUCCESS;
}
