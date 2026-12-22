// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"
#include "dbg.h"

#include "uniso.h"
#include "isoimage.h"
#include "audio.h"
#include "../../common/salnrgcdtext.h" // feature 331: the NRG chunks' bounds

#include "uniso.rh"
#include "uniso.rh2"
#include "lang\lang.rh"

// ****************************************************************************
//
// CAudio
//

CAudio::CAudio(CISOImage* image, int track) : CUnISOFSAbstract(image)
{
    Track = track;
}

CAudio::~CAudio()
{
}

BOOL CAudio::DumpInfo(FILE* outStream)
{
    return TRUE;
}

BOOL CAudio::AddFileDir(const char* path, char* fileName,
                        CSalamanderDirectoryAbstract* dir, CPluginDataInterfaceAbstract*& pluginData)
{
    // feature 329: the panel listing's own rule first (sallistingname.h, CSalamanderDirectory::AddFile) -
    // a refused track name is left out alone and named in the report (ListArchive, 328); it showed
    // "Error" and cleared the listing (the tracks listed before it)
    if (!ListingTakesFile(path, fileName))
    {
        Image->ListingLeftOut.Add(path, fileName);
        return TRUE;
    }

    CFileData fd;

    fd.Name = SalamanderGeneral->DupStr(fileName);
    if (fd.Name == NULL)
    {
        Image->ListingLeftOut.SetIncomplete(); // feature 329: marked incomplete, nothing cleared
        Error(IDS_INSUFFICIENT_MEMORY);
        return FALSE;
    } // if

    fd.NameLen = strlen(fd.Name);
    char* s = strrchr(fd.Name, '.');
    if (s != NULL)
        fd.Ext = s + 1; // ".cvspass" is extension in Windows
    else
        fd.Ext = fd.Name + fd.NameLen;

    fd.PluginData = 0;

    SYSTEMTIME st;
    GetSystemTime(&st);
    SystemTimeToFileTime(&st, &fd.LastWrite);

    fd.DosName = NULL;

    fd.Attr = FILE_ATTRIBUTE_READONLY; // everything is read-only by default
    fd.Hidden = 0;

    fd.Size = CQuadWord(0, 0);

    // file
    fd.IsLink = SalamanderGeneral->IsFileLink(fd.Ext);
    fd.IsOffline = 0;
    if (dir && !dir->AddFile(path, fd, pluginData))
    {
        // feature 329: refused although the rule took it (out of memory) - marked incomplete, nothing
        // cleared
        DWORD err = GetLastError(); // feature 528: refused for its length - left out and named, as above
        SalamanderGeneral->Free(fd.Name); // review 1 of 329: DupStr's memory (it was free())
        if (err == ERROR_FILENAME_EXCED_RANGE)
        {
            Image->ListingLeftOut.Add(path, fileName);
            return TRUE;
        }
        Image->ListingLeftOut.SetIncomplete();
        return Error(IDS_ERROR);
    }

    return TRUE;
}

BOOL CAudio::ListDirectory(char* path, int session, CSalamanderDirectoryAbstract* dir,
                           CPluginDataInterfaceAbstract*& pluginData)
{
    CALL_STACK_MESSAGE3("CAudio::ListDirectory(%s, %d, ,)", path, session);

    // feature 331: the whole name on the heap - a CD-Text label of any length (it was formatted into
    // char[MAX_PATH]: a label of 257+ bytes overran the stack); AddFileDir's listing rule lists it or
    // leaves it out and reports it (329). Feature 499: the CD-Text title made UTF-8 (strict UTF-8 kept,
    // else ISO 8859-1) and the name made safe by feature 087's one-name rule, as every other reader's
    // names since 326 / 327 (it was listed byte for byte: "02 ..\..\X", invalid UTF-8)
    char* audioTrack = SalNrgAudioTrackListedNameAlloc(Track + 1, Image->GetTrack(Track)->GetLabel());
    if (audioTrack == NULL)
    {
        Image->ListingLeftOut.SetIncomplete();
        Error(IDS_INSUFFICIENT_MEMORY);
        return FALSE;
    }

    BOOL ret = AddFileDir(path, audioTrack, dir, pluginData);
    free(audioTrack);
    return ret;
}

int CAudio::UnpackFile(CSalamanderForOperationsAbstract* salamander, const char* srcPath, const char* path,
                       const char* nameInArc, const CFileData* fileData, DWORD& silent, BOOL& toSkip)
{
    return UNPACK_AUDIO_UNSUP;
}

BOOL CAudio::Open(BOOL quiet)
{
    return TRUE;
}

// ****************************************************************************
//
// CAudioTrack
//

CAudioTrack::~CAudioTrack()
{
    if (Label)
    {
        free(Label);
    }
}

const char* CAudioTrack::GetLabel()
{
    return Label ? Label : "";
}

void CAudioTrack::SetLabel(const char* label)
{
    if (Label)
    {
        free(Label);
    }
    Label = _strdup(label);
}
