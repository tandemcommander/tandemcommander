// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"
#include "dbg.h"

#include "uniso.h"
#include "isoimage.h"
#include "udfiso.h"
#include "hfslabel.h" // feature 522: when the HFS+ part gets the volume name as its label

#include "uniso.rh"
#include "uniso.rh2"
#include "lang\lang.rh"

// ****************************************************************************
//
// CUDFISO
//

CUDFISO::CUDFISO(CISOImage* image, DWORD extent, BOOL hasISO, BOOL hasUDF) : CUnISOFSAbstract(image)
{
    ExtentOffset = extent;
    ISO = NULL;
    UDF = NULL;
    HFS = NULL;
    HasISO = hasISO;
    HasUDF = hasUDF;
    PartMissing = FALSE;
}

CUDFISO::~CUDFISO()
{
    delete ISO;
    delete UDF;
    delete HFS;
}

BOOL CUDFISO::Open(BOOL quiet)
{
    CALL_STACK_MESSAGE2("CUDFISO::Open(%d)", quiet);

    // scan ISO part
    CISO9660* iso = new CISO9660(Image, ExtentOffset);
    if (!iso)
    {
        Error(IDS_INSUFFICIENT_MEMORY);
        return FALSE;
    }

    if (iso->Open(quiet))
        ISO = iso;
    else
        delete iso;

    // scan udf part
    CUDF* udf = new CUDF(Image, ExtentOffset, 0 /****/);
    if (!udf)
    {
        Error(IDS_INSUFFICIENT_MEMORY);
        return FALSE;
    }

    // feature 358: a UDF volume found whose VAT is missing or unreadable does not open - it is a UDF part
    // that is not listed, also without an anchor at sector 256 (330's sign below; a sequential medium may
    // have its anchor elsewhere)
    BOOL udfVatMissing = FALSE;
    BOOL udfMapsRefused = FALSE; // feature 378: its partition maps did not fit - the same, see below
    if (udf->Open(quiet))
        UDF = udf;
    else
    {
        udfVatMissing = udf->VatMissing;
        udfMapsRefused = udf->MapsRefused;
        delete udf;
    }

    // scan udf part
    CHFS* hfs = new CHFS(Image);
    if (!hfs)
    {
        Error(IDS_INSUFFICIENT_MEMORY);
        return FALSE;
    }

    // Scan HFS part but silently ignore any problem
    BOOL hfsMissing = FALSE;
    if (hfs->Open((udf || iso) ? TRUE : quiet))
        HFS = hfs;
    else
    {
        // feature 333: an HFS part whose volume header declares an HFS+ volume and does not open is
        // missing, as an ISO 9660 / UDF part below (an Apple partition map alone declares nothing:
        // install images hold their EFI image in an "Apple_HFS" partition)
        hfsMissing = hfs->Declared;
        delete hfs;
    }

    // feature 330: a declared ISO 9660 or UDF part that does not open (e.g. its volume descriptors
    // cannot be read) is dropped from the listing - the listing is incomplete then (ListDirectory),
    // so a whole unpack fails and "Delete archive after unpacking" keeps the image (it was deleted,
    // files only in that part lost). The HFS part stays quiet (no message), feature 333 marks it too
    PartMissing = (HasISO && ISO == NULL) || hfsMissing;
    if (HasUDF && UDF == NULL && udfVatMissing)
        PartMissing = TRUE;
    // feature 378 (review 2): a refused logical volume descriptor marks the listing also when the track type
    // declares no UDF part (ISO 9660 + HFS / APFS - CUDFISO still opens and lists a UDF part it finds); a
    // descriptor whose tag names its own sector was found, so failing closed costs at most a kept image
    if (UDF == NULL && udfMapsRefused)
        PartMissing = TRUE;
    if (HasUDF && UDF == NULL && !PartMissing)
    {
        // review 3 of 330: DetectTrackFS finds "NSR02" / "NSR03" in any of sectors 16-128, file data
        // too (a plain ISO 9660 image holding a UDF image) - only a UDF anchor at sector 256 (ECMA-167,
        // its tag ID 2 and its own location) shows that a UDF part is there and could not be read
        BYTE sector[0x800];
        if (Image->ReadBlock(256, sizeof(sector), sector) == sizeof(sector) && *(WORD*)sector == 2 &&
            *(DWORD*)(sector + 12) - ExtentOffset == 256)
        {
            PartMissing = TRUE;
        }
    }

    return TRUE;
}

BOOL CUDFISO::ListDirectory(char* path, int session, CSalamanderDirectoryAbstract* dir,
                            CPluginDataInterfaceAbstract*& pluginData)
{
    CALL_STACK_MESSAGE3("CUDFISO::ListDirectory(%s, %d, , )", path, session);

    // feature 522: room for "\\HFS (" + a whole HFS+ volume name (HFS_ROOT_NAME_U8) + ")" as well
    char partPath[2 * MAX_PATH + HFS_ROOT_NAME_U8 + 16];
    ZeroMemory(&partPath, sizeof(partPath));
    int pathLen = (int)strlen(path);

    if (PartMissing) // feature 330: see Open
        Image->ListingLeftOut.SetIncomplete();

    if (ISO != NULL)
    {
        char volId[3 * 33 + 1]; // volume identifier for ISO is 32 chars long (UTF-8: up to 3B/char)
        strncpy_s(volId, 33, (char*)ISO->PVD.VolumeIdentifier, _TRUNCATE);
        // trim trailing spaces
        int i;
        for (i = 32; i > 0 && (volId[i] == ' ' || volId[i] == '\0'); i--)
            volId[i] = '\0';
        // format boundary (interface 104): the ISO volume identifier holds plain bytes
        EnsureU8Name(volId, sizeof(volId));
        if (strlen(volId) != 0)
            sprintf(partPath, "\\ISO (%s)", volId);
        else
            strcpy(partPath, "\\ISO partition");
        // feature 327: the label is a folder name of the listing - "v\..\..\w" moved every file of
        // the volume out of the target folder
        MakeSafeName(partPath + 1, sizeof(partPath) - 1);

        strcat(path, partPath);

        // avoid creating virtual session folder
        // (we have created ISO virtual folder (for partition) and therefore virtual session folder is not needed)
        if (ISO->BootRecordInfo != NULL && session == -1)
            session = 1;
        ISO->ListDirectory(path, session, dir, pluginData);

        path[pathLen] = '\0';
    }

    if (UDF != NULL)
    {
        // logical volume identifier for UDF is 128 chars long; UTF-8 needs up to 3B/char
        char volId[3 * 130 + 1] = {0};

        BYTE len;
        memcpy(&len, UDF->LVD.LogicalVolumeIdentifier, 1);

        // very stupid detection if the name is encoded with 16bit chars or 8bit chars
        // note: only very stupid sw use 8bit chars and violates the standard
        if (UDF->LVD.LogicalVolumeIdentifier[3] == 0 &&
            UDF->LVD.LogicalVolumeIdentifier[5] == 0)
        {
            // seems to be 16bit char - format boundary (interface 104): UTF-16 -> UTF-8
            WCHAR w[65];
            memcpy(w, UDF->LVD.LogicalVolumeIdentifier + 2, 64 * sizeof(WCHAR));
            w[64] = 0;
            if (SplWToU8(w, volId, sizeof(volId)) == 0)
                // encoding-check: allow lossy-lenient-at-intake - fallback after SplWToU8 (WTF-8, total since 089), which fails only on a too small buffer; 64 units always fit 'volId' (255)
                WideCharToMultiByte(CP_UTF8, 0, w, -1, volId, sizeof(volId) - 1, 0, 0);
            volId[sizeof(volId) - 1] = 0;
        }
        else
        {
            if (len * 2 > (int)sizeof(volId) - 1)
                len = (BYTE)((sizeof(volId) - 1) / 2);
            memcpy(volId, UDF->LVD.LogicalVolumeIdentifier + 1, len * 2);
            volId[len > 0 ? 2 * len - 1 : 0] = 0;
            // format boundary (interface 104): 8-bit identifiers hold plain bytes
            EnsureU8Name(volId, sizeof(volId));
        }

        if (volId[0] != 0)
            sprintf(partPath, "\\UDF (%s)", volId);
        else
            strcpy(partPath, "\\UDF partition");
        MakeSafeName(partPath + 1, sizeof(partPath) - 1); // feature 327: as the ISO label above

        strcat(path, partPath);

        UDF->ListDirectory(path, session, dir, pluginData);

        path[pathLen] = '\0';
    }

    if (HFS != NULL)
    {
        // feature 522: the whole volume name is read (WTF-8, an unpaired surrogate kept); whether it becomes
        // the label is HfsLabelAccepted's (hfslabel.h)
        char rootName[HFS_ROOT_NAME_U8];
        rootName[0] = 0; // GetRootName's call-stack message shows it before it is written (review of 522)
        BOOL labelled = FALSE;

        if (HFS->GetRootName(rootName, SizeOf(rootName)))
        {
            // feature 505: appended to the session's folder as the ISO and UDF parts above - it overwrote
            // 'path', so in "Session NN" mode every session's HFS+ part was listed at the image root (two
            // sessions of one volume name merged into one folder)
            sprintf(partPath, "\\HFS (%s)", rootName);
            // feature 327: as the ISO label above ("HFS (...)" is never a device name: no growth)
            MakeSafeName(partPath + 1, (int)strlen(partPath + 1) + 1);
            // feature 522: the label is a folder of the listing - used only when the folder part it makes
            // stays within the listing's limit (hfslabel.h); otherwise it is refused whole, never cut, and
            // the root stays an entry: the part is "\HFS\<name>\..." as when the name did not convert
            // before 522 (the listing's own rule decides about that folder) - the name is never dropped
            if (HfsLabelAccepted(strlen(path), strlen(partPath)))
            {
                strcat(path, partPath);
                labelled = TRUE;
            }
            else
                HFS->bSkipRootParent = false; // GetRootName set it for the label (review of 522, round 2)
        }
        if (!labelled)
        {
            strcat(path, "\\HFS");
        }

        HFS->ListDirectory(path, session, dir, pluginData);

        path[pathLen] = '\0';
    }

    return TRUE;
}

int CUDFISO::UnpackFile(CSalamanderForOperationsAbstract* salamander, const char* srcPath, const char* path,
                        const char* nameInArc, const CFileData* fileData, DWORD& silent, BOOL& toSkip)
{
    CALL_STACK_MESSAGE7("CUDFISO::UnpackFile( , %s, %s, %s, %p, %u, %d)", srcPath, path, nameInArc, fileData, silent, toSkip);

    if (fileData == NULL)
        return UNPACK_ERROR;

    CISOImage::CFilePos* fp = (CISOImage::CFilePos*)fileData->PluginData;
    if (fp == NULL)
        return UNPACK_ERROR;
    // feature 505: a part of this track that did not open (Open: ISO / UDF / HFS stay NULL) reads nothing -
    // a file of that kind is refused (an ISO 9660 file is routed here by its sector, so another track's
    // record can land on a hybrid track whose ISO 9660 part is missing); it was dereferenced
    switch (fp->Type)
    {
    case FS_TYPE_ISO9660:
        if (ISO == NULL)
            return Error(IDS_UNKNOWN_TRACK_TYPE);
        return ISO->UnpackFile(salamander, srcPath, path, nameInArc, fileData, silent, toSkip);

    case FS_TYPE_UDF:
        if (UDF == NULL)
            return Error(IDS_UNKNOWN_TRACK_TYPE);
        return UDF->UnpackFile(salamander, srcPath, path, nameInArc, fileData, silent, toSkip);

    case FS_TYPE_HFS:
        if (HFS == NULL)
            return Error(IDS_UNKNOWN_TRACK_TYPE);
        return HFS->UnpackFile(salamander, srcPath, path, nameInArc, fileData, silent, toSkip);

    default:
        return UNPACK_ERROR;
    }
}

BOOL CUDFISO::DumpInfo(FILE* outStream)
{
    CALL_STACK_MESSAGE1("CUDFISO::DumpInfo( )");

    return ISO->DumpInfo(outStream);
}
