// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salisotrack.h
//
// Which tracks of a disc image with a track table (NRG, CCD/IMG, ...) leave
// the ISO plug-in's listing incomplete (feature 334). Header-only, no
// globals; for the ISO plug-in (uniso, isoimage.cpp) and saltests.
//
// The plug-in lists a multi-session image with one folder per session and a
// single-session one by its last data track (falling back to the other
// tracks when that one does not open). A track that did not open was skipped
// without marking the listing (feature 328's "incomplete" mark, which makes a
// whole unpack fail), and a data track lying past the end of the image was
// taken as a raw data track that lists nothing - Unpack with "Delete archive
// after unpacking" then deleted the image and the files of that track.
// Feature 335: so did a data track within the image whose file system area is damaged - it is told
// from a Video CD's MPEG stream (Mode 2 Form 2 sectors) by its sector 16.
// Feature 336: and so did such a Form 2 stream that no listed file starts in.
// Feature 337: and so did a stream whose listed files read only part of it.
// Feature 340: the session counts of an NRG image (one SINF chunk a session) are bounded by the
// track table: a count above the tracks left read past it.
// Feature 370: so are they in the image information (CISOImage::DumpInfo): it walks the sessions by the
// same rule and lists the tracks no session count covers under a line of their own.
// Feature 352: a CloneCD .ccd's rows, entry session numbers and session layout are checked before
// the reader indexes its tables with them.
// Feature 353: a CloneCD .img opened without its .ccd is listed by the plain detection (the volume at
// its sector 16 - the first session); a raw image that holds room for a later volume past that one
// leaves the listing incomplete.
// Feature 354: so does a cooked (2048-byte sector) image of the plain detection whose rest past the
// volume at its sector 16 is not shown to be zero bytes beyond room for a later volume.
// Feature 356: and so does a cooked UDF-only image (no ISO 9660 descriptor at sector 16) whose file holds
// more than its UDF volume - the volume's end read from its anchors, descriptor sequences and partitions.
// Feature 509: with session folders off, an earlier session's track with a UDF, HFS+, APFS or Xbox part
// (no later session refers to it) leaves the listing incomplete - SalIsoFlatTrackOutcome; so does an ISO
// 9660 track no listed ISO 9660 directory can carry (the listed track has none, or the track comes later).
//
//*****************************************************************************

#include <algorithm>

// the track's kind in the image's track table
enum
{
    SAL_ISO_TRACK_DATA = 0,    // a data track (a file system, or raw data the plug-in does not list)
    SAL_ISO_TRACK_AUDIO = 1,   // an audio track
    SAL_ISO_TRACK_UNKNOWN = 2, // a type the track table does not name: never listed by any path
};

// what the listing did with the track
enum
{
    SAL_ISO_TRACK_NOT_TRIED = 0,   // not opened by this listing (a single-session listing lists one data track)
    SAL_ISO_TRACK_NOT_OPENED = 1,  // tried, its reader did not open it
    SAL_ISO_TRACK_LIST_FAILED = 2, // opened, its listing failed
    SAL_ISO_TRACK_LISTED = 3,      // opened and listed
    SAL_ISO_TRACK_LEFT_OUT = 4,    // no session of the track table covers it (the session counts are short)
};

// Feature 334: does this track leave the listing incomplete (a whole unpack then fails and "Delete
// archive after unpacking" keeps the image)?
//   - a data track: when its content is lost to every listing ('rawLost': no file system was found
//     and its volume descriptor area is not within the image file - SalIsoTrackSectorOutside - or,
//     feature 335, is not a Mode 2 Form 2 sector - SalIsoSectorIsForm2), or when the listing tried it
//     and it did not open or list, or left it out. A data track a single-session listing does not try
//     is not marked (that listing shows the last data track, whose directory holds the earlier
//     sessions' files); a raw data track in Form 2 sectors (a Video CD's MPEG track) is not marked
//     either.
//   - an audio track: always - the plug-in never extracts audio (a whole unpack skips it silently),
//     listed or not (review 1: a data + audio disc lost its audio tracks).
//   - an unknown track: always - no listing ever shows it (review 1).
//   - a kind or an outcome this rule does not know: marked (fails closed).
inline bool SalIsoTrackMarksListing(int kind, bool rawLost, int outcome)
{
    if (kind != SAL_ISO_TRACK_DATA)
        return true;
    if (rawLost)
        return true;
    return outcome != SAL_ISO_TRACK_NOT_TRIED && outcome != SAL_ISO_TRACK_LISTED;
}

// Feature 509: the file system parts of a track (a mask; a hybrid is the OR of its parts)
#define SAL_ISO_PARTS_NONE 0    // no file system part: raw data, audio, unknown
#define SAL_ISO_PARTS_ISO9660 1 // an ISO 9660 part
#define SAL_ISO_PARTS_OTHER 2   // a UDF, HFS+, APFS or Xbox part

// Feature 509: the outcome (SAL_ISO_TRACK_*) of a track the flat listing does not list - the listing of
// the last data track alone, used for an image of one session and, with "Show Session As Directory" off,
// for an image of 'sessions' sessions. 'parts' are the track's file system parts, 'listedParts' those of
// the listed track; 'afterListed' = the track lies after the listed one in the track table.
// SalIsoTrackMarksListing then decides the mark from the outcome.
//   - no file system part (raw data, audio, unknown): not tried - its kind or lost content decides, as
//     before (334, 335);
//   - one session: every other track with a file system is left out (334 review 2: that directory holds
//     no other track);
//   - more sessions, ISO 9660 alone, before a listed track with an ISO 9660 part: not tried - the last
//     session's ISO 9660 directory is taken to carry the earlier sessions' files (334's design);
//   - more sessions, any other part (UDF, HFS+, APFS, Xbox, alone or in a hybrid - no later session refers
//     to it), or bits this rule does not know: left out. With session folders off, Unpack with "Delete
//     archive after unpacking" deleted the image and an earlier session's HFS+ files with it;
//   - (review 1, S1) ISO 9660 alone when the listed track has no ISO 9660 part (HFS+, UDF or APFS alone):
//     no ISO 9660 directory is listed to carry it - left out;
//   - (review 1, N1) ISO 9660 alone after the listed track (a later session the listing passed over):
//     an earlier directory cannot carry a later session - left out.
inline int SalIsoFlatTrackOutcome(int sessions, int parts, int listedParts, bool afterListed)
{
    if (parts == SAL_ISO_PARTS_NONE)
        return SAL_ISO_TRACK_NOT_TRIED;
    if (sessions <= 1)
        return SAL_ISO_TRACK_LEFT_OUT;
    if (parts == SAL_ISO_PARTS_ISO9660 && !afterListed && listedParts > 0 && (listedParts & SAL_ISO_PARTS_ISO9660) != 0)
        return SAL_ISO_TRACK_NOT_TRIED;
    return SAL_ISO_TRACK_LEFT_OUT;
}

// Feature 334: is the user data of a track's sector at byte offset 'at' (sectorUser bytes) outside an
// image file of 'fileSize' bytes? A negative offset (a track start read as a huge or negative number,
// or an offset that overflowed) is outside too (review 1).
inline bool SalIsoTrackSectorOutside(long long at, long long sectorUser, long long fileSize)
{
    if (at < 0 || sectorUser < 0 || fileSize < 0)
        return true;
    return at > fileSize || sectorUser > fileSize - at;
}

// Feature 351: the kind of a CloneCD track by the MODE of its [TRACK n] section in the .ccd file - 0
// audio, 1 / 2 a Mode 1 / Mode 2 data track (its file system is detected), any other value unknown
// (never detected nor listed; it marks the listing). The reader gave only audio a type: a data
// track kept what the heap held, and in the Release build that was often "unknown" - the image did
// not open.
inline int SalIsoCcdTrackKind(int ccdMode)
{
    if (ccdMode == 0)
        return SAL_ISO_TRACK_AUDIO;
    if (ccdMode == 1 || ccdMode == 2)
        return SAL_ISO_TRACK_DATA;
    return SAL_ISO_TRACK_UNKNOWN;
}

// Feature 352: the integer value of a .ccd row ("MODE=1", "Point=0xa0", "PLBA=-150"), read as the
// reader's sscanf("%d") / sscanf("%x") read a valid value - leading blanks, an optional sign, for hex an
// optional "0x", then digits; text after the digits is ignored - but a value with no number ("x", "")
// fails instead of leaving the field uninitialised, and so does one outside 32 bits (decimal: the int
// range; hex: up to 0xFFFFFFFF, stored as the int sscanf gave). 'out' is written only on success.
inline bool SalIsoCcdReadInt(const char* value, bool hex, int& out)
{
    if (value == nullptr)
        return false;
    const char* s = value;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n' || *s == '\v' || *s == '\f')
        s++;
    bool neg = false;
    if (*s == '+' || *s == '-')
    {
        neg = *s == '-';
        s++;
    }
    auto digit = [hex](char c) -> int
    {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (hex && c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        if (hex && c >= 'A' && c <= 'F')
            return c - 'A' + 10;
        return -1;
    };
    if (hex && s[0] == '0' && (s[1] == 'x' || s[1] == 'X') && digit(s[2]) >= 0)
        s += 2;
    const long long base = hex ? 16 : 10;
    const long long limit = hex ? 0xFFFFFFFFLL : (neg ? 0x80000000LL : 0x7FFFFFFFLL);
    long long v = 0;
    int n = 0;
    for (; digit(*s) >= 0; s++, n++)
    {
        v = v * base + digit(*s);
        if (v > limit)
            return false;
    }
    if (n == 0)
        return false;
    if (hex)
    {
        unsigned int u = (unsigned int)v;
        if (neg)
            u = 0u - u;
        out = (int)u;
    }
    else
        out = (int)(neg ? -v : v);
    return true;
}

// Feature 352: the needed rows of one .ccd section ([TRACK n]: MODE, INDEX 1; [Entry n]: Session,
// Point, PLBA, ADR; [Session n]: PreGapMode, PreGapSubC). The reader counted a row whether its value
// parsed or not, so a row repeated while another was missing, or a value that did not parse, left a
// field uninitialised. Each needed row must now appear once and parse.
struct CSalIsoCcdFields
{
    unsigned int Seen = 0; // the fields (one bit each) whose row was read
    bool Bad = false;      // a row repeated or not parsed

    // a row of the field 'bit' was read; 'parsed' = its value parsed
    void Row(unsigned int bit, bool parsed)
    {
        if (!parsed || (Seen & bit) != 0)
            Bad = true;
        Seen |= bit;
    }

    // every field of 'required' was read once and parsed
    bool Complete(unsigned int required) const { return !Bad && (Seen & required) == required; }
};

// Feature 352: the row of the reader's per-session tables (one per [Session n] section, 'sections')
// for an [Entry n] naming session 'session' (1-based); -1 when the .ccd has no such section - the
// reader then refuses the .ccd. It used session - 1 unchecked (stored in a byte): Session=0 wrote
// before the tables, Session=200 far past them, Session=257 became session 1.
inline int SalIsoCcdSessionIndex(int session, int sections)
{
    if (sections <= 0 || session < 1 || session > sections)
        return -1;
    return session - 1;
}

// Feature 352: the reader splits the track list into sessions where a track's INDEX 1 is 0 ('splits'
// runs); the table of contents gives per-[Session n] section offsets. The row of the per-session
// tables for split 'split' (0-based), or -1 when the .ccd has fewer sections than splits (the split
// then gets no offset: 0).
inline int SalIsoCcdSplitSection(int split, int sections)
{
    if (split < 0 || split >= sections)
        return -1;
    return split;
}

// Feature 352: the session layout can be trusted only when the sections and the splits agree; a real
// multi-session dump whose INDEX 1 values are absolute has more sections than splits (one split) -
// read within bounds, its listing is marked incomplete (a whole unpack fails, the image is kept).
inline bool SalIsoCcdLayoutTrusted(int sections, int splits)
{
    return sections > 0 && sections == splits;
}

// Feature 365: the sectors of a CloneCD track that starts at disc sector 'start' and ends before
// 'end' - end - start; a table where the end comes before the start (a damaged one: positions going
// backwards, a lead-out before a track) gives 0 and sets 'inconsistent' (the reader marks the listing
// incomplete). The reader subtracted as a DWORD: the count wrapped to about 4 billion sectors.
inline long long SalIsoCcdSectorCount(long long start, long long end, bool& inconsistent)
{
    if (end < start)
    {
        inconsistent = true;
        return 0;
    }
    return end - start;
}

// Feature 365: the layout of a CloneCD image from its table of contents ([Entry n] rows), as libmirage
// builds it: the PLBA of an entry counts from the start of the disc, the [TRACK n] INDEX values from the
// start of their session (psx-spx) - or, in tables some readers met, from the start of the disc; the
// .img holds the sessions one after another, without the 11400 (6900) sectors of lead-out, lead-in and
// pregap between them (DiscImageCreator issue 121). The reader split the tracks where INDEX 1 is 0,
// which reads only the first form.
#define SAL_ISO_CCD_TOC_NONE 0         // the table cannot be followed: the reader keeps its INDEX 1 split
#define SAL_ISO_CCD_TOC_OK 1           // followed
#define SAL_ISO_CCD_TOC_INCONSISTENT 2 // followed, a track's negative sector count made 0 - mark the listing
#define SAL_ISO_CCD_POINT_LEADOUT 0xA2 // the entry point of a session's lead-out

struct SalIsoCcdTocEntry
{
    int Session; // 1-based (checked against the [Session n] sections by feature 352)
    int Point;   // 1..99 a track, 0xA0 / 0xA1 / 0xA2 / 0xB0 / 0xC0 ...
    int Adr;     // 1 = a position entry (the only ones taken)
    long long Plba;
};

struct SalIsoCcdTocTrack
{
    int Session;           // 1-based
    long long Extent;      // the track's first disc sector (its PLBA)
    long long FirstSector; // the index of its first sector in the .img
    long long Sectors;     // its sectors in the .img
};

// the PLBA of the ADR-1 entry of 'point' in 'session' (any session when 'session' is 0) through
// 'plba' and its session through 'foundSession'; false when there is none, or two such entries disagree
inline bool SalIsoCcdTocFind(const SalIsoCcdTocEntry* e, int n, int point, int session, long long& plba,
                             int& foundSession)
{
    bool found = false;
    int i;
    for (i = 0; i < n; i++)
    {
        if (e[i].Adr != 1 || e[i].Point != point || (session != 0 && e[i].Session != session))
            continue;
        if (found && (e[i].Plba != plba || e[i].Session != foundSession))
            return false;
        found = true;
        plba = e[i].Plba;
        foundSession = e[i].Session;
    }
    return found;
}

// The layout of 'trackCount' tracks (the [TRACK n] sections in their order: the k-th is track number
// first + k, first = the smallest ADR-1 track point 1..99) from the 'n' entries 'e' into 'out'. A track
// belongs to the session of its ADR-1 entry and starts at the disc sector of its PLBA; within a session
// it ends where the next track starts, the session's last track at the session's lead-out (0xA2); each
// session starts in the .img where the previous one ended. SAL_ISO_CCD_TOC_NONE (out undefined) when
// a track has no entry, the table has more track points than [TRACK n] sections, two entries of a
// track or a lead-out disagree, a PLBA is negative, a track
// belongs to an earlier session than the one before it, a session holding tracks has no lead-out, or
// there are no or more than 99 tracks.
inline int SalIsoCcdTocLayout(const SalIsoCcdTocEntry* e, int n, int trackCount, SalIsoCcdTocTrack* out)
{
    if (trackCount <= 0 || trackCount > 99 || n <= 0)
        return SAL_ISO_CCD_TOC_NONE;
    int first = 0;
    int i;
    for (i = 0; i < n; i++)
    {
        if (e[i].Adr == 1 && e[i].Point >= 1 && e[i].Point <= 99 && (first == 0 || e[i].Point < first))
            first = e[i].Point;
    }
    if (first == 0 || first + trackCount - 1 > 99)
        return SAL_ISO_CCD_TOC_NONE;
    // as many track points as [TRACK n] sections (fewer sections would end the last at the lead-out)
    int points = 0;
    int p;
    for (p = 1; p <= 99; p++)
    {
        for (i = 0; i < n; i++)
        {
            if (e[i].Adr == 1 && e[i].Point == p)
            {
                points++;
                break;
            }
        }
    }
    if (points != trackCount)
        return SAL_ISO_CCD_TOC_NONE;
    int k;
    for (k = 0; k < trackCount; k++)
    {
        long long plba = 0;
        int session = 0;
        if (!SalIsoCcdTocFind(e, n, first + k, 0, plba, session) || plba < 0 || session < 1 ||
            (k > 0 && session < out[k - 1].Session))
            return SAL_ISO_CCD_TOC_NONE;
        out[k].Session = session;
        out[k].Extent = plba;
    }
    bool inconsistent = false;
    long long at = 0; // the next sector of the .img
    for (k = 0; k < trackCount; k++)
    {
        long long end;
        if (k + 1 < trackCount && out[k + 1].Session == out[k].Session)
            end = out[k + 1].Extent;
        else
        {
            int session = 0;
            if (!SalIsoCcdTocFind(e, n, SAL_ISO_CCD_POINT_LEADOUT, out[k].Session, end, session) || end < 0)
                return SAL_ISO_CCD_TOC_NONE;
        }
        out[k].FirstSector = at;
        out[k].Sectors = SalIsoCcdSectorCount(out[k].Extent, end, inconsistent);
        at += out[k].Sectors;
    }
    return inconsistent ? SAL_ISO_CCD_TOC_INCONSISTENT : SAL_ISO_CCD_TOC_OK;
}

// Feature 335: is a track's sector a CD-ROM XA Mode 2 Form 2 sector? 'raw' holds the first 'len' bytes
// of the sector as the image stores it, in sectors of 'sectorRawSize' bytes:
//   - 2352 bytes or more (a raw sector, also with subchannel data after it): the sync pattern
//     (00 FF x 10 00), the mode byte at 15 = 2 and the subheader at 16..23;
//   - 2336 bytes (a Mode 2 sector without sync and header): the subheader at 0..7;
//   - any other size (only the 2048 bytes of user data): a Form 2 sector's 2324 bytes cannot be stored -
//     never Form 2.
// The subheader is file, channel, submode, coding - twice. It counts only when it is a valid CD-ROM XA
// subheader - both copies equal, the channel number below 32, at most one of the data / audio / video
// submode bits (0x08 / 0x04 / 0x02) - and its submode carries the Form 2 bit (0x20): a 2336-byte sector
// has no sync to check, and a sector overwritten with 0xFF or text could otherwise pass (review 1).
// A file system's volume descriptors are never in Form 2 sectors (no ECC layer; on a Video CD / SVCD
// only the MPEG stream tracks are Form 2), so a data track whose sector 16 is Form 2 is a stream, not a
// lost file system. Anything else - Mode 1, Form 1, a destroyed sync or header, one copy only, too few
// bytes - is not Form 2 (the caller then marks the track: fails closed). A whole track is decided by
// SalIsoForm2SectorsToCheck below.
// Feature 367: the form of a stored sector by the checks above - a valid CD-ROM XA Mode 2 subheader with
// the Form 2 bit is Form 2 (2324 bytes of user data), a valid one without it is Form 1 (2048 bytes of user
// data, its EDC / ECC after them), anything else (no sync or mode 2 in a raw sector, unequal copies, a
// channel of 32 or more, two type bits, too few bytes, a size that holds no subheader) is unknown - whether
// it held 2048 or 2324 bytes of user data cannot be told.
const int SAL_ISO_SECTOR_UNKNOWN = 0;
const int SAL_ISO_SECTOR_FORM1 = 1;
const int SAL_ISO_SECTOR_FORM2 = 2;
inline int SalIsoSectorForm(const unsigned char* raw, long long len, long long sectorRawSize)
{
    if (raw == nullptr || len < 0)
        return SAL_ISO_SECTOR_UNKNOWN;
    int sub; // offset of the subheader in 'raw'
    if (sectorRawSize >= 2352)
    {
        if (len < 24)
            return SAL_ISO_SECTOR_UNKNOWN;
        if (raw[0] != 0x00 || raw[11] != 0x00)
            return SAL_ISO_SECTOR_UNKNOWN;
        for (int i = 1; i < 11; i++)
        {
            if (raw[i] != 0xFF)
                return SAL_ISO_SECTOR_UNKNOWN;
        }
        if (raw[15] != 2)
            return SAL_ISO_SECTOR_UNKNOWN;
        sub = 16;
    }
    else if (sectorRawSize == 2336)
    {
        if (len < 8)
            return SAL_ISO_SECTOR_UNKNOWN;
        sub = 0;
    }
    else
        return SAL_ISO_SECTOR_UNKNOWN;
    for (int i = 0; i < 4; i++)
    {
        if (raw[sub + i] != raw[sub + 4 + i])
            return SAL_ISO_SECTOR_UNKNOWN;
    }
    if (raw[sub + 1] >= 32)
        return SAL_ISO_SECTOR_UNKNOWN;
    unsigned char type = raw[sub + 2] & 0x0E;
    if (type != 0 && type != 0x08 && type != 0x04 && type != 0x02)
        return SAL_ISO_SECTOR_UNKNOWN;
    return (raw[sub + 2] & 0x20) != 0 ? SAL_ISO_SECTOR_FORM2 : SAL_ISO_SECTOR_FORM1;
}

inline bool SalIsoSectorIsForm2(const unsigned char* raw, long long len, long long sectorRawSize)
{
    return SalIsoSectorForm(raw, len, sectorRawSize) == SAL_ISO_SECTOR_FORM2;
}

// Feature 335 (reviews 2, 3): which sectors decide whether a raw data track is a Form 2 stream. A track
// is a stream only when every sector from its sector 16 on, up to SAL_ISO_FORM2_STREAM_SECTORS of them,
// is Form 2 (SalIsoSectorIsForm2) - review 2: a sector 16 overwritten with UTF-16 text that starts with
// spaces ("20 00 20 00" twice) is a valid Form 2 subheader, the Form 1 sectors after it are not; a Video
// CD's MPEG track is Form 2 throughout (its front margin, then the stream).
// Returns how many sectors, from sector 16 on, to read: those whose stored sector ('sectorRawSize' bytes
// from 'sector16At' on, the next ones following it) lies wholly within the image file of 'fileSize' bytes
// and, when the track's end is known ('trackEnd' after 'trackStart'), within the track. 0 = sector 16
// itself is not there (review 3: a short track before a stream would read the stream's sectors; a
// negative offset or size) - the track is not a stream.
const int SAL_ISO_FORM2_STREAM_SECTORS = 16;
inline int SalIsoForm2SectorsToCheck(long long sector16At, long long sectorRawSize, long long trackStart,
                                     long long trackEnd, long long fileSize)
{
    if (sector16At < 0 || sectorRawSize <= 0 || fileSize < 0)
        return 0;
    long long limit = fileSize;
    if (trackEnd > trackStart && trackEnd < limit)
        limit = trackEnd;
    int n = 0;
    long long at = sector16At;
    while (n < SAL_ISO_FORM2_STREAM_SECTORS && at <= limit && sectorRawSize <= limit - at)
    {
        n++;
        at += sectorRawSize;
    }
    return n;
}

// Feature 336: the track a file's start extent (the disc address of its first sector) lies in - the rule
// of CISOImage::GetTrackFromExtent, by which the unpack picks the track it reads the file from: the track
// before the first track (from the second on) whose extent offset is above the extent, else the last
// track (-1 when there is none). 'extentOffsetOf(t)' gives track t's extent offset.
template <class TExtentOffsetOf>
inline int SalIsoTrackOfExtent(int trackCount, unsigned long extent, TExtentOffsetOf extentOffsetOf)
{
    for (int t = 1; t < trackCount; t++)
    {
        if (extent < extentOffsetOf(t))
            return t - 1;
    }
    return trackCount - 1;
}

// Feature 336: a listed file of 'size' bytes starting at 'extent' covers the track it starts in
// (covered[t] = true, 'covered' holds 'trackCount' flags). A file of zero bytes extracts nothing of the
// track and covers nothing (fails closed); so does a file whose 'extent' is not a disc address
// ('discAddress' false - review 1: an HFS+ catalog record number, a UDF partition-relative block; only
// ISO 9660 records give the disc address of a file's first sector).
// Feature 337: the rules of SalIsoNoteFileStart, returning the track (-1 = the file covers no track).
template <class TExtentOffsetOf>
inline int SalIsoFileStartTrack(int trackCount, unsigned long extent, unsigned long long size, bool discAddress,
                                TExtentOffsetOf extentOffsetOf)
{
    if (size == 0 || !discAddress)
        return -1;
    int t = SalIsoTrackOfExtent(trackCount, extent, extentOffsetOf);
    // review 2: the unpack keeps the track number in a byte (GetTrackFromExtent returns BYTE) - a file of
    // a track above 255 (a malformed track table; a CD has at most 99) is read from another track
    if (t >= 0 && t < trackCount && t <= 255)
        return t;
    return -1;
}

// Feature 505: the track whose file system extracts a listed file (CISOImage::UnpackFile). Only an ISO 9660
// record holds a disc address ('discAddress' true): the file is read from the track its first sector lies
// in (a later session's directory names files written by earlier sessions). Every other reader's number is
// not a disc address - an HFS+ catalog record index, a UDF ICB location plus its listing track's offset, an
// Xbox volume-relative sector - and only the reader that listed the file can use it: the track it was
// listed from ('listedTrack', -1 = unknown). -1 = refuse: no tracks, the chosen track unknown or outside
// the track table, or above 255 (as SalIsoFileStartTrack: track numbers are kept in a byte elsewhere; a
// CD has at most 99).
template <class TExtentOffsetOf>
inline int SalIsoReadTrack(int trackCount, bool discAddress, unsigned long extent, int listedTrack,
                           TExtentOffsetOf extentOffsetOf)
{
    if (trackCount <= 0)
        return -1;
    int t = discAddress ? SalIsoTrackOfExtent(trackCount, extent, extentOffsetOf) : listedTrack;
    if (t < 0 || t >= trackCount || t > 255)
        return -1;
    return t;
}

// Feature 505 (review 1, S1): the reader kinds of a track (CISOImage::Track::FSType, mapped by the plug-in)
// as far as an ISO 9660 record's file is concerned. Such a file goes to the track its sector lies in
// (SalIsoReadTrack); only a reader that reads it by its disc address may take it:
//   SAL_ISO_READER_ISO9660 - a track with an ISO 9660 part, alone or in a hybrid (the hybrid dispatches by
//                            the file's kind, a missing part refuses);
//   SAL_ISO_READER_RAW     - raw sectors read at the address (a Video CD's Form 2 stream track, 335 / 366);
//   SAL_ISO_READER_AUDIO   - an audio track (answers "not extractable", as before);
//   SAL_ISO_READER_OWN     - a reader that takes the number as its own: HFS+ (a catalog record index), UDF
//                            alone (an ICB location), Xbox (a volume sector), APFS - it would write another
//                            file's content under the name; refused.
enum
{
    SAL_ISO_READER_ISO9660 = 1,
    SAL_ISO_READER_RAW = 2,
    SAL_ISO_READER_AUDIO = 3,
    SAL_ISO_READER_OWN = 4,
};

inline bool SalIsoTrackTakesDiscAddress(int readerKind)
{
    return readerKind == SAL_ISO_READER_ISO9660 || readerKind == SAL_ISO_READER_RAW ||
           readerKind == SAL_ISO_READER_AUDIO;
}

template <class TExtentOffsetOf>
inline void SalIsoNoteFileStart(bool* covered, int trackCount, unsigned long extent, unsigned long long size,
                                bool discAddress, TExtentOffsetOf extentOffsetOf)
{
    if (covered == nullptr)
        return;
    int t = SalIsoFileStartTrack(trackCount, extent, size, discAddress, extentOffsetOf);
    if (t >= 0)
        covered[t] = true;
}

// Feature 336: does a track leave the listing incomplete because it is a Form 2 stream (feature 335:
// no file system, sectors 16..31 Mode 2 Form 2) that no listed file starts in? A Video CD's streams are
// extracted through its AVSEQnn files, which start in them; a stream no file refers to (in a session of
// its own, or a Video CD whose directory lost the entries) is in no listing - a whole unpack then fails
// and "Delete archive after unpacking" keeps the image.
inline bool SalIsoStreamTrackMarksListing(bool form2Stream, bool fileStartsInTrack)
{
    return form2Stream && !fileStartsInTrack;
}

// Feature 337: a file that starts in a stream does not cover all of it - a damaged or crafted directory
// record shorter than its stream extracts only its part. A stream a file starts in counts as covered only
// when every sector of the track that no such file reads is an empty Form 2 sector (2324 zero bytes of
// user data) and there are at most SAL_ISO_STREAM_GAP_SECTORS of them. Measured on real vcdimager Video
// CDs / SVCDs: each AVSEQnn file starts at its track's first sector and leaves the last 150 sectors (the
// next track's pregap, the post-gap before the lead-out) uncovered - all of them empty; the files' own
// margins are inside the files. A count alone cannot tell such a disc from a 64-sector stream whose file
// reads one sector; the content can.

// the sectors of a stream the uncovered part may have at most: a 150-sector pregap and a 150-sector
// post-gap (2 seconds each); more are not read - the listing is marked
const long long SAL_ISO_STREAM_GAP_SECTORS = 300;
// the bytes the unpack reads from each sector of a file (ISO 9660 logical blocks)
const long long SAL_ISO_FILE_SECTOR_SIZE = 2048;
// the user data of a Mode 2 Form 2 sector
const int SAL_ISO_FORM2_PAYLOAD = 2324;

// Feature 337: how many stored sectors of 'sectorSize' bytes a stream track holds, from byte 'start' of an
// image file of 'fileSize' bytes - a last sector stored only in part counts too (review 1: its bytes are
// checked; it cannot be read whole, so it marks the listing unless a file covers it). Fails closed on a
// wrong track-table end: an end at or before the start is unknown (the image's end is taken); a next
// track ('nextStart', -1 = none; for the last track the caller passes the end of the image's sector data -
// review 2) that starts later in the file than the end extends it (an end too small - the bytes up to the
// next track are checked too); nothing past the image file counts. 0 = no sector (the caller marks the
// listing).
inline long long SalIsoStreamTrackSectors(long long start, long long end, long long nextStart, long long fileSize,
                                          long long sectorSize)
{
    if (start < 0 || sectorSize <= 0 || fileSize < 0 || start >= fileSize)
        return 0;
    long long e = end > start ? end : fileSize;
    if (nextStart > e)
        e = nextStart;
    if (e > fileSize)
        e = fileSize;
    return (e - start) / sectorSize + ((e - start) % sectorSize != 0 ? 1 : 0);
}

// Feature 337: the sectors [first, end) of a stream track (counted from its first sector, the disc address
// 'trackFirst'; 'trackSectors' sectors) that a listed file of 'size' bytes starting at disc address
// 'extent' extracts whole - floor(size / 2048) sectors from the extent on, clipped to the track. Review 1:
// the unpack reads ceil(size / 2048) sectors (CRawFS::UnpackFile) but writes only size % 2048 bytes of the
// last one - the rest of that sector is not extracted, so it is left to the gap check. False (nothing
// covered): a file of less than one sector, no sectors, an extent before the track's first sector (the
// unpack's block number would wrap) or at or after its end.
// Feature 366: 'bytesPerSector' is what the unpack reads of each of the file's sectors - 2048, or 2324 for a
// Form 2 file (SalIsoXaIsForm2File; its listed size is sectors x 2324 - counted by 2048 it would cover 13 %
// more sectors than it reads). A value of 0 or below covers nothing.
inline bool SalIsoFileSectorSpan(unsigned long extent, unsigned long long size, unsigned long trackFirst,
                                 long long trackSectors, long long* first, long long* end,
                                 long long bytesPerSector = SAL_ISO_FILE_SECTOR_SIZE)
{
    if (first == nullptr || end == nullptr || trackSectors <= 0 || extent < trackFirst || bytesPerSector <= 0)
        return false;
    long long f = (long long)(extent - trackFirst);
    unsigned long long sectors = size / (unsigned long long)bytesPerSector;
    if (f >= trackSectors || sectors == 0)
        return false;
    unsigned long long room = (unsigned long long)(trackSectors - f);
    *first = f;
    *end = f + (long long)(sectors < room ? sectors : room);
    return true;
}

// Feature 337: the sectors [First, End) of stream track 'Track' a listed file reads
struct SalIsoStreamSpan
{
    int Track;
    long long First;
    long long End;
};

// Feature 337: sorts 'spans' by track and first sector and merges the overlapping or adjacent spans of a
// track (empty spans are dropped); returns the number of merged spans at the start of 'spans'.
inline int SalIsoMergeStreamSpans(SalIsoStreamSpan* spans, int n)
{
    if (spans == nullptr || n <= 0)
        return 0;
    std::sort(spans, spans + n, [](const SalIsoStreamSpan& a, const SalIsoStreamSpan& b)
              { return a.Track != b.Track ? a.Track < b.Track : a.First < b.First; });
    int m = 0;
    for (int i = 0; i < n; i++)
    {
        if (spans[i].End <= spans[i].First)
            continue;
        if (m > 0 && spans[m - 1].Track == spans[i].Track && spans[i].First <= spans[m - 1].End)
        {
            if (spans[i].End > spans[m - 1].End)
                spans[m - 1].End = spans[i].End;
        }
        else
            spans[m++] = spans[i];
    }
    return m;
}

// Feature 337: how many of the 'trackSectors' sectors of track 'track' no merged span (SalIsoMergeStreamSpans)
// covers.
inline long long SalIsoStreamUncovered(const SalIsoStreamSpan* merged, int n, int track, long long trackSectors)
{
    if (trackSectors <= 0)
        return 0;
    long long covered = 0;
    for (int i = 0; merged != nullptr && i < n; i++)
    {
        if (merged[i].Track != track)
            continue;
        long long f = merged[i].First < 0 ? 0 : merged[i].First;
        long long e = merged[i].End < trackSectors ? merged[i].End : trackSectors;
        if (e > f)
            covered += e - f;
    }
    return trackSectors - covered;
}

// Feature 337: the next run [*gapFirst, *gapEnd) of the sectors of track 'track' that no merged span covers, at
// or after '*cursor' (start with 0; it is moved past the run). False = no further run.
inline bool SalIsoStreamNextGap(const SalIsoStreamSpan* merged, int n, int track, long long trackSectors,
                                long long* cursor, long long* gapFirst, long long* gapEnd)
{
    if (cursor == nullptr || gapFirst == nullptr || gapEnd == nullptr)
        return false;
    long long pos = *cursor < 0 ? 0 : *cursor;
    for (int i = 0; merged != nullptr && i < n && pos < trackSectors; i++)
    {
        if (merged[i].Track != track || merged[i].End <= pos)
            continue;
        if (merged[i].First > pos)
        {
            *gapFirst = pos;
            *gapEnd = merged[i].First < trackSectors ? merged[i].First : trackSectors;
            *cursor = *gapEnd;
            return true;
        }
        pos = merged[i].End;
    }
    if (pos < trackSectors)
    {
        *gapFirst = pos;
        *gapEnd = trackSectors;
        *cursor = trackSectors;
        return true;
    }
    *cursor = pos;
    return false;
}

// Feature 337: where a stored sector of 'sectorRawSize' bytes holds its 2324 bytes of Form 2 user data
// (after the 8-byte subheader): 24 in a raw sector (2352 bytes, also with subchannel data after it), 8 in
// a 2336-byte Mode 2 sector; -1 = no Form 2 data can be stored (a stream track never has such a size).
inline long long SalIsoForm2PayloadOffset(long long sectorRawSize)
{
    if (sectorRawSize >= 2352)
        return 24;
    if (sectorRawSize == 2336)
        return 8;
    return -1;
}

// Feature 366: a Video CD / SVCD keeps its video files (MPEGAV/AVSEQnn.DAT, MPEG2/AVSEQnn.MPG) in Mode 2 Form 2
// sectors of 2324 user bytes; the ISO 9660 record gives them sectors x 2048 bytes and marks them in its CD-XA
// system-use record. The plug-in read every file 2048 bytes a sector - the video extracted cut (276 bytes of
// every 2324 lost, measured on vcdimager 2.0.1 discs). A Form 2 file is now read 2324 bytes a sector.

// CD-XA attribute bits (the record's attributes, big-endian; the low bits are permissions)
const unsigned SAL_ISO_XA_FORM1 = 0x0800;
const unsigned SAL_ISO_XA_FORM2 = 0x1000;
const unsigned SAL_ISO_XA_INTERLEAVED = 0x2000;
const unsigned SAL_ISO_XA_CDDA = 0x4000;
const unsigned SAL_ISO_XA_DIRECTORY = 0x8000;
// the CD-XA system-use record: owner group id (2), owner user id (2), attributes (2), "XA", file number (1),
// reserved (5)
const int SAL_ISO_XA_RECORD = 14;

// Feature 366: the CD-XA attributes of an ISO 9660 directory record - 'rec' holds the record's 'recLen' bytes
// (its length byte first). The system-use area starts after the 33-byte fixed part and the identifier (its
// length at byte 32), padded to an even offset; the XA record must lie whole in it with its signature "XA" at
// its bytes 6..7. False (attrs untouched) when the record has none.
inline bool SalIsoXaAttributes(const unsigned char* rec, long long recLen, unsigned& attrs)
{
    if (rec == nullptr || recLen < 34)
        return false;
    long long len = rec[0];
    if (len > recLen)
        len = recLen; // never past the bytes given
    long long idLen = rec[32];
    long long su = 33 + idLen + (idLen % 2 == 0 ? 1 : 0);
    if (su + SAL_ISO_XA_RECORD > len)
        return false;
    if (rec[su + 6] != 'X' || rec[su + 7] != 'A')
        return false;
    attrs = ((unsigned)rec[su + 4] << 8) | rec[su + 5];
    return true;
}

// Feature 366: do a file's CD-XA attributes say it is stored in Form 2 sectors only - the Form 2 bit set, the
// Form 1 bit (a mixed, interleaved file of both forms - its sectors would need a size each) and the
// directory bit clear? The interleaved bit does not matter (all its sectors are Form 2 then).
inline bool SalIsoXaIsForm2File(unsigned attrs)
{
    return (attrs & SAL_ISO_XA_FORM2) != 0 && (attrs & SAL_ISO_XA_FORM1) == 0 && (attrs & SAL_ISO_XA_DIRECTORY) == 0;
}

// Feature 366: does a track of 'sectorRawSize'-byte stored sectors, whose user data the plug-in reads after
// 'sectorHeaderSize' bytes, hold a Form 2 sector's 2324 user bytes there - the stored sector carries the
// subheader (2352 bytes and more: sync, header, subheader; 2336: subheader) and the header size is where the
// Form 2 user data starts? A cooked track (2048), a Mode 1 track (header 16) or a layout read from another
// place (Mode 2 / 2448 with a header of 16) does not - its files are read as before.
inline bool SalIsoTrackStoresForm2(long long sectorRawSize, long long sectorHeaderSize)
{
    long long at = SalIsoForm2PayloadOffset(sectorRawSize);
    return at >= 0 && at == sectorHeaderSize && at + SAL_ISO_FORM2_PAYLOAD <= sectorRawSize;
}

// Feature 366: the size a Form 2 file is listed and extracted with - the sectors its record's 'dataLength'
// spans (2048-byte logical blocks, rounded up) x 2324. 0 stays 0.
inline unsigned long long SalIsoForm2FileSize(unsigned long long dataLength)
{
    unsigned long long sectors = dataLength / SAL_ISO_FILE_SECTOR_SIZE + (dataLength % SAL_ISO_FILE_SECTOR_SIZE != 0 ? 1 : 0);
    return sectors * SAL_ISO_FORM2_PAYLOAD;
}

// Feature 367 (review 1): a sector whose subheader says Form 1 but whose EDC does not check is not known to be
// Form 1 - its bytes after the 2048 read may be user data (a crafted or damaged subheader); SalIsoSectorScanAdd
// does not count it as read whole.
const int SAL_ISO_SECTOR_FORM1_UNSURE = 3;

// Feature 367 (review 1): the CD-ROM EDC of 'n' bytes (ECMA-130: CRC-32, polynomial
// (x^16 + x^15 + x^2 + 1)(x^16 + x^2 + x + 1), bits taken least significant first - 0xD8018001 reflected -,
// starting from 0). Checked on the real vcdimager 2.0.1 discs: all 300 Form 1 sectors of each verify.
inline unsigned int SalIsoCdEdc(const unsigned char* p, long long n)
{
    unsigned int e = 0;
    if (p == nullptr)
        return 0;
    for (long long i = 0; i < n; i++)
    {
        e ^= p[i];
        for (int k = 0; k < 8; k++)
            e = (e >> 1) ^ ((e & 1) != 0 ? 0xD8018001u : 0u);
    }
    return e;
}

// Feature 367 (review 1): may a sector whose subheader says Form 1 count as read whole with its 2048 user bytes?
// 'raw' holds the stored sector of 'sectorRawSize' bytes from its start ('len' bytes read). Yes when its EDC
// checks (stored little-endian after the user data; it covers the subheader and the user data - in a raw sector
// from byte 16, in a 2336-byte sector from byte 0): a true Form 1 sector, whose remaining bytes are EDC / ECC. Yes
// also when the 276 bytes after the 2048 user bytes (the rest of what a Form 2 sector would hold) are all zero -
// nothing is left unread. Anything else - a short read, a size that holds no subheader - no (fails closed).
inline bool SalIsoForm1SectorWhole(const unsigned char* raw, long long len, long long sectorRawSize)
{
    long long pay = SalIsoForm2PayloadOffset(sectorRawSize);
    if (raw == nullptr || pay < 0 || len < pay + SAL_ISO_FORM2_PAYLOAD)
        return false;
    long long edcFrom = sectorRawSize >= 2352 ? 16 : 0;
    long long edcAt = pay + 2048;
    unsigned int stored = (unsigned int)raw[edcAt] | ((unsigned int)raw[edcAt + 1] << 8) |
                          ((unsigned int)raw[edcAt + 2] << 16) | ((unsigned int)raw[edcAt + 3] << 24);
    if (SalIsoCdEdc(raw + edcFrom, edcAt - edcFrom) == stored)
        return true;
    for (long long i = edcAt; i < pay + SAL_ISO_FORM2_PAYLOAD; i++)
    {
        if (raw[i] != 0)
            return false;
    }
    return true;
}

// Feature 367: a file stored in Form 2 sectors that SalIsoXaIsForm2File does not recognise - no CD-XA record
// (a plain ISO 9660 directory pointing into a Video CD's stream), mixed attributes (Form 1 + Form 2, as
// interleaved game streams), a Form 1 first sector followed by Form 2 sectors - was read 2048 bytes a sector
// (276 bytes of each Form 2 sector lost) and its stream counted as extracted. Such a file is now examined at
// listing: the subheader of each of its sectors decides what is read of it.

// Feature 367: is a listed ISO 9660 file examined sector by sector? Not when feature 366 already reads it as
// Form 2 ('readAsForm2'), when its track does not store Form 2 user data where the plug-in reads user data
// ('trackStoresForm2', SalIsoTrackStoresForm2) or when it has no bytes. Otherwise yes when it starts in a
// Form 2 stream track ('startsInStream', feature 336), when its CD-XA attributes ('xaKnown', 'xaAttrs') carry
// the Form 2 bit and not the directory bit (also with the Form 1 bit), or when its first sector is a Form 2
// sector ('firstSectorForm2'). A plain Mode 2 Form 1 disc's files have none of these - they cost one read of
// their first sector's head, never a read of all their sectors.
inline bool SalIsoFileNeedsSectorScan(bool readAsForm2, bool trackStoresForm2, unsigned long long dataLength,
                                      bool startsInStream, bool xaKnown, unsigned xaAttrs, bool firstSectorForm2)
{
    if (readAsForm2 || !trackStoresForm2 || dataLength == 0)
        return false;
    if (startsInStream || firstSectorForm2)
        return true;
    return xaKnown && (xaAttrs & SAL_ISO_XA_FORM2) != 0 && (xaAttrs & SAL_ISO_XA_DIRECTORY) == 0;
}

// Feature 367: the result of examining a file's sectors in order (SalIsoSectorScanInit, then
// SalIsoSectorScanAdd with SalIsoSectorForm of each sector). The reader writes per sector: 2324 bytes of a
// Form 2 sector, 2048 of any other - of a last sector that is not Form 2, only the record's remaining bytes.
struct SalIsoSectorScan
{
    unsigned long long Sectors; // the sectors the record spans: ceil(length / 2048)
    unsigned long long LastLen; // the record's bytes in its last sector (1..2048)
    unsigned long long Seen;    // sectors added
    unsigned long long Form2;   // Form 2 sectors among them
    unsigned long long Whole;   // the leading run of sectors the reader reads whole
    bool Stopped;               // the leading run has ended
    int LastForm;               // the form of the last sector added
};

inline void SalIsoSectorScanInit(SalIsoSectorScan& s, unsigned long long dataLength)
{
    s.Sectors = dataLength / SAL_ISO_FILE_SECTOR_SIZE + (dataLength % SAL_ISO_FILE_SECTOR_SIZE != 0 ? 1 : 0);
    s.LastLen = dataLength - (s.Sectors > 0 ? (s.Sectors - 1) * SAL_ISO_FILE_SECTOR_SIZE : 0);
    s.Seen = 0;
    s.Form2 = 0;
    s.Whole = 0;
    s.Stopped = false;
    s.LastForm = SAL_ISO_SECTOR_UNKNOWN;
}

// Adds the next sector's form (sectors past s.Sectors are ignored). The leading run of sectors read whole
// (what the stream coverage of feature 337 may count) takes a Form 2 sector, and a Form 1 sector (its 2048
// bytes are all its user data; the caller passes SAL_ISO_SECTOR_FORM1 only when SalIsoForm1SectorWhole holds,
// else SAL_ISO_SECTOR_FORM1_UNSURE - review 1) unless the record ends inside it; it stops at the first other
// sector (unknown, Form 1 unsure) - whether 276 bytes of it are lost cannot be told: the gap check reads it
// (fails closed). Every sector that is not Form 2 is read 2048 bytes.
inline void SalIsoSectorScanAdd(SalIsoSectorScan& s, int form)
{
    if (s.Seen >= s.Sectors)
        return;
    bool last = s.Seen + 1 == s.Sectors;
    s.Seen++;
    s.LastForm = form;
    if (form == SAL_ISO_SECTOR_FORM2)
        s.Form2++;
    bool whole = form == SAL_ISO_SECTOR_FORM2 ||
                 (form == SAL_ISO_SECTOR_FORM1 && (!last || s.LastLen == SAL_ISO_FILE_SECTOR_SIZE));
    if (!s.Stopped && whole)
        s.Whole++;
    else
        s.Stopped = true;
}

// What the scan decides: the file stays as before (no Form 2 sector), is read as a Form 2 file (every sector
// Form 2 - as feature 366's files) or sector by sector (mixed). A scan that did not see every sector decides
// nothing (stays as before).
const int SAL_ISO_SCAN_NONE = 0;
const int SAL_ISO_SCAN_FORM2 = 1;
const int SAL_ISO_SCAN_MIXED = 2;
inline int SalIsoSectorScanKind(const SalIsoSectorScan& s)
{
    if (s.Sectors == 0 || s.Seen != s.Sectors || s.Form2 == 0)
        return SAL_ISO_SCAN_NONE;
    return s.Form2 == s.Sectors ? SAL_ISO_SCAN_FORM2 : SAL_ISO_SCAN_MIXED;
}

// The size the file is listed and extracted with: 2324 bytes of each Form 2 sector, 2048 of each other one
// before the last, and of a last sector that is not Form 2 the record's remaining bytes. Equals the record's
// length when no sector is Form 2 and SalIsoForm2FileSize when all are.
inline unsigned long long SalIsoSectorScanSize(const SalIsoSectorScan& s)
{
    if (s.Sectors == 0)
        return 0;
    if (s.Seen != s.Sectors) // not every sector seen: the record's length (nothing decided)
        return (s.Sectors - 1) * SAL_ISO_FILE_SECTOR_SIZE + s.LastLen;
    bool lastForm2 = s.LastForm == SAL_ISO_SECTOR_FORM2;
    unsigned long long others = s.Sectors - s.Form2; // sectors that are not Form 2
    if (lastForm2)
        return s.Form2 * SAL_ISO_FORM2_PAYLOAD + others * SAL_ISO_FILE_SECTOR_SIZE;
    return s.Form2 * SAL_ISO_FORM2_PAYLOAD + (others - 1) * SAL_ISO_FILE_SECTOR_SIZE + s.LastLen;
}

// Feature 337: is a sector's Form 2 user data ('len' bytes read) empty - read whole and all zero? A short
// read is not (fails closed); a Form 1 sector's ECC lies in these bytes, so it never passes as empty.
inline bool SalIsoPayloadEmpty(const unsigned char* payload, long long len)
{
    if (payload == nullptr || len != SAL_ISO_FORM2_PAYLOAD)
        return false;
    for (int i = 0; i < SAL_ISO_FORM2_PAYLOAD; i++)
    {
        if (payload[i] != 0)
            return false;
    }
    return true;
}

// Feature 337: does a stream track that a listed file starts in leave the listing incomplete? Yes when it
// has no sector, when more than SAL_ISO_STREAM_GAP_SECTORS of its sectors are uncovered (they are not
// read), or when an uncovered sector is not empty ('gapsEmpty' false - also an unreadable one).
inline bool SalIsoStreamGapsMark(long long trackSectors, long long uncovered, bool gapsEmpty)
{
    if (trackSectors <= 0 || uncovered < 0 || uncovered > SAL_ISO_STREAM_GAP_SECTORS)
        return true;
    return !gapsEmpty;
}

// Feature 340: how many tracks of the image's track table ('trackCount' tracks) a session starting at
// track 'first' gets, when the image says it holds 'declared' tracks (an NRG SINF chunk: an unsigned
// 32-bit count - read as an int before, 0xFFFFFFFF became -1). At most the tracks left from 'first' (none
// when 'first' is outside the table), so the listing never looks past the table; 'fits' = the declared
// count is no more than the tracks left (a count that does not fit leaves the listing incomplete).
inline int SalIsoSessionTracks(int first, unsigned int declared, int trackCount, bool& fits)
{
    long long left = (first >= 0 && first < trackCount) ? (long long)trackCount - first : 0;
    fits = (long long)declared <= left;
    return (int)(fits ? (long long)declared : left);
}

// Feature 353: a later session's volume descriptors start at its own sector 16, so a file holding no more
// than this many whole sectors past the listed volume cannot hold another volume.
const long long SAL_ISO_LATER_VOLUME_SECTOR = 16;
// the bytes of a primary volume descriptor SalIsoPvdVolumeSectors needs
const long long SAL_ISO_PVD_BYTES = 132;

// Feature 353: the size in sectors of the volume a primary volume descriptor describes - 'desc' holds the
// first 'len' bytes of the descriptor (the user data of the volume's sector 16). True only for a valid
// primary volume descriptor (type 1, "CD001", version 1) whose two copies of the volume space size (bytes
// 80..83 little-endian, 84..87 big-endian) agree and whose logical block size (128..129 little-endian,
// 130..131 big-endian) is 2048 - one block a CD sector; 'sectors' is left untouched otherwise.
inline bool SalIsoPvdVolumeSectors(const unsigned char* desc, long long len, unsigned long long& sectors)
{
    if (desc == nullptr || len < SAL_ISO_PVD_BYTES)
        return false;
    if (desc[0] != 1 || desc[1] != 'C' || desc[2] != 'D' || desc[3] != '0' || desc[4] != '0' || desc[5] != '1' ||
        desc[6] != 1)
        return false;
    unsigned long le = (unsigned long)desc[80] | ((unsigned long)desc[81] << 8) | ((unsigned long)desc[82] << 16) |
                       ((unsigned long)desc[83] << 24);
    unsigned long be = (unsigned long)desc[87] | ((unsigned long)desc[86] << 8) | ((unsigned long)desc[85] << 16) |
                       ((unsigned long)desc[84] << 24);
    unsigned int blockLe = (unsigned int)desc[128] | ((unsigned int)desc[129] << 8);
    unsigned int blockBe = (unsigned int)desc[131] | ((unsigned int)desc[130] << 8);
    if (le != be || blockLe != 2048 || blockBe != 2048)
        return false;
    sectors = le;
    return true;
}

// Feature 353: does an .img opened without its .ccd leave the listing incomplete? 'raw' = the .ccd could
// not be opened and the file starts with the CD sync pattern (a raw dump, as CloneCD writes it; an image of
// 2048-byte sectors is a plain disk image - never marked). The plain detection lists the volume at sector
// 16 only (a multi-session dump's first session); a later session lies past it. Marked when the volume's
// size is not known ('volumeKnown' false - fails closed), when the stored sector size is not positive, or
// when the file holds more than SAL_ISO_LATER_VOLUME_SECTOR whole sectors (of 'sectorRawSize' bytes, from
// 'dataOffset') past the volume's 'volumeSectors'. Review 1: also when the file ends within the volume the
// descriptor claims - the size cannot be trusted then (a damaged or crafted descriptor claiming more than
// the first session hides the later one); a truncated image kept loses nothing (feature 338).
inline bool SalIsoNoCcdRestMarks(bool raw, bool volumeKnown, unsigned long long volumeSectors, long long fileSize,
                                 long long dataOffset, long long sectorRawSize)
{
    if (!raw)
        return false;
    if (!volumeKnown || sectorRawSize <= 0)
        return true;
    long long whole = fileSize > dataOffset && dataOffset >= 0 ? (fileSize - dataOffset) / sectorRawSize : 0;
    return (unsigned long long)whole < volumeSectors ||
           (unsigned long long)whole > volumeSectors + (unsigned long long)SAL_ISO_LATER_VOLUME_SECTOR;
}

// Feature 354: the most sectors of a cooked image's rest past its volume that are read to see that the rest
// is zero bytes only (1 MiB: xorriso's native padding outside the volume measured 168 sectors, isohybrid
// aligns the file to 1 MiB); a longer rest is not read and marks the listing.
const long long SAL_ISO_ZERO_REST_SECTORS = 512;
// the bytes of a cooked sector
const long long SAL_ISO_COOKED_SECTOR = 2048;

// what SalIsoCookedRestDecision tells the plug-in to do with the listing
enum
{
    SAL_ISO_REST_KEEP_LISTING = 0, // the rest cannot hold a later volume (or the rule does not apply)
    SAL_ISO_REST_MARK = 1,         // mark the listing incomplete
    SAL_ISO_REST_CHECK = 2,        // read checkBytes from checkFrom; mark unless all read and all zero
};

// Feature 354: a cooked image (no CD sync pattern at its start, 2048-byte sectors from offset 0) opened by
// the plain detection lists the volume whose descriptor is at sector 16 only - a multi-session image's
// first session; a later session lies past it. 'iso9660' = sector 16 holds an ISO 9660 primary descriptor
// header (type 1, "CD001"; false for a UDF-only image - the rule does not apply, the listing is kept);
// 'volumeKnown' / 'volumeSectors' = SalIsoPvdVolumeSectors read its size; 'fileSize' = the file's bytes.
// MARK when the size is not known, the file size is negative, or the file holds fewer whole sectors than
// the volume (a size that cannot be trusted, as SalIsoNoCcdRestMarks); KEEP_LISTING when it holds at most
// SAL_ISO_LATER_VOLUME_SECTOR whole sectors past the volume; MARK when the bytes past the volume are more
// than SAL_ISO_ZERO_REST_SECTORS sectors (not all checked - fails closed); else CHECK: 'checkFrom' /
// 'checkBytes' = the bytes from the volume's end to the end of the file (a rest of zero bytes only holds
// neither a later volume, whose descriptors are not zero, nor data). The outputs are set for CHECK only.
inline int SalIsoCookedRestDecision(bool iso9660, bool volumeKnown, unsigned long long volumeSectors,
                                    long long fileSize, long long& checkFrom, long long& checkBytes)
{
    if (!iso9660)
        return SAL_ISO_REST_KEEP_LISTING;
    if (!volumeKnown || fileSize < 0)
        return SAL_ISO_REST_MARK;
    unsigned long long whole = (unsigned long long)(fileSize / SAL_ISO_COOKED_SECTOR);
    if (whole < volumeSectors)
        return SAL_ISO_REST_MARK;
    if (whole - volumeSectors <= (unsigned long long)SAL_ISO_LATER_VOLUME_SECTOR)
        return SAL_ISO_REST_KEEP_LISTING;
    // whole >= volumeSectors, so volumeSectors * 2048 <= fileSize: no overflow
    long long from = (long long)volumeSectors * SAL_ISO_COOKED_SECTOR;
    long long rest = fileSize - from;
    if (rest > SAL_ISO_ZERO_REST_SECTORS * SAL_ISO_COOKED_SECTOR)
        return SAL_ISO_REST_MARK;
    checkFrom = from;
    checkBytes = rest;
    return SAL_ISO_REST_CHECK;
}

// Feature 354: are all 'len' bytes of 'data' zero? (a null 'data' with bytes to check is not)
inline bool SalIsoBytesAllZero(const unsigned char* data, long long len)
{
    if (len <= 0)
        return true;
    if (data == nullptr)
        return false;
    for (long long i = 0; i < len; i++)
        if (data[i] != 0)
            return false;
    return true;
}

// Feature 355: the user-data bytes of each raw sector past the volume SalIsoRawRestDecision has read (one
// ISO 9660 block - a later volume's descriptor lies within them also when its sectors are Mode 2 XA and the
// opened layout is Mode 1, 8 bytes earlier)
const long long SAL_ISO_RAW_REST_READ = 2048;

// Feature 355: a raw image (the file starts with the CD sync pattern) opened by the plain detection under any
// name but an .img whose .ccd is missing (353's SalIsoNoCcdRestMarks) lists the volume whose descriptor is at
// the opened layout's sector 16 only - a multi-session image's first session; a later session, or audio
// tracks of a .bin without its .cue, lie past it. 'volumeKnown' / 'volumeSectors' = SalIsoPvdVolumeSectors of
// that descriptor; 'fileSize' = the file's bytes; 'dataOffset' / 'sectorRawSize' = the opened layout's offset
// of sector 0 and stored sector size. MARK when the size is not known (no ISO 9660 descriptor - fails
// closed), the sector size is not positive, the file size or offset is negative, or the file holds fewer
// whole sectors than the volume (a size that cannot be trusted, as 353); KEEP_LISTING when it holds at most
// SAL_ISO_LATER_VOLUME_SECTOR whole sectors past the volume; MARK when more than SAL_ISO_ZERO_REST_SECTORS lie
// past it (not all checked); else CHECK: read SAL_ISO_RAW_REST_READ bytes of user data of each of 'sectors'
// sectors from 'firstSector' at the layout, and mark unless every read is whole and zero bytes only (a raw
// sector's sync, header and error correction are never all zero, so the user data is what is checked; a
// post-gap or run-out holds zero user data, a later volume's descriptor and audio do not). A partial sector
// at the end of the file is not counted. The outputs are set for CHECK only.
inline int SalIsoRawRestDecision(bool volumeKnown, unsigned long long volumeSectors, long long fileSize,
                                 long long dataOffset, long long sectorRawSize, long long& firstSector,
                                 long long& sectors)
{
    if (!volumeKnown || sectorRawSize <= 0 || fileSize < 0 || dataOffset < 0)
        return SAL_ISO_REST_MARK;
    unsigned long long whole =
        fileSize > dataOffset ? (unsigned long long)((fileSize - dataOffset) / sectorRawSize) : 0;
    if (whole < volumeSectors)
        return SAL_ISO_REST_MARK;
    unsigned long long past = whole - volumeSectors;
    if (past <= (unsigned long long)SAL_ISO_LATER_VOLUME_SECTOR)
        return SAL_ISO_REST_KEEP_LISTING;
    if (past > (unsigned long long)SAL_ISO_ZERO_REST_SECTORS)
        return SAL_ISO_REST_MARK;
    // whole >= volumeSectors and whole fits a long long, so volumeSectors does too
    firstSector = (long long)volumeSectors;
    sectors = (long long)past;
    return SAL_ISO_REST_CHECK;
}

// Feature 357: the check of CISOImage::Open's plain detection (no table of sessions read) that opened the file,
// in the order the detection tries them
enum
{
    SAL_ISO_PLAIN_NONE = 0, // no check opened the file
    SAL_ISO_PLAIN_ISO,      // CheckForISO - at the detected layout (without a raw start: cooked from offset 0, 354)
    SAL_ISO_PLAIN_NRG,      // CheckForNRG - sector 0 at 0x4B000
    SAL_ISO_PLAIN_2336,     // CheckFor2336 - Mode 2 sectors of 2336 bytes
    SAL_ISO_PLAIN_NCD,      // CheckForNCD - sector 0 at 0x16E4E
    SAL_ISO_PLAIN_PDI,      // CheckForPDI - sector 0 at 0x130
    SAL_ISO_PLAIN_ECDC,     // CheckForECDC - Easy CD Creator: 2352-byte sectors, sync and header zeroed
    SAL_ISO_PLAIN_CIF,      // CheckForCIF - RIFF chunks, then sectors of 2056 bytes
    SAL_ISO_PLAIN_C2D,      // CheckForC2D - WinOnCD (0x20000; 0x76220 Mode 2) and Roxio (0x120)
    SAL_ISO_PLAIN_CIF2332,  // CheckForCIF2332 - sectors of 2332 bytes
    SAL_ISO_PLAIN_XBOX,     // CheckForXbox - XDVDFS
    SAL_ISO_PLAIN_MDF,      // CheckForMDF - needs the sync pattern at offset 0
    SAL_ISO_PLAIN_HFS,      // CheckForHFS
    SAL_ISO_PLAIN_APFS,     // CheckForAPFS
};

// Feature 357: does feature 355's rule of the rest past the listed volume (SalIsoRawRestDecision at the opened
// layout) apply to an image the plain detection opened? 'rawStart' = the file starts with the CD sync pattern;
// 'ccdMissing' = an .img whose .ccd could not be opened; 'layout' = SAL_ISO_PLAIN_*. A raw start applies as 355
// decided (any layout) unless the .ccd is missing (353's rule). Without a raw start the rule applies to the CD
// layouts whose listed volume is an ISO 9660 volume at the layout's sector 16 and whose sectors carry the user
// data at a fixed place - NRG offset, 2336, NCD, PDI, ECDC, CIF, C2D, CIF 2332: a later session of a
// multi-session disc lies past that volume. Not to ISO (cooked from offset 0 - 354's rule), Xbox (XDVDFS: no ISO
// 9660 size, no sessions), HFS, APFS (no CD sessions), MDF (it needs the sync pattern at offset 0, which is a raw
// start unless sector 0's mode byte is neither 1 nor 2 - such a file is left as before) or an unknown value.
inline bool SalIsoPlainRawRuleApplies(bool rawStart, bool ccdMissing, int layout)
{
    if (rawStart)
        return !ccdMissing;
    switch (layout)
    {
    case SAL_ISO_PLAIN_NRG:
    case SAL_ISO_PLAIN_2336:
    case SAL_ISO_PLAIN_NCD:
    case SAL_ISO_PLAIN_PDI:
    case SAL_ISO_PLAIN_ECDC:
    case SAL_ISO_PLAIN_CIF:
    case SAL_ISO_PLAIN_C2D:
    case SAL_ISO_PLAIN_CIF2332:
        return true;
    default:
        return false;
    }
}

// Feature 356: a cooked image whose sector 16 holds the UDF volume recognition sequence and no ISO 9660
// primary descriptor (a UDF-only image - IMAPI2FS, mkudffs, Blu-ray) is listed from its UDF descriptors (the
// plug-in's CUDF reads 2048-byte blocks, the anchor at sector 256 first). Feature 354's rule needs the
// volume's size; here it is read from the UDF structures (ECMA-167 / OSTA UDF), all in 2048-byte sectors:
//   - the anchor volume descriptor pointer at sector 256 names the main and the reserve volume descriptor
//     sequence; a closed volume has its own anchors also at its last sector and 256 before it;
//   - the partition descriptors of the main sequence give each partition's start and length;
//   - a volume with a virtual partition (VAT, sequentially written media) claims the whole medium in its
//     partition descriptor, and its last recorded sector is the VAT's (extended) file entry.
// Measured (fix-log of 356): every plain image ends with its own anchor at its last sector or, VAT (open or
// closed), with its VAT there; IMAPI2FS fills the sectors past its reserve sequence with its own anchors.

// the anchor's sector; the most sectors of the main descriptor sequence read for its partition descriptors
const long long SAL_ISO_UDF_ANCHOR_SECTOR = 256;
const long long SAL_ISO_UDF_VDS_READ = 64;
// descriptor tag identifiers
const unsigned int SAL_ISO_UDF_TAG_ANCHOR = 2;
const unsigned int SAL_ISO_UDF_TAG_PARTITION = 5;
const unsigned int SAL_ISO_UDF_TAG_LOGICAL_VOLUME = 6;
const unsigned int SAL_ISO_UDF_TAG_TERMINATING = 8;
const unsigned int SAL_ISO_UDF_TAG_FILE_ENTRY = 261;
const unsigned int SAL_ISO_UDF_TAG_EXT_FILE_ENTRY = 266;

inline unsigned long SalIsoUdfLe32(const unsigned char* p)
{
    return (unsigned long)p[0] | ((unsigned long)p[1] << 8) | ((unsigned long)p[2] << 16) |
           ((unsigned long)p[3] << 24);
}

// Is the descriptor tag in the first 16 of 'len' bytes of 'sec' a valid tag of identifier 'id' recorded at
// 'location'? The identifier (bytes 0-1), the checksum (byte 4 = the sum of bytes 0-3 and 5-15, modulo 256)
// and the tag location (bytes 12-15) are checked; the descriptor CRC is not (as the plug-in's UDF reader).
inline bool SalIsoUdfTagValid(const unsigned char* sec, long long len, unsigned int id, unsigned long long location)
{
    if (sec == nullptr || len < 16)
        return false;
    if (((unsigned int)sec[0] | ((unsigned int)sec[1] << 8)) != id)
        return false;
    unsigned int sum = 0;
    for (int i = 0; i < 16; i++)
        if (i != 4)
            sum += sec[i];
    if ((sum & 0xFF) != sec[4])
        return false;
    return (unsigned long long)SalIsoUdfLe32(sec + 12) == location;
}

// the descriptor sequences an anchor names (extent lengths in bytes, locations in sectors)
struct SalIsoUdfAnchor
{
    unsigned long MainLength;
    unsigned long MainLocation;
    unsigned long ReserveLength;
    unsigned long ReserveLocation;
};

// Is 'sec' (its first 'len' bytes) a valid anchor recorded at sector 'at'? Fills 'a' only then.
inline bool SalIsoUdfReadAnchor(const unsigned char* sec, long long len, unsigned long long at, SalIsoUdfAnchor& a)
{
    if (len < 32 || !SalIsoUdfTagValid(sec, len, SAL_ISO_UDF_TAG_ANCHOR, at))
        return false;
    a.MainLength = SalIsoUdfLe32(sec + 16);
    a.MainLocation = SalIsoUdfLe32(sec + 20);
    a.ReserveLength = SalIsoUdfLe32(sec + 24);
    a.ReserveLocation = SalIsoUdfLe32(sec + 28);
    return true;
}

// Is 'sec' an anchor of the volume whose anchor at sector 256 is 'vol' - valid at sector 'at' and naming the
// same two descriptor sequences? (A later or joined volume's anchors name its own sequences.)
inline bool SalIsoUdfAnchorOf(const unsigned char* sec, long long len, unsigned long long at, const SalIsoUdfAnchor& vol)
{
    SalIsoUdfAnchor a;
    return SalIsoUdfReadAnchor(sec, len, at, a) && a.MainLength == vol.MainLength &&
           a.MainLocation == vol.MainLocation && a.ReserveLength == vol.ReserveLength &&
           a.ReserveLocation == vol.ReserveLocation;
}

// the sector after an extent of 'lengthBytes' bytes from sector 'location'
inline unsigned long long SalIsoUdfExtentEnd(unsigned long location, unsigned long lengthBytes)
{
    return (unsigned long long)location + ((unsigned long long)lengthBytes + 2047) / 2048;
}

// the sector after the anchor at 256 and both descriptor sequences it names
inline unsigned long long SalIsoUdfDescriptorsEnd(const SalIsoUdfAnchor& a)
{
    unsigned long long end = (unsigned long long)SAL_ISO_UDF_ANCHOR_SECTOR + 1;
    end = (std::max)(end, SalIsoUdfExtentEnd(a.MainLocation, a.MainLength));
    end = (std::max)(end, SalIsoUdfExtentEnd(a.ReserveLocation, a.ReserveLength));
    return end;
}

// Is 'sec' a valid partition descriptor recorded at sector 'at'? Then 'start' = its starting sector and
// 'end' = the sector after its last (start + length, bytes 188-191 and 192-195).
inline bool SalIsoUdfPartition(const unsigned char* sec, long long len, unsigned long long at, unsigned long& start,
                               unsigned long long& end)
{
    if (len < 196 || !SalIsoUdfTagValid(sec, len, SAL_ISO_UDF_TAG_PARTITION, at))
        return false;
    start = SalIsoUdfLe32(sec + 188);
    end = (unsigned long long)start + SalIsoUdfLe32(sec + 192);
    return true;
}

// Is 'sec' a valid logical volume descriptor recorded at sector 'at' with a virtual partition map - a type 2
// map (byte 0 = 2, byte 1 = its length) whose partition type identifier (bytes 5.. of the map) is
// "*UDF Virtual Partition"? The maps (from byte 440, the table's length at 264, their count at 268) are
// walked within 'len' bytes only.
inline bool SalIsoUdfLvdHasVirtualMap(const unsigned char* sec, long long len, unsigned long long at)
{
    if (len < 440 || !SalIsoUdfTagValid(sec, len, SAL_ISO_UDF_TAG_LOGICAL_VOLUME, at))
        return false;
    static const char virt[] = "*UDF Virtual Partition";
    const long long idLen = (long long)sizeof(virt) - 1;
    unsigned long count = SalIsoUdfLe32(sec + 268);
    long long end = 440 + (long long)SalIsoUdfLe32(sec + 264);
    if (end > len)
        end = len;
    long long off = 440;
    for (unsigned long i = 0; i < count && off + 2 <= end; i++)
    {
        long long mapLen = sec[off + 1];
        if (mapLen < 2 || off + mapLen > end)
            break;
        if (sec[off] == 2 && 5 + idLen <= mapLen)
        {
            bool same = true;
            for (long long k = 0; k < idLen && same; k++)
                same = sec[off + 5 + k] == (unsigned char)virt[k];
            if (same)
                return true;
        }
        off += mapLen;
    }
    return false;
}

// Is 'sec' a valid (extended) file entry of the partition starting at 'partitionStart', read from sector
// 'at'? (Its tag location is the logical block within the partition.) The VAT of an open VAT volume.
inline bool SalIsoUdfFileEntryAt(const unsigned char* sec, long long len, unsigned long partitionStart,
                                 unsigned long long at)
{
    if (at < partitionStart)
        return false;
    unsigned long long block = at - partitionStart;
    return SalIsoUdfTagValid(sec, len, SAL_ISO_UDF_TAG_FILE_ENTRY, block) ||
           SalIsoUdfTagValid(sec, len, SAL_ISO_UDF_TAG_EXT_FILE_ENTRY, block);
}

// Feature 356: does the file end with the volume - is its last whole sector 'last' (its first 'len' bytes in
// 'sec') an anchor of the volume (never the anchor at 256 itself) or, for a volume with a virtual partition
// map, a file entry of the partition starting at 'partitionStart' (an open VAT volume's VAT)? Only the last
// sector counts: the sector 256 before it is no proof - IMAPI2FS fills every sector past its reserve
// sequence with the volume's anchors, so data appended after such a volume would find one there (review 1).
inline bool SalIsoUdfClosesFile(const unsigned char* sec, long long len, unsigned long long last,
                                const SalIsoUdfAnchor& vol, bool virtualMap, unsigned long partitionStart)
{
    if (last <= (unsigned long long)SAL_ISO_UDF_ANCHOR_SECTOR || len != SAL_ISO_COOKED_SECTOR)
        return false; // a sector not read whole proves nothing
    return SalIsoUdfAnchorOf(sec, len, last, vol) ||
           (virtualMap && SalIsoUdfFileEntryAt(sec, len, partitionStart, last));
}

// What the plug-in read of a UDF-only cooked image:
//   AnchorKnown    the anchor at sector 256 is valid (Anchor = its sequences)
//   PartitionKnown the main sequence (at most SAL_ISO_UDF_VDS_READ sectors) holds a valid partition
//                  descriptor (PartitionStart = the first one's start)
//   DescriptorsEnd the sector after the anchor at 256, both sequences and every partition found
//   ClosedAtEnd    SalIsoUdfClosesFile of the file's last whole sector: the volume ends where the file ends
//   VirtualMap     the logical volume descriptor has a virtual partition map (a VAT volume)
struct SalIsoUdfVolume
{
    bool AnchorKnown;
    SalIsoUdfAnchor Anchor;
    bool PartitionKnown;
    unsigned long PartitionStart;
    unsigned long long DescriptorsEnd;
    bool ClosedAtEnd;
    bool VirtualMap;
};

// Feature 356: what to do with the listing of a UDF-only cooked image of 'fileSize' bytes. MARK when the
// anchor at 256 or a partition descriptor is not known (the volume's end cannot be read - fails closed) or
// the file size is negative; KEEP_LISTING when the volume closes at the file's end; MARK for a VAT volume
// that does not (its partition claims the whole medium, so the descriptors do not tell where it ends -
// review 2); else feature 354's rule with the descriptors' end as the volume's size (more than 16 whole
// sectors past it are read, up to 512; fewer whole sectors than it mark). For CHECK, every sector of the rest
// must pass SalIsoUdfRestSectorEmpty.
inline int SalIsoUdfRestDecision(const SalIsoUdfVolume& v, long long fileSize, long long& checkFrom,
                                 long long& checkBytes)
{
    if (!v.AnchorKnown || !v.PartitionKnown || fileSize < 0)
        return SAL_ISO_REST_MARK;
    if (v.ClosedAtEnd)
        return SAL_ISO_REST_KEEP_LISTING;
    if (v.VirtualMap)
        return SAL_ISO_REST_MARK;
    return SalIsoCookedRestDecision(true, true, v.DescriptorsEnd, fileSize, checkFrom, checkBytes);
}

// Feature 356: is a sector of the rest past a UDF volume empty - zero bytes only, or a whole sector holding
// an anchor of this volume (as IMAPI2FS fills the rest) at its own sector 'at'? Anything else (data, a later
// volume, a sparing table) is not.
inline bool SalIsoUdfRestSectorEmpty(const unsigned char* sec, long long len, unsigned long long at,
                                     const SalIsoUdfAnchor& vol)
{
    if (SalIsoBytesAllZero(sec, len))
        return true;
    return len == SAL_ISO_COOKED_SECTOR && SalIsoUdfAnchorOf(sec, len, at, vol);
}
