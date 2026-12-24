// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"
#include <tchar.h>
#include <crtdbg.h>
#include <ostream>
#include <stdio.h>
#include <commctrl.h>

#include "spl_com.h"
#include "spl_base.h"
#include "spl_gen.h"
#include "spl_arc.h"
#include "spl_menu.h"
#include "spl_vers.h" // VERSINFO_HOLDER_TANDEM for the default SFX vendor string
#include "dbg.h"

#include "array2.h"

#include "selfextr/comdefs.h"
#include "config.h"
#include "typecons.h"
#include "zip.rh"
#include "zip.rh2"
#include "lang\lang.rh"
#include "chicon.h"
#include "common.h"
#include "chicon.h"
#include "add_del.h"
#include "deflate.h"
#include "crypt.h"
#include "dialogs.h"
//#include "sfxmake/sfxmake.h"

CZipPack::CZipPack(const char* zipName, const char* zipRoot,
                   CSalamanderForOperationsAbstract* salamander) : CZipCommon(zipName, zipRoot, salamander, NULL), DelFiles(256),
                                                                   Replacements(256), AddFiles(256)
{
    ReplacedDeletedFirst = false; // feature 113
    DeleteAfterPack = false;      // feature 113
    RecoverOK = true;
    PackPassword[0] = 0;
    PackPasswordReady = false;
    DiskNum = 0;
    Extract = false;
    Options.Icons = NULL;
    NewestFileTime.dwLowDateTime = 0;
    NewestFileTime.dwHighDateTime = 0;
    SeccondPass = FALSE;
    TempNameOurs = false;
    CreatedVolumes = NULL;                 // feature 119
    ReplaceTarget = NULL;                  // feature 399
    TempName = (char*)malloc(U8_MAX_PATH); // full path (UTF-8, long paths) -> heap
    if (TempName == NULL)
        ErrorID = IDS_LOWMEM;
    else
        *TempName = 0;
}

// feature 094 (contract Z3): code-page bytes when the system code page can
// represent the typed text (as every version wrote them), otherwise UTF-8 -
// never '?' in place of a character. A self-extracting archive keeps the
// bytes the old read gave: the stub's own prompt, which is not changed,
// reads the password exactly that way.
const char* CZipPack::GetPackPassword()
{
    if (!PackPasswordReady)
    {
        if (SalZipPwdPackForm(Options.Password, PackPassword, sizeof(PackPassword),
                              (Options.Action & PA_SELFEXTRACT) != 0) < 0)
            SalZipPwdUtf8(Options.Password, PackPassword, sizeof(PackPassword));
        PackPasswordReady = true;
    }
    return PackPassword;
}

CZipPack::~CZipPack()
{
    SecureZeroMemory(PackPassword, sizeof(PackPassword)); // feature 094
    if (Options.Icons)
        DestroyIcons(Options.Icons, Options.IconsCount);
    if (TempName)
        free(TempName);
    if (ReplaceTarget)
        free(ReplaceTarget);
}

int CZipPack::PackToArchive(BOOL move, const char* sourcePath,
                            SalEnumSelection2 next, void* param)
{
    CALL_STACK_MESSAGE3("CZipPack::PackToArchive(%d, %s, , )", move, sourcePath);
    bool noexist = false;
    unsigned flags = 0;

    /*HWND dlg = CreateDialog(HLanguage, MAKEINTRESOURCE(IDD_POKUS),
                          GetParent(), PokusDlg);
  if (dlg)
  {
    MSG msg;
    BOOL ret;
    while (ret = GetMessage(&msg, NULL, 0, 0))// && IsWindow(Dlg))
    {
      if (//!TranslateAccelerator(dlg, Accel, &msg) &&
          !IsDialogMessage(dlg, &msg))
      {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
      }
    }
  }*/

    ZipAttr = SalamanderGeneral->SalGetFileAttributes(ZipName);
    if (ZipAttr == 0xFFFFFFFF)
    {
        int err = GetLastError();
        if (err == ERROR_FILE_NOT_FOUND)
        {
            ZipAttr = FILE_ATTRIBUTE_NORMAL;
            noexist = true;
        }
        else
        {
            ProcessError(IDS_ERRACCESS, err, ZipName, PE_NORETRY | PE_NOSKIP, NULL);
            return ErrorID = IDS_NODISPLAY;
        }
    }
    if (ZipAttr & FILE_ATTRIBUTE_READONLY)
    {
        return ErrorID = IDS_READONLY;
    }
    DetectRemovable();

    flags |= (noexist ? PD_NEWARCHIVE : 0) | (Removable ? PD_REMOVALBE : 0);

    if ((ErrorID = LoadExPackOptions(flags)) != 0)
        return ErrorID;
    if (Options.Encrypt && Config.Level < 1)
        return ErrorID = IDS_ECRYPTSTORED;
    if ((Options.Action & PA_SELFEXTRACT) && Options.Encrypt && (Config.EncryptMethod > EM_ZIP20))
        return ErrorID = IDS_ECRYPTSFX;
    if (Options.Action & PA_MULTIVOL && Config.Level < 1)
        return ErrorID = IDS_MULTISTORED;

    SourcePath = sourcePath;
    SourceLen = lstrlen(SourcePath);
    if (*(SourcePath + SourceLen - 1) == '\\')
        SourceLen--;
    SkipAllIOErrors = false;
    Move = move ? true : false;
    Pack = true;

    if (*OriginalCurrentDir)
        SetCurrentDirectoryU8(sourcePath);
    switch (Options.Action)
    {
    case PA_NORMAL:
        ErrorID = PackNormal(next, param);
        break;
    case PA_SELFEXTRACT:
        ErrorID = PackSelfExtract(next, param);
        break;
    case PA_MULTIVOL | PA_SELFEXTRACT:
    case PA_MULTIVOL:
        //if (noexist)
        ErrorID = PackMultiVol(next, param);
        //else
        // ErrorID = IDS_CANTMULTIVOL;
        break;
    }
    return ErrorID;
}

int CZipPack::DeleteFromArchive(SalEnumSelection next, void* param)
{
    CALL_STACK_MESSAGE1("CZipPack::DeleteFromArchive(, )");
    TIndirectArray2<CExtInfo> delNames(256);
    int dirs;
    int filesDeleted;
    int filesInRoot;
    CFileInfo rootDir;
    char* buffer = NULL;

    rootDir.Name = NULL;

    //  if (ErrorID = LoadConfig())
    //    return ErrorID;
    Pack = false;
    ZipAttr = SalamanderGeneral->SalGetFileAttributes(ZipName);
    if (ZipAttr == 0xFFFFFFFF)
    {
        ProcessError(IDS_ERRACCESS, GetLastError(), ZipName, PE_NORETRY | PE_NOSKIP, NULL);
        return ErrorID = IDS_NODISPLAY;
    }
    if (ZipAttr & FILE_ATTRIBUTE_READONLY)
    {
        return ErrorID = IDS_READONLY;
    }
    int ret = CreateCFile(&ZipFile, ZipName, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ,
                          OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, PE_NOSKIP, NULL, true, false);
    if (ret)
    {
        if (ret == ERR_LOWMEM)
            return ErrorID = IDS_LOWMEM;
        else
            return ErrorID = IDS_NODISPLAY;
    }
    Options.Action = PA_NORMAL;
    Options.Encrypt = false;
    OpenProgressDialogU8(Salamander, IDS_DELPROGTITLE, SalamanderGeneral->SalPathFindFileName(ZipName), TRUE); // feature 130
    Salamander->ProgressDialogAddText(LoadStrU8(IDS_PREPAREDATA), FALSE);
    ErrorID = CheckZip();
    if (!ErrorID && EOCentrDir.DiskNum == 0xFFFF)
        ErrorID = IDS_MODIFICATION_NOT_SUPPORTED;
    if (!ErrorID)
    {
        if (Config.BackupZip)
            ErrorID = CreateTempFile();
        else
            TempFile = ZipFile;
        if (!ErrorID)
        {
            //      RootLen = lstrlen(ZipRoot);
            if (EOCentrDir.DiskNum)
            {
                ErrorID = IDS_MULDISK;
                Fatal = true;
            }
            else
            {
                ErrorID = EnumFiles(delNames, dirs, next, param);
                if (!ErrorID)
                {
                    ErrorID = LoadCentralDirectory();
                    if (!ErrorID)
                    {
                        MatchedTotalSize = CQuadWord(0, 0);
                        ErrorID = CZipCommon::MatchFiles(DelFiles, delNames, dirs, NewCentrDir);
                        if (!ErrorID && DelFiles.Count)
                        {
                            QuickSortHeaders(0, DelFiles.Count - 1, DelFiles);
                            ProgressTotalSize = CQuadWord().SetUI64(ZipFile->Size) -
                                                CQuadWord().SetUI64(DelFiles[0]->LocHeaderOffs) -
                                                MatchedTotalSize -
                                                CQuadWord(sizeof(CLocalFileHeader) * DelFiles.Count, 0) -
                                                CQuadWord().SetUI64(CentrDirSize) -
                                                CQuadWord(sizeof(CEOCentrDirRecord), 0) -
                                                CQuadWord(EOCentrDir.CommentLen, 0);
                            if (Config.BackupZip)
                                ProgressTotalSize += CQuadWord().SetUI64(DelFiles[0]->LocHeaderOffs);
                            //Salamander->ProgressSetTotalSize(0, AssumedDelProgress);
                            bool exist;
                            if (RootLen && !Config.NoEmptyDirs)
                                ErrorID = CountFilesInRoot(&filesInRoot, &exist);
                            // feature 528: a folder whose name (made safe, so longer than the stored one)
                            // does not fit a header gets no entry of its own when it is emptied
                            if (RootLen + 1 > ZIP_STORED_NAME_MAX)
                                exist = true;
                            if (!ErrorID)
                            {
                                ErrorID = DeleteFiles(&filesDeleted, CentrDirOffs);
                                if (ErrorID && !Config.BackupZip)
                                    Recover();
                                if (!ErrorID && (!UserBreak || UserBreak && !Config.BackupZip))
                                {
                                    if (RootLen && !Config.NoEmptyDirs && filesDeleted == filesInRoot && !exist)
                                    {
                                        rootDir.CompSize = 0;
                                        rootDir.Crc = 0;
                                        rootDir.FileAttr = FILE_ATTRIBUTE_DIRECTORY;
                                        rootDir.Flag = 0;
                                        rootDir.InterAttr = 0;
                                        rootDir.IsDir = true;
                                        GetFileTime(ZipFile->File, NULL, NULL, &rootDir.LastWrite);
                                        rootDir.LocHeaderOffs = /*EONewCentrDir.*/ NewCentrDirOffs;
                                        rootDir.Method = CM_STORED;
                                        rootDir.Size = 0;
                                        rootDir.StartDisk = 0;
                                        TempFile->FilePointer = /*EONewCentrDir.*/ NewCentrDirOffs;
                                        rootDir.Name = (char*)malloc(lstrlen(ZipRoot) + 1);
                                        buffer = (char*)malloc(MAX_HEADER_SIZE);
                                        if (buffer && rootDir.Name)
                                        {
                                            lstrcpy(rootDir.Name, ZipRoot);
                                            rootDir.NameLen = RootLen;
                                            ErrorID = WriteLocalHeader(&rootDir, buffer);
                                            /*EONewCentrDir.*/ NewCentrDirOffs = /*(unsigned) */ TempFile->FilePointer;
                                        }
                                        else
                                            ErrorID = IDS_LOWMEM;
                                    }
                                    if (!ErrorID)
                                    {
                                        ErrorID = WriteCentrDir();
                                        if (!ErrorID)
                                        {
                                            if (RootLen && !Config.NoEmptyDirs && filesDeleted == filesInRoot && !exist)
                                            {
                                                lstrcpy(rootDir.Name, ZipRoot);
                                                ErrorID = WriteCentralHeader(&rootDir, buffer, TRUE, FPR_NORMAL);
                                            }
                                            if (!ErrorID)
                                            {
                                                ErrorID = WriteEOCentrDirRecord();
                                                if (!ErrorID)
                                                {
                                                    if (!Flush(TempFile, TempFile->OutputBuffer, TempFile->BufferPosition, NULL))
                                                    {
                                                        SetEndOfFile(TempFile->File);
                                                    }
                                                    else
                                                        ErrorID = IDS_NODISPLAY;
                                                }
                                            }
                                        }
                                    }
                                    if (buffer)
                                        free(buffer);
                                    //if (rootDir.Name) free(rootDir.Name); it will delete itself, rootDir already has a destructor
                                }
                            }
                        }
                        free(NewCentrDir);
                    }
                }
            }
            if (Config.BackupZip)
            {
                if (ErrorID || UserBreak)
                {
                    CloseCFile(TempFile);
                    DeleteFileU8(TempName);
                }
                else
                {
                    CloseCFile(ZipFile);
                    ZipFile = NULL;
                    if (ZipAttr & FILE_ATTRIBUTE_COMPRESSED)
                    {
                        NTFSCompressFile(TempFile->File);
                        ZipAttr &= ~FILE_ATTRIBUTE_COMPRESSED;
                    }

                    if (Config.TimeToNewestFile &&
                        NewestFileTime.dwLowDateTime != 0 && NewestFileTime.dwHighDateTime != 0)
                        SetFileTime(TempFile->File, NULL, NULL, &NewestFileTime);

                    CloseCFile(TempFile);
                    ErrorID = ReplaceArchiveWithTemp(); // feature 320: never deletes the archive first
                }
            }
            else
            {
                if (!ErrorID && Config.TimeToNewestFile &&
                    NewestFileTime.dwLowDateTime != 0 && NewestFileTime.dwHighDateTime != 0)
                    SetFileTime(ZipFile->File, NULL, NULL, &NewestFileTime);
            }
        }
    }
    Salamander->CloseProgressDialog();
    return ErrorID;
}

BOOL CZipPack::LoadDefaults()
{
    CALL_STACK_MESSAGE1("CZipPack::LoadDefaults()");
    Options = DefOptions;
    //Options.SfxSettings.IconIndex = -IDI_SFXICON;

    // Config->DefSfxFile is "" when we do not find any *.sfx, so we cannot package SFX
    if (*Config.DefSfxFile)
    {
        if (DefLanguage && lstrcmp(DefLanguage->FileName, Config.DefSfxFile))
        {
            delete DefLanguage;
            DefLanguage = NULL;
        }
        lstrcpy(Options.SfxSettings.SfxFile, Config.DefSfxFile);
        char file[U8_MAX_NAME + MAX_PATH]; // UTF-8 path in the plugin's directory
        GetModuleFileNameU8(DLLInstance, file, (DWORD)sizeof(file));
        SalamanderGeneral->CutDirectory(file);
        SalamanderGeneral->SalPathAppend(file, "sfx", (int)sizeof(file));
        SalamanderGeneral->SalPathAppend(file, Config.DefSfxFile, (int)sizeof(file));
        if (!DefLanguage && LoadSfxFileData(file, &DefLanguage))
        {
            char err[512];
            _snprintf_s(err, _TRUNCATE, LoadStrU8(IDS_UNABLEREADSFX2), file); // feature 130: 'file' is UTF-8
            SplU8TrimTornTail(err);
            SalamanderGeneral->ShowMessageBox(err, LoadStrU8(IDS_ERROR), MSGBOX_ERROR);
            // code-page text: the settings of the self-extractor, kept in the code page
            LoadStrCpBuf(IDS_DEFAULTTEXT, Options.SfxSettings.Text, _countof(Options.SfxSettings.Text));
            // code-page text: the settings of the self-extractor, kept in the code page
            LoadStrCpBuf(IDS_DEFSFXTITLE, Options.SfxSettings.Title, _countof(Options.SfxSettings.Title));
            lstrcpy(Options.About, "Version 1.40");
            // code-page text: the settings of the self-extractor, kept in the code page
            LoadStrCpBuf(IDS_DEFEXTRBUTTON, Options.SfxSettings.ExtractBtnText, _countof(Options.SfxSettings.ExtractBtnText));
            // code-page text: the settings of the self-extractor, kept in the code page
            lstrcpy(Options.SfxSettings.Vendor, "Self-Extractor © 2000-2026 Open Salamander Authors, © 2026 " VERSINFO_HOLDER_TANDEM);
            lstrcpy(Options.SfxSettings.WWW, "https://tandemcommander.org");
        }
        else
        {
            lstrcpy(Options.SfxSettings.Text, DefLanguage->DlgText);
            lstrcpy(Options.SfxSettings.Title, DefLanguage->DlgTitle);
            lstrcpyn(Options.About, DefLanguage->AboutLicenced, SE_MAX_ABOUT);
            lstrcpy(Options.SfxSettings.ExtractBtnText, DefLanguage->ButtonText);
            lstrcpy(Options.SfxSettings.Vendor, DefLanguage->Vendor);
            lstrcpy(Options.SfxSettings.WWW, DefLanguage->WWW);
        }
        lstrcpy(Options.SfxSettings.TargetDir, "");

        GetModuleFileNameU8(DLLInstance, Options.SfxSettings.IconFile, MAX_PATH);
        Options.SfxSettings.IconIndex = -IDI_SFXICON;
        int ret = LoadIcons(Options.SfxSettings.IconFile, Options.SfxSettings.IconIndex,
                            &Options.Icons, &Options.IconsCount);
        switch (ret)
        {
        case 1:
            ret = IDS_ERROPENICO;
            break;
        case 2:
            ret = IDS_ERRLOADLIB;
            break;
        case 3:
            ret = IDS_ERRLOADLIB2;
            break;
        case 4:
            ret = IDS_ERRLOADICON;
            break;
        }
        if (ret)
        {
            char buffer[1024];
            int e = GetLastError();
            SalamanderGeneral->ShowMessageBox(ErrorTextU8(buffer, ret, e), LoadStrU8(IDS_ERROR), MSGBOX_ERROR);
            return FALSE;
        }
    }

    return TRUE;
}

int CZipPack::LoadExPackOptions(unsigned flags)
{
    CALL_STACK_MESSAGE2("CZipPack::LoadExPackOptions(0x%X)", flags);

    if (!LoadDefaults())
        return IDS_NODISPLAY;
    if (Config.ShowExOptions)
    {
        if (PackDialog(SalamanderGeneral->GetMainWindowHWND(), this, &Config, &Options, ZipName, flags) != IDOK)
        {
            // do not store it; keep the old VolSizeCache
            int i;
            for (i = 0; i < 5; i++)
            {
                memcpy(Config.VolSizeCache[i], ::Config.VolSizeCache[i], MAX_VOL_STR);
                Config.VolSizeUnits[i] = ::Config.VolSizeUnits[i];
            }
            Config.LastUsedAuto = ::Config.LastUsedAuto;
            ::Config = Config;
            return ErrorID = IDS_NODISPLAY;
        }
        else
            ::Config = Config;
    }
    if (Options.SfxSettings.Flags & SE_AUTO)
        Options.SfxSettings.Flags |= SE_NOTALLOWCHANGE;
    if (Options.Action & PA_SELFEXTRACT)
    {
        LastUsedSfxSet.Settings = Options.SfxSettings;
        // this name is only needed internally (it is checked for "" somewhere else)
        lstrcpy(LastUsedSfxSet.Name, "Last Used");
    }
    return 0;
}

int CZipPack::CreateSFX()
{
    CALL_STACK_MESSAGE1("CZipPack::CreateSFX()");

    //MenuSfx = true;
    if (!*Config.DefSfxFile)
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_NOSFXINSTALLED), LoadStrU8(IDS_ERROR), MSGBOX_ERROR);
        return ErrorID = IDS_NODISPLAY;
    }

    if (!LoadDefaults())
        return ErrorID = IDS_NODISPLAY;

    char* exeName = (char*)malloc(U8_MAX_PATH); // full path (UTF-8) of the created SFX -> heap
    if (exeName == NULL)
        return ErrorID = IDS_LOWMEM;
    lstrcpyn(exeName, ZipName, U8_MAX_PATH);
    SalamanderGeneral->SalPathRenameExtension(exeName, ".exe", U8_MAX_PATH);
    CCreateSFXDialog dlg(SalamanderGeneral->GetMainWindowHWND(), ZipName, exeName, &Options, this);
    if (dlg.Proceed() != IDOK)
    {
        free(exeName);
        return ErrorID = IDS_NODISPLAY;
    }

    LastUsedSfxSet.Settings = Options.SfxSettings;
    // this name is only needed internally (it is checked for "" somewhere else)
    lstrcpy(LastUsedSfxSet.Name, "Last Used");

    if (Options.SfxSettings.Flags & SE_AUTO)
        Options.SfxSettings.Flags |= SE_NOTALLOWCHANGE;

    int ret = CreateCFile(&ZipFile, ZipName, GENERIC_READ, FILE_SHARE_READ,
                          OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, PE_NOSKIP, NULL,
                          false, false);
    if (ret)
    {
        if (ret == ERR_LOWMEM)
            ErrorID = IDS_LOWMEM;
        else
            ErrorID = IDS_NODISPLAY;
        free(exeName);
        return ErrorID;
    }
    ErrorID = CheckArchiveForSFXCompatibility();
    if (ErrorID)
    {
        free(exeName);
        return ErrorID;
    }

    if (TestIfExist(exeName))
    {
        free(exeName);
        return ErrorID;
    }

    ret = CreateCFile(&TempFile, exeName, GENERIC_WRITE, FILE_SHARE_READ,
                      CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, PE_NOSKIP, NULL,
                      false, false);
    if (ret)
    {
        free(exeName);
        if (ret == ERR_LOWMEM)
            return ErrorID = IDS_LOWMEM;
        else
            return ErrorID = IDS_NODISPLAY;
    }

    OpenProgressDialogU8(Salamander, IDS_SFXPROGTITLE, SalamanderGeneral->SalPathFindFileName(exeName), FALSE); // feature 130
    ProgressTotalSize = CQuadWord().SetUI64(ZipFile->Size);
    ErrorID = WriteSfxExecutable(exeName, Options.SfxSettings.SfxFile, FALSE, 1);
    if (!ErrorID)
    {
        if (!WriteSFXHeader("", unsigned(EOCentrDirOffs + ExtraBytes), (unsigned)ZipFile->Size))
            ErrorID = IDS_NODISPLAY;
        else
        {
            Salamander->ProgressDialogAddText(LoadStrU8(IDS_COPYDATA), FALSE);
            char* buffer = (char*)malloc(DECOMPRESS_INBUFFER_SIZE);
            if (!buffer)
                ErrorID = IDS_LOWMEM;
            {
                ErrorID = MoveData(ArchiveDataOffs, 0, ZipFile->Size, buffer);
                if (!ErrorID && Flush(TempFile, TempFile->OutputBuffer, TempFile->BufferPosition, NULL))
                    ErrorID = IDS_NODISPLAY;
            }
            free(buffer);
        }
    }

    Salamander->CloseProgressDialog();
    CloseCFile(TempFile);
    if (ErrorID)
        DeleteFileU8(exeName);
    free(exeName);

    return ErrorID;
}

int CZipPack::CommentArchive()
{
    CALL_STACK_MESSAGE1("CZipPack::CommentArchive()");

    int ret = CreateCFile(&ZipFile, ZipName, GENERIC_READ, FILE_SHARE_READ,
                          OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, PE_NOSKIP, NULL,
                          true, false);
    if (ret)
    {
        if (ret == ERR_LOWMEM)
            ErrorID = IDS_LOWMEM;
        else
            ErrorID = IDS_NODISPLAY;
        return ErrorID;
    }

    ZipAttr = SalamanderGeneral->SalGetFileAttributes(ZipName);
    if (ZipAttr == 0xFFFFFFFF)
    {
        ProcessError(IDS_ERRACCESS, GetLastError(), ZipName, PE_NORETRY | PE_NOSKIP, NULL);
        return ErrorID = IDS_NODISPLAY;
    }
    Extract = true;
    ErrorID = CheckZip();
    if (ErrorID)
        return ErrorID;

    if (MultiVol)
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_COMMENTMV), LoadStrU8(IDS_PLUGINNAME), MSGBOX_INFO);
    }

    EONewCentrDir = EOCentrDir;
    NewCentrDirSize = CentrDirSize;
    NewCentrDirOffs = CentrDirOffs;

    void* temp = realloc(Comment, MAX_ZIPCOMMENT);
    if (!temp)
        return ErrorID = IDS_LOWMEM;
    Comment = (char*)temp;
    Comment[EONewCentrDir.CommentLen] = 0; // just to be sure

    CCommentDialog dlg(SalamanderGeneral->GetMainWindowHWND(), this);
    if (dlg.Proceed() != IDOK)
        return ErrorID = IDS_NODISPLAY;

    return ErrorID;
}
