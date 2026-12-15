// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"
#include "dbg.h"

#include "isoimage.h"
#include "audio.h"
#include "../../common/salnrgcdtext.h" // feature 331: the NRG chunks' bounds

#include "uniso.h"
#include "uniso.rh"
#include "uniso.rh2"
#include "lang\lang.rh"

// Nero Header
// for reading information about sessions/tracks in .NRG
struct NRGHeader
{
    char ID[4];
    DWORD Size;
};

struct DAOX
{
    DWORD Size;
    BYTE Data[0x10];
    BYTE FirstTrack;
    BYTE LastTrack;
};

// swaping macros

#define SWAPWORD(d) \
    (((d) & 0x00FF) << 8) | \
        (((d) & 0xFF00) >> 8)

#define SWAPDWORD(d) \
    (((d) & 0x000000FF) << 24) | \
        (((d) & 0x0000FF00) << 8) | \
        (((d) & 0x00FF0000) >> 8) | \
        (((d) & 0xFF000000) >> 24)

#define SWAPLONGLONG(l) \
    (((l) & 0x00000000000000FF) << 56) | \
        (((l) & 0x000000000000FF00) << 40) | \
        (((l) & 0x0000000000FF0000) << 24) | \
        (((l) & 0x00000000FF000000) << 8) | \
        (((l) & 0x000000FF00000000) >> 8) | \
        (((l) & 0x0000FF0000000000) >> 24) | \
        (((l) & 0x00FF000000000000) >> 40) | \
        (((l) & 0xFF00000000000000) >> 56)

static WORD
getWord(void* var)
{
    WORD w;
    memcpy(&w, var, 2);
    return SWAPWORD(w);
}

static DWORD
getDWord(void* var)
{
    DWORD d;
    memcpy(&d, var, 4);
    return SWAPDWORD(d);
}

static LONGLONG
getLongLong(void* var)
{
    LONGLONG l;
    memcpy(&l, var, 8);
    return SWAPLONGLONG(l);
}

static void SetTrackTypeMode(CISOImage::Track* track, int type)
{
    CALL_STACK_MESSAGE2("SetTrackTypeMode(, %d)", type);

    if (type == 0x07)
    {
        track->FSType = CISOImage::fsAudio;
        track->Mode = CISOImage::mNone;
    }
    else if (type == 0x00 || type == 0x05)
    {
        track->FSType = CISOImage::fsISO9660;
        track->Mode = CISOImage::mMode1;
    }
    else if (type & 0x02)
    {
        track->FSType = CISOImage::fsISO9660;
        track->Mode = CISOImage::mMode2;
    }
    else
    {
        track->FSType = CISOImage::fsUnknown;
        track->Mode = CISOImage::mNone;
    }
}

static BOOL
ReadHeader(CFile& file, NRGHeader* header)
{
    CALL_STACK_MESSAGE2("ReadHeader(, %p)", header);

    DWORD read;

    BYTE hdr[8];
    if (!file.Read(hdr, sizeof(hdr), &read, NULL, NULL))
        return FALSE;

    if (read != sizeof(hdr))
        return FALSE;

    memcpy(header->ID, hdr, 4);
    header->Size = getDWord(hdr + 4);

    return TRUE;
}

static BOOL
readCUEX(CFile& file, NRGHeader* header, CISOImage* iso)
{
    CALL_STACK_MESSAGE3("readCUEX(, %p, %p)", header, iso);

    // feature 350: the chunk's size comes from the image - (Size - 16) / 16 underflowed for a chunk
    // under 16 bytes (268 million entries) and the reader built a track from every 16 bytes up to the
    // end of the file. Now the chunk is read only when it lies within the image (else skipped like an
    // unknown chunk, as readCDTX), it gives only the whole entries it holds, no track comes from a
    // short read, a chunk larger than any disc's CUEX or past what a disc's CUEX chunks give
    // together is skipped (reviews 1 to 3), and the next chunk header is read right after the chunk
    DWORD fileSizeHi;
    DWORD fileSizeLo = file.GetFileSize(&fileSizeHi);
    __int64 pos = file.Seek(0, FILE_CURRENT);
    if (fileSizeLo == INVALID_FILE_SIZE || pos < 0 || // (as ReadSessionNRG)
        !SalNrgChunkFits((unsigned long long)pos, header->Size, ((unsigned long long)fileSizeHi << 32) | fileSizeLo))
    {
        file.Seek(header->Size, FILE_CURRENT);
        return FALSE;
    }

    if (!SalNrgCuexSizePlausible(header->Size))
    {
        // (reviews 1, 2) larger than any disc's CUEX (99 tracks of index 0..99) - a damaged chunk lying
        // within the image would still build one track per 16 bytes of it: skipped like a chunk that does
        // not fit, no track; feature 501 (review 1): the tracks it may describe are not listed - the
        // listing is marked incomplete, so a whole unpack fails and keeps the image (as readSINF)
        iso->ListingLeftOut.SetIncomplete();
        file.Seek(pos + header->Size, FILE_BEGIN);
        return FALSE;
    }

    // feature 502: the chunk (at most 79,216 bytes, above) is read whole and decoded as Nero's 8-byte
    // index records - one track per track number, its extent offset the sector of its index 1
    // (SalNrgCuexDecode). The 16-byte pairing made extra tracks of a disc with index points, and a later
    // session's DAOX entries then filled them (measured: session 2 of a two-session image not read). A
    // chunk with no record of a track's index 1 (not that layout) keeps the old reading below
    BYTE* data = NULL;
    if (header->Size > 0)
    {
        data = (BYTE*)malloc(header->Size);
        DWORD read;
        if (data == NULL || !file.Read(data, header->Size, &read, NULL, NULL) || read != header->Size)
        {
            free(data);
            iso->ListingLeftOut.SetIncomplete(); // feature 501 (review 1): the chunk's tracks not listed
            file.Seek(pos + header->Size, FILE_BEGIN);
            return FALSE;
        }
    }

    SalNrgCuexTrack tracks[SAL_NRG_CUEX_MAX_TRACKS];
    size_t count = 0;
    SalNrgCuexLayout layout = SalNrgCuexDecode(data, header->Size, tracks, count);
    // the old reading: the first 16 bytes a header, one track per following whole 16 bytes
    unsigned long long entries = layout == salNrgCuexRecords ? count : SalNrgCuexEntryCount(header->Size);
    if (layout == salNrgCuexTooManyTracks ||
        !SalNrgCuexTotalPlausible((unsigned long long)iso->GetTrackCount(), entries))
    {
        // more tracks than a disc has (502), or (350 review 3) than all CUEX chunks of a disc can give:
        // skipped as damaged, no track, the listing marked incomplete (501)
        free(data);
        iso->ListingLeftOut.SetIncomplete();
        file.Seek(pos + header->Size, FILE_BEGIN);
        return FALSE;
    }

    unsigned long long i;
    for (i = 0; i < entries; i++)
    {
        CISOImage::Track* track = new CAudioTrack;
        if (layout == salNrgCuexRecords)
            track->ExtentOffset = tracks[i].Sector;
        else
            track->ExtentOffset = getDWord(data + SAL_NRG_CUEX_HEADER + i * SAL_NRG_CUEX_ENTRY + 0x04);
        iso->AddTrack(track);
    } // for
    free(data);

    // the next chunk header follows the chunk (the bytes after the last whole record / entry are neither)
    if (file.Seek(pos + header->Size, FILE_BEGIN) == -1)
        return FALSE;

    return TRUE;
}

static BOOL
readDAOX(CFile& file, NRGHeader* header, CISOImage* iso)
{
    CALL_STACK_MESSAGE3("readDAOX(, %p, %p)", header, iso);

    DWORD read;

    BYTE daox_hdr[0x16];
    if (!file.Read(&daox_hdr, sizeof(daox_hdr), &read, NULL, NULL) || read != sizeof(daox_hdr))
        return FALSE;

    BYTE firstTrack = daox_hdr[0x14];
    BYTE lastTrack = daox_hdr[0x15];

    int i;
    for (i = firstTrack; i <= lastTrack; i++)
    {
        BYTE data[0x2A];
        if (!file.Read(&data, sizeof(data), &read, NULL, NULL) || read != sizeof(data))
            return FALSE;

        // feature 331: the track number comes from the image - an entry applies only to a track the
        // CUEX chunk added (0 gave GetTrack(-1) = NULL, count + 1 a pointer past the track table)
        if (!SalNrgDaoTrackInRange(i, iso->GetTrackCount()))
            continue;
        CISOImage::Track* track = iso->GetTrack(i - 1);
        if (track == NULL)
            continue;
        track->SectorSize = getWord(data + 0x0C);
        SetTrackTypeMode(track, data[0x0E]);
        track->Start = getLongLong(data + 0x1A);
        track->End = getLongLong(data + 0x22);
        track->SectorHeaderSize = CISOImage::GetHeaderSizeFromMode(track->Mode, track->SectorSize);
    } // for

    return TRUE;
}

static BOOL
readETNF(CFile& file, NRGHeader* header, CISOImage* iso)
{
    CALL_STACK_MESSAGE3("readETNF(, %p, %p)", header, iso);

    // feature 501: the chunk's size comes from the image - the reader allocated and zeroed that many bytes
    // before reading (1 GiB claimed in a 47 KB image: 1.1 GB; 0xFFFFFFF0: 4.2 GB) and built a track per
    // 20 bytes of a chunk within the image (96 MiB: the window did not answer for minutes). Now, as readETN2:
    // a chunk outside the image, of more entries than a disc has tracks, or past the image's track bound is
    // skipped like an unknown chunk; the entries are read one by one, no track from a short read; the next
    // chunk header follows the chunk
    DWORD fileSizeHi;
    DWORD fileSizeLo = file.GetFileSize(&fileSizeHi);
    __int64 pos = file.Seek(0, FILE_CURRENT);
    if (fileSizeLo == INVALID_FILE_SIZE || pos < 0 || // (as ReadSessionNRG)
        !SalNrgChunkFits((unsigned long long)pos, header->Size, ((unsigned long long)fileSizeHi << 32) | fileSizeLo))
    {
        file.Seek(header->Size, FILE_CURRENT);
        return FALSE;
    }
    unsigned long long entries = SalNrgEtnEntryCount(header->Size, false);
    if (!SalNrgEtnChunkPlausible(header->Size, false) ||
        !SalNrgEtnTotalPlausible((unsigned long long)iso->GetTrackCount(), entries))
    {
        // (review 1) the tracks it may describe are not listed: marked incomplete, a whole unpack keeps the image
        iso->ListingLeftOut.SetIncomplete();
        file.Seek(pos + header->Size, FILE_BEGIN);
        return FALSE;
    }

    DWORD read;
    unsigned long long i;
    for (i = 0; i < entries; i++)
    {
        BYTE data[SAL_NRG_ETNF_ENTRY];
        if (!file.Read(&data, sizeof(data), &read, NULL, NULL) || read != sizeof(data))
        {
            iso->ListingLeftOut.SetIncomplete(); // feature 501 (review 1): the chunk's other entries not listed
            return FALSE;
        }

        CISOImage::Track* track = new CISOImage::Track;

        // sector size; feature 365: by Nero's mode byte - bit 0 made raw Mode 1 (0x05, 2352 bytes) 2336
        // and raw Mode 2 (0x06) 2048, so such a track's file system was not found (salnrgcdtext.h)
        track->SectorSize = (WORD)SalNrgEtnSectorSize(data[0x0B], false);

        track->Start = (LONGLONG)getDWord(data + 0x00);
        track->End = track->Start + (LONGLONG)getDWord(data + 0x04);
        SetTrackTypeMode(track, data[0x0B]);
        track->SectorHeaderSize = CISOImage::GetHeaderSizeFromMode(track->Mode, track->SectorSize);
        track->ExtentOffset = getDWord(data + 0x0C);
        iso->AddTrack(track);
    }

    // the bytes after the last whole entry are not entries
    if (file.Seek(pos + header->Size, FILE_BEGIN) == -1)
        return FALSE;

    return TRUE;
}

// 'firstSector': the first-sector field of the image's first ETN2 entry, -1 until one was read
static BOOL
readETN2(CFile& file, NRGHeader* header, CISOImage* iso, LONGLONG* firstSector)
{
    CALL_STACK_MESSAGE3("readETN2(, %p, %p)", header, iso);

    // feature 365: one track per whole 32-byte entry, as readETNF - the reader took only the first entry
    // of a chunk, as Mode 1 / 2048 from disc sector 0 with its end at its length: the second session of a
    // two-session image was not found and a file of the first was read from the second's bytes (both
    // tracks at extent 0). A chunk outside the image, or with more entries than a disc has tracks, is
    // skipped like an unknown chunk (as readCUEX / readCDTX); the next chunk header follows the chunk
    DWORD fileSizeHi;
    DWORD fileSizeLo = file.GetFileSize(&fileSizeHi);
    __int64 pos = file.Seek(0, FILE_CURRENT);
    if (fileSizeLo == INVALID_FILE_SIZE || pos < 0 || // (as ReadSessionNRG)
        !SalNrgChunkFits((unsigned long long)pos, header->Size, ((unsigned long long)fileSizeHi << 32) | fileSizeLo))
    {
        file.Seek(header->Size, FILE_CURRENT);
        return FALSE;
    }
    // feature 501: and only while the image's tracks stay within its bound (96 MiB of back-to-back chunks of
    // 99 entries built a track per 32 bytes - the window did not answer for minutes)
    unsigned long long entries = SalNrgEtnEntryCount(header->Size, true);
    if (!SalNrgEtn2ChunkPlausible(header->Size) ||
        !SalNrgEtnTotalPlausible((unsigned long long)iso->GetTrackCount(), entries))
    {
        // (review 1) the tracks it may describe are not listed: marked incomplete, a whole unpack keeps the image
        iso->ListingLeftOut.SetIncomplete();
        file.Seek(pos + header->Size, FILE_BEGIN);
        return FALSE;
    }

    DWORD read;
    unsigned long long i;
    for (i = 0; i < entries; i++)
    {
        BYTE data[SAL_NRG_ETN2_ENTRY];
        if (!file.Read(&data, sizeof(data), &read, NULL, NULL) || read != sizeof(data))
        {
            iso->ListingLeftOut.SetIncomplete(); // feature 501 (review 1): the chunk's other entries not listed
            return FALSE;
        }

        SalNrgEtnEntry entry;
        SalNrgEtnDecode(data, true, entry);

        CISOImage::Track* track = new CISOImage::Track;
        track->SectorSize = (WORD)SalNrgEtnSectorSize(entry.Mode, true);
        if (SalNrgModeVerified(entry.Mode))
            SetTrackTypeMode(track, entry.Mode);
        else
        {
            // another mode keeps what the reader gave every ETN2 track before
            track->FSType = CISOImage::fsISO9660;
            track->Mode = CISOImage::mMode1;
        }
        track->SectorHeaderSize = CISOImage::GetHeaderSizeFromMode(track->Mode, track->SectorSize);
        track->Start = (LONGLONG)SalNrgEtnEnd(entry.Start, 0); // (review 1: capped as the end)
        track->End = (LONGLONG)SalNrgEtnEnd(entry.Start, entry.Length);
        // review 1: the image's first ETN2 track is disc sector 0, the others are placed by the difference
        // of their first-sector fields (what Nero stores in the field is not known - salnrgcdtext.h)
        if (*firstSector < 0)
            *firstSector = entry.Sector;
        track->ExtentOffset = SalNrgEtnExtent(entry.Sector, (unsigned long)*firstSector);
        iso->AddTrack(track);
    }

    // the bytes after the last whole entry are not entries
    if (file.Seek(pos + header->Size, FILE_BEGIN) == -1)
        return FALSE;

    return TRUE;
}

static BOOL
readCDTX(CFile& file, NRGHeader* header, CISOImage* iso)
{
    CALL_STACK_MESSAGE3("readCDTX(, %p, %p)", header, iso);

    // feature 331: the chunk's size comes from the image - it is used only when the chunk lies within
    // the image (the buffer was Size + 1 + tracks in 32-bit arithmetic, which wraps near 4 GiB), else
    // the chunk is skipped like an unknown one and the tracks keep "Audio Track NN"
    DWORD fileSizeHi;
    DWORD fileSizeLo = file.GetFileSize(&fileSizeHi);
    __int64 pos = file.Seek(0, FILE_CURRENT);
    if (fileSizeLo == INVALID_FILE_SIZE || pos < 0 || // (as ReadSessionNRG)
        !SalNrgChunkFits((unsigned long long)pos, header->Size, ((unsigned long long)fileSizeHi << 32) | fileSizeLo) ||
        header->Size == 0)
    {
        file.Seek(header->Size, FILE_CURRENT);
        return FALSE;
    }

    unsigned char* data = (unsigned char*)malloc(header->Size);
    if (data == NULL)
    {
        file.Seek(header->Size, FILE_CURRENT);
        return FALSE;
    }

    DWORD read;
    if (!file.Read(data, header->Size, &read, NULL, NULL) || read != header->Size)
    {
        free(data);
        return FALSE;
    }

    // the text of the blocks of 12 bytes (after 4 bytes of flags, each followed by 6 other bytes),
    // gathered in place within the chunk; then the volume label and one label per track, each taken
    // by its length (a label without a terminator ends at the text's end)
    size_t textLen = SalNrgCdTextGather(data, header->Size, data);
    size_t next = 0, start, len;
    int j;
    for (j = -1; j < iso->GetTrackCount() && SalNrgCdTextNext(data, textLen, next, start, len); j++)
    {
        char* label = (char*)malloc(len + 1);
        if (label == NULL)
            break;
        memcpy(label, data + start, len);
        label[len] = 0;
        if (j < 0)
            iso->SetLabel(label);
        else
            iso->GetTrack(j)->SetLabel(label);
        free(label);
    }

    free(data);
    return TRUE;
}

static BOOL
readSINF(CFile& file, NRGHeader* header, CISOImage* iso)
{
    CALL_STACK_MESSAGE3("readSINF(, %p, %p)", header, iso);

    // feature 369: the chunk's size comes from the image - the reader always took 4 bytes, so a chunk of
    // another size made the loop read the next chunk header from inside this one (or the next one) and the
    // rest of the table was misread (a session lost, "Unknown track type."), and a short read left the
    // count unset. Now the count is taken only from a chunk of exactly 4 bytes within the image, read
    // whole; any other chunk gives no count and marks the listing incomplete (a whole unpack fails, the
    // image is kept). ReadNRGRoot reads the next chunk header at this chunk's end
    DWORD fileSizeHi;
    DWORD fileSizeLo = file.GetFileSize(&fileSizeHi);
    __int64 pos = file.Seek(0, FILE_CURRENT);
    DWORD read = 0;
    BYTE data[SAL_NRG_SINF_SIZE];
    if (fileSizeLo == INVALID_FILE_SIZE || pos < 0 || // (as ReadSessionNRG)
        !SalNrgSinfUsable((unsigned long long)pos, header->Size, ((unsigned long long)fileSizeHi << 32) | fileSizeLo) ||
        !file.Read(data, sizeof(data), &read, NULL, NULL) || read != sizeof(data))
    {
        TRACE_I("readSINF(): a SINF chunk of " << header->Size << " bytes (read " << read << ") gives no session count");
        iso->ListingLeftOut.SetIncomplete();
        return FALSE;
    }

    iso->AddSessionTracks((int)getDWord(data));

    return TRUE;
}

static BOOL
ReadNRGRoot(CFile& file, CISOImage* iso, LONGLONG* chunks)
{
    CALL_STACK_MESSAGE2("ReadNRGRoot(, %p)", iso);

    BOOL ret = FALSE;
    LONGLONG etnFirstSector = -1; // feature 365 (review 1): readETN2

    // check header
    NRGHeader header;
    DWORD read;

    if (!file.Read(&header.ID, sizeof(header.ID), &read, NULL, NULL))
        return FALSE;

    if ((read != 4) || (strncmp(header.ID, "NER5", 4) != 0))
        return FALSE;

    // read offset
    LONGLONG offset;
    if (!file.Read(&offset, sizeof(offset), &read, NULL, NULL))
        return FALSE;
    if (read != 8)
        return FALSE;

    offset = getLongLong(&offset);
    // feature 337 (review 2): the chunks follow the sector data - where the last track's data ends at most
    *chunks = offset;

    // set file pointer to start of session information
    if (file.Seek(offset, FILE_BEGIN) == -1)
        return FALSE;

    do
    {
        if (!ReadHeader(file, &header))
            return FALSE;

        // feature 369: the next chunk header follows this chunk as its header declares it, whatever its
        // reader took (readSINF always took 4 bytes, readDAOX takes what its track range claims, a reader
        // stops at a short read) - else the rest of the table was read from the wrong place
        __int64 chunkStart = file.Seek(0, FILE_CURRENT);
        if (chunkStart < 0)
            return FALSE;

        if (strncmp(header.ID, "CUEX", 4) == 0)
            readCUEX(file, &header, iso);
        else if (strncmp(header.ID, "DAOX", 4) == 0)
            readDAOX(file, &header, iso);
        else if (strncmp(header.ID, "SINF", 4) == 0)
            readSINF(file, &header, iso);
        else if (strncmp(header.ID, "ETNF", 4) == 0)
            readETNF(file, &header, iso);
        else if (strncmp(header.ID, "ETN2", 4) == 0)
            readETN2(file, &header, iso, &etnFirstSector);
        else if (strncmp(header.ID, "CDTX", 4) == 0)
            readCDTX(file, &header, iso);

        if (file.Seek(chunkStart + (__int64)header.Size, FILE_BEGIN) == -1)
            return FALSE;

    } while (strncmp(header.ID, "NER5", 4) != 0);

    return TRUE;
}

BOOL CISOImage::ReadSessionNRG(BOOL quiet /* = FALSE*/)
{
    CALL_STACK_MESSAGE2("CISOImage::ReadSessionNRG(%d)", quiet);

    DWORD fileSizeHi;
    DWORD fileSizeLo = File->GetFileSize(&fileSizeHi);
    if (INVALID_FILE_SIZE == fileSizeLo)
        return FALSE;

    LARGE_INTEGER pos;
    pos.QuadPart = (((LONGLONG)fileSizeHi) << 32) + fileSizeLo - 12;
    if (File->Seek(pos.QuadPart, FILE_BEGIN) == -1)
        return FALSE;

    LONGLONG chunks = -1;
    BOOL ret = ReadNRGRoot(*File, this, &chunks);
    ImageDataEnd = chunks;

    return ret;
}
