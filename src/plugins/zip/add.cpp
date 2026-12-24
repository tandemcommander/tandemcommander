// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"
#include <winioctl.h>
#include <crtdbg.h>
#include <ostream>
#include <commctrl.h>
#include <stdio.h>

#include "spl_com.h"
#include "spl_base.h"
#include "spl_gen.h"
#include "spl_arc.h"
#include "spl_menu.h"
#include "dbg.h"

#include "array2.h"

#include "selfextr/comdefs.h"
#include "config.h"
#include "typecons.h"
#include "chicon.h"
#include "common.h"
#include "add_del.h"
#include "../../common/salcasetwins.h" // feature 290: names that differ only in case (before deflate.h: its Len macro)
#include "../../common/sallistingname.h" // feature 528: the longest path a listing shows
#include "deflate.h"
#include "crypt.h"
#include "iosfxset.h"
#include "sfxmake/sfxmake.h"
#include "../../common/salsamefile.h" // feature 106: is an output file one of the packed files?
#include "../../common/salzipname.h"  // feature 110: is a member the file being added?
#include "../../common/salzipmember.h" // feature 113: a replaced member put back
#include "../../common/salpackvol.h"   // feature 119: the volumes a failed multi-volume pack deletes

#include "../../common/salsafereplace.h" // feature 320: the archive replaced only by a complete file

#ifndef SSZIP
#include "zip.rh"
#include "zip.rh2"
#include "lang\lang.rh"
#include "dialogs.h"
#else //SSZIP
#include "sszip/dialogs.h"
#endif //SSZIP

// feature 113: salzipmember.h counts bytes with these constants; DeleteFiles with the structures
static_assert(sizeof(CLocalFileHeader) == SALZIP_LOCAL_FIXED, "local file header size");
static_assert(sizeof(CFileHeader) == SALZIP_CENTRAL_FIXED, "central directory record size");
static_assert(sizeof(CDataDescriptor) == 16 && sizeof(CZip64DataDescriptor) == 24, "data descriptor sizes");
static_assert(GPF_DATADESCR == SALZIP_GPF_DATADESCR, "data descriptor flag");

#define PUT(type, val) \
    { \
        *(type*)extra64 = val; \
        extra64 += sizeof(type); \
    }

void* LoadRCData(int id, DWORD& size)
{
    HRSRC hRsrc = FindResource(DLLInstance, MAKEINTRESOURCE(id), RT_RCDATA);
    if (hRsrc)
    {
        void* data = LoadResource(DLLInstance, hRsrc);
        if (data)
        {
            size = SizeofResource(DLLInstance, hRsrc);
            return data;
        }
    }
    return NULL;
}

int CZipPack::PackNormal(SalEnumSelection2 next, void* param)
{
    CALL_STACK_MESSAGE1("CZipPack::PackNormal( , )");

    int ret = CreateCFile(&ZipFile, ZipName, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ,
                          OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, PE_NOSKIP, NULL,
                          true, false);
    if (ret)
        if (ret == ERR_LOWMEM)
            return ErrorID = IDS_LOWMEM;
        else
            return ErrorID = IDS_NODISPLAY;
    OpenProgressDialogU8(Salamander, IDS_ADDPROGTITLE, SalamanderGeneral->SalPathFindFileName(ZipName), TRUE); // feature 130
    Salamander->ProgressDialogAddText(LoadStrU8(IDS_PREPAREDATA), FALSE);
    ErrorID = CheckZip();
    if (ZeroZip)
    {
        EOCentrDir.Signature = SIG_EOCENTRDIR;
        EOCentrDir.DiskNum = 0;
        EOCentrDir.StartDisk = 0;
        EOCentrDir.DiskTotalEntries = 0;
        EOCentrDir.TotalEntries = 0;
        EOCentrDir.DiskTotalEntries64 = EOCentrDir.TotalEntries64 = 0; // feature 165
        /*EOCentrDir.*/ CentrDirSize = 0;
        /*EOCentrDir.*/ CentrDirOffs = 0;
        EOCentrDir.CommentLen = 0;
        Config.BackupZip = false;
    }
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
            ErrorID = EnumFiles2(next, param);
            if (!ErrorID)
            {
                ErrorID = LoadCentralDirectory();
                if (!ErrorID)
                {
                    AddTotalSize = CQuadWord(0, 0);
                    MatchedTotalSize = CQuadWord(0, 0); //size of deleted files
                    int addCount;
                    ErrorID = MatchFiles(addCount);
                    if (!ErrorID && addCount > 0xFFFF &&
                        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_LOTFILES),
                                                          LoadStrU8(IDS_PLUGINNAME), MSGBOX_EX_QUESTION) != IDYES)
                    {
                        ErrorID = IDS_NODISPLAY;
                        UserBreak = TRUE;
                    }
                    if (!ErrorID && !NothingToDo)
                    {
                        // feature 113: a member is deleted only if the file replacing it is stored.
                        // Temporary-copy mode (the default): the replaced members are left out of the
                        // new archive first, as before, and PackFiles copies a member back from the
                        // untouched original when its file is not stored (read error -> Skip).
                        // In-place mode the old data is overwritten as it is compacted, so nothing
                        // could be copied back: the files are packed FIRST (after the old data) and
                        // only then are the members of the stored files deleted - the compaction
                        // moves the added files too. A cancel or an error while packing leaves the
                        // archive as it was (before 113: the replaced members were already gone).
                        bool packFirst = DelFiles.Count && !Config.BackupZip && !ZeroZip;
                        if (DelFiles.Count)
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
                            if (packFirst)
                                ProgressTotalSize += AddTotalSize; // the compaction moves the added files too (estimate)
                        }
                        else if (Config.BackupZip)
                            ProgressTotalSize = CQuadWord().SetUI64(CentrDirOffs); //size of backuped file
                        else
                            ProgressTotalSize = CQuadWord(0, 0);
                        ProgressTotalSize += AddTotalSize + CQuadWord(addCount, 0);
                        if (DelFiles.Count && !packFirst)
                        {
                            int i;
                            ReplacedDeletedFirst = true; // feature 113: PackFiles puts back a member whose file is not stored
                            ErrorID = DeleteFiles(&i, CentrDirOffs);
                            if (ErrorID && !Config.BackupZip && !ZeroZip)
                                Recover();
                        }
                        else //backup zip
                            if (Config.BackupZip)
                                ErrorID = BackupZip();
                        if (!ErrorID && !UserBreak)
                        {
                            ErrorID = PackFiles();
                            if (ErrorID && !Config.BackupZip && !ZeroZip)
                                Recover(); // packFirst: nothing was deleted yet - the archive as it was
                        }
                        if (packFirst && !ErrorID && !UserBreak)
                        {
                            ErrorID = DeleteReplacedAfterPack();
                            if (ErrorID)
                                Recover(true);
                        }
                        if (!ErrorID && (!UserBreak || UserBreak && !Config.BackupZip && !ZeroZip))
                            ErrorID = FinishPack();
                    }
                }
                if (NewCentrDir)
                    free(NewCentrDir);
            }
            if (Config.BackupZip)
            {
                if (ErrorID || UserBreak || NothingToDo)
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
                if (ZeroZip && (ErrorID || UserBreak || NothingToDo))
                {
                    CloseCFile(ZipFile);
                    ZipFile = NULL;
                    DeleteFileU8(ZipName);
                }
                else
                {
                    if (Config.TimeToNewestFile &&
                        NewestFileTime.dwLowDateTime != 0 && NewestFileTime.dwHighDateTime != 0)
                        SetFileTime(ZipFile->File, NULL, NULL, &NewestFileTime);
                }
            }
            if (Move && !ErrorID && !UserBreak)
                ErrorID = CleanUpSource();
        }
    }
    Salamander->CloseProgressDialog();
    return ErrorID;
}

int CZipPack::PackMultiVol(SalEnumSelection2 next, void* param)
{
    CALL_STACK_MESSAGE1("CZipPack::PackMultiVol( , )");

    bool firstSfxDisk = false;
    QWORD ecrecOffs; // for SFX

    // feature 119: with "WinZip names" the last volume is renamed to the archive's own name at the
    // end - a rename that never replaces; an existing file of that name (the core's question was
    // answered Add, or it is switched off) left the set ending with name.z0N and the old file in
    // place, silently. Refused before anything is created, with the plug-in's own text for it.
    // Removable media: the rename happens on the last disk - its failure is reported below.
    if (SalMultiVolFinalNameTaken((Options.Action & PA_SELFEXTRACT) != 0, Options.SeqNames, Config.WinZipNames,
                                  Removable, SalamanderGeneral->SalGetFileAttributes(ZipName) != INVALID_FILE_ATTRIBUTES))
    {
        ProcessError(IDS_CANTMULTIVOL, 0, ZipName, PE_NORETRY | PE_NOSKIP, NULL);
        return ErrorID = IDS_NODISPLAY;
    }

    // feature 119: every volume CreateNextFile creates is recorded here; a pack that ends without
    // a complete archive deletes them (DeleteCreatedVolumes)
    CSalPackCreatedFiles created;
    struct CCreatedScope
    {
        CZipPack* Pack;
        CCreatedScope(CZipPack* pack, CSalPackCreatedFiles* list) : Pack(pack) { pack->CreatedVolumes = list; }
        ~CCreatedScope() { Pack->CreatedVolumes = NULL; }
    } createdScope(this, &created);
    BOOL outputComplete = FALSE; // feature 119: the archive is finished - a later failure deletes nothing

    IgnoreAllFreeSp = false;
    OverwriteAll = false;
    EOCentrDir.Signature = SIG_EOCENTRDIR;
    EOCentrDir.DiskNum = 0;
    EOCentrDir.StartDisk = 0;
    EOCentrDir.DiskTotalEntries = 0;
    EOCentrDir.TotalEntries = 0;
    EOCentrDir.DiskTotalEntries64 = EOCentrDir.TotalEntries64 = 0; // feature 165
    /*EOCentrDir.*/ NewCentrDirSize = CentrDirSize = 0;
    /*EOCentrDir.*/ NewCentrDirOffs = CentrDirOffs = 4;
    EOCentrDir.CommentLen = 0;
    NewCentrDir = NULL;
    EONewCentrDir = EOCentrDir;

    OpenProgressDialogU8(Salamander, IDS_ADDPROGTITLE, SalamanderGeneral->SalPathFindFileName(ZipName), TRUE); // feature 130

    // feature 106: the files to pack are listed before any output exists - the first volume (and
    // the self-extractor) used to be created first, so a selected file of the same name was
    // truncated before it was read; every output is now checked against this list
    Salamander->ProgressDialogAddText(LoadStrU8(IDS_PREPAREDATA), FALSE);
    ErrorID = EnumFiles2(next, param);
    if (!ErrorID)
    {
        MatchAll();
        if (AddFiles.Count > 0xFFFF)
        {
            if (Options.Action & PA_SELFEXTRACT)
            {
                SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_LOTFILESSFX), LoadStrU8(IDS_PLUGINNAME), MSGBOX_ERROR);
                ErrorID = IDS_NODISPLAY;
                UserBreak = TRUE;
            }
            else
            {
                if (SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_LOTFILES),
                                                      LoadStrU8(IDS_PLUGINNAME), MSGBOX_EX_QUESTION) != IDYES)
                {
                    ErrorID = IDS_NODISPLAY;
                    UserBreak = TRUE;
                }
            }
        }
    }
    if (ErrorID || NothingToDo) // nothing was created yet
    {
        Salamander->CloseProgressDialog();
        return ErrorID;
    }

    if (Options.Action & PA_SELFEXTRACT)
    {
        Salamander->ProgressDialogAddText(LoadStrU8(IDS_WRITINGEXE), FALSE);

        char* name = (char*)malloc(U8_MAX_PATH); // full path (UTF-8) -> heap
        if (name == NULL)
        {
            Salamander->CloseProgressDialog();
            return ErrorID = IDS_LOWMEM;
        }
        lstrcpyn(name, ZipName, U8_MAX_PATH);
        if (!SalamanderGeneral->SalPathRenameExtension(name, ".exe", U8_MAX_PATH))
        {
            free(name);
            Salamander->CloseProgressDialog();
            return IDS_TOOLONGZIPNAME;
        }

        if (IsPackedSource(name)) // feature 106: never asked "overwrite?" for a file being packed
        {
            RefusePackedSource(name);
            free(name);
            Salamander->CloseProgressDialog();
            return ErrorID = IDS_NODISPLAY;
        }
        if (TestIfExist(name))
        {
            free(name);
            Salamander->CloseProgressDialog();
            return ErrorID;
        }

        int ret = CreateCFile(&TempFile, name, GENERIC_WRITE, FILE_SHARE_READ,
                              CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, PE_NOSKIP, NULL,
                              false, false);
        if (ret)
        {
            if (ret == ERR_LOWMEM)
                ErrorID = IDS_LOWMEM;
            else
                ErrorID = IDS_NODISPLAY;
            free(name);
            Salamander->CloseProgressDialog();
            return ErrorID;
        }

        ErrorID = WriteSfxExecutable(name, Options.SfxSettings.SfxFile, FALSE, 0);
        if (!ErrorID)
        {
            char archNameU8[U8_MAX_NAME + 16];
            char archName[MAX_PATH]; // name stored in the SFX header (OEM, the SFX module reads it)
            MakeFileName(1, Options.SeqNames, SalamanderGeneral->SalPathFindFileName(ZipName), archNameU8,
                         false);
            if (!U8ToOem(archNameU8, archName, (int)sizeof(archName)))
                ErrorID = IDS_TOOLONGZIPNAME; // the volume name cannot be stored in the SFX header
            else if (!WriteSFXHeader(archName, 0, 0) ||
                     Write(TempFile, &EONewCentrDir, sizeof(CEOCentrDirRecord), NULL) || // just as a placeholder, we update it later
                     Flush(TempFile, TempFile->OutputBuffer, TempFile->BufferPosition, NULL))
            {
                ErrorID = IDS_NODISPLAY;
            }
        }
        ecrecOffs = TempFile->FilePointer - sizeof(CEOCentrDirRecord);
        ArchiveDataOffs += sizeof(CEOCentrDirRecord);
        if (TempFile)
            CloseCFile(TempFile);
        TempFile = NULL;
        if (ErrorID)
        {
            ::free(name);
            Salamander->CloseProgressDialog();
            return ErrorID;
        }

        SalamanderGeneral->CutDirectory(name);
        CQuadWord free;
#pragma warning(suppress : 4995) // code-page call: the plug-in interface's own GetDiskFreeSpace (a UTF-8 path), renamed by the SDK macro - not the Windows function
        SalamanderGeneral->GetDiskFreeSpace(&free, name, NULL);
        if (free == CQuadWord(-1, -1))
        {
            ProcessError(IDS_ERRGETDISKFREESP, 0, name, PE_NOSKIP | PE_NORETRY, NULL);
            ErrorID = IDS_NODISPLAY;
            ::free(name);
            Salamander->CloseProgressDialog();
            return ErrorID;
        }
        ::free(name);

        if (free < CQuadWord(MIN_VOLSIZE, 0) ||
            Options.VolumeSize != -1 &&
                (ArchiveDataOffs + MIN_VOLSIZE > (QWORD)Options.VolumeSize ||
                 ArchiveDataOffs + free.Value < (QWORD)Options.VolumeSize))
        {
            if (Removable)
            {
                char buf[500];
                sprintf(buf, LoadStrU8(IDS_CHDISKTEXT), 1, 2);
                if (ChangeDiskDialog(SalamanderGeneral->GetMsgBoxParent(), buf) != IDOK)
                {
                    Salamander->CloseProgressDialog();
                    return ErrorID = IDS_NODISPLAY;
                }
            }
            DiskNum++;
        }
        else
            firstSfxDisk = true;
    }

    ErrorID = CreateNextFile(firstSfxDisk);
    if (!ErrorID)
    {
        if (!NothingToDo && !ErrorID)
        {
            unsigned i = SIG_DATADESCR;
            if (Write(TempFile, &i, 4, NULL))
            {
                ErrorID = IDS_NODISPLAY;
            }
            else
            {
                // reserve space for the central directory at the beginning of the file
                if (Options.Action & PA_SELFEXTRACT)
                {
                    ErrorID = FinishPack(FPR_SFXRESERVE);
                    /*EONewCentrDir.*/ NewCentrDirOffs = /*(unsigned)*/ TempFile->FilePointer;
                }
                if (!ErrorID)
                {
                    ErrorID = PackFiles();
                    if (!ErrorID && !UserBreak)
                    {
                        if (Options.Action & PA_SELFEXTRACT)
                        {
                            /*EONewCentrDir.*/ NewCentrDirOffs = 4;
                            ErrorID = FinishPack(FPR_SFXEND);
                            if (!ErrorID && /*EONewCentrDir.*/ NewCentrDirSize == 0)
                                ErrorID = IDS_EMPTYARCHIVE;
                        }
                        else
                        {
                            ErrorID = FinishPack(FPR_NORMAL);
                            // rename the last file
                            if (!ErrorID && Options.SeqNames && Config.WinZipNames)
                            {
                                if (TempFile)
                                {
                                    char* name = _strdup(TempFile->FileName); // full path (UTF-8) -> heap
                                    NoteVolumeSize();                         // feature 119
                                    CloseCFile(TempFile);
                                    TempFile = NULL;
                                    // feature 119: the result was not checked - a set ending with
                                    // name.z0N cannot be opened, and a Move then deleted the sources.
                                    // A failed rename is now a failed pack: reported, the sources
                                    // stay, the volumes this operation created are deleted
                                    if (name == NULL)
                                        ErrorID = IDS_LOWMEM;
                                    else
                                    {
                                        if (!MoveFileU8(name, ZipName))
                                        {
                                            DWORD err = GetLastError();
                                            if (err == ERROR_ALREADY_EXISTS || err == ERROR_FILE_EXISTS)
                                                ProcessError(IDS_CANTMULTIVOL, 0, ZipName, PE_NORETRY | PE_NOSKIP, NULL);
                                            else
                                                ProcessError(IDS_ERRCREATE, err, ZipName, PE_NORETRY | PE_NOSKIP, NULL);
                                            ErrorID = IDS_NODISPLAY;
                                        }
                                        free(name);
                                    }
                                }
                            }
                        }
                        if (!ErrorID && !UserBreak)
                        {
                            if (Options.Action & PA_SELFEXTRACT)
                            {
                                CloseCFile(TempFile);
                                TempFile = NULL;
                                ErrorID = WriteSFXECRec(ecrecOffs);
                                if (!ErrorID)
                                {
                                    ErrorID = WriteSFXCentralDir();
                                    if (!ErrorID)
                                    {
                                        if (Flush(TempFile, TempFile->OutputBuffer, TempFile->BufferPosition, NULL))
                                            ErrorID = IDS_NODISPLAY;
                                    }
                                }
                            }
                            // feature 119: the archive is complete; whatever fails from here on
                            // (the Move's source clean-up) never deletes it
                            if (!ErrorID && !UserBreak)
                                outputComplete = TRUE;
                            if (Move && !ErrorID && !UserBreak)
                            {
                                ErrorID = CleanUpSource();
                            }
                        }
                    }
                }
            }
        }
        if (TempFile)
        {
            NoteVolumeSize(); // feature 119
            CloseCFile(TempFile);
            TempFile = NULL;
        }
    }
    // feature 106: only a volume this operation created; a name whose overwrite was declined or
    // refused (the user's file, possibly one of the sources) is never deleted. Feature 119: every
    // volume it created, not only the current one - also when volume 1 could not be created
    // (nothing recorded then) - and nothing once the archive is complete
    int cleanup = SalPackVolCleanupScope(ErrorID || UserBreak || NothingToDo, outputComplete, Removable);
    if (cleanup != salPackVolDeleteNone)
        DeleteCreatedVolumes(cleanup == salPackVolDeleteAll);
    Salamander->CloseProgressDialog();
    return ErrorID;
}

// Feature 119: the multi-volume pack ends without a complete archive (an error, a refusal, Cancel,
// a failed rename of the last volume). Before 119 only the current volume was deleted - volumes
// 1..n-1 stayed behind, a set that cannot be opened. A fixed disk ('all'): every recorded volume
// whose name still holds the file this operation created (SalPackCreatedMayDelete - never another
// file that took the name; kept when that cannot be told). Removable media: the earlier volumes are
// on other disks and one name exists on every disk - only the most recent volume, and only while
// TempNameOurs (NextDisk clears it when it closes a volume, before the disk is changed) and while the
// name on the disk now in the drive is still that file (code review SF2: before, Cancel in the
// "insert disk" dialog deleted TempName on the NEW disk - with sequential names off the user's
// name.zip). TempNameOurs is false for a declined or refused name and for the reopened volume of a
// self-extractor's second pass: never deleted.
BOOL CZipPack::DeleteCreatedVolume(int i)
{
    WCHAR* w = SplU8ToWExtAlloc(CreatedVolumes->GetName(i));
    if (w == NULL)
        return FALSE; // low memory: left in place rather than deleted unchecked
    CSalFileIdentity now;
    BOOL exists = SalGetFileIdentityW(w, TRUE, &now);
    BOOL del = SalPackCreatedMayDelete(CreatedVolumes->GetId(i), CreatedVolumes->GetSizeKnown(i),
                                       CreatedVolumes->GetSize(i), exists, now);
    if (del)
        del = DeleteFileW(w);
    free(w);
    return del;
}

void CZipPack::DeleteCreatedVolumes(BOOL all)
{
    CALL_STACK_MESSAGE2("CZipPack::DeleteCreatedVolumes(%d)", all);
    if (CreatedVolumes == NULL)
    {
        TempNameOurs = false;
        return;
    }
    if (!all)
    {
        int last = CreatedVolumes->GetCount() - 1;
        if (TempNameOurs && last >= 0 && strcmp(CreatedVolumes->GetName(last), TempName) == 0)
            DeleteCreatedVolume(last);
    }
    else
    {
        for (int i = CreatedVolumes->GetCount() - 1; i >= 0; i--)
            DeleteCreatedVolume(i);
    }
    CreatedVolumes->Clear();
    TempNameOurs = false;
}

// Feature 119: the volume this operation created and is writing (TempNameOurs) is about to be
// closed - its size on disk is recorded as the second witness for SalPackCreatedMayDelete
void CZipPack::NoteVolumeSize()
{
    if (CreatedVolumes == NULL || !TempNameOurs || TempFile == NULL || TempFile->File == INVALID_HANDLE_VALUE)
        return;
    LARGE_INTEGER size;
    if (GetFileSizeEx(TempFile->File, &size))
        CreatedVolumes->SetLastSize((ULONGLONG)size.QuadPart);
}

int CZipPack::PackSelfExtract(SalEnumSelection2 next, void* param)
{
    CALL_STACK_MESSAGE1("CZipPack::PackSelfExtract( , )");
    int ret;

    if (!SalamanderGeneral->SalPathRenameExtension(ZipName, ".exe", U8_MAX_PATH))
        return IDS_TOOLONGZIPNAME;

    // feature 106: the files to pack are listed first, and the self-extractor is never written
    // over one of them (it used to be created first and could truncate a selected file of its name)
    ErrorID = EnumFiles2(next, param);
    if (ErrorID)
        return ErrorID;
    if (IsPackedSource(ZipName))
    {
        RefusePackedSource(ZipName);
        return ErrorID = IDS_NODISPLAY;
    }

    if (TestIfExist(ZipName))
        return ErrorID;

    ret = CreateCFile(&TempFile, ZipName, GENERIC_WRITE, FILE_SHARE_READ,
                      CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, PE_NOSKIP, NULL,
                      false, false);
    if (ret)
    {
        if (ret == ERR_LOWMEM)
            return ErrorID = IDS_LOWMEM;
        else
            return ErrorID = IDS_NODISPLAY;
    }
    IgnoreAllFreeSp = false;
    OverwriteAll = false;
    EOCentrDir.Signature = SIG_EOCENTRDIR;
    EOCentrDir.DiskNum = 0;
    EOCentrDir.StartDisk = 0;
    EOCentrDir.DiskTotalEntries = 0;
    EOCentrDir.TotalEntries = 0;
    EOCentrDir.DiskTotalEntries64 = EOCentrDir.TotalEntries64 = 0; // feature 165
    /*EOCentrDir.*/ NewCentrDirSize = CentrDirSize = 0;
    /*EOCentrDir.*/ NewCentrDirOffs = CentrDirOffs = 4;
    EOCentrDir.CommentLen = 0;
    NewCentrDir = NULL;
    EONewCentrDir = EOCentrDir;
    OpenProgressDialogU8(Salamander, IDS_ADDPROGTITLE, SalamanderGeneral->SalPathFindFileName(ZipName), TRUE); // feature 130
    Salamander->ProgressDialogAddText(LoadStrU8(IDS_PREPAREDATA), FALSE);
    if (!ErrorID)
    {
        // (the files were listed above, feature 106)
        if (!ErrorID)
        {
            MatchAll();
            if (AddFiles.Count > 0xFFFF)
            {
                SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_LOTFILESSFX),
                                                  LoadStrU8(IDS_PLUGINNAME), MSGBOX_ERROR);
                ErrorID = IDS_NODISPLAY;
                UserBreak = TRUE;
            }
            if (!NothingToDo && !ErrorID)
            {
                ErrorID = WriteSfxExecutable(ZipName, Options.SfxSettings.SfxFile, FALSE, 0);
                if (!ErrorID)
                {

                    ErrorID = PackFiles();
                    if (!ErrorID && !UserBreak)
                    {
                        ErrorID = FinishPack();
                        if (!ErrorID && /*EONewCentrDir.*/ NewCentrDirSize == 0)
                            ErrorID = IDS_EMPTYARCHIVE;
                        if (Move && !ErrorID && !UserBreak)
                        {
                            ErrorID = CleanUpSource();
                        }
                    }
                }
            }
        }
        if (TempFile)
        {
            CloseCFile(TempFile);
        }
        if (ErrorID || UserBreak || NothingToDo)
        {
            DeleteFileU8(ZipName);
        }
    }
    Salamander->CloseProgressDialog();
    return ErrorID;
}

int CZipPack::WriteCentrDir()
{
    CALL_STACK_MESSAGE1("CZipPack::WriteCentrDir()");
    if (Config.TimeToNewestFile)
    {
        int e = FindNewestFile();
        if (e)
            return e;
    }
    TempFile->FilePointer = /*EONewCentrDir.*/ NewCentrDirOffs;
    if (Write(TempFile, NewCentrDir, /*EONewCentrDir.*/ (unsigned)NewCentrDirSize, NULL))
    {
        return IDS_NODISPLAY;
    }
    return 0;
}
int CZipPack::WriteEOCentrDirRecord()
{
    CALL_STACK_MESSAGE1("CZipPack::WriteEOCentrDirRecord()");
    unsigned comLen = Comment ? EONewCentrDir.CommentLen : 0;
    unsigned len = 0;

    // feature 165: 65,535 entries or more need the zip64 end record (it was written only for the
    // directory's size or offset - the 16-bit counts wrapped)
    // A self-extracting archive keeps the 16-bit counts: its stub reads the end record where the zip64
    // records would be (FinishPack writes EOCentrDirOffs into its header) and it takes at most 65,535
    // files (IDS_LOTFILESSFX) - review of 165
    unsigned short total16, disk16;
    if (SalZipEndRecordCounts(EONewCentrDir.TotalEntries64, EONewCentrDir.DiskTotalEntries64, &total16, &disk16) &&
        !(Options.Action & PA_SELFEXTRACT))
        len = sizeof(CZip64EOCentrDirRecord) + sizeof(CZip64EOCentrDirLocator);
    EONewCentrDir.TotalEntries = total16;
    EONewCentrDir.DiskTotalEntries = disk16;

    if (NewCentrDirSize < 0xFFFFFFFF)
        EONewCentrDir.CentrDirSize = (__UINT32)NewCentrDirSize;
    else
    {
        EONewCentrDir.CentrDirSize = 0xFFFFFFFF;
        len = sizeof(CZip64EOCentrDirRecord) + sizeof(CZip64EOCentrDirLocator);
    }
    if (NewCentrDirOffs < 0xFFFFFFFF)
        EONewCentrDir.CentrDirOffs = (__UINT32)NewCentrDirOffs;
    else
    {
        EONewCentrDir.CentrDirOffs = 0xFFFFFFFF;
        len = sizeof(CZip64EOCentrDirRecord) + sizeof(CZip64EOCentrDirLocator);
    }

    if (Options.Action & PA_MULTIVOL &&
        sizeof(CEOCentrDirRecord) + comLen + len > DiskSize - TempFile->FilePointer)
    {
        int error = NextDisk();
        if (error)
            return error;
        EONewCentrDir.DiskTotalEntries = 0;
        EONewCentrDir.DiskTotalEntries64 = 0; // feature 165
    }
    EONewCentrDir.DiskNum = DiskNum;
    if (len > 0)
    {
        CZip64EOCentrDirRecord cdr64;
        CZip64EOCentrDirLocator cdl64;

        cdr64.Signature = SIG_ZIP64EOCENTRDIR;
        cdr64.Size = sizeof(CZip64EOCentrDirRecord) - sizeof(cdr64.Signature) - sizeof(cdr64.Size);
        cdr64.Version = cdr64.VersionExtr = VN_ZIP64;
        cdr64.DiskNum = DiskNum;
        cdr64.StartDisk = EONewCentrDir.StartDisk;
        cdr64.DiskTotalEntries = EONewCentrDir.DiskTotalEntries64; // feature 165: the 64-bit counts
        cdr64.TotalEntries = EONewCentrDir.TotalEntries64;
        cdr64.CentrDirSize = NewCentrDirSize;
        cdr64.CentrDirOffs = NewCentrDirOffs;

        cdl64.Signature = SIG_ZIP64LOCATOR;
        cdl64.Zip64StartDisk = DiskNum; // ???
        cdl64.Zip64Offset = TempFile->FilePointer;
        cdl64.TotalDisks = DiskNum + 1; // feature 165: the disks of a multi-volume archive (this is the last one)

        if (Write(TempFile, &cdr64, sizeof(CZip64EOCentrDirRecord), NULL))
        {
            return IDS_NODISPLAY;
        }
        if (Write(TempFile, &cdl64, sizeof(CZip64EOCentrDirLocator), NULL))
        {
            return IDS_NODISPLAY;
        }
    }
    if (Write(TempFile, &EONewCentrDir, sizeof(CEOCentrDirRecord), NULL))
    {
        return IDS_NODISPLAY;
    }
    if (Comment && Write(TempFile, Comment, comLen, NULL))
    {
        return IDS_NODISPLAY;
    }
    return 0;
}

void CZipPack::AddAESExtraField(CFileInfo* fileInfo, CAESExtraField* extraAES, __UINT16* pExtraLen)
{
    if (Options.Encrypt && (Config.EncryptMethod >= EM_AES128))
    {
        extraAES->HeaderID = AES_HEADER_ID;
        extraAES->DataSize = 7;
        extraAES->Version = AES_VERSION_1;
        extraAES->VendorID = AES_NONVENDOR_ID;
        extraAES->Strength = (Config.EncryptMethod == EM_AES128) ? 1 : 3;
        extraAES->Method = (fileInfo->InternalFlags & IF_STORED_AES) ? CM_STORED : CM_DEFLATED;
        *pExtraLen += sizeof(CAESExtraField);
    }
}

int CZipPack::ExportLocalHeader(CFileInfo* fileInfo, char* buffer)
{
    CALL_STACK_MESSAGE1("CZipPack::ExportLocalHeader(, )");
    CLocalFileHeader* localHeader = (CLocalFileHeader*)buffer;
    FILETIME ft;
    SYSTEMTIME st;

    localHeader->Signature = SIG_LOCALFH;
    localHeader->VersionExtr = VN_NEED_TO_EXTR(fileInfo->Method);
    //localHeader->VersionExtr |= HS_FAT << 8;
    localHeader->Method = fileInfo->Method;
    localHeader->Flag = fileInfo->Flag;
    FileTimeToLocalFileTime(&fileInfo->LastWrite, &ft);
    //Y2K
    if (FileTimeToSystemTime(&ft, &st))
        if (st.wYear > MaxZipTime.wYear ||
            st.wYear == MaxZipTime.wYear &&
                st.wMonth == MaxZipTime.wMonth &&
                st.wDay == MaxZipTime.wDay &&
                st.wHour == MaxZipTime.wHour &&
                st.wMinute == MaxZipTime.wMinute &&
                st.wSecond >= MaxZipTime.wSecond)
            st = MaxZipTime;
        else
        {
            if (st.wYear < MinZipTime.wYear)
                st = MinZipTime;
        }
    else
        st = MaxZipTime;
    SystemTimeToFileTime(&st, &ft);
    FileTimeToDosDateTime(&ft, (unsigned short*)&localHeader->Date,
                          (unsigned short*)&localHeader->Time);
    localHeader->Crc = fileInfo->Crc;
    int Zip64Size = 0;
    if (fileInfo->CompSize < 0xFFFFFFFF)
        localHeader->CompSize = (__UINT32)fileInfo->CompSize;
    else
    {
        localHeader->CompSize = 0xFFFFFFFF;
        Zip64Size = 8 + 8; // In Local Header, both Size and CompSize must be present, if any
    }
    if (fileInfo->Size < 0xFFFFFFFF)
        localHeader->Size = (__UINT32)fileInfo->Size;
    else
    {
        localHeader->Size = 0xFFFFFFFF;
        Zip64Size = 8 + 8; // In Local Header, both Size and CompSize must be present, if any
    }
    BOOL nameUTF8;
    localHeader->NameLen = ExportName(buffer + sizeof(CLocalFileHeader), fileInfo, &nameUTF8);
    if (nameUTF8)
        localHeader->Flag |= GPF_UTF8; // general purpose bit 11: the name is UTF-8
    localHeader->ExtraLen = 0;
    if (Zip64Size)
    {
        char* extra64 = (char*)(buffer + sizeof(CLocalFileHeader) + localHeader->NameLen);
        PUT(WORD, 1); // HeaderID = 1;
        PUT(WORD, Zip64Size);
        PUT(QWORD, fileInfo->Size);
        PUT(QWORD, fileInfo->CompSize);
        localHeader->ExtraLen = 2 + 2 + Zip64Size;
        // AES version is higher than ZIP64 version
        if (localHeader->VersionExtr < VN_ZIP64)
            localHeader->VersionExtr = VN_ZIP64;
    }
    AddAESExtraField(fileInfo, (CAESExtraField*)((char*)buffer + sizeof(CLocalFileHeader) + localHeader->NameLen + localHeader->ExtraLen), &localHeader->ExtraLen);

    return sizeof(CLocalFileHeader) + localHeader->NameLen + localHeader->ExtraLen;
}

int CZipPack::WriteLocalHeader(CFileInfo* fileInfo, char* buffer)
{
    CALL_STACK_MESSAGE1("CZipPack::WriteLocalHeader(, )");
    int size = ExportLocalHeader(fileInfo, buffer);

    if (Write(TempFile, buffer, size, NULL))
        return IDS_NODISPLAY;
    return 0;
}

int CZipPack::WriteDataDecriptor(CFileInfo* fileInfo)
{
    CALL_STACK_MESSAGE1("CZipPack::WriteDataDecriptor()");
    union
    {
        CDataDescriptor descr32;
        CZip64DataDescriptor descr64;
    } descr;
    int error = 0;
    size_t len;

    descr.descr32.Signature = SIG_DATADESCR; // Shared with 64bit
    descr.descr32.Crc = fileInfo->Crc;       // Shared with 64bit
    if ((fileInfo->CompSize >= 0xFFFFFFFF) || (fileInfo->Size >= 0xFFFFFFFF) || (fileInfo->LocHeaderOffs >= 0xFFFFFFFF))
    {
        descr.descr64.CompSize = fileInfo->CompSize;
        descr.descr64.Size = fileInfo->Size;
        len = sizeof(descr.descr64);
    }
    else
    {
        descr.descr32.CompSize = (__UINT32)fileInfo->CompSize;
        descr.descr32.Size = (__UINT32)fileInfo->Size;
        len = sizeof(descr.descr32);
    }
    if (Options.Action & PA_MULTIVOL &&
        len > DiskSize - TempFile->FilePointer)
    {
        error = NextDisk();
    }
    if (!error)
    {
        if (Write(TempFile, &descr, (unsigned int)len, NULL))
            error = IDS_NODISPLAY;
    }
    return error;
}

int CZipPack::WriteCentralHeader(CFileInfo* fileInfo, char* buffer, BOOL first, int reason)
{
    CALL_STACK_MESSAGE3("CZipPack::WriteCentralHeader(, , %d, %d)", first, reason);
    CFileHeader* centralHeader = (CFileHeader*)buffer;
    FILETIME ft;
    SYSTEMTIME st;
    int Zip64Size = 0;

    centralHeader->Signature = SIG_CENTRFH;
    centralHeader->Version = VN_MADE_BY;
    centralHeader->Version |= HS_FAT << 8;
    centralHeader->VersionExtr = VN_NEED_TO_EXTR(fileInfo->Method);
    //centralHeader->VersionExtr |= HS_FAT << 8;
    centralHeader->Flag = fileInfo->Flag;
    centralHeader->Method = fileInfo->Method;
    FileTimeToLocalFileTime(&fileInfo->LastWrite, &ft);
    //Y2K
    if (FileTimeToSystemTime(&ft, &st))
        if (st.wYear > MaxZipTime.wYear ||
            st.wYear == MaxZipTime.wYear &&
                st.wMonth == MaxZipTime.wMonth &&
                st.wDay == MaxZipTime.wDay &&
                st.wHour == MaxZipTime.wHour &&
                st.wMinute == MaxZipTime.wMinute &&
                st.wSecond >= MaxZipTime.wSecond)
            st = MaxZipTime;
        else
        {
            if (st.wYear < MinZipTime.wYear)
                st = MinZipTime;
        }
    else
        st = MaxZipTime;
    SystemTimeToFileTime(&st, &ft);
    FileTimeToDosDateTime(&ft, (unsigned short*)&centralHeader->Date,
                          (unsigned short*)&centralHeader->Time);
    centralHeader->Crc = fileInfo->Crc;
    if (fileInfo->Size < 0xFFFFFFFF)
        centralHeader->Size = (__UINT32)fileInfo->Size;
    else
    {
        centralHeader->Size = 0xFFFFFFFF;
        Zip64Size = 8;
    }
    if (fileInfo->CompSize < 0xFFFFFFFF)
        centralHeader->CompSize = (__UINT32)fileInfo->CompSize;
    else
    {
        centralHeader->Size = 0xFFFFFFFF;
        centralHeader->CompSize = 0xFFFFFFFF;
        Zip64Size = 16;
    }

    BOOL nameUTF8;
    centralHeader->NameLen = ExportName(buffer + sizeof(CFileHeader), fileInfo, &nameUTF8);
    if (nameUTF8)
        centralHeader->Flag |= GPF_UTF8; // general purpose bit 11: the name is UTF-8
    centralHeader->ExtraLen = 0;
    centralHeader->CommentLen = 0;
    if (fileInfo->StartDisk < 0xFFFF)
        centralHeader->StartDisk = fileInfo->StartDisk;
    else
    {
        centralHeader->Size = 0xFFFF;
        Zip64Size += 4;
    }
    centralHeader->InterAttr = fileInfo->InterAttr;
    centralHeader->ExternAttr = fileInfo->FileAttr;
    if (fileInfo->LocHeaderOffs < 0xFFFFFFFF)
        centralHeader->LocHeaderOffs = (__UINT32)fileInfo->LocHeaderOffs;
    else
    {
        centralHeader->LocHeaderOffs = 0xFFFFFFFF;
        Zip64Size += 8;
    }
    if (Zip64Size > 0)
    {
        char* extra64 = (char*)(buffer + sizeof(CFileHeader) + centralHeader->NameLen);
        PUT(WORD, 1);         //HeaderID = 1;
        PUT(WORD, Zip64Size); // DataSize = Zip64Size;
        if (centralHeader->Size == 0xFFFFFFFF)
            PUT(QWORD, fileInfo->Size);
        if (centralHeader->CompSize == 0xFFFFFFFF)
            PUT(QWORD, fileInfo->CompSize);
        if (centralHeader->LocHeaderOffs == 0xFFFFFFFF)
            PUT(QWORD, fileInfo->LocHeaderOffs);
        if (centralHeader->StartDisk == 0xFFFF)
            PUT(DWORD, fileInfo->StartDisk);
        centralHeader->ExtraLen = 2 + 2 + Zip64Size;
        centralHeader->VersionExtr = VN_ZIP64;
    }
    AddAESExtraField(fileInfo, (CAESExtraField*)((char*)buffer + sizeof(CFileHeader) + centralHeader->NameLen + centralHeader->ExtraLen), &centralHeader->ExtraLen);

    int centrDirSizeUpd = sizeof(CFileHeader) + centralHeader->NameLen + centralHeader->ExtraLen;
    if (Options.Action & PA_MULTIVOL &&
        centrDirSizeUpd > DiskSize - TempFile->FilePointer &&
        reason != FPR_SFXEND)
    {
        int error = NextDisk();
        if (error)
            return error;
        EONewCentrDir.DiskTotalEntries = 0;
        EONewCentrDir.DiskTotalEntries64 = 0; // feature 165
    }
    if (first && Options.Action & PA_MULTIVOL &&
        reason != FPR_SFXEND && reason != FPR_WRITE)
    {
        EONewCentrDir.StartDisk = DiskNum;
        /*EONewCentrDir.*/ NewCentrDirOffs = /*(unsigned) */ TempFile->FilePointer;
    }
    switch (reason)
    {
    case FPR_NORMAL:
        /*EONewCentrDir.*/ NewCentrDirSize += centrDirSizeUpd;
        EONewCentrDir.TotalEntries++;
        EONewCentrDir.DiskTotalEntries++;
        EONewCentrDir.TotalEntries64++; // feature 165
        EONewCentrDir.DiskTotalEntries64++;
    case FPR_WRITE:
        if (Write(TempFile, buffer, centrDirSizeUpd, NULL))
            return IDS_NODISPLAY;
        break;
    case FPR_SFXEND:
        /*EONewCentrDir.*/ NewCentrDirSize += centrDirSizeUpd;
        EONewCentrDir.TotalEntries++;
        EONewCentrDir.TotalEntries64++; // feature 165
        //EONewCentrDir.DiskTotalEntries++; // hopefully such a minor offense will not matter much
        break;
    case FPR_SFXRESERVE:
        TempFile->FilePointer += centrDirSizeUpd;
        break;
    }
    return 0;
}

// interface 104: fileInfo->Name is UTF-8; names with non-ASCII characters are
// stored as UTF-8 and the caller must set the general purpose bit 11 (GPF_UTF8)
// in the header ('isUTF8' says so); pure ASCII names keep the legacy (OEM) form,
// which is byte-identical to their UTF-8 form
int CZipPack::ExportName(char* name, CFileInfo* fileInfo, BOOL* isUTF8)
{
    CALL_STACK_MESSAGE1("CZipPack::ExportName(, , )");

    char* sour = fileInfo->Name;
    char* dest = name;

    while (*sour)
        if (*sour == '\\')
        {
            *dest++ = '/';
            sour++;
        }
        else
            *dest++ = *sour++;
    if (fileInfo->IsDir)
        *dest++ = '/';
    *dest = 0;

    *isUTF8 = !SplIsASCII(name); // non-ASCII -> the name stays UTF-8, as we got it from Salamander

    //*dest = NULL;
    return (int)(dest - name);
}

// feature 320: the complete, closed temporary working file takes the closed archive's place in one
// step (salsafereplace.h, ReplaceFileW). Before 320 the archive was deleted and the temporary file
// renamed over it: a failed delete (the archive open elsewhere without delete sharing) left the
// Sal*.tmp behind, and a failed rename after a successful delete (an archive in a data stream, 319)
// left the archive gone - both under "Archive was not changed."
int CZipPack::ReplaceArchiveWithTemp()
{
    CALL_STACK_MESSAGE1("CZipPack::ReplaceArchiveWithTemp()");
    // feature 399: the real archive when ZipName is a file symbolic link (messages keep ZipName)
    const char* target = ReplaceTarget != NULL ? ReplaceTarget : ZipName;
    WCHAR* wZip = SplU8ToWExtAlloc(target);
    WCHAR* wTemp = SplU8ToWExtAlloc(TempName);
    int errorID = 0;
    if (wZip == NULL || wTemp == NULL)
    {
        DeleteFileU8(TempName); // the archive was not touched
        errorID = IDS_LOWMEM;
    }
    else
    {
        DWORD err = 0;
        switch (SalReplaceWithTempW(wZip, wTemp, TRUE, TRUE, &err))
        {
        case srrDone:
            SetFileAttributesU8(target, ZipAttr | FILE_ATTRIBUTE_ARCHIVE);
            // ReplaceFileW copies the archive's named streams (Zone.Identifier) into the new file,
            // which moves its last-write time: "set zip file time to the newest file time" again
            if (Config.TimeToNewestFile && NewestFileTime.dwLowDateTime != 0 && NewestFileTime.dwHighDateTime != 0)
            {
                HANDLE h = CreateFileW(wZip, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                       NULL, OPEN_EXISTING, 0, NULL);
                if (h != INVALID_HANDLE_VALUE)
                {
                    SetFileTime(h, NULL, NULL, &NewestFileTime);
                    CloseHandle(h);
                }
            }
            break;

        case srrLeftAtTemp: // the archive is gone (a third party): the temporary file is the only copy - kept, named
            ProcessError(IDS_ERRCREATE, err, ZipName, PE_NORETRY | PE_NOSKIP, NULL, TempName);
            errorID = IDS_NODISPLAY;
            break;

        case srrFailedBothGone: // the archive and the temporary file are gone (a third party)
            ProcessError(IDS_ERRACCESS, err, ZipName, PE_NORETRY | PE_NOSKIP, NULL);
            errorID = IDS_NODISPLAY;
            break;

        default: // srrFailedKept: the archive as it was - the message is true now
            DeleteFileU8(TempName);
            errorID = IDS_ERRRESTORE;
            break;
        }
    }
    if (wZip != NULL)
        free(wZip);
    if (wTemp != NULL)
        free(wTemp);
    return errorID;
}

int CZipPack::CreateTempFile()
{
    CALL_STACK_MESSAGE1("CZipPack::CreateTempFile()");
    char* pathBuf = (char*)malloc(U8_MAX_PATH); // full path (UTF-8) -> heap
    if (pathBuf == NULL)
        return IDS_LOWMEM;
    char* path = pathBuf;
    char* name;
    DWORD lastError; //value returned by GetLastError()
    int ret;
    int errorID;

    // feature 399: when the archive's name is a file symbolic link, the temporary file goes next to
    // the real archive (its folder, its volume) and replaces it there - a replace onto the link's
    // name fails (1464). A link that cannot be resolved keeps the name: the replace fails safe.
    if (ReplaceTarget != NULL)
    {
        free(ReplaceTarget);
        ReplaceTarget = NULL;
    }
    if (ZipFile != NULL && ZipFile->File != INVALID_HANDLE_VALUE)
    {
        WCHAR* wZip = SplU8ToWExtAlloc(ZipName);
        WCHAR* wTarget = wZip != NULL ? SalReplaceTargetOfLinkW(wZip, ZipFile->File) : NULL;
        if (wTarget != NULL)
        {
            char* target = SplWToU8Alloc(wTarget);
            if (target != NULL && strlen(target) < U8_MAX_PATH) // never cut (rule 097): a longer one is not used
            {
                ReplaceTarget = target;
                // the real archive's attributes, not the link's own (the \\?\ form: a long path too)
                WCHAR* wTargetExt = SplU8ToWExtAlloc(target);
                DWORD attr = wTargetExt != NULL ? GetFileAttributesW(wTargetExt) : INVALID_FILE_ATTRIBUTES;
                if (attr != INVALID_FILE_ATTRIBUTES)
                    ZipAttr = attr;
                if (wTargetExt != NULL)
                    free(wTargetExt);
            }
            else if (target != NULL)
                free(target);
            free(wTarget);
        }
        if (wZip != NULL)
            free(wZip);
    }

    SplitPath(&path, &name, ReplaceTarget != NULL ? ReplaceTarget : ZipName);
    TempName[0] = 0;
    while (1)
    {
        if (SalamanderGeneral->SalGetTempFileName(path, "Sal", TempName, TRUE, &lastError))
        {
            ret = CreateCFile(&TempFile, TempName, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ,
                              CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, PE_NOSKIP, NULL,
                              true, false);
            switch (ret)
            {
            case ERR_NOERROR:
                errorID = 0;
                break;
            case ERR_LOWMEM:
                *TempName = 0;
                errorID = IDS_LOWMEM;
                break;
            default:
                *TempName = 0;
                errorID = IDS_NODISPLAY;
                break;
            }
            free(pathBuf);
            return errorID;
        }
        ret = ProcessError(IDS_ERRTEMP, lastError, TempName, PE_NOSKIP, NULL);
        if (ret != ERR_RETRY)
        {
            *TempName = 0;
            free(pathBuf);
            return IDS_NODISPLAY;
        }
    }
}

void CZipPack::NTFSCompressFile(HANDLE file)
{
    CALL_STACK_MESSAGE1("CZipPack::NTFSCompressFile()");
    USHORT state = COMPRESSION_FORMAT_DEFAULT;
    ULONG length;

    DeviceIoControl(file, FSCTL_SET_COMPRESSION, &state,
                    sizeof(USHORT), NULL, 0, &length, FALSE);
}

int CZipPack::CheckStoredName(const char* relName)
{
    size_t len = (size_t)RootLen + (RootLen ? 1 : 0) + strlen(relName);
    if (len + 1 > ZIP_STORED_NAME_MAX) // + the '/' of a folder
        return ERR_SKIP;
    // a header is never divided between volumes: one longer than the volume would make "the space left"
    // negative and the volume would grow over its size (256 = the header without the name, its extra fields)
    if ((Options.Action & PA_MULTIVOL) && Options.VolumeSize != -1 && len + 1 + 256 > (QWORD)Options.VolumeSize)
        return ERR_SKIP;
    char* full = (char*)malloc(len + 1);
    if (full == NULL)
        return ERR_LOWMEM;
    if (RootLen)
    {
        memcpy(full, ZipRoot, RootLen);
        full[RootLen] = '\\';
    }
    strcpy(full + RootLen + (RootLen ? 1 : 0), relName);
    // a member the listing refuses could never be reached again (a Move would delete its source)
    char* name = strrchr(full, '\\');
    const char* path = "";
    if (name != NULL)
    {
        *name++ = 0;
        path = full;
    }
    else
        name = full;
    BOOL fits = SalListingAcceptsDirLimitU8(path, strlen(path), name, strlen(name), SAL_MAX_PATH_UTF8);
    free(full);
    return fits ? 0 : ERR_SKIP;
}

int CZipPack::EnumFiles2(SalEnumSelection2 next, void* param)
{
    CALL_STACK_MESSAGE1("CZipPack::EnumFiles2( , )");
    CAddInfo* newFile;
    const char* nextName;
    BOOL isDir;
    CQuadWord size;
    int errorID = 0;
    int errorOccured = SALENUM_SUCCESS;
    bool skipAllLongNames = false;

    while ((nextName = next(SalamanderGeneral->GetMsgBoxParent(), 3, NULL, &isDir, &size, NULL, NULL, param, &errorOccured)) != NULL)
    {
        // feature 528: a name too long for the archive is left out (a Move keeps its source)
        int check = CheckStoredName(nextName);
        if (check == ERR_SKIP)
        {
            if (ProcessError(IDS_TOOLONGNAME, 0, nextName, PE_NORETRY, &skipAllLongNames) == ERR_CANCEL)
            {
                errorID = IDS_NODISPLAY;
                break;
            }
            continue;
        }
        if (check != 0)
        {
            errorID = IDS_LOWMEM;
            break;
        }
        newFile = new CAddInfo;
        if (!newFile)
        {
            errorID = IDS_LOWMEM;
            break;
        }
        newFile->NameLen = lstrlen(nextName) + SourceLen + 1;
        newFile->Name = (char*)malloc(newFile->NameLen + 1);
        if (!newFile->Name)
        {
            delete newFile;
            errorID = IDS_LOWMEM;
            break;
        }
        lstrcpy(newFile->Name, SourcePath);
        *(newFile->Name + SourceLen) = '\\';
        lstrcpy(newFile->Name + SourceLen + 1, nextName);
        newFile->IsDir = isDir ? true : false;
        newFile->Size = size;
        newFile->Action = AF_ADD;
        if (Config.NoEmptyDirs && newFile->IsDir)
            if (IsDirectoryEmpty(newFile->Name))
            {
                //newFile->FreeDir = true;
                newFile->Action = AF_NOADD;
            }
            else
                newFile->Action = AF_DEL;
        //    else
        //      newFile->FreeDir = false;
        if (!AddFiles.Add(newFile))
        {
            delete newFile;
            errorID = IDS_LOWMEM;
            break;
        }
    }

    // an error occurred and the user wants to cancel the operation
    if (errorOccured == SALENUM_CANCEL)
        errorID = IDS_NODISPLAY;

    return errorID;
}

int CZipPack::LoadCentralDirectory()
{
    CALL_STACK_MESSAGE1("CZipPack::LoadCentralDirectory()");
    int errorID = 0;
    int ret;
    unsigned bytesRead;

    if (ZeroZip)
    {
        NewCentrDir = NULL;
        EONewCentrDir = EOCentrDir;
        NewCentrDirSize = CentrDirSize;
        NewCentrDirOffs = CentrDirOffs;
    }
    else
    {
        NewCentrDir = (char*)malloc(/*EOCentrDir.*/ (size_t)CentrDirSize);
        if (!NewCentrDir)
            errorID = IDS_LOWMEM;
        else
        {
            ZipFile->FilePointer = /*EOCentrDir.*/ CentrDirOffs;
            ret = Read(ZipFile, NewCentrDir, /*EOCentrDir.*/ (unsigned)CentrDirSize, &bytesRead, NULL);
            if (ret || bytesRead != /*EOCentrDir.*/ CentrDirSize)
            {
                if (ret)
                    errorID = IDS_NODISPLAY;
                else
                {
                    errorID = IDS_ERRFORMAT;
                    Fatal = true;
                }
                free(NewCentrDir);
                NewCentrDir = NULL; // feature 113: PackNormal frees it again (it was a double free)
            }
            else
            {
                EONewCentrDir = EOCentrDir;
                NewCentrDirSize = CentrDirSize;
                NewCentrDirOffs = CentrDirOffs;
                // feature 165: the archive is written with the records it has - its end record may
                // say otherwise (an earlier version wrote 4,464 for 70,000; counting down from such
                // a value would underflow). A directory that does not read whole keeps the end
                // record's counts (deleting from it refuses, feature 113).
                unsigned long long records;
                if (SalZipCountCentralRecords((const unsigned char*)NewCentrDir, (size_t)NewCentrDirSize, &records))
                {
                    EONewCentrDir.TotalEntries64 = records;
                    if (!MultiVol)
                        EONewCentrDir.DiskTotalEntries64 = records;
                }
            }
        }
    }
    return errorID;
}

int CZipPack::MatchFiles(int& count)
{
    CALL_STACK_MESSAGE1("CZipPack::MatchFiles()");
    CFileHeader* centralHeader;
    char* inZip;
    unsigned inZipLen;
    CFileInfo file;
    int errorID = 0;
    char* destNameBuf;
    unsigned destLen;
    char* destName;
    CAddInfo* next;
    int j; //temporary variable
    bool overwriteAll = false;
    bool skipAll = false;
    DWORD pathFlag = NORM_IGNORECASE;

    inZip = (char*)malloc(ZIP_NAME_BUFFER_SIZE); // feature 481: ProcessName's output
    // feature 528: ZipRoot (up to SAL_MAX_PATH_UTF8) and the longest name to add; CheckStoredName keeps a
    // name taken from a member (Unix, below) under MAX_HEADER_SIZE
    int maxRelLen = MAX_HEADER_SIZE;
    for (j = 0; j < AddFiles.Count; j++)
    {
        if (AddFiles[j]->NameLen - SourceLen > maxRelLen)
            maxRelLen = AddFiles[j]->NameLen - SourceLen;
    }
    destNameBuf = (char*)malloc((size_t)RootLen + 1 + maxRelLen + 1);
    if (!inZip || !destNameBuf)
    {
        if (inZip)
            free(inZip);
        if (destNameBuf)
            free(destNameBuf);
        return IDS_LOWMEM;
    }
    if (RootLen)
    {
        lstrcpy(destNameBuf, ZipRoot);
        *(destNameBuf + RootLen) = '\\';
        destName = destNameBuf + RootLen + 1;
    }
    else
        destName = destNameBuf;

    count = 0;

    // test for a Unix archive and count files in the archive
    for (centralHeader = (CFileHeader*)NewCentrDir;
         (char*)centralHeader < NewCentrDir + /*EONewCentrDir.*/ NewCentrDirSize &&
         !errorID;
         centralHeader = (CFileHeader*)((char*)centralHeader +
                                        sizeof(CFileHeader) +
                                        centralHeader->NameLen +
                                        centralHeader->ExtraLen +
                                        centralHeader->CommentLen))
    {
        if ((char*)centralHeader + sizeof(CFileHeader) > NewCentrDir + /*EONewCentrDir.*/ NewCentrDirSize ||
            (char*)centralHeader + sizeof(CFileHeader) + centralHeader->NameLen +
                    centralHeader->ExtraLen + centralHeader->CommentLen >
                NewCentrDir + /*EONewCentrDir.*/ NewCentrDirSize)
        {
            errorID = IDS_ERRFORMAT;
            Fatal = true;
            break;
        }
        if (centralHeader->Version >> 8 == HS_UNIX)
        {
            pathFlag = 0;
            Unix = TRUE;
        }
        count++;
    }

    // feature 290: an archive that holds, in some folder, names that differ only in case (made in a
    // case-sensitive folder or on Unix) is listed case-sensitively since 271 - the panel shows D and
    // d, A.txt and a.txt apart. An added item then replaces only the member of its exact name; before,
    // every member equal ignoring case was asked about and replaced (Windows: the panel's folder too,
    // Unix: below it), and the other twin was lost. The listing's rule (salcasetwins.h) on the names
    // as ProcessName gives them to the listing; the central directory is in memory (no new read).
    BOOL nameIgnoreCase = TRUE;
    if (!errorID && count > 1)
    {
        SalCaseTwinName* names = (SalCaseTwinName*)malloc(sizeof(SalCaseTwinName) * (size_t)count);
        size_t* offsets = (size_t*)malloc(sizeof(size_t) * (size_t)count);
        char* text = NULL;
        size_t textSize = 0;
        size_t textUsed = 0;
        bool lowMem = names == NULL || offsets == NULL;
        int n = 0;
        for (centralHeader = (CFileHeader*)NewCentrDir; !lowMem && n < count;
             centralHeader = (CFileHeader*)((char*)centralHeader +
                                            sizeof(CFileHeader) +
                                            centralHeader->NameLen +
                                            centralHeader->ExtraLen +
                                            centralHeader->CommentLen))
        {
            int len = ProcessName(centralHeader, inZip); // the pass above checked every header's bounds
            if (textUsed + len + 1 > textSize)
            {
                size_t newSize = textSize * 2;
                if (newSize < textUsed + len + 1)
                    newSize = textUsed + len + 1;
                if (newSize < 65536)
                    newSize = 65536;
                char* grown = (char*)realloc(text, newSize);
                if (grown == NULL)
                {
                    lowMem = true;
                    break;
                }
                text = grown;
                textSize = newSize;
            }
            memcpy(text + textUsed, inZip, len + 1);
            offsets[n] = textUsed;
            SalCaseTwinName item = {NULL, len}; // not ".Len =": deflate.h defines Len as a macro
            names[n] = item;
            textUsed += len + 1;
            n++;
        }
        if (!lowMem)
        {
            for (int i = 0; i < n; i++)
                names[i].Name = text + offsets[i];
            BOOL lowMemory = FALSE;
            if (SalPathsHaveCaseTwins(names, n, &lowMemory))
            {
                pathFlag = 0;
                nameIgnoreCase = FALSE;
            }
            if (lowMemory)
                lowMem = true;
        }
        free(names);
        free(offsets);
        free(text);
        if (lowMem)
            errorID = IDS_LOWMEM; // refused before any question; the archive is not changed
    }

    for (centralHeader = (CFileHeader*)NewCentrDir;
         (char*)centralHeader < NewCentrDir + /*EONewCentrDir.*/ NewCentrDirSize &&
         !errorID;
         centralHeader = (CFileHeader*)((char*)centralHeader +
                                        sizeof(CFileHeader) +
                                        centralHeader->NameLen +
                                        centralHeader->ExtraLen +
                                        centralHeader->CommentLen))
    {
        if ((char*)centralHeader + sizeof(CFileHeader) > NewCentrDir + /*EONewCentrDir.*/ NewCentrDirSize ||
            (char*)centralHeader + sizeof(CFileHeader) + centralHeader->NameLen +
                    centralHeader->ExtraLen + centralHeader->CommentLen >
                NewCentrDir + /*EONewCentrDir.*/ NewCentrDirSize)
        {
            errorID = IDS_ERRFORMAT;
            Fatal = true;
            break;
        }
        inZipLen = ProcessName(centralHeader, inZip);
        for (j = 0; j < AddFiles.Count; j++)
        {
            next = AddFiles[j];
            if (next->Action != AF_ADD && !Config.NoEmptyDirs ||
                next->Action != AF_ADD && !next->IsDir ||
                next->Action == AF_DEL || next->Action == AF_OVERWRITE)
            {
                // on Unix we continue asking about overwriting files that were already skipped; there may be
                // another file with the same name but a different timestamp
                if (!Unix || next->Action != AF_NOADD)
                    continue;
            }
            lstrcpy(destName, next->Name + SourceLen + 1);
            destLen = RootLen + next->NameLen - SourceLen - (RootLen ? 0 : 1);
            // feature 110: names are compared by SalZipMemberIs / SalZipMemberIsOrIsIn
            // (salzipname.h) - UTF-8 names ordinally (what Windows calls one file name), legacy
            // text the old way. The old CompareString on the UTF-8 BYTES took e.g. h-circumflex
            // and L-acute for one name (CP1250): adding one asked to overwrite - and deleted - the
            // other. No byte-length guard: a few case pairs differ in UTF-8 length.
            if (next->Action == AF_NOADD && next->IsDir) // this may already apply to directories; files are skipped above
                if (Move)
                {
                    if (SalZipMemberIsOrIsIn(inZip, inZipLen, destNameBuf, destLen, RootLen, pathFlag == NORM_IGNORECASE,
                                             nameIgnoreCase))
                    {
                        next->Action = AF_DEL;
                        continue;
                    }
                }
                else
                    continue;
            int inZipRootBytes = 0; // bytes of inZip that hold ZipRoot (with UTF-8 they can differ from RootLen)
            if (SalZipMemberIs(inZip, inZipLen, destNameBuf, destLen, RootLen, pathFlag == NORM_IGNORECASE, &inZipRootBytes,
                               nameIgnoreCase))
            {
                ProcessHeader(centralHeader, &file);
                if (file.IsDir && next->IsDir)
                {
                    next->Action = AF_DEL;
                    break;
                }
                if (!file.IsDir && !next->IsDir)
                {
                    bool overwrite;

                    overwrite = false;
                    // feature 110: a member is deleted only if the file replacing it is stored.
                    // Several members can be one name with the added file (a DOS/Windows ZIP with
                    // Ax.txt and ax.txt, now also accented case pairs). Once a "Yes" put one of them
                    // on the delete list (next->Replaced), a later "Skip" keeps only THAT member: it
                    // must not turn the whole file into "do not add" - before, the member of the
                    // "Yes" was deleted and the new file never stored.
                    if (skipAll)
                    {
                        if (next->Replaced == 0)
                            next->Action = AF_NOADD;
                        break;
                    }
                    if (overwriteAll)
                        overwrite = true;
                    else
                    {
                        CFile* sourFile;
                        int ret;

                        ret = CreateCFile(&sourFile, next->Name, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, OPEN_EXISTING, 0, 0, &SkipAllIOErrors,
                                          false, false);
                        switch (ret)
                        {
                        case ERR_NOERROR:
                        {
                            char attr1[101], attr2[101];
                            FILETIME ft;
                            char* buffer;
                            int len;

                            len = lstrlen(ZipFile->FileName);
                            buffer = (char*)malloc(len + 1 + inZipLen + 1);
                            if (!buffer)
                                errorID = IDS_LOWMEM;
                            else
                            {
                                lstrcpy(buffer, ZipFile->FileName);
                                *(buffer + len) = '\\';
                                lstrcpy(buffer + len + 1, inZip);
                                GetInfo(attr1, &file.LastWrite, file.Size);
                                GetFileTime(sourFile->File, NULL, NULL, &ft);
                                GetInfo(attr2, &ft, sourFile->Size);
                                switch (SalamanderGeneral->DialogOverwrite(SalamanderGeneral->GetMsgBoxParent(), BUTTONS_YESALLSKIPCANCEL,
                                                                           buffer, attr1, next->Name, attr2))
                                {
                                case DIALOG_ALL:
                                    overwriteAll = true;
                                case DIALOG_YES:
                                    overwrite = true;
                                    break;
                                case DIALOG_SKIPALL:
                                    skipAll = true;
                                case DIALOG_SKIP:
                                    if (next->Replaced == 0) // feature 110: see above
                                        next->Action = AF_NOADD;
                                    break;
                                case DIALOG_CANCEL:
                                default:
                                    errorID = IDS_NODISPLAY;
                                }
                                free(buffer);
                            }
                            CloseCFile(sourFile);
                            break;
                        }

                        case ERR_SKIP:
                            if (next->Replaced == 0) // feature 110: see above
                                next->Action = AF_NOADD;
                            break;
                        case ERR_CANCEL:
                            errorID = IDS_NODISPLAY;
                            break;
                        case ERR_LOWMEM:
                            errorID = IDS_LOWMEM;
                        }
                    }
                    if (overwrite)
                    {
                        CFileInfo* newFile = new CFileInfo;
                        if (!newFile)
                        {
                            errorID = IDS_LOWMEM;
                            break;
                        }
                        *newFile = file;
                        newFile->NameLen = inZipLen;
                        newFile->Name = (char*)malloc(inZipLen + 1);
                        if (!newFile->Name)
                        {
                            delete (newFile);
                            errorID = IDS_LOWMEM;
                            break;
                        }
                        lstrcpy(newFile->Name, inZip);
                        // feature 113: which file replaces the member, and its central record as it is now
                        // (NewCentrDir is not changed before DeleteFiles), so it can be put back
                        CReplacedMember* replaced = new CReplacedMember;
                        unsigned recLen = (unsigned)sizeof(CFileHeader) + centralHeader->NameLen + centralHeader->ExtraLen +
                                          centralHeader->CommentLen;
                        if (replaced == NULL || (replaced->Central = (unsigned char*)malloc(recLen)) == NULL)
                        {
                            delete replaced;
                            delete newFile;
                            errorID = IDS_LOWMEM;
                            break;
                        }
                        memcpy(replaced->Central, centralHeader, recLen);
                        replaced->CentralLen = recLen;
                        replaced->Member = newFile;
                        replaced->Owner = next;
                        if (!DelFiles.Add(newFile))
                        {
                            delete replaced;
                            delete newFile;
                            errorID = IDS_LOWMEM;
                            break;
                        }
                        if (!Replacements.Add(replaced))
                        {
                            delete replaced;
                            errorID = IDS_LOWMEM; // newFile is in DelFiles now; nothing is deleted after this error
                            break;
                        }
                        MatchedTotalSize += CQuadWord().SetUI64(newFile->CompSize);
                        next->Replaced++;

                        if (Unix)
                        {
                            // in a Unix archive it could have been skipped once and selected the second time
                            // for overwrite, mark that the file should be added
                            next->Action = AF_OVERWRITE;

                            // also set the source file name to match (including case)
                            // the name of the file being overwritten
                            // feature 110: the member's spelling may be longer than the source's
                            // (U+023A / U+2C65 ... differ in UTF-8 length) and its folder part is
                            // inZipRootBytes long - the buffer grows instead of being overrun
                            const char* memberRel = inZip + inZipRootBytes + (RootLen ? 1 : 0);
                            int relLen = lstrlen(memberRel);
                            int check = CheckStoredName(memberRel);
                            if (check == ERR_LOWMEM)
                            {
                                errorID = IDS_LOWMEM;
                                break;
                            }
                            if (check != 0)
                                break; // feature 528: the member's name, made safe, is too long to store - the source's stays
                            if (relLen > next->NameLen - SourceLen - 1)
                            {
                                char* grown = (char*)realloc(next->Name, SourceLen + 1 + relLen + 1);
                                if (grown == NULL)
                                {
                                    errorID = IDS_LOWMEM;
                                    break;
                                }
                                next->Name = grown;
                            }
                            strcpy(next->Name + SourceLen + 1, memberRel);
                            next->NameLen = SourceLen + 1 + relLen;
                        }
                    }
                    break;
                }
            }
        }
    }
    NothingToDo = true;
    for (j = 0; j < AddFiles.Count; j++)
    {
        next = AddFiles[j];
        if (next->Action != AF_ADD && next->Action != AF_OVERWRITE)
            continue;
        AddTotalSize += next->Size;
        NothingToDo = false;
        count++;
    }
    count -= DelFiles.Count;
    free(inZip);
    free(destNameBuf);
    return errorID;
}

int CZipPack::BackupZip()
{
    CALL_STACK_MESSAGE1("CZipPack::BackupZip()");
    char* buffer;

    buffer = (char*)malloc(DECOMPRESS_INBUFFER_SIZE);
    if (!buffer)
        return IDS_LOWMEM;
    Salamander->ProgressDialogAddText(LoadStrU8(IDS_BACKUPING), TRUE);
    Salamander->ProgressSetTotalSize(CQuadWord().SetUI64(CentrDirOffs), ProgressTotalSize);
    int ret = MoveData(0, 0, /*EOCentrDir.*/ CentrDirOffs, buffer);
    free(buffer);
    return ret;
}

int ReadInput(char* buffer, unsigned size, int* error, void* user)
{
    CALL_STACK_MESSAGE2("ReadInput( , %u, , )", size);
    unsigned read;
    int ret;
    CZipPack* pack = (CZipPack*)user;

    if (!pack->Salamander->ProgressAddSize(pack->SizeToAdd, TRUE))
    {
        *error = IDS_USERBREAK;
        return 0;
    }
    ret = pack->Read(pack->SourFile, buffer, size, &read, &pack->SkipAllIOErrors);
    pack->SizeToAdd = read;
    switch (ret)
    {
    case ERR_NOERROR:
        if (read)
        {
            pack->Crc = SalamanderGeneral->UpdateCrc32(buffer, read, pack->Crc);
            return read;
        }
        else
        {
            //TRACE_I("EOF");
            return EOF;
        }
    case ERR_SKIP:
        *error = IDS_SKIP;
        return 0;
    case ERR_CANCEL:
        *error = IDS_NODISPLAY;
        return 0;
    }
    return 0;
}

int WriteOutput(char* buffer, unsigned size, void* user)
{
    CALL_STACK_MESSAGE2("WriteOutput( , %u, )", size);
    CZipPack* pack = (CZipPack*)user;
    int error = 0;

    // Note: The compressed output slightly grows if buffer content is modified here anyhow (e.g. memset)
    // I don't know why, looks like a bug in the compressor?
    // NOTE: The file still gets successfully decompressed even then...
    if (pack->Options.Encrypt)
        if (pack->AESContextValid)
            SalamanderCrypt->AESEncrypt(&pack->AESContext, buffer, size);
        else
            Encrypt(buffer, size, pack->Keys);
    if (pack->Options.Action & PA_MULTIVOL)
    {
        unsigned left = size;
        while (left)
        {
            if (left <= pack->DiskSize - pack->TempFile->FilePointer)
            {
                if (pack->Write(pack->TempFile, buffer, left, NULL))
                    return IDS_NODISPLAY;
                left = 0;
            }
            else
            {
                unsigned i = (unsigned)(pack->DiskSize - pack->TempFile->FilePointer);
                if (pack->Write(pack->TempFile, buffer, i, NULL))
                    return IDS_NODISPLAY;
                error = pack->NextDisk();
                if (error)
                    return error;
                left -= i;
                buffer += i;
            }
        }
    }
    else
    {
        if (pack->Write(pack->TempFile, buffer, size, NULL))
            return IDS_NODISPLAY;
    }
    return 0;
}

int CZipPack::PackFiles()
{
    CALL_STACK_MESSAGE1("CZipPack::PackFiles()");
    char* buffer;
    CFileInfo file;
    CAddInfo* next;
    int i;
    int ret;
    __UINT64 writePos;
    CDeflate* defObj = new CDeflate();
    int errorID = 0;
    char progrTextBuf[U8_MAX_NAME + MAX_PATH + 32]; // UTF-8 name of the packed file
    char* progrText;
    int progrPrefixLen; //"adding: "
    const char* sour;
    unsigned locHeadSize;
#pragma pack(push)
#pragma pack(1)
    union
    {
        char header[ENCRYPT_HEADER_SIZE];
        struct
        {
            unsigned char salt_pwdVer[SAL_AES_MAX_SALT_LENGTH + SAL_AES_PWD_VER_LENGTH];
        } AES;
    } encHeader;
#pragma pack(pop)
    int encHeaderSize = 0;

    AESContextValid = FALSE; // initialization

    buffer = (char*)malloc(MAX_HEADER_SIZE);
    if (!buffer || !defObj)
    {
        if (buffer)
            free(buffer);
        if (defObj)
            delete defObj;
        return IDS_LOWMEM;
    }
    sour = LoadStrU8(IDS_ADDING); // feature 130: the prefix of a UTF-8 name
    // feature 131: the prefix is bounded (it was copied without a limit); cut at a whole character
    SplU8CopyTrunc(progrTextBuf, PROGRESS_PREFIX_SIZE, sour);
    progrPrefixLen = (int)strlen(progrTextBuf);
    progrText = progrTextBuf + progrPrefixLen;
    Salamander->ProgressDialogAddText(LoadStrU8(IDS_ADDFILES), FALSE);
    if ((Options.Action & (PA_SELFEXTRACT | PA_MULTIVOL)) == PA_SELFEXTRACT)
        writePos = ArchiveDataOffs;
    else
        writePos = /*EONewCentrDir.*/ NewCentrDirOffs;
    for (i = 0; i < AddFiles.Count && !errorID && !UserBreak; i++)
    {
        int skipRest = 0; // feature 113: bytes of the source not read when it is skipped (progress)
        next = AddFiles[i];
        if (next->Action != AF_ADD && next->Action != AF_OVERWRITE)
            continue;
        //TRACE_I("Packing file: " << next->Name);
        // feature 131: a name that does not fit the line is shortened at a whole character (shown only)
        SplU8CopyTrunc(progrText, (int)sizeof(progrTextBuf) - progrPrefixLen, next->Name + SourceLen + 1);
        Salamander->ProgressDialogAddText(progrTextBuf, TRUE);
        if (!Salamander->ProgressSetSize(CQuadWord(0, 0), CQuadWord(-1, -1), TRUE))
        {
            UserBreak = true;
            break;
        }
        Salamander->ProgressSetTotalSize(next->Size, ProgressTotalSize);
        file.NameLen = next->NameLen - SourceLen + RootLen - (RootLen ? 0 : 1);
        file.Name = (char*)malloc(file.NameLen + 1);
        if (!file.Name)
        {
            errorID = IDS_LOWMEM;
            break;
        }
        if (RootLen)
        {
            lstrcpy(file.Name, ZipRoot);
            *(file.Name + RootLen) = '\\';
        }
        lstrcpy(file.Name + RootLen + (RootLen ? 1 : 0), next->Name + SourceLen + 1);
        if (next->IsDir)
        {
            ret = GetDirInfo(next->Name, &next->FileAttr, &next->LastWrite);
            if (ret)
            {
                free(file.Name);
                file.Name = NULL;
                switch (ret)
                {
                case ERR_SKIP:
                    UserBreak = !Salamander->ProgressAddSize((int)next->Size.Value + 1, TRUE);
                    next->Action = AF_NOADD;
                    continue;
                case ERR_CANCEL:
                    errorID = IDS_NODISPLAY;
                }
                break;
            }
            next->FileAttr &= FILE_ATTTRIBUTE_MASK;
            file.FileAttr = next->FileAttr;
            file.LastWrite = next->LastWrite;
            file.IsDir = next->IsDir;
            file.Flag = next->Flag = 0;
            file.InterAttr = next->InterAttr = 0;
            file.Method = next->Method = CM_STORED;
            file.Crc = next->Crc = Crc = INIT_CRC;
            file.CompSize = next->CompSize = 0;
            file.Size = 0;
            file.InternalFlags = next->InternalFlags = 0;
            locHeadSize = ExportLocalHeader(&file, buffer);
            if (Options.Action & PA_MULTIVOL)
            {
                if (locHeadSize >= DiskSize - writePos)
                {
                    errorID = NextDisk();
                    if (!errorID)
                    {
                        file.LocHeaderOffs = next->LocHeaderOffs = writePos = 0;
                    }
                }
                else
                {
                    file.LocHeaderOffs = next->LocHeaderOffs = writePos;
                }
                next->StartDisk = file.StartDisk = DiskNum;
                if (!errorID)
                {
                    TempFile->FilePointer = file.LocHeaderOffs;
                    errorID = WriteLocalHeader(&file, buffer);
                }
            }
            else
            {
                next->StartDisk = file.StartDisk = DiskNum;
                file.LocHeaderOffs = next->LocHeaderOffs = writePos;
                TempFile->FilePointer = writePos + locHeadSize;
            }
        }
        else
        {
            ret = CreateCFile(&SourFile, next->Name, GENERIC_READ, FILE_SHARE_READ,
                              OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, 0, &SkipAllIOErrors,
                              // Do not allow files over 4GB in SFX files, the SFX module probably doesn't support them
                              (Options.Action & PA_SELFEXTRACT) ? false : true, false);
            if (ret)
            {
                free(file.Name);
                file.Name = NULL;
                switch (ret)
                {
                case ERR_LOWMEM:
                    errorID = IDS_LOWMEM;
                    break;
                case ERR_SKIP:
                    UserBreak = !Salamander->ProgressAddSize((int)next->Size.Value + 1, TRUE);
                    next->Action = AF_NOADD;
                    errorID = RestoreReplaced(next, &writePos); // feature 113: the member it was to replace stays
                    continue;
                case ERR_CANCEL:
                    errorID = IDS_NODISPLAY;
                }
                break;
            }
            file.FileAttr = next->FileAttr = SalamanderGeneral->SalGetFileAttributes(next->Name) & FILE_ATTTRIBUTE_MASK;
            GetFileTime(SourFile->File, NULL, NULL, &file.LastWrite);
            next->LastWrite = file.LastWrite;
            file.IsDir = next->IsDir;
            file.InterAttr = 0;
            file.Method = next->Method = Config.Level && SourFile->Size
                                             ? ((Options.Encrypt && (Config.EncryptMethod >= EM_AES128)) ? CM_AES : CM_DEFLATED)
                                             : CM_STORED;
            file.Flag = next->Flag = (Options.Action & PA_MULTIVOL || Removable) &&
                                             SourFile->Size
                                         ? GPF_DATADESCR
                                         : 0;
            file.InternalFlags = next->InternalFlags = 0;
            file.Crc = Crc = INIT_CRC;
            file.CompSize = 0;
            file.Size = SourFile->Size;
            next->Size = CQuadWord().SetUI64(file.Size);
            locHeadSize = ExportLocalHeader(&file, buffer);
            next->InterAttr = next->Method == CM_STORED ? 0 : -1;
            if (Options.Encrypt && next->Method != CM_STORED)
            {
                if (Config.EncryptMethod == EM_ZIP20)
                {
                    unsigned short check;
                    FILETIME ft;
                    unsigned short date; //dummy
                    unsigned short time;

                    next->Flag |= GPF_ENCRYPTED | GPF_DATADESCR;
                    // NOTE: Patera 2008.12.03: This FAST/SLOW flag is normally set in CDeflate::lm_init()
                    // in deflate.cpp. But in case of encrypted files LocalHeder is written before lm_init() gets called.
                    // IMHO it would be cleaner to do the same as with non-encrypted files.
                    // WinZIP 12.0 complains about different GPF flags in loc & central headers otherwise.
                    if (Config.Level <= 2)
                    {
                        next->Flag |= FAST;
                    }
                    else if (Config.Level >= 8)
                    {
                        next->Flag |= SLOW;
                    }
                    file.Flag = next->Flag;
                    FileTimeToLocalFileTime(&file.LastWrite, &ft);
                    FileTimeToDosDateTime(&ft, &date, &time);
                    check = time;
                    CryptHeader(GetPackPassword(), encHeader.header, check, Keys);
                    encHeaderSize = ENCRYPT_HEADER_SIZE;
                }
                else
                { // AES
                    int strength = Config.EncryptMethod == EM_AES128 ? 1 : 3;
                    int salLen = SAL_AES_SALT_LENGTH(strength);

                    FillBufferWithRandomData((char*)encHeader.AES.salt_pwdVer, salLen);

                    if (SalamanderCrypt->AESInit(&AESContext, strength, GetPackPassword(), strlen(GetPackPassword()),
                                                 encHeader.AES.salt_pwdVer, (LPWORD)(encHeader.AES.salt_pwdVer + salLen)) == SAL_AES_ERR_GOOD_RETURN)
                    {
                        file.Flag = next->Flag |= GPF_ENCRYPTED;
                        encHeaderSize = salLen + SAL_AES_PWD_VER_LENGTH;
                        AESContextValid = TRUE;
                    }
                    else
                    {
                        errorID = IDS_PWDTOOLONG;
                    }
                }
            }
            else
                *Keys = 0;
            if (Options.Action & PA_MULTIVOL && locHeadSize >= DiskSize - writePos)
            {
                errorID = NextDisk();
                if (!errorID)
                {
                    file.LocHeaderOffs = next->LocHeaderOffs = writePos = 0;
                }
            }
            else
            {
                file.LocHeaderOffs = next->LocHeaderOffs = writePos;
            }
            if (!errorID)
            {
                next->StartDisk = file.StartDisk = DiskNum;
                if (Options.Action & PA_MULTIVOL)
                {
                    TempFile->FilePointer = file.LocHeaderOffs;
                    // Pleasee the comment for encrypted archives 35 lines above, it applies also here
                    if (Config.Level <= 2)
                    {
                        next->Flag |= FAST;
                    }
                    else if (Config.Level >= 8)
                    {
                        next->Flag |= SLOW;
                    }
                    file.Flag = next->Flag;
                    errorID = WriteLocalHeader(&file, buffer);
                    if (file.Flag & GPF_ENCRYPTED && !errorID)
                    {
                        if (encHeaderSize <= DiskSize - TempFile->FilePointer)
                        {
                            if (Write(TempFile, &encHeader, encHeaderSize, NULL))
                            {
                                errorID = IDS_NODISPLAY;
                            }
                        }
                        else
                        {
                            if (Write(TempFile, &encHeader, (unsigned)(DiskSize - TempFile->FilePointer), NULL))
                            {
                                errorID = IDS_NODISPLAY;
                            }
                            else
                            {
                                int left;

                                left = encHeaderSize - (unsigned)(DiskSize - TempFile->FilePointer);
                                errorID = NextDisk();
                                if (!errorID)
                                {
                                    if (Write(TempFile, (char*)&encHeader + (encHeaderSize - left), left, NULL))
                                    {
                                        errorID = IDS_NODISPLAY;
                                    }
                                }
                            }
                        }
                    }
                }
                else
                {
                    if (file.Flag & GPF_DATADESCR)
                    {
                        TempFile->FilePointer = file.LocHeaderOffs;
                        errorID = WriteLocalHeader(&file, buffer);
                    }
                    TempFile->FilePointer = file.LocHeaderOffs + locHeadSize;
                    if (file.Flag & GPF_ENCRYPTED)
                    {
                        if (Write(TempFile, &encHeader, encHeaderSize, NULL))
                        {
                            errorID = IDS_NODISPLAY;
                        }
                    }
                }
            }
            if (errorID)
            {
                CloseCFile(SourFile);
                free(file.Name);
                file.Name = NULL;
                break;
            }
            SizeToAdd = 0;
            if (next->Method == CM_STORED)
            {
                if (file.Size)
                {
                    __UINT64 size = 0;
                    errorID = Store(&size);
                    file.CompSize = size;
                }
            }
            else
            {
                ullg size = 0;
                int method = next->Method;
                errorID = defObj->Deflate(&next->InterAttr, &method, Config.Level, &next->Flag,
                                          &size, WriteOutput, ReadInput, this);
                file.CompSize = size;
                switch (errorID)
                {
                case 1:
                    errorID = IDS_BADPACKLEVEL;
                case 2:
                    errorID = IDS_BLOCKVANISHED;
                }
                if (CM_STORED == method)
                {
                    // Deflate() decided to store the file uncompressed -> propagate the actual method
                    if (CM_AES == next->Method)
                    {
                        file.InternalFlags |= IF_STORED_AES;
                        next->InternalFlags |= IF_STORED_AES;
                    }
                    else
                    {
                        next->Method = CM_STORED;
                    }
                }
            }
            if (errorID == IDS_USERBREAK)
            {
                UserBreak = true;
                errorID = 0;
            }
            file.Flag |= next->Flag;
            file.InterAttr = next->InterAttr;
            file.Method = next->Method;
            file.Crc = next->Crc = Crc;
            if (file.Flag & GPF_ENCRYPTED)
            {
                file.CompSize += encHeaderSize;
                if (AESContextValid)
                {
                    unsigned char mac[AES_MAXHMAC];
                    DWORD macLen;

                    SalamanderCrypt->AESEnd(&AESContext, mac, &macLen);
                    AESContextValid = FALSE;
                    // feature 113: the MAC ends a stored file only. Its write used to REPLACE errorID, so
                    // a read error answered Skip or Cancel on an AES-encrypted file was lost: the partly
                    // read file was stored as complete (a Move then deleted its source), and Cancel went
                    // on with the operation.
                    if (!errorID)
                    {
                        if (Write(TempFile, mac, macLen, NULL))
                            errorID = IDS_NODISPLAY;
                        else
                            file.CompSize += macLen;
                    }
                }
            }
            next->CompSize = file.CompSize;
            // feature 113: what was not read yet (progress after a Skip) - SourFile is freed by CloseCFile;
            // the IDS_SKIP branch below used to read it after that
            if (SourFile->Size > SourFile->FilePointer)
            {
                QWORD rest = SourFile->Size - SourFile->FilePointer;
                skipRest = rest > 0x7FFFFFFF ? 0x7FFFFFFF : (int)rest;
            }
            CloseCFile(SourFile);
            SourFile = NULL;
        }
        if (!errorID && !UserBreak)
        {
            if (file.Flag & GPF_DATADESCR)
            {
                errorID = WriteDataDecriptor(&file);
                writePos = TempFile->FilePointer;
            }
            else
            {
                writePos = TempFile->FilePointer;
                TempFile->FilePointer = file.LocHeaderOffs;
                errorID = WriteLocalHeader(&file, buffer);
            }
        }
        else
            switch (errorID)
            {
            case IDS_SKIP:
                next->Action = AF_NOADD;
                UserBreak = !Salamander->ProgressAddSize(skipRest, TRUE);
                // feature 113: the member it was to replace stays (temporary-copy mode: copied back at
                // writePos, over what was written of this file)
                errorID = RestoreReplaced(next, &writePos);
                break;
            case IDS_BADPACKLEVEL:
                Fatal = true;
            }
        free(file.Name);
        file.Name = NULL;
        UserBreak = !Salamander->ProgressAddSize(1, TRUE);
    }
    if (!errorID && !UserBreak)
        /*EONewCentrDir.*/ NewCentrDirOffs = writePos;
    free(buffer);
    delete defObj;
    return errorID;
}

// feature 113: temporary-copy mode. 'owner' was not stored (its source could not be opened or read
// and the answer was Skip / Skip all), but DeleteFiles has already left the members it was to replace
// out of the new archive. Each of them is copied back from the original archive - untouched until the
// operation ends - to *writePos: its local header, data and data descriptor byte for byte
// (SalZipMemberSpan, the count DeleteFiles left out; an encrypted member stays as it is), and its
// central directory record byte for byte with the new offset (SalZipRelocateCentralRecord) appended
// to NewCentrDir. Any failure is an error of the whole operation: the new archive is then discarded
// and the original stays - never a member lost silently.
int CZipPack::RestoreReplaced(CAddInfo* owner, __UINT64* writePos)
{
    CALL_STACK_MESSAGE1("CZipPack::RestoreReplaced(, )");
    if (!ReplacedDeletedFirst || owner->Replaced == 0 || UserBreak)
        return 0; // nothing was left out for it (or the operation is being cancelled - all is discarded)

    char* buffer = NULL;
    unsigned char* moved = NULL;
    int errorID = 0;
    int i;
    for (i = 0; i < Replacements.Count && !errorID; i++)
    {
        CReplacedMember* rm = Replacements[i];
        if (rm->Owner != owner || rm->Member == NULL)
            continue;
        CFileInfo* member = rm->Member;
        if (buffer == NULL && (buffer = (char*)malloc(DECOMPRESS_INBUFFER_SIZE)) == NULL)
        {
            errorID = IDS_LOWMEM;
            break;
        }
        // the member's size in the original archive, counted as DeleteFiles counted it
        CLocalFileHeader localHeader;
        unsigned bytesRead;
        ZipFile->FilePointer = member->LocHeaderOffs;
        int ret = Read(ZipFile, &localHeader, sizeof(CLocalFileHeader), &bytesRead, NULL);
        if (ret || bytesRead != sizeof(CLocalFileHeader) || localHeader.Signature != SIG_LOCALFH)
        {
            errorID = ret ? IDS_NODISPLAY : IDS_ERRFORMAT;
            break;
        }
        QWORD span = SalZipMemberSpan(localHeader.NameLen, localHeader.ExtraLen, member->CompSize, member->Flag,
                                      member->Size, member->LocHeaderOffs);
        // its central record at the new place (at most SALZIP_RELOCATE_GROWTH bytes longer)
        size_t cap = (size_t)rm->CentralLen + SALZIP_RELOCATE_GROWTH;
        unsigned char* grownMoved = (unsigned char*)realloc(moved, cap);
        if (grownMoved == NULL)
        {
            errorID = IDS_LOWMEM;
            break;
        }
        moved = grownMoved;
        size_t movedLen = SalZipRelocateCentralRecord(rm->Central, rm->CentralLen, *writePos, moved, cap);
        if (movedLen == 0)
        {
            errorID = IDS_ERRFORMAT; // its record cannot take the new offset - the operation is not done
            break;
        }
        char* grownDir = (char*)realloc(NewCentrDir, (size_t)NewCentrDirSize + movedLen);
        if (grownDir == NULL)
        {
            errorID = IDS_LOWMEM;
            break;
        }
        NewCentrDir = grownDir;
        Salamander->ProgressSetTotalSize(CQuadWord().SetUI64(span), ProgressTotalSize);
        errorID = MoveData(*writePos, member->LocHeaderOffs, span, buffer); // original -> new archive
        if (!errorID && UserBreak)
            errorID = IDS_NODISPLAY; // copied only in part: the new archive is discarded
        if (errorID)
            break;
        memcpy(NewCentrDir + NewCentrDirSize, moved, movedLen);
        NewCentrDirSize += movedLen;
        EONewCentrDir.TotalEntries++;
        EONewCentrDir.DiskTotalEntries++;
        EONewCentrDir.TotalEntries64++; // feature 165
        EONewCentrDir.DiskTotalEntries64++;
        *writePos += span;
        rm->Member = NULL; // put back
    }
    if (buffer != NULL)
        free(buffer);
    if (moved != NULL)
        free(moved);
    return errorID;
}

// feature 113: in-place mode, after PackFiles succeeded. The replaced members are still in the
// archive (before the added files); those whose replacing file was stored are deleted now - the
// compaction moves the added files down too (UpdateAddedOffsets) - and those whose file was not
// stored simply stay. The compaction is not interrupted by Cancel: every added file is stored, and
// stopping half-way would leave old members beside their replacements.
int CZipPack::DeleteReplacedAfterPack()
{
    CALL_STACK_MESSAGE1("CZipPack::DeleteReplacedAfterPack()");
    int i;
    for (i = 0; i < DelFiles.Count; i++)
        DelFiles[i]->InternalFlags &= ~IF_KEEP_MEMBER; // MatchFiles copies InternalFlags uninitialized
    for (i = 0; i < Replacements.Count; i++)
    {
        CReplacedMember* rm = Replacements[i];
        if (rm->Member != NULL && rm->Owner->Action != AF_ADD && rm->Owner->Action != AF_OVERWRITE)
            rm->Member->InternalFlags |= IF_KEEP_MEMBER;
    }
    for (i = 0; i < Replacements.Count; i++)
    {
        CReplacedMember* rm = Replacements[i];
        if (rm->Member != NULL && (rm->Member->InternalFlags & IF_KEEP_MEMBER))
            rm->Member = NULL; // dropped from DelFiles below
    }
    for (i = DelFiles.Count - 1; i >= 0; i--) // backwards: Delete moves the last entry into the hole
    {
        if (DelFiles[i]->InternalFlags & IF_KEEP_MEMBER)
            DelFiles.Delete(i);
    }
    if (DelFiles.Count == 0)
        return 0; // no replacing file was stored: the archive keeps every member
    QuickSortHeaders(0, DelFiles.Count - 1, DelFiles);

    // The compaction READS what PackFiles wrote through the same CFile (TempFile == ZipFile here):
    // Read goes to the handle, so the output buffer (at least the last file's local header) must be
    // on disk first, and CFile::Size is the size at opening (Write never changes it) - Read refuses
    // anything beyond it ("end of file").
    if (Flush(TempFile, TempFile->OutputBuffer, TempFile->BufferPosition, NULL))
        return IDS_NODISPLAY;
    TempFile->BufferPosition = 0;
    if (ZipFile->Size < NewCentrDirOffs)
        ZipFile->Size = NewCentrDirOffs;

    Salamander->ProgressEnableCancel(FALSE);
    DeleteAfterPack = true;
    int deleted;
    int errorID = DeleteFiles(&deleted, NewCentrDirOffs); // NewCentrDirOffs: the end of the added files (PackFiles)
    DeleteAfterPack = false;
    UserBreak = false; // a cancel pressed now came too late: everything is stored
    return errorID;
}

int CZipPack::FinishPack(int reason)
{
    CALL_STACK_MESSAGE1("CZipPack::FinishPack()");
    CFileInfo file;
    CAddInfo* next;
    char* buffer;
    int errorID = 0;
    int i;
    BOOL first = TRUE;

    if (!(Options.Action & PA_MULTIVOL))
        errorID = WriteCentrDir();
    if (!errorID)
    {
        if (!UserBreak)
        {
            buffer = (char*)malloc(MAX_HEADER_SIZE);
            if (!buffer)
                return IDS_LOWMEM;
            for (i = 0; i < AddFiles.Count; i++)
            {
                next = AddFiles[i];
                if (next->Action != AF_ADD && next->Action != AF_OVERWRITE)
                    continue;
                file.NameLen = next->NameLen - SourceLen + RootLen - (RootLen ? 0 : 1);
                file.Name = (char*)malloc(file.NameLen + 1);
                if (!file.Name)
                {
                    errorID = IDS_LOWMEM;
                    break;
                }
                if (RootLen)
                {
                    strcpy(file.Name, ZipRoot);
                    *(file.Name + RootLen) = '\\';
                }
                strcpy(file.Name + RootLen + (RootLen ? 1 : 0), next->Name + SourceLen + 1);
                file.FileAttr = next->FileAttr;
                file.LastWrite = next->LastWrite;
                file.IsDir = next->IsDir;
                file.Flag = next->Flag;
                file.InterAttr = next->InterAttr;
                file.Method = next->Method;
                file.Crc = next->Crc;
                file.CompSize = next->CompSize;
                file.Size = next->Size.Value;
                file.StartDisk = next->StartDisk;
                file.InternalFlags = next->InternalFlags;
                file.LocHeaderOffs = next->LocHeaderOffs;
                if ((Options.Action & (PA_SELFEXTRACT | PA_MULTIVOL)) == PA_SELFEXTRACT)
                    file.LocHeaderOffs -= ArchiveDataOffs;
                errorID = WriteCentralHeader(&file, buffer, first, reason);
                first = false;
                free(file.Name);
                file.Name = NULL;
                if (errorID)
                    break;
                if ((reason == FPR_NORMAL || reason == FPR_SFXEND) && Config.TimeToNewestFile && !file.IsDir &&
                    (file.LastWrite.dwHighDateTime > NewestFileTime.dwHighDateTime ||
                     file.LastWrite.dwHighDateTime == NewestFileTime.dwHighDateTime &&
                         file.LastWrite.dwLowDateTime > NewestFileTime.dwLowDateTime))
                {
                    NewestFileTime = file.LastWrite;
                }
            }
            free(buffer);
        }
        if (errorID)
            return errorID;
        if (reason == FPR_SFXRESERVE || reason == FPR_WRITE)
            return 0;
        if ((Options.Action & (PA_SELFEXTRACT | PA_MULTIVOL)) == PA_SELFEXTRACT)
        {
            /*
      CSelfExtrHeader header;
      header.Signature = SELFEXTR_SIG;
      header.HeaderSize = ArchiveDataOffs - ArchiveHeaderOffs;
      header.Flags = Options.SfxSettings.Flags;
      header.EOCentrDirOffs = TempFile->FilePointer - ArchiveDataOffs;
      header.ArchiveSize = header.EOCentrDirOffs + sizeof(CEOCentrDirRecord);
      header.CommandLen = lstrlen(Options.SfxSettings.Command);
      if (header.CommandLen) header.CommandLen++;
      header.TextLen = lstrlen(Options.SfxSettings.Text) + 1;
      //if (header.TextLen) header.QuestionLen++;
      header.TitleLen = lstrlen(Options.SfxSettings.Title) + 1;
      header.SubDirLen = lstrlen(Options.SfxSettings.SubDir) + 1;
      header.AboutLen = lstrlen(Options.About) + 1;
      header.ExtractBtnTextLen = lstrlen(Options.SfxSettings.ExtractBtnText) + 1;
      header.ArchiveNameLen = 1;
      TempFile->FilePointer = ArchiveHeaderOffs;
      if (Write(TempFile, &header, sizeof(CSelfExtrHeader), NULL)) return IDS_NODISPLAY;
      if (header.CommandLen &&
          Write(TempFile, Options.SfxSettings.Command, header.CommandLen, NULL)) return IDS_NODISPLAY;
      if (Write(TempFile, Options.SfxSettings.Text, header.TextLen, NULL)) return IDS_NODISPLAY;
      if (Write(TempFile, Options.SfxSettings.Title, header.TitleLen, NULL)) return IDS_NODISPLAY;
      if (Write(TempFile, Options.SfxSettings.SubDir, header.SubDirLen, NULL)) return IDS_NODISPLAY;
      if (Write(TempFile, Options.About, header.AboutLen, NULL)) return IDS_NODISPLAY;
      if (Write(TempFile, Options.SfxSettings.ExtractBtnText, header.ExtractBtnTextLen, NULL)) return IDS_NODISPLAY;
      if (Write(TempFile, "", header.ArchiveNameLen, NULL)) return IDS_NODISPLAY;
      */
            QWORD offs = TempFile->FilePointer - ArchiveDataOffs;
            if (!WriteSFXHeader("", offs, (unsigned)(offs + sizeof(CEOCentrDirRecord))))
                return IDS_NODISPLAY;
            TempFile->FilePointer = ArchiveDataOffs + offs;
            /*EONewCentrDir.*/ NewCentrDirOffs -= ArchiveDataOffs;
        }
        errorID = WriteEOCentrDirRecord();
        if (!errorID)
        {
            if (!Flush(TempFile, TempFile->OutputBuffer, TempFile->BufferPosition, NULL))
            {
                SetEndOfFile(TempFile->File);
            }
            else
                errorID = IDS_NODISPLAY;
        }
    }
    return errorID;
}

int CZipPack::GetDirInfo(const char* name, DWORD* attr, FILETIME* lastWrite)
{
    CALL_STACK_MESSAGE2("CZipPack::GetDirInfo(%s, , )", name);
    WIN32_FIND_DATAW data;
    HANDLE search;
    int ret;

    while (1)
    {
        search = FindFirstFileU8(name, &data);
        if (search == INVALID_HANDLE_VALUE)
        {
            ret = ProcessError(IDS_ERRACCESDIR, GetLastError(), name, 0, &SkipAllIOErrors);
            if (ret != ERR_RETRY)
                return ret;
        }
        else
        {
            *attr = data.dwFileAttributes;
            *lastWrite = data.ftLastWriteTime;
            FindClose(search);
            return 0;
        }
    }
}

int CZipPack::IsDirectoryEmpty(const char* name)
{
    CALL_STACK_MESSAGE2("CZipPack::IsDirectoryEmpty(%s)", name);
    int len;
    HANDLE search;
    WIN32_FIND_DATAW data;
    int lastError;
    BOOL ret;

    len = lstrlen(name);
    char* buf = (char*)malloc(len + 5); // full path (UTF-8) -> heap
    if (buf == NULL)
        return 1; //like an empty directory
    memcpy(buf, name, len);
    lstrcpy(buf + len, "\\*.*");
    search = FindFirstFileU8(buf, &data);
    free(buf);
    if (search == INVALID_HANDLE_VALUE)
    {
        ProcessError(IDS_ERRACCESDIR, GetLastError(), name, PE_NORETRY | PE_NOSKIP, NULL);
        return 1; //like an empty directory
    }
    ret = TRUE;
    do
    {
        if (data.cFileName[0] != 0 && wcscmp(data.cFileName, L".") && wcscmp(data.cFileName, L".."))
        {
            ret = FALSE;
            break;
        }
    } while (FindNextFileW(search, &data));
    if (ret) // treat any error as if directory is empty
    {
        lastError = GetLastError();
        if (lastError != ERROR_NO_MORE_FILES)
            ProcessError(IDS_ERRACCESDIR, lastError, name, PE_NORETRY | PE_NOSKIP, NULL);
    }
    FindClose(search);
    return ret;
}

int CZipPack::InsertDir(char* dir, TIndirectArray2<TIndirectArray2_char_>& table)
{
    CALL_STACK_MESSAGE1("CZipPack::InsertDir( , )");
    int level;
    const char* sour;

    level = 0;
    sour = dir + SourceLen + 1;
    while (*sour)
    {
        if (*sour == '\\')
            level++;
        sour++;
    }
    if (level + 1 > table.Count)
    {
        //increase table size
        int i = level + 1 - table.Count;
        TIndirectArray2<char>* temp;

        while (i)
        {
            temp = new TIndirectArray2<char>(16, FALSE);
            if (!temp)
                return IDS_LOWMEM;
            if (!table.Add(temp))
                return IDS_LOWMEM;
            i--;
        }
    }
    if (!table[level]->Add(dir))
        return IDS_LOWMEM;
    return 0;
}

int CZipPack::CleanUpSource()
{
    CALL_STACK_MESSAGE1("CZipPack::CleanUpSource()");
    CAddInfo* next;
    TIndirectArray2<TIndirectArray2_char_> table(8);
    int l; //directory level
    int i;
    int errorID = 0;

    //delete files
    for (i = 0; i < AddFiles.Count; i++)
    {
        next = AddFiles[i];
        if (next->Action != AF_ADD && next->Action != AF_OVERWRITE || next->IsDir)
            continue;
        SalamanderGeneral->ClearReadOnlyAttr(next->Name);
        DeleteFileU8(next->Name);
    }
    //remove directories
    //sort directories by level
    for (i = 0; i < AddFiles.Count; i++)
    {
        next = AddFiles[i];
        if (!next->IsDir || next->Action == AF_NOADD)
            continue;
        errorID = InsertDir(next->Name, table);
        if (errorID)
            return errorID;
    }
    if (!errorID)
    {
        l = table.Count;
        while (l)
        {
            l--;
            for (i = 0; i < table[l]->Count; i++)
            {
                SalamanderGeneral->ClearReadOnlyAttr((*table[l])[i]);
                if (!RemoveDirectoryU8((*table[l])[i]))
                    TRACE_I("error on RemoveDirectory " << GetLastError());
            }
        }
    }
    return 0;
}
/*
int CZipPack::LoadExPackOptions(unsigned flags)
{
  CALL_STACK_MESSAGE1("CZipPack::LoadExPackOptions(unsigned flags)");

  if (!LoadDefaults()) return IDS_NODISPLAY;
  if (Config.ShowExOptions)
  {
    CPackDialog dlg(SalamanderGeneral->GetMainWindowHWND(), this, &Config, &Options,
                    ZipName, flags);
    if (dlg.Proceed() == IDOK) ::Config = Config;
    else return ErrorID = IDS_NODISPLAY;
  }
  if (Options.SfxSettings.Flags & SE_AUTO) Options.SfxSettings.Flags |= SE_NOTALLOWCHANGE;
  if (Options.Action & PA_SELFEXTRACT)
  {
    LastUsedSfxSet.Settings = Options.SfxSettings;
    // this name is only needed internally (it is checked for "" somewhere else)
    lstrcpy(LastUsedSfxSet.Name,  "Last Used");
  }
  return 0;
}
*/
int CZipPack::Store(__UINT64* size)
{
    CALL_STACK_MESSAGE1("CZipPack::Store()");

    char* buffer = (char*)malloc(DECOMPRESS_INBUFFER_SIZE);
    //unsigned  left = SourFile->Size;
    unsigned read = 1;
    int error = 0;
    int ret;

    if (!buffer)
        return IDS_LOWMEM;
    *size = 0;
    while (read)
    {
        ret = Read(SourFile, buffer, DECOMPRESS_INBUFFER_SIZE, &read, &SkipAllIOErrors);
        if (ret)
        {
            if (ret == ERR_SKIP)
                error = IDS_SKIP;
            else
                error = IDS_NODISPLAY;
            break;
        }
        if (read)
        {
            Crc = SalamanderGeneral->UpdateCrc32(buffer, read, Crc);
            if (Write(TempFile, buffer, read, NULL))
            {
                error = IDS_NODISPLAY;
                break;
            }
            *size += read;
            if (!Salamander->ProgressAddSize(read, TRUE))
            {
                error = IDS_USERBREAK;
                break;
            }
        }
    }
    free(buffer);
    return error;
}

int CZipPack::CreateNextFile(bool firstSfxDisk)
{
    CALL_STACK_MESSAGE2("CZipPack::CreateNextFile(%d)", firstSfxDisk);

    char buf[128];
    bool overwrite = false;
    int error = 0;
    CQuadWord freesp;
    int lastErr;
    const char* text;
    int flags;
    bool retry;
    char* zipPath;
    char* dummy;
    bool testSpace = true;

    MakeFileName(DiskNum + 1, Options.SeqNames, ZipName, TempName,
                 Config.WinZipNames && !(Options.Action & PA_SELFEXTRACT));
    TempNameOurs = false; // feature 106: not until this operation creates it
    if (SeccondPass)
    {
        switch (CreateCFile(&TempFile, TempName, GENERIC_WRITE, FILE_SHARE_READ,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, PE_NOSKIP, NULL,
                            false, false))
        {
        case 0:
            // feature 106 (review N3): opened by name on the disk now in the drive - it may be another
            // disk with the user's file of that name; a failure never deletes it (TempNameOurs stays false)
            return 0;
        case ERR_LOWMEM:
            return IDS_LOWMEM;
        default:
            return IDS_NODISPLAY;
        }
    }
    char* pathBuf = (char*)malloc(U8_MAX_PATH); // full path (UTF-8) -> heap
    if (pathBuf == NULL)
        return IDS_LOWMEM;
    if ((TempFile = (CFile*)malloc(sizeof(CFile))) == NULL ||
        (TempFile->FileName = (char*)malloc(lstrlen(TempName) + 1)) == NULL ||
        (TempFile->OutputBuffer = (char*)malloc(OUTPUT_BUFFER_SIZE)) == NULL)
    {
        if (TempFile)
        {
            if (TempFile->FileName)
                free(TempFile->FileName);
            if (TempFile->OutputBuffer)
                free(TempFile->OutputBuffer);
            free(TempFile);
            TempFile = NULL;
        }
        free(pathBuf);
        return IDS_LOWMEM;
    }
    TempFile->InputBuffer = NULL;
    zipPath = pathBuf;
    SplitPath(&zipPath, &dummy, ZipName);
    do
    {
        retry = false;
        if (!SalamanderGeneral->CheckAndCreateDirectory(zipPath, NULL, TRUE, buf, 128))
        {
            switch (ProcessError(IDS_ERRCREATEDIR, 0, zipPath, PE_NOSKIP, NULL, buf))
            {
            case ERR_RETRY:
                retry = true;
                break;
            case ERR_CANCEL:
                error = IDS_NODISPLAY;
            }
        }
        else
        {
#pragma warning(suppress : 4995) // code-page call: the plug-in interface's own GetDiskFreeSpace (a UTF-8 path), renamed by the SDK macro - not the Windows function
            SalamanderGeneral->GetDiskFreeSpace(&freesp, zipPath, NULL);
            if (freesp == CQuadWord(-1, -1))
            {
                switch (ProcessError(IDS_ERRGETDISKFREESP, 0, zipPath, PE_NOSKIP, NULL))
                {
                case ERR_RETRY:
                    retry = true;
                    break;
                case ERR_CANCEL:
                    error = IDS_NODISPLAY;
                }
            }
            else
            {
                flags = 0;
                text = NULL;
                if (freesp < CQuadWord(MIN_VOLSIZE, 0))
                {
                    text = LoadStrU8(IDS_TOOLOWSPACE);
                    flags |= LSD_NOIGNORE;
                }
                else
                {
                    if (Options.VolumeSize == -1)
                    {
                        if (freesp < CQuadWord(0xFFFFFFFF, 0))
                            DiskSize = freesp.Value;
                        else
                            DiskSize = 0xFFFFFFFF;
                        if (freesp < CQuadWord(SMALL_VOLSIZE, 0) && !firstSfxDisk && testSpace)
                        {
                            text = LoadStrU8(IDS_LOWSPACE2);
                        }
                    }
                    else
                    {
                        DiskSize = Options.VolumeSize;
                        if (firstSfxDisk)
                        {
                            // for the case of non-removable disks; removable ones are handled above
                            if (ArchiveDataOffs + MIN_VOLSIZE <= (QWORD)Options.VolumeSize)
                            {
                                DiskSize -= ArchiveDataOffs;
                            }
                            if (Removable)
                                firstSfxDisk = false;
                        }
                        if ((freesp.Value < DiskSize) && testSpace)
                        {
                            text = LoadStrU8(IDS_LOWSPACE);
                        }
                    }
                }
                testSpace = true;
                if (((flags & LSD_NOIGNORE) || !IgnoreAllFreeSp) && text)
                {
                    switch (LowDiskSpaceDialog(SalamanderGeneral->GetMsgBoxParent(), text, zipPath, freesp.Value,
                                               Options.VolumeSize, flags))
                    {
                    case IDC_ALL:
                        IgnoreAllFreeSp = true;
                    case IDC_IGNORE:
                        testSpace = false;
                        break;
                    case IDC_RETRY:
                        retry = true;
                        break;
                    case IDCANCEL:
                    default:
                        error = IDS_NODISPLAY;
                    }
                }
                if (!error && !retry)
                {
                    if (OverwriteAll)
                        overwrite = true;
                    // feature 106: a volume is never written over one of the files being packed
                    // (any spelling - the file system's identity decides); refused before the
                    // overwrite question, and the file is left as it is
                    if (overwrite && IsPackedSource(TempName))
                    {
                        error = RefusePackedSource(TempName);
                        break;
                    }
                    TempFile->File = CreateFileU8(TempName, GENERIC_WRITE, /*FILE_SHARE_READ*/ NULL, NULL,
                                                  overwrite ? CREATE_ALWAYS : CREATE_NEW,
                                                  FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, NULL);
                    if (TempFile->File != INVALID_HANDLE_VALUE)
                    {
                        // feature 119: recorded with its identity (read from this handle), so that a
                        // failure deletes it later only if its name still holds this very file
                        if (CreatedVolumes != NULL)
                        {
                            CSalFileIdentity id;
                            if (!SalFileIdentityFromHandle(TempFile->File, &id))
                            { // code review SF1: read by name at once (a FILE_READ_ATTRIBUTES open ignores
                                // our share mode 0); still nothing -> Valid FALSE: never deleted later
                                WCHAR* w = SplU8ToWExtAlloc(TempName);
                                if (w == NULL || !SalGetFileIdentityW(w, TRUE, &id))
                                    SalFileIdentityClear(&id);
                                if (w != NULL)
                                    free(w);
                            }
                            if (!CreatedVolumes->Add(TempName, id))
                            {
                                CloseHandle(TempFile->File); // low memory: not kept unrecorded
                                DeleteFileU8(TempName);      // created here (or overwritten as confirmed)
                                error = IDS_LOWMEM;
                                break;
                            }
                        }
                        lstrcpy(TempFile->FileName, TempName);
                        TempFile->FilePointer = 0;
                        TempFile->Flags = PE_NOSKIP;
                        TempFile->RealFilePointer = 0;
                        TempFile->BufferPosition = 0;
                        TempNameOurs = true; // feature 106: created (or overwritten as confirmed) here
                        free(pathBuf);
                        return 0; //success
                    }
                    overwrite = false;
                    lastErr = GetLastError();
                    if ((lastErr == ERROR_FILE_EXISTS || lastErr == ERROR_ALREADY_EXISTS) && IsPackedSource(TempName))
                    {
                        error = RefusePackedSource(TempName); // feature 106: see above
                    }
                    else if (lastErr == ERROR_FILE_EXISTS || lastErr == ERROR_ALREADY_EXISTS)
                    {
                        CFile* file;
                        int ret;

                        ret = CreateCFile(&file, TempName, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, OPEN_EXISTING, 0, PE_NOSKIP, &SkipAllIOErrors,
                                          false, false);
                        switch (ret)
                        {
                        case ERR_NOERROR:
                        {
                            char attr[101];
                            FILETIME ft;

                            GetFileTime(file->File, NULL, NULL, &ft);
                            GetInfo(attr, &ft, file->Size);
                            switch (OverwriteDialog(SalamanderGeneral->GetMsgBoxParent(), TempName, attr))
                            {
                            case IDC_ALL:
                                OverwriteAll = true;
                            case IDC_YES:
                                overwrite = true;
                            case IDC_RETRY:
                                retry = true;
                                break;
                            case IDCANCEL:
                            default:
                                error = IDS_NODISPLAY;
                            }
                            CloseCFile(file);
                            break;
                        }

                        case ERR_CANCEL:
                            retry = true;
                            break;
                        case ERR_LOWMEM:
                            error = IDS_LOWMEM;
                        }
                    }
                    else
                    {
                        switch (ProcessError(IDS_ERRCREATE, lastErr, zipPath, PE_NOSKIP, NULL))
                        {
                        case ERR_RETRY:
                            retry = true;
                            break;
                        case ERR_CANCEL:
                            error = IDS_NODISPLAY;
                        }
                    }
                }
            }
        }
    } while (retry);
    free(pathBuf);
    free(TempFile->FileName);
    free(TempFile->OutputBuffer);
    free(TempFile);
    TempFile = NULL;
    return error;
}

// Feature 106: TRUE when the existing file 'nameU8' - an output this operation is about to write
// (a volume of a multi-volume archive, the self-extractor) - is one of the files it packs
// (AddFiles), under any spelling: the 8.3 name, \\localhost\C$, another case, a hard link. Writing
// over it would truncate a source before or after it is read (and a Move would then delete the
// archive's own volume). The file system's identity decides (SalPackOutputIsSource,
// salsamefile.h). Every listed file is compared: the listed size is no filter - NTFS updates the
// size of a directory entry only for the name a write went through, so a hard-linked source can be
// listed with a stale size (review SF-1, reproduced), and a symbolic link may be listed with 0.
// The check runs only when an output file already exists.
BOOL CZipPack::IsPackedSource(const char* nameU8)
{
    CALL_STACK_MESSAGE2("CZipPack::IsPackedSource(%s)", nameU8);
    WCHAR* w = SplU8ToWExtAlloc(nameU8);
    if (w == NULL)
        return FALSE;
    CSalFileIdentity out;
    BOOL exists = SalGetFileIdentityW(w, FALSE, &out);
    free(w);
    if (!exists)
        return FALSE; // nothing there to write over
    for (int i = 0; i < AddFiles.Count; i++)
    {
        CAddInfo* src = AddFiles[i];
        if (src->IsDir)
            continue;
        WCHAR* ws = SplU8ToWExtAlloc(src->Name);
        if (ws == NULL)
            continue;
        CSalFileIdentity id;
        BOOL got = SalGetFileIdentityW(ws, FALSE, &id);
        free(ws);
        if (got && SalPackOutputIsSource(out, id))
            return TRUE;
    }
    return FALSE;
}

int CZipPack::RefusePackedSource(const char* nameU8)
{
    CALL_STACK_MESSAGE2("CZipPack::RefusePackedSource(%s)", nameU8);
    ProcessError(IDS_PACKEDSOURCE, 0, nameU8, PE_NORETRY | PE_NOSKIP, NULL);
    return IDS_NODISPLAY;
}

int CZipPack::MatchAll()
{
    CALL_STACK_MESSAGE1("CZipPack::MatchAll()");
    CAddInfo* next;
    int j;

    AddTotalSize = CQuadWord(0, 0);
    NothingToDo = true;
    for (j = 0; j < AddFiles.Count; j++)
    {
        next = AddFiles[j];
        AddTotalSize += next->Size;
        NothingToDo = false;
    }
    ProgressTotalSize = AddTotalSize + CQuadWord(AddFiles.Count, 0);
    return 0;
}

int CZipPack::NextDisk()
{
    CALL_STACK_MESSAGE1("CZipPack::NextDisk()");
    char buf[500];
    INT_PTR i;

    if (TempFile)
    {
        //    SetEndOfFile(TempFile->File);
        if (Flush(TempFile, TempFile->OutputBuffer, TempFile->BufferPosition, NULL))
        {
            return IDS_NODISPLAY;
        }
        NoteVolumeSize(); // feature 119
        CloseCFile(TempFile);
        TempFile = NULL;
    }
    // feature 119 (code review SF2): the closed volume is complete; on removable media the next disk
    // goes in now and TempName would name a file on THAT disk - a Cancel below must not delete it
    TempNameOurs = false;
    DiskNum++;
    if (Removable)
    {
        if (SeccondPass)
            sprintf(buf, LoadStrU8(IDS_CHDISKTEXT3), DiskNum + 1);
        else
            sprintf(buf, LoadStrU8(IDS_CHDISKTEXT), DiskNum, DiskNum + 1);
        i = ChangeDiskDialog(SalamanderGeneral->GetMsgBoxParent(), buf);
    }
    else
    {
        i = IDOK;
    }
    if (i == IDOK)
    {
        if (CreateNextFile())
        {
            return IDS_NODISPLAY;
        }
    }
    else
    {
        return IDS_NODISPLAY;
    }
    return 0;
}

int CZipPack::WriteSfxExecutable(const char* sfxFile, const char* sfxPackage, BOOL preview, int progressMode)
{
    CALL_STACK_MESSAGE5("CZipPack::WriteSfxExecutable(%s, %s, %d, %d)", sfxFile,
                        sfxPackage, preview, progressMode);
    CFile* sfx;
    char* buffer;
    int ret;
    unsigned int read;
    unsigned size;
    CSfxFileHeader sfxHead;

    //copy exetutable
    char package[U8_MAX_NAME + MAX_PATH]; // UTF-8 path in the plugin's directory
    GetModuleFileNameU8(DLLInstance, package, (DWORD)sizeof(package));
    SalamanderGeneral->CutDirectory(package);
    SalamanderGeneral->SalPathAppend(package, "sfx", (int)sizeof(package));
    SalamanderGeneral->SalPathAppend(package, sfxPackage, (int)sizeof(package));
    ret = CreateCFile(&sfx, package, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING,
                      FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, PE_NOSKIP, NULL,
                      false, false);
    if (ret)
    {
        if (ret == ERR_LOWMEM)
            return ErrorID = IDS_LOWMEM;
        else
            return ErrorID = IDS_NODISPLAY;
    }
    ret = Read(sfx, &sfxHead, sizeof(CSfxFileHeader), &read, NULL);
    if (ret || read != sizeof(CSfxFileHeader) ||
        sfxHead.Signature != SFX_SIGNATURE ||
        sfxHead.CompatibleVersion != SFX_SUPPORTEDVERSION ||
        sfxHead.HeaderCRC != SalamanderGeneral->UpdateCrc32(&sfxHead, sizeof(CSfxFileHeader) - sizeof(DWORD), INIT_CRC))
    {
        CloseCFile(sfx);
        if (ret)
            ErrorID = IDS_NODISPLAY;
        else
        {
            if (sfxHead.CompatibleVersion != SFX_SUPPORTEDVERSION)
                ErrorID = IDS_BADSFXVER2;
            else
                ErrorID = IDS_CORRUPTSFX;
        }
        return ErrorID;
    }
    BOOL bigSfx = !preview && (Options.Encrypt || Options.Action & PA_MULTIVOL ||
                               Options.SfxSettings.Flags & SE_REMOVEAFTER && *Options.SfxSettings.WaitFor);
    if (bigSfx)
    {
        size = sfxHead.BigSfxSize;
        sfx->FilePointer = sfxHead.BigSfxOffset;
    }
    else
    {
        size = sfxHead.SmallSfxSize;
        sfx->FilePointer = sfxHead.SmallSfxOffset;
    }
    if (!preview && !(Options.Action & PA_MULTIVOL))
    {
        ProgressTotalSize += CQuadWord(size, 0);
        Salamander->ProgressDialogAddText(LoadStrU8(IDS_WRITINGEXE), FALSE);
        if (progressMode == 1)
        {
            Salamander->ProgressSetTotalSize(ProgressTotalSize, CQuadWord(-1, -1));
        }
        else
        {
            Salamander->ProgressSetTotalSize(CQuadWord(size, 0), ProgressTotalSize);
        }
    }
    buffer = (char*)malloc(size);
    char* buffer2 = (char*)malloc(64 * 1024);
    if (!buffer || !buffer2)
    {
        if (buffer)
            free(buffer);
        CloseCFile(sfx);
        return IDS_LOWMEM;
    }
    ret = Read(sfx, buffer, size, &read, NULL);
    if (ret || read != size)
    {
        if (ret)
            ErrorID = IDS_NODISPLAY;
        else
        {
            if (ret)
                ErrorID = IDS_NODISPLAY;
            else
                ErrorID = IDS_CORRUPTSFX;
        }
    }
    else
    {
        int ucsize = 64 * 1024;
        ErrorID = InflateBuffer(buffer, size, buffer2, &ucsize);
        if (ErrorID)
        {
            if (ErrorID == IDS_CORRUPTSFX2)
                ErrorID = IDS_CORRUPTSFX;
        }
        else
        {
            __UINT32 crc = SalamanderGeneral->UpdateCrc32(buffer2, ucsize, INIT_CRC);
            if (crc != (bigSfx ? sfxHead.BigSfxCRC : sfxHead.SmallSfxCRC))
                ErrorID = IDS_CORRUPTSFX;
            else
            {
                if (Write(TempFile, buffer2, ucsize, NULL))
                {
                    ErrorID = IDS_NODISPLAY;
                }
                else
                {
                    if (!preview && !(Options.Action & PA_MULTIVOL))
                    {
                        if (!Salamander->ProgressAddSize(size, TRUE))
                        {
                            UserBreak = true;
                            Salamander->ProgressDialogAddText(LoadStrU8(IDS_CANCELING), FALSE);
                            Salamander->ProgressEnableCancel(FALSE);
                        }
                    }
                }
            }
        }
    }
    free(buffer);
    free(buffer2);
    CloseCFile(sfx);
    if (ErrorID)
        return ErrorID;
    if (Flush(TempFile, TempFile->OutputBuffer, TempFile->BufferPosition, NULL))
    {
        return IDS_NODISPLAY;
    }

    if (preview)
        return 0;

    CloseCFile(TempFile);
    TempFile = NULL;

    // load appropriate manifest
    DWORD manifestSize;
    void* manifest = LoadRCData((Options.SfxSettings.Flags & SE_REQUIRESADMIN)
                                    ? ID_SFX_MANIFEST_ADMIN
                                    : ID_SFX_MANIFEST_REGULAR,
                                manifestSize);
    if (!manifest)
        return ErrorID = IDS_ERROR; // this should never happen

    //change icon
    if (!ChangeSfxIconAndAddManifest(sfxFile, Options.Icons, Options.IconsCount,
                                     manifest, manifestSize))
        return ErrorID = IDS_ERRADDICON;

    ret = CreateCFile(&TempFile, sfxFile, GENERIC_WRITE, FILE_SHARE_READ,
                      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, PE_NOSKIP, NULL,
                      false, false);
    if (ret)
    {
        if (ret == ERR_LOWMEM)
            return ErrorID = IDS_LOWMEM;
        else
            return ErrorID = IDS_NODISPLAY;
    }
    TempFile->FilePointer = TempFile->Size;

    //compute data offset
    ArchiveHeaderOffs = (unsigned)TempFile->Size;
    ArchiveDataOffs = ArchiveHeaderOffs + sizeof(CSelfExtrHeader);
    int l = lstrlen(Options.SfxSettings.Command);
    ArchiveDataOffs += l ? ++l : 0;
    l = lstrlen(Options.SfxSettings.Text);
    ArchiveDataOffs += ++l;
    l = lstrlen(Options.SfxSettings.Title);
    ArchiveDataOffs += ++l;

    unsigned td;
    const char* sd;
    const char* sdl;
    const char* sdr;
    // we do not recheck the return value; it was already verified earlier
    ParseTargetDir(Options.SfxSettings.TargetDir, &td, &sd, &sdl, &sdr, NULL);
    l = lstrlen(sd);
    ArchiveDataOffs += ++l;
    l = lstrlen(Options.About);
    ArchiveDataOffs += ++l;
    l = lstrlen(Options.SfxSettings.ExtractBtnText);
    ArchiveDataOffs += ++l;
    l = lstrlen(Options.SfxSettings.Vendor);
    ArchiveDataOffs += ++l;
    l = lstrlen(Options.SfxSettings.WWW);
    ArchiveDataOffs += ++l;

    ArchiveDataOffs++; // we assume ArchiveName is ""; if it differs, lstrlen(ArchiveName) is added later

    ArchiveDataOffs += (sdr - sdl) + 1;
    if (td == SE_REGVALUE)
    {
        ArchiveDataOffs += sizeof(LONG); // store HKEY at the beginning; even the 64-bit version keeps only a 32-bit key (known roots like HKEY_CURRENT_USER are defined as 32-bit IDs)
        const char* bs = StrNChr(sdl, (int)(sdr - sdl), '\\');
        if (!bs)
            ArchiveDataOffs += 1; // add a character to separate the subkey and value
    }
    l = lstrlen(Options.SfxSettings.MBoxTitle);
    ArchiveDataOffs += ++l;
    if (Options.SfxSettings.MBoxText)
    {
        l = lstrlen(Options.SfxSettings.MBoxText);
        ArchiveDataOffs += ++l;
    }
    else
        ArchiveDataOffs++;
    l = lstrlen(Options.SfxSettings.WaitFor);
    ArchiveDataOffs += Options.SfxSettings.Flags & SE_REMOVEAFTER ? ++l : 1;
    /*
  if (Options.Action & PA_MULTIVOL)
  {
    CSelfExtrHeader header;
    char archname[MAX_PATH];

    MakeFileName(1, Options.SeqNames, PathFindFileName(ZipName), archname);
    header.ArchiveNameLen = lstrlen(archname) + 1;
    ArchiveDataOffs += header.ArchiveNameLen;
    header.Signature = SELFEXTR_SIG;
    header.HeaderSize = ArchiveDataOffs - ArchiveHeaderOffs;
    header.Flags = Options.SfxSettings.Flags | SE_MULTVOL | (Options.SeqNames ? SE_SEQNAMES : 0);
    header.EOCentrDirOffs = 0;
    header.ArchiveSize = 0;
    header.CommandLen = lstrlen(Options.SfxSettings.Command);
    if (header.CommandLen) header.CommandLen++;
    header.TextLen = lstrlen(Options.SfxSettings.Text) + 1;
    //if (header.TextLen) header.QuestionLen++;
    header.TitleLen = lstrlen(Options.SfxSettings.Title) + 1;
    header.SubDirLen = lstrlen(Options.SfxSettings.SubDir) + 1;
    header.AboutLen = lstrlen(Options.About) + 1;
    header.ExtractBtnTextLen = lstrlen(Options.SfxSettings.ExtractBtnText) + 1;
    TempFile->FilePointer = ArchiveHeaderOffs;
    if (Write(TempFile, &header, sizeof(CSelfExtrHeader), NULL)) return IDS_NODISPLAY;
    if (header.CommandLen &&
        Write(TempFile, Options.SfxSettings.Command, header.CommandLen, NULL)) return IDS_NODISPLAY;
    if (Write(TempFile, Options.SfxSettings.Text, header.TextLen, NULL)) return IDS_NODISPLAY;
    if (Write(TempFile, Options.SfxSettings.Title, header.TitleLen, NULL)) return IDS_NODISPLAY;
    if (Write(TempFile, Options.SfxSettings.SubDir, header.SubDirLen, NULL)) return IDS_NODISPLAY;
    if (Write(TempFile, Options.About, header.AboutLen, NULL)) return IDS_NODISPLAY;
    if (Write(TempFile, Options.SfxSettings.ExtractBtnText, header.ExtractBtnTextLen, NULL)) return IDS_NODISPLAY;
    if (Write(TempFile, archname, header.ArchiveNameLen, NULL)) return IDS_NODISPLAY;
    if (Flush(TempFile, TempFile->OutputBuffer, TempFile->BufferPosition, NULL)) return IDS_NODISPLAY;
  }*/
    return ErrorID;
}

BOOL CZipPack::WriteSFXHeader(const char* archName, QWORD eoCentrDirOffs, DWORD archSize)
{
    CALL_STACK_MESSAGE4("CZipPack::WriteSFXHeader(%s, 0x%I64X, 0x%X)", archName, eoCentrDirOffs,
                        archSize);

    CSelfExtrHeader header;
    int offs = sizeof(CSelfExtrHeader);

    int l = lstrlen(Options.SfxSettings.Command);
    if (l)
    {
        header.CommandOffs = offs;
        offs += ++l;
    }
    else
        header.CommandOffs = 0;
    header.TextOffs = offs;
    l = lstrlen(Options.SfxSettings.Text);
    offs += ++l;
    header.TitleOffs = offs;
    l = lstrlen(Options.SfxSettings.Title);
    offs += ++l;
    header.SubDirOffs = offs;

    unsigned td;
    const char* sd;
    const char* sdl;
    const char* sdr;
    HKEY key;
    // we do not recheck the return value; it was already verified earlier
    ParseTargetDir(Options.SfxSettings.TargetDir, &td, &sd, &sdl, &sdr, &key);
    l = lstrlen(sd);
    offs += ++l;
    header.AboutOffs = offs;
    l = lstrlen(Options.About);
    offs += ++l;
    header.ExtractBtnTextOffs = offs;
    l = lstrlen(Options.SfxSettings.ExtractBtnText);
    offs += ++l;
    header.VendorOffs = offs;
    l = lstrlen(Options.SfxSettings.Vendor);
    offs += ++l;
    header.WWWOffs = offs;
    l = lstrlen(Options.SfxSettings.WWW);
    offs += ++l;
    header.ArchiveNameOffs = offs;
    l = lstrlen(archName);
    ArchiveDataOffs += l; // we did not count this earlier
    offs += ++l;
    header.TargetDirSpecOffs = offs;
    offs += (int)(sdr - sdl) + 1;
    if (td == SE_REGVALUE)
    {
        offs += sizeof(LONG); // the HKEY is stored at the beginning; even the 64-bit version keeps only a 32-bit key (known roots like HKEY_CURRENT_USER are defined as 32-bit IDs)
        const char* bs = StrNChr(sdl, (int)(sdr - sdl), '\\');
        if (!bs)
            offs += 1; // add a character to separate the subkey and value
    }
    header.MBoxStyle = (lstrlen(Options.SfxSettings.MBoxTitle) ||
                        Options.SfxSettings.MBoxText && lstrlen(Options.SfxSettings.MBoxText))
                           ? Options.SfxSettings.MBoxStyle
                           : -1;
    header.MBoxTitleOffs = offs;
    l = lstrlen(Options.SfxSettings.MBoxTitle);
    offs += ++l;
    header.MBoxTextOffs = offs;
    if (Options.SfxSettings.MBoxText)
    {
        l = lstrlen(Options.SfxSettings.MBoxText);
        offs += ++l;
    }
    else
        offs++;
    header.WaitForOffs = offs;
    l = lstrlen(Options.SfxSettings.WaitFor);
    offs += Options.SfxSettings.Flags & SE_REMOVEAFTER ? ++l : 1;

    header.Signature = SELFEXTR_SIG;
    header.HeaderSize = (int)(ArchiveDataOffs - ArchiveHeaderOffs);
    header.Flags = Options.SfxSettings.Flags | td;
    if (td == SE_TEMPDIREX)
        header.Flags |= SE_TEMPDIR;
    if (Options.Action & PA_MULTIVOL)
        header.Flags |= SE_MULTVOL | (Options.SeqNames ? SE_SEQNAMES : 0);
    header.EOCentrDirOffs = (__UINT32)eoCentrDirOffs;
    header.ArchiveSize = archSize;

    TempFile->FilePointer = ArchiveHeaderOffs;
    if (Write(TempFile, &header, sizeof(CSelfExtrHeader), NULL))
        return FALSE;
    l = lstrlen(Options.SfxSettings.Command);
    if (l &&
        Write(TempFile, Options.SfxSettings.Command, ++l, NULL))
        return FALSE;
    if (Write(TempFile, Options.SfxSettings.Text, lstrlen(Options.SfxSettings.Text) + 1, NULL))
        return FALSE;
    if (Write(TempFile, Options.SfxSettings.Title, lstrlen(Options.SfxSettings.Title) + 1, NULL))
        return FALSE;
    if (Write(TempFile, (void*)sd, lstrlen(sd) + 1, NULL))
        return FALSE;
    if (Write(TempFile, Options.About, lstrlen(Options.About) + 1, NULL))
        return FALSE;
    if (Write(TempFile, Options.SfxSettings.ExtractBtnText, lstrlen(Options.SfxSettings.ExtractBtnText) + 1, NULL))
        return FALSE;
    if (Write(TempFile, Options.SfxSettings.Vendor, lstrlen(Options.SfxSettings.Vendor) + 1, NULL))
        return FALSE;
    if (Write(TempFile, Options.SfxSettings.WWW, lstrlen(Options.SfxSettings.WWW) + 1, NULL))
        return FALSE;
    if (Write(TempFile, archName, lstrlen(archName) + 1, NULL))
        return FALSE;
    if (td == SE_REGVALUE)
    {
        // key - even the 64-bit version keeps only a 32-bit key; these are just known roots (e.g. HKEY_CURRENT_USER) defined as 32-bit IDs
        LONG lkey = (LONG)(DWORD_PTR)key;
        if (Write(TempFile, &lkey, sizeof(lkey), NULL))
            return FALSE;

        //subkey
        const char* bs = StrRChr(sdl, sdr, '\\');
        if (bs)
        {
            if (Write(TempFile, (void*)sdl, (unsigned int)(bs - sdl), NULL))
                return FALSE;
        }
        if (Write(TempFile, "", 1, NULL))
            return FALSE;

        //value
        if (bs)
        {
            bs++;
            if (Write(TempFile, (void*)bs, (unsigned int)(sdr - bs), NULL))
                return FALSE;
        }
        else
        {
            if (Write(TempFile, (void*)sdl, (unsigned int)(sdr - sdl), NULL))
                return FALSE;
        }
        if (Write(TempFile, "", 1, NULL))
            return FALSE;
    }
    else
    {
        if (Write(TempFile, (void*)sdl, (unsigned int)(sdr - sdl), NULL))
            return FALSE;
        if (Write(TempFile, "", 1, NULL))
            return FALSE;
    }
    if (Write(TempFile, Options.SfxSettings.MBoxTitle, lstrlen(Options.SfxSettings.MBoxTitle) + 1, NULL))
        return FALSE;
    const char* str = Options.SfxSettings.MBoxText ? Options.SfxSettings.MBoxText : "";
    if (Write(TempFile, str, lstrlen(str) + 1, NULL))
        return FALSE;
    str = Options.SfxSettings.Flags & SE_REMOVEAFTER ? Options.SfxSettings.WaitFor : "";
    if (Write(TempFile, str, lstrlen(str) + 1, NULL))
        return FALSE;
    return TRUE;
}

/*
BOOL CZipPack::LoadDefaults()
{
  Options = DefOptions;

  // Config->DefSfxFile is "" when we do not find any *.sfx, so we cannot package SFX
  if (Config.DefSfxFile)
  {
    char file[MAX_PATH];
    GetModuleFileName(DLLInstance, file, MAX_PATH);
    PathRemoveFileSpec(file);
    PathAppend(file, "sfx");
    PathAppend(file, Config.DefSfxFile);
    if (DefLanguage && lstrcmp(DefLanguage->FileName, file))
    {
      delete DefLanguage;
      DefLanguage = NULL;
    }
    lstrcpy(Options.SfxSettings.SfxFile, file);
    if (!DefLanguage && LoadSfxFileData(file, &DefLanguage))
    {
      char err[512];
      // encoding-check: allow mixed-composition - inside the commented-out old CZipPack::LoadDefaults - not compiled; the live copy in add_del.cpp uses LoadStrU8 (130, 255)
      sprintf(err, LoadStrU8(IDS_UNABLEREADSFX2), file);
      SalamanderGeneral->ShowMessageBox(err, LoadStrU8(IDS_ERROR), MSGBOX_ERROR);
      lstrcpy(Options.SfxSettings.Text, LoadStrU8(IDS_DEFAULTTEXT));
      lstrcpy(Options.SfxSettings.Title, LoadStrU8(IDS_DEFSFXTITLE));
      lstrcpy(Options.About, "Version 1.0 beta, Personal Edition\r\n\r\n"
                                  "Coded by Lukas Cerman\r\n\r\n"
                                  "ATTENTION: This selfextractor edition is licenced only for "
                                  "personal use and may not be used in business or for programs "
                                  "distribution.");
      lstrcpy(Options.SfxSettings.ExtractBtnText, LoadStrU8(IDS_DEFEXTRBUTTON));
    }
    else
    {
      lstrcpy(Options.SfxSettings.Text, DefLanguage->DlgText);
      lstrcpy(Options.SfxSettings.Title, DefLanguage->DlgTitle);
      lstrcpy(Options.About, DefLanguage->AboutFree);
      lstrcpy(Options.SfxSettings.ExtractBtnText, DefLanguage->ButtonText);
    }
    lstrcpy(Options.SfxSettings.SubDir, "");

    GetModuleFileName(DLLInstance, Options.SfxSettings.IconFile, MAX_PATH);
    Options.SfxSettings.IconIndex = -IDI_SFXICON;
    int ret = LoadIcons(Options.SfxSettings.IconFile, Options.SfxSettings.IconIndex,
                                    &Options.Icons, &Options.IconsCount);
    if (ret)
    {
      char buffer[1024];
      SalamanderGeneral->ShowMessageBox(ErrorTextU8(buffer, ret, GetLastError()),
                                        LoadStrU8(IDS_ERROR), MSGBOX_ERROR);
      return FALSE;
    }
  }

  return TRUE;
}
*/

int CZipPack::CheckArchiveForSFXCompatibility()
{
    CALL_STACK_MESSAGE1("CZipPack::CheckArchiveForSFXCompatibility()");

    ErrorID = CheckZip();
    if (ErrorID)
        return ErrorID;
    if (ZeroZip || /*EOCentrDir.*/ CentrDirSize == 0)
        return IDS_EMPTYARCHIVE;

    CFileHeader* header = (CFileHeader*)malloc(MAX_HEADER_SIZE);
    if (!header)
        return IDS_LOWMEM;
    __UINT64 offset = /*EOCentrDir.*/ CentrDirOffs + /*(unsigned) */ ExtraBytes;
    __UINT64 maxOffset = /*EOCentrDir.*/ CentrDirOffs + /*(unsigned) */ ExtraBytes + /*EOCentrDir.*/ CentrDirSize;
    int i;
    for (i = 0; offset < maxOffset && i <= 0xFFFF; i++)
    {
        QWORD qw = offset;
        ErrorID = ReadCentralHeader(header, &qw, NULL);
        offset = qw;
        if (ErrorID)
            break;
        if (header->Flag & GPF_ENCRYPTED)
            Options.Encrypt = true;
        if (header->Method != CM_STORED && header->Method != CM_DEFLATED)
        {
            ErrorID = IDS_BADMETHODSFX;
            break;
        }
        if (header->VersionExtr >= MIN_ZIP64_VERSION &&
            (header->Size == 0xFFFFFFFF ||
             header->CompSize == 0xFFFFFFFF ||
             header->LocHeaderOffs == 0xFFFFFFFF ||
             header->StartDisk == 0xFFFF))
        {
            // this is Zip64, reject it
            ErrorID = IDS_ERRZIP64;
            break;
        }
    }
    if (i > 0xFFFF)
        ErrorID = IDS_LOTFILESSFX;
    free(header);
    return ErrorID;
}

int CZipPack::SaveComment()
{
    CALL_STACK_MESSAGE1("CZipPack::SaveComment()");
    if (ZipAttr & FILE_ATTRIBUTE_READONLY)
        return IDS_READONLY;
    // open it for writing
    CloseCFile(ZipFile);
    ZipFile = NULL;
    int ret = CreateCFile(&ZipFile, ZipName, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ,
                          OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, PE_NOSKIP, NULL,
                          true, false);
    if (ret)
    {
        if (ret == ERR_LOWMEM)
            ErrorID = IDS_LOWMEM;
        else
            ErrorID = IDS_NODISPLAY;
    }

    EONewCentrDir.CommentLen = (__UINT16)strlen(Comment);
    ZipFile->FilePointer = EOCentrDirOffs;
    if (Write(ZipFile, &EONewCentrDir, sizeof(CEOCentrDirRecord), NULL))
    {
        return IDS_NODISPLAY;
    }
    if (Write(ZipFile, Comment, EONewCentrDir.CommentLen, NULL))
    {
        return IDS_NODISPLAY;
    }
    if (Flush(ZipFile, ZipFile->OutputBuffer, ZipFile->BufferPosition, NULL))
    {
        return IDS_NODISPLAY;
    }
    SetEndOfFile(ZipFile->File);
    return 0;
}

int CZipPack::FindNewestFile()
{
    CALL_STACK_MESSAGE1("CZipPack::FindNewestFile()");
    CFileHeader* header;
    header = (CFileHeader*)NewCentrDir;
    for (;
         (char*)header < NewCentrDir + /*EONewCentrDir.*/ NewCentrDirSize;
         header = (CFileHeader*)((char*)header + sizeof(CFileHeader) + header->NameLen +
                                 header->ExtraLen + header->CommentLen))
    {
        if ((char*)header + sizeof(CFileHeader) > NewCentrDir + /*EONewCentrDir.*/ NewCentrDirSize ||
            (char*)header + sizeof(CFileHeader) + header->NameLen + header->ExtraLen +
                    header->CommentLen >
                NewCentrDir + /*EONewCentrDir.*/ NewCentrDirSize ||
            header->Signature != SIG_CENTRFH)
        {
            Fatal = true;
            return IDS_ERRFORMAT;
        }
        FILETIME lft, ft;
        if (!DosDateTimeToFileTime(header->Date, header->Time, &lft))
        {
            SystemTimeToFileTime(&MinZipTime, &lft);
        }
        LocalFileTimeToFileTime(&lft, &ft);
        if (ft.dwHighDateTime > NewestFileTime.dwHighDateTime ||
            ft.dwHighDateTime == NewestFileTime.dwHighDateTime &&
                ft.dwLowDateTime > NewestFileTime.dwLowDateTime)
        {
            NewestFileTime = ft;
        }
    }
    return 0;
}

int CZipPack::WriteSFXECRec(QWORD offset)
{
    CALL_STACK_MESSAGE2("CZipPack::WriteSFXECRec(0x%I64X)", offset);
    if (Removable && DiskNum != 0)
    {
        char buf[500];
        sprintf(buf, LoadStrU8(IDS_CHDISKTEXT3), 1);
        if (ChangeDiskDialog(SalamanderGeneral->GetMsgBoxParent(), buf) != IDOK)
        {
            return IDS_NODISPLAY;
        }
    }
    DiskNum = 0;

    char* name = (char*)malloc(U8_MAX_PATH); // full path (UTF-8) -> heap
    if (name == NULL)
        return ErrorID = IDS_LOWMEM;
    lstrcpyn(name, ZipName, U8_MAX_PATH);
    if (!SalamanderGeneral->SalPathRenameExtension(name, ".exe", U8_MAX_PATH))
    {
        free(name);
        Salamander->CloseProgressDialog();
        return IDS_TOOLONGZIPNAME;
    }

    CFile* file;
    int ret = CreateCFile(&file, name, GENERIC_WRITE, FILE_SHARE_READ,
                          OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, PE_NOSKIP, NULL,
                          false, false);
    free(name);
    if (ret)
    {
        if (ret == ERR_LOWMEM)
            ErrorID = IDS_LOWMEM;
        else
            ErrorID = IDS_NODISPLAY;
        return ErrorID;
    }

    file->FilePointer = offset;
    if (Write(file, &EONewCentrDir, sizeof(CEOCentrDirRecord), NULL) ||
        Flush(file, file->OutputBuffer, file->BufferPosition, NULL))
    {
        ret = IDS_NODISPLAY;
    }
    CloseCFile(file);
    return 0;
}

int CZipPack::WriteSFXCentralDir()
{
    CALL_STACK_MESSAGE1("CZipPack::WriteSFXCentralDir()");
    if (Removable && DiskNum != EONewCentrDir.StartDisk)
    {
        char buf[500];
        sprintf(buf, LoadStrU8(IDS_CHDISKTEXT3), EONewCentrDir.StartDisk + 1);
        if (ChangeDiskDialog(SalamanderGeneral->GetMsgBoxParent(), buf) != IDOK)
        {
            return IDS_NODISPLAY;
        }
    }
    DiskNum = EONewCentrDir.StartDisk;
    SeccondPass = TRUE;
    int ret = CreateNextFile();
    if (ret)
        ret;

    TempFile->FilePointer = 4; // skip the signature
    return FinishPack(FPR_WRITE);
}
