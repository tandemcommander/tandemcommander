// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"
#include "dbg.h"

#include "isoimage.h"

#include "uniso.h"
#include "uniso.rh"
#include "uniso.rh2"
#include "lang\lang.rh"

#include "fs.h"

/*
void
CISOImage::CopyDateTimeRecord(CISOImage::CVolumeDateTime &date, BYTE bytes[])
{
#define CpyN(Var, Ofs, N) \
  memcpy(&(date.##Var), bytes + Ofs, N);

  CpyN(Year, 0, 4);
  CpyN(Month, 4, 2);
  CpyN(Day, 6, 2);
  CpyN(Hour, 8, 2);
  CpyN(Minute, 10, 2);
  CpyN(Second, 12, 2);
  CpyN(Second100, 14, 2);
  CpyN(Zone, 16, 1);
#undef CpyN
}
*/

char* ViewerPrintSystemTime(SYSTEMTIME* st)
{
    static char buffer[128];

    char date[50], time[50];
    if (SalGetTimeFormatU8(LOCALE_USER_DEFAULT, 0, st, NULL, time, 50) == 0)
        sprintf(time, "%u:%02u:%02u", st->wHour, st->wMinute, st->wSecond);
    if (SalGetDateFormatU8(LOCALE_USER_DEFAULT, DATE_SHORTDATE, st, NULL, date, 50) == 0)
        sprintf(date, "%u.%u.%u", st->wDay, st->wMonth, st->wYear);

    sprintf(buffer, "%s %s", date, time);
    return buffer;
}

// a text of the image for the information file, as UTF-8 like the sentences around it (feature 546): one byte that is
// not UTF-8 would make the viewer read the whole file in the code page
char* ViewerStrNcpy(char data[], int count)
{
    char buffer[129]; // 128 chars + ending '\0'

    if (count > sizeof(buffer) - 1)
        count = sizeof(buffer) - 1; // we do not want to overwrite memory beyond the buffer
    strncpy_s(buffer, count + 1, data, _TRUNCATE);

    // kill trailing spaces
    int idx = (int)strlen(buffer);
    if (idx && !buffer[idx - 1])
        idx--;
    while (idx && (buffer[idx - 1] == ' '))
        idx--;

    buffer[idx] = '\0';

    static char textU8[3 * _countof(buffer)];
    SplLegacyToU8(buffer, textU8, _countof(textU8));
    return textU8;
}

static char*
getTrackTypeStr(CISOImage::Track* track)
{
    CALL_STACK_MESSAGE1("getTrackTypeStr( )");

    static char buffer[64];

    ZeroMemory(buffer, 64);

    switch (track->FSType)
    {
    case CISOImage::fsUnknown:
        strcpy(buffer, "Unknown");
        break;
    case CISOImage::fsAudio:
        strcpy(buffer, "Audio");
        break;
    case CISOImage::fsISO9660:
        strcpy(buffer, "ISO 9660");
        break;
    case CISOImage::fsUDF_ISO9660:
        strcpy(buffer, "UDF/ISO 9660");
        break;
    case CISOImage::fsUDF_ISO9660_HFS:
        strcpy(buffer, "UDF/ISO 9660/HFS+");
        break;
    case CISOImage::fsUDF_HFS:
        strcpy(buffer, "UDF/HFS+");
        break;
    case CISOImage::fsISO9660_HFS:
        strcpy(buffer, "ISO 9660/HFS+");
        break;
    case CISOImage::fsHFS:
        strcpy(buffer, "HFS+");
        break;
    case CISOImage::fsUDF_ISO9660_APFS:
        strcpy(buffer, "UDF/ISO 9660/APFS");
        break;
    case CISOImage::fsUDF_APFS:
        strcpy(buffer, "UDF/APFS");
        break;
    case CISOImage::fsISO9660_APFS:
        strcpy(buffer, "ISO 9660/APFS");
        break;
    case CISOImage::fsAPFS:
        strcpy(buffer, "APFS");
        break;
    case CISOImage::fsUDF:
        strcpy(buffer, "UDF");
        break;
    case CISOImage::fsData:
        strcpy(buffer, "Data");
        break;
    case CISOImage::fsXbox:
        strcpy(buffer, "Xbox");
        break;
    }

    if (track->Bootable)
    {
        strcat(buffer, "/bootable");
    }

    if (track->FSType != CISOImage::fsUnknown && track->FSType != CISOImage::fsAudio && track->FSType != CISOImage::fsHFS)
    {
        if (track->Mode == CISOImage::mMode1)
            strcat(buffer, " (Mode 1)");
        else if (track->Mode == CISOImage::mMode2)
            strcat(buffer, " (Mode 2)");
    }

    return buffer;
}

// a label of the disc or of a track (CD-Text: raw bytes) as UTF-8, see ViewerStrNcpy
struct CLabelU8
{
    char* Text;
    CLabelU8(const char* label) { Text = SplLegacyToU8Alloc(label); }
    ~CLabelU8() { free(Text); }
    const char* Get() const { return Text != NULL ? Text : ""; }
};

// one track of the image information: its number, type, size and label, then its file system's details
void CISOImage::DumpTrackInfo(FILE* outStream, int track)
{
    CALL_STACK_MESSAGE2("CISOImage::DumpTrackInfo(, %d)", track);

    DWORD size = (DWORD)((Tracks[track]->End - Tracks[track]->Start) / 1024);
    CLabelU8 label(Tracks[track]->GetLabel());
    fprintf(outStream, LoadStrU8(*label.Get() ? IDS_INFO_TRACK_TYPE_SIZE_LABEL : IDS_INFO_TRACK_TYPE_SIZE), track + 1, getTrackTypeStr(Tracks[track]), size, label.Get());
    if (OpenTrack(track, TRUE))
    {
        Tracks[track]->FileSystem->DumpInfo(outStream);
    }
}

BOOL CISOImage::DumpInfo(FILE* outStream)
{
    CALL_STACK_MESSAGE1("CISOImage::DumpInfo( )");

    // display information about sessions
    CLabelU8 label(GetLabel());
    fprintf(outStream, LoadStrU8(*label.Get() ? IDS_INFO_LABEL_LABEL : IDS_INFO_LABEL), label.Get());
    fprintf(outStream, LoadStrU8(IDS_INFO_CNT_SESSIONS), Session.Count);

    // feature 370: walk the sessions, not the tracks - each session gets the tracks feature 340's rule
    // gives it (the image's count read unsigned, at most the tracks left: an NRG image's SINF counts may
    // cover fewer or more tracks than its track table holds, or be missing); the tracks no session
    // covers follow under a line of their own. Before, the walk over the tracks read Session[] past its
    // end and took a count of 2^31 or more as a negative number.
    int first = 0;
    int session;
    for (session = 0; session < Session.Count; session++)
    {
        bool fits;
        int trackCount = SalIsoSessionTracks(first, (unsigned int)Session[session], Tracks.Count, fits);
        fprintf(outStream, LoadStrU8(IDS_INFO_SESSION_NUM), session + 1);
        fprintf(outStream, LoadStrU8(IDS_INFO_CNT_TRACKS), trackCount);
        int i;
        for (i = first; i < first + trackCount; i++)
            DumpTrackInfo(outStream, i);
        first += trackCount;
    }
    if (first < Tracks.Count)
    {
        fprintf(outStream, "%s", LoadStrU8(IDS_INFO_NO_SESSION));
        int i;
        for (i = first; i < Tracks.Count; i++)
            DumpTrackInfo(outStream, i);
    }

    /*
  fprintf(outStream, "Bootable:                      %s\n", Bootable ? LoadStrU8(IDS_YES): LoadStrU8(IDS_NO));
  if (Bootable)
  {
    fprintf(outStream, "Boot System Identifier:        %s\n", MyStrNcpy((char *)BootRecord.BootSystemIdentifier, 32));
    fprintf(outStream, "Boot Identifier:               %s\n", MyStrNcpy((char *)BootRecord.BootIdentifier, 32));
  }

*/
    return TRUE;
}
