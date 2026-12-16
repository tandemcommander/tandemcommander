// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salundeletedisk.h
//
// The bounds of the on-disk NTFS, FAT and exFAT structures the Undelete plug-in
// reads (feature 489). Header-only, no globals; for the plug-in
// (src/plugins/undelete/library: ntfs.h, fat.h, exfat.h, volume.h, dataruns.h,
// stream.h) and saltests.
//
// Undelete reads a volume - or any file the user opens as a disk image - and
// builds its listing from the structures it finds there. Before this feature
// it used the numbers it read as indexes, offsets and lengths without checking
// them: an NTFS extension record's base-record number indexed the MFT array (a
// pointer was written past its end), an attribute of length 0 made the record
// walk endless, a data-runs offset past the attribute made a ~4 GB copy, the FAT
// array was smaller than the cluster numbers used to index it, an exFAT
// cluster-chain cycle never ended. A crafted image crashed or hung the program.
// The rules here decide, from the raw values only, whether a structure can be
// used; the plug-in skips a bad record or refuses the volume with its existing
// messages.
//
//   NTFS   SalNtfsRecordGeometry   the boot sector's sector, cluster and record
//                                  sizes (a record of 256 B .. 64 KB)
//          SalNtfsUsaFits          the update-sequence array inside the record
//          SalNtfsRecordNumber     a file reference's record number below the
//                                  number of MFT items
//          SalNtfsCheckAttribute   one attribute of a record: its header, name,
//                                  value or data runs inside the record and the
//                                  values the parser reads inside the value
//          SalNtfsRecordAttributesOk the whole attribute chain of a record
//          SalNtfsRunValue*        a data run's length / offset field (1..8 bytes)
//   LZNT1  SalLznt1DecompressChunk / SalLznt1DecompressUnit  NTFS compression,
//                                  never reading or writing outside the buffers
//   FAT    SalFatGeometryCheck     the boot sector's layout: the data area after
//                                  the reserved, FAT and root sectors, a FAT that
//                                  holds an entry for every cluster, a FAT32 root
//                                  cluster inside the volume
//   exFAT  SalExFatGeometryCheck   sector and cluster size exponents, a FAT that
//                                  holds every cluster, the root inside the heap
//          SalExFatDirClusterLimit / SalExFatContiguousFits  a directory's size
//          CSalVisitCounter        how often a directory was read (a directory that contains
//                                  itself, or a tree whose entries meet again, ends)
//          SalClusterRunEnd        the clusters of a data run a stream uses inside a bitmap
//          SalClusterChainLength   a FAT chain's distinct clusters: a cycle ends at its
//                                  first repeated cluster, never more than the volume holds
//   Names  SalUndeleteStreamNameUsableU8  a named NTFS stream's name can follow "<file>:" in a
//                                  path and stay a stream of <file> (feature 491)
//          SalUndeleteItemNameUsableU8    a deleted file's or folder's own name is ONE name that can
//                                  be joined to a restore target (feature 506)
//
//*****************************************************************************

#include <windows.h>
#include <string.h>
#include <stdlib.h>

#include "salcachename.h" // SalCacheTmpNameIsOneComponentU8 (feature 477) - the one-name rule

// ---------------------------------------------------------------------------- shared

inline bool SalUndIsPow2(unsigned __int64 v) { return v != 0 && (v & (v - 1)) == 0; }

inline WORD SalUndRd16(const BYTE* p) { return (WORD)(p[0] | (p[1] << 8)); }
inline DWORD SalUndRd32(const BYTE* p) { return (DWORD)p[0] | ((DWORD)p[1] << 8) | ((DWORD)p[2] << 16) | ((DWORD)p[3] << 24); }

// the part of a data run [lcn, lcn + length) a stream still uses ('clustersLeft' clusters) and a
// bitmap of 'clusterCount' clusters holds: the caller visits [lcn, end) of the returned end; end == lcn
// when nothing is left. Never wraps (a run of 2^40 clusters, or one past the volume, is cut).
inline unsigned __int64 SalClusterRunEnd(unsigned __int64 lcn, unsigned __int64 length, unsigned __int64 clustersLeft,
                                         unsigned __int64 clusterCount)
{
    if (lcn >= clusterCount)
        return lcn;
    unsigned __int64 n = length < clustersLeft ? length : clustersLeft;
    unsigned __int64 room = clusterCount - lcn;
    return lcn + (n < room ? n : room);
}

// the length of a cluster chain that starts at 'first': clusters are valid in [validLo, validHi);
// 'next(c)' gives the FAT entry of cluster c and 'isEnd(v)' says whether v ends the chain. The length is
// the number of distinct clusters from 'first' until the terminator, an entry outside the valid range
// (the clusters up to it are counted) or the first cluster met a second time (a cycle: every cluster
// is used once) - and never more than 'cap' (the volume's clusters). Returns 0 when 'first' itself is
// not valid. The walk is Brent's cycle detection: no memory, at most about 3 x (length + 1) calls of
// 'next' and never more than 3 x 'cap' + 3 in its first phase.
template <class TNext, class TIsEnd>
inline unsigned __int64 SalClusterChainLength(DWORD first, DWORD validLo, unsigned __int64 validHi, unsigned __int64 cap,
                                              TNext next, TIsEnd isEnd)
{
    if (first < validLo || first >= validHi || cap == 0)
        return 0;
    // the cluster after 'c'; false when the chain ends after 'c'
    auto step = [&](DWORD c, DWORD* n) -> bool
    {
        DWORD v = next(c);
        if (isEnd(v) || v < validLo || v >= validHi)
            return false;
        *n = v;
        return true;
    };
    // Brent: the tortoise waits at positions 2^k - 1, the hare walks; they meet only inside a cycle,
    // and they meet before the hare's position 3 x (mu + lambda) + 2 (mu = clusters before the cycle,
    // lambda = the cycle's length). A walk that gets further holds more than 'cap' distinct clusters.
    const unsigned __int64 walkLimit = cap > (1ULL << 60) ? ~0ULL : 3 * cap + 3;
    DWORD tortoise = first, hare;
    if (!step(first, &hare))
        return 1;
    unsigned __int64 hareIndex = 1, power = 1, lambda = 1;
    while (hare != tortoise)
    {
        if (power == lambda)
        {
            tortoise = hare;
            power *= 2;
            lambda = 0;
        }
        DWORD n;
        if (!step(hare, &n)) // no cycle: positions 0 .. hareIndex are distinct clusters
            return hareIndex + 1 < cap ? hareIndex + 1 : cap;
        hare = n;
        lambda++;
        hareIndex++;
        if (hareIndex > walkLimit)
            return cap;
    }
    // a cycle of 'lambda' clusters; mu = the position where it starts: a walker 'lambda' ahead of a
    // walker from 'first' meets it there
    DWORD t = first, h = first;
    for (unsigned __int64 i = 0; i < lambda; i++)
    {
        if (!step(h, &h)) // 'next' changed its answer (a read error): count what was walked
            return i + 1 < cap ? i + 1 : cap;
    }
    unsigned __int64 mu = 0;
    while (t != h)
    {
        if (!step(t, &t) || !step(h, &h) || mu > walkLimit)
            break;
        mu++;
    }
    unsigned __int64 len = mu + lambda;
    return len < cap ? len : cap;
}

// ---------------------------------------------------------------------------- NTFS

// the largest compression unit NTFS writes (16 clusters); a larger one is refused
const BYTE SALNTFS_MAX_COMPRESSION_UNIT = 4;

// sizes of the parts the parser reads (ntfs.h)
const DWORD SALNTFS_RECORD_HEADER = 42;      // FILE_RECORD_HEADER (through NextAttrId)
const DWORD SALNTFS_ATTR_FIXED = 16;         // Type .. AttrId, common to both forms
const DWORD SALNTFS_ATTR_RESIDENT = 24;      // + AttrLength, AttrOffset, Indexed, padding
const DWORD SALNTFS_ATTR_NONRESIDENT = 64;   // + StartVCN .. AttrInitSize
const DWORD SALNTFS_SI_VALUE = 48;           // ATTRIBUTE_STANDARD_INFORMATION
const DWORD SALNTFS_FN_VALUE = 66;           // ATTRIBUTE_FILE_NAME up to FileName
const DWORD SALNTFS_VI_VALUE = 12;           // ATTRIBUTE_VOLUME_INFORMATION: 8 + VerMajor, VerMinor, Flags

const DWORD SALNTFS_TYPE_SI = 0x10;
const DWORD SALNTFS_TYPE_FN = 0x30;
const DWORD SALNTFS_TYPE_VI = 0x70;
const DWORD SALNTFS_TYPE_END = 0xFFFFFFFF;

// the record size from the boot sector: a negative 'clustersPerRecord' is a power of two of bytes
// (-10 = 1 KB), a positive one a count of clusters. TRUE when the sector size is a power of two of
// 256..4096 bytes, the cluster has at least one sector and the record is 256 B .. 64 KB (and a whole
// number of sectors when it is larger than one); then 'bytesPerRecord' and 'sectorsPerRecord' are set
// (sectors = bytes / sector size, 0 for a record smaller than a sector - as the parser always computed)
inline bool SalNtfsRecordGeometry(DWORD bytesPerSector, DWORD sectorsPerCluster, signed char clustersPerRecord,
                                  DWORD* bytesPerRecord, DWORD* sectorsPerRecord)
{
    if (!SalUndIsPow2(bytesPerSector) || bytesPerSector < 256 || bytesPerSector > 4096 || sectorsPerCluster == 0)
        return false;
    unsigned __int64 bytes;
    if (clustersPerRecord < 0)
    {
        int shift = -(int)clustersPerRecord;
        if (shift < 8 || shift > 16)
            return false;
        bytes = (unsigned __int64)1 << shift;
    }
    else
    {
        if (clustersPerRecord == 0)
            return false;
        bytes = (unsigned __int64)clustersPerRecord * sectorsPerCluster * bytesPerSector;
        if (bytes > 65536)
            return false;
    }
    if (bytes > bytesPerSector && bytes % bytesPerSector != 0)
        return false;
    *bytesPerRecord = (DWORD)bytes;
    *sectorsPerRecord = (DWORD)(bytes / bytesPerSector);
    return true;
}

// TRUE when the update-sequence array at 'updateOffset' (the sequence number and one saved word per
// sector) lies inside a record of 'bytesPerRecord' bytes
inline bool SalNtfsUsaFits(DWORD updateOffset, DWORD sectorsPerRecord, DWORD bytesPerRecord)
{
    return (unsigned __int64)updateOffset + 2 * ((unsigned __int64)sectorsPerRecord + 1) <= bytesPerRecord;
}

// the record number of a file reference (its low 48 bits; the high 16 bits are the sequence number):
// TRUE and 'index' when it is below 'mftItems'
inline bool SalNtfsRecordNumber(unsigned __int64 fileRef, unsigned __int64 mftItems, unsigned __int64* index)
{
    unsigned __int64 n = fileRef & 0x0000FFFFFFFFFFFFULL;
    if (n >= mftItems)
        return false;
    *index = n;
    return true;
}

enum CSalNtfsAttrCheck
{
    salNtfsAttrOk,  // a usable attribute; '*next' is the offset of the following one
    salNtfsAttrEnd, // the end marker, or no room left for one more attribute (the walk ends here)
    salNtfsAttrBad, // a damaged attribute: the record is not used
};

// one attribute at 'offset' of a record of 'recSize' bytes. Usable when its header (resident 24,
// non-resident 64 bytes) fits its Length, the Length fits the record, its name (NameOffset +
// 2 x NameLength) lies in the attribute, a resident value (AttrOffset + AttrLength) lies in the
// attribute, a non-resident attribute's data runs start inside it and its compression unit is at
// most SALNTFS_MAX_COMPRESSION_UNIT; a resident $STANDARD_INFORMATION, $FILE_NAME (with its name) or
// $VOLUME_INFORMATION value holds what the parser reads. An offset with fewer than 4 bytes left, or
// the end marker, ends the walk.
inline CSalNtfsAttrCheck SalNtfsCheckAttribute(const BYTE* rec, DWORD recSize, DWORD offset, DWORD* next)
{
    if ((unsigned __int64)offset + 4 > recSize)
        return salNtfsAttrEnd;
    const BYTE* a = rec + offset;
    DWORD type = SalUndRd32(a);
    if (type == SALNTFS_TYPE_END)
        return salNtfsAttrEnd;
    if ((unsigned __int64)offset + SALNTFS_ATTR_FIXED > recSize)
        return salNtfsAttrBad;
    DWORD length = SalUndRd32(a + 4);
    BYTE nonResident = a[8];
    BYTE nameLength = a[9];
    WORD nameOffset = SalUndRd16(a + 10);
    DWORD minHeader = nonResident ? SALNTFS_ATTR_NONRESIDENT : SALNTFS_ATTR_RESIDENT;
    if (length < minHeader || length > recSize - offset)
        return salNtfsAttrBad;
    if (nameLength != 0 && (DWORD)nameOffset + 2 * (DWORD)nameLength > length)
        return salNtfsAttrBad;
    if (nonResident)
    {
        WORD runsOffset = SalUndRd16(a + 32);
        BYTE compUnit = a[34];
        if (runsOffset > length || compUnit > SALNTFS_MAX_COMPRESSION_UNIT)
            return salNtfsAttrBad;
    }
    else
    {
        DWORD valueLength = SalUndRd32(a + 16);
        WORD valueOffset = SalUndRd16(a + 20);
        if ((unsigned __int64)valueOffset + valueLength > length)
            return salNtfsAttrBad;
        const BYTE* v = a + valueOffset;
        if (type == SALNTFS_TYPE_SI && valueLength < SALNTFS_SI_VALUE)
            return salNtfsAttrBad;
        if (type == SALNTFS_TYPE_FN && (valueLength < SALNTFS_FN_VALUE ||
                                         SALNTFS_FN_VALUE + 2 * (DWORD)v[64] > valueLength))
            return salNtfsAttrBad;
        if (type == SALNTFS_TYPE_VI && valueLength < SALNTFS_VI_VALUE)
            return salNtfsAttrBad;
    }
    *next = offset + length;
    return salNtfsAttrOk;
}

// TRUE when every attribute from 'firstOffset' to the end marker (or to the end of the record) is
// usable (SalNtfsCheckAttribute); a record whose chain is damaged anywhere is not used at all
inline bool SalNtfsRecordAttributesOk(const BYTE* rec, DWORD recSize, DWORD firstOffset)
{
    DWORD offset = firstOffset;
    for (;;)
    {
        DWORD next = 0;
        CSalNtfsAttrCheck r = SalNtfsCheckAttribute(rec, recSize, offset, &next);
        if (r == salNtfsAttrEnd)
            return true;
        if (r == salNtfsAttrBad)
            return false;
        offset = next; // next > offset: the length is at least 24
    }
}

// a data run's field of 'length' bytes (little endian): a field of more than 8 bytes cannot be held
// and the caller refuses the runs (SalNtfsRunFieldsOk); 0 bytes is the value 0
inline bool SalNtfsRunFieldsOk(BYTE lengthBytes, BYTE offsetBytes) { return lengthBytes <= 8 && offsetBytes <= 8; }

inline unsigned __int64 SalNtfsRunValueUnsigned(const BYTE* run, BYTE length)
{
    unsigned __int64 val = 0;
    for (int i = 0; i < length && i < 8; i++)
        val |= (unsigned __int64)run[i] << (i * 8);
    return val;
}

// the signed form (an LCN offset): the top bit of the last byte is the sign
inline __int64 SalNtfsRunValueSigned(const BYTE* run, BYTE length)
{
    if (length == 0)
        return 0;
    if (length > 8)
        length = 8;
    unsigned __int64 val = SalNtfsRunValueUnsigned(run, length);
    if (length < 8 && (run[length - 1] & 0x80))
        val |= ~0ULL << (length * 8);
    return (__int64)val;
}

// ---------------------------------------------------------------------------- LZNT1

// one compressed chunk ('len' bytes at 'src') into 'dest' of 'destMax' bytes; a chunk never gives more
// than 4096 bytes. Returns the bytes written, or -1 when the chunk is damaged (a back reference
// before the start, output past 'destMax' or 4096, a token cut off at the end of the input).
inline int SalLznt1DecompressChunk(const BYTE* src, DWORD len, BYTE* dest, DWORD destMax)
{
    if (destMax > 4096)
        destMax = 4096;
    const BYTE* max = src + len;
    DWORD i = 0, j = 0, mask = 0;
    DWORD lmask = 0xFFF, dshift = 12, amask = ~(DWORD)0xF;
    while (src < max)
    {
        while (j != 0 && ((j - 1) & amask))
        {
            lmask >>= 1;
            dshift--;
            amask <<= 1;
        }
        if (!(i++ & 7))
        {
            mask = *src++;
            if (src >= max)
                break;
        }
        if (mask & 1)
        {
            if (max - src < 2)
                return -1;
            DWORD ref = SalUndRd16(src);
            src += 2;
            DWORD l = (ref & lmask) + 3;
            DWORD disp = (ref >> dshift) + 1;
            do
            {
                if (j >= destMax || j < disp)
                    return -1;
                BYTE b = dest[j - disp];
                dest[j++] = b;
            } while (--l);
        }
        else
        {
            if (j >= destMax)
                return -1;
            dest[j++] = *src++;
        }
        mask >>= 1;
    }
    return (int)j;
}

// one compression unit of 'srcLen' bytes into 'dest' of 'destLen' bytes, chunk by chunk (a 2-byte
// header: length - 1 in the low 12 bits; a chunk of 4096 bytes is stored as it is). A header of
// length 0 ends the unit and zeroes the rest of 'dest'; so does a single 0 byte left at the end of the
// input (the unit's data ends one byte before the end of its last cluster - the Linux driver's case;
// review 2 of 489: such a unit was restored as raw compressed bytes). The unit also ends when 'dest' is
// full (what follows is the cluster's slack). Returns what the last compressed chunk gave (>= 0), or -1
// when a chunk is damaged, a header (other than that 0 byte) or a chunk is cut off by the end of the
// input, or a stored chunk would not fit 'dest' - or when no compressed chunk was met (the caller then
// takes the raw data, as the plug-in always did).
inline int SalLznt1DecompressUnit(const BYTE* src, size_t srcLen, BYTE* dest, size_t destLen)
{
    size_t s = 0, d = 0;
    int ret = -1;
    while (s < srcLen && d < destLen)
    {
        if (srcLen - s < 2)
        {
            if (src[s] != 0)
                return -1;
            memset(dest + d, 0, destLen - d);
            break;
        }
        DWORD len = SalUndRd16(src + s) & 0x0FFF;
        if (len == 0)
        {
            memset(dest + d, 0, destLen - d);
            break;
        }
        len++;
        s += 2;
        if (len > srcLen - s)
            return -1;
        if (len < 4096)
        {
            size_t room = destLen - d;
            ret = SalLznt1DecompressChunk(src + s, len, dest + d, room > 4096 ? 4096 : (DWORD)room);
            if (ret == -1)
                return -1;
            d += ret;
        }
        else
        {
            if (destLen - d < 4096)
                return -1;
            memcpy(dest + d, src + s, 4096);
            d += 4096;
        }
        s += len;
    }
    return ret;
}

// ---------------------------------------------------------------------------- FAT

struct CSalFatGeometry
{
    DWORD RootDirSectors;  // sectors of the FAT12/16 root directory
    DWORD FirstDataSec;    // the first sector of cluster 2
    DWORD DataSec;         // sectors of the data area
    DWORD CountOfClusters; // clusters of the data area (valid clusters: 2 .. CountOfClusters + 1)
    DWORD FatBits;         // 12, 16 or 32 (by the cluster count, as the FAT specification decides)
    DWORD FatEntries;      // entries one FAT holds (FATSz x BytsPerSec x 8 / FatBits)
};

// the layout of a FAT volume from its boot sector. TRUE when the sector size is a power of two of
// 128..4096 bytes, a cluster has at least one sector, there is at least one FAT of at least one
// sector, the volume is larger than its reserved, FAT and root-directory sectors, it holds at least
// one cluster (at most 0x0FFFFFF5), one FAT holds an entry for every cluster (+ the two reserved
// entries) and a FAT32 volume's root cluster is one of its clusters. Otherwise the volume is refused.
inline bool SalFatGeometryCheck(DWORD bytsPerSec, DWORD secPerClus, DWORD rsvdSecCnt, DWORD numFATs, DWORD rootEntCnt,
                                DWORD totSec, DWORD fatSz, DWORD rootClus, CSalFatGeometry* g)
{
    if (!SalUndIsPow2(bytsPerSec) || bytsPerSec < 128 || bytsPerSec > 4096 || secPerClus == 0 ||
        numFATs == 0 || fatSz == 0)
        return false;
    unsigned __int64 rootSecs = ((unsigned __int64)rootEntCnt * 32 + bytsPerSec - 1) / bytsPerSec;
    unsigned __int64 overhead = (unsigned __int64)rsvdSecCnt + (unsigned __int64)numFATs * fatSz + rootSecs;
    if (overhead >= totSec)
        return false;
    unsigned __int64 dataSec = totSec - overhead;
    unsigned __int64 count = dataSec / secPerClus;
    if (count == 0)
        return false;
    DWORD bits = count < 4085 ? 12 : (count < 65525 ? 16 : 32);
    if (count > 0x0FFFFFF5) // FAT32 cluster numbers are 28 bits; 0x0FFFFFF7 marks a bad cluster
        return false;
    unsigned __int64 entries = (unsigned __int64)fatSz * bytsPerSec * 8 / bits;
    if (entries < count + 2)
        return false;
    if (bits == 32 && (rootClus < 2 || rootClus >= count + 2))
        return false;
    g->RootDirSectors = (DWORD)rootSecs;
    g->FirstDataSec = (DWORD)overhead;
    g->DataSec = (DWORD)dataSec;
    g->CountOfClusters = (DWORD)count;
    g->FatBits = bits;
    g->FatEntries = entries > 0xFFFFFFFFULL ? 0xFFFFFFFF : (DWORD)entries;
    return true;
}

// ---------------------------------------------------------------------------- exFAT

// the largest directory exFAT allows (the specification: 256 MB)
const unsigned __int64 SALEXFAT_MAX_DIR_BYTES = 256ULL * 1024 * 1024;

// the boot sector of an exFAT volume: sector size 2^9..2^12, cluster at most 32 MB (sectors per
// cluster exponent <= 25 - sector exponent), one or two FATs, at least one cluster (at most
// 0xFFFFFFF5), one FAT of 'fatLength' sectors holding an entry for every cluster (+ 2), the root
// directory's first cluster inside the cluster heap. FALSE = the volume is refused.
inline bool SalExFatGeometryCheck(DWORD bytesPerSectorExp, DWORD sectorsPerClusterExp, DWORD numberOfFats,
                                  DWORD fatLength, DWORD clusterCount, DWORD rootFirstCluster)
{
    if (bytesPerSectorExp < 9 || bytesPerSectorExp > 12 || sectorsPerClusterExp > 25 - bytesPerSectorExp)
        return false;
    if (numberOfFats < 1 || numberOfFats > 2 || clusterCount == 0 || clusterCount > 0xFFFFFFF5)
        return false;
    unsigned __int64 entries = (unsigned __int64)fatLength * ((unsigned __int64)1 << bytesPerSectorExp) / 4;
    if (entries < (unsigned __int64)clusterCount + 2)
        return false;
    if (rootFirstCluster < 2 || (unsigned __int64)rootFirstCluster >= (unsigned __int64)clusterCount + 2)
        return false;
    return true;
}

// the most clusters one directory can occupy: 256 MB (at least one cluster), never more than the
// volume's clusters
inline unsigned __int64 SalExFatDirClusterLimit(DWORD bytesPerCluster, DWORD clusterCount)
{
    unsigned __int64 n = bytesPerCluster ? SALEXFAT_MAX_DIR_BYTES / bytesPerCluster : 0;
    if (n == 0)
        n = 1;
    return n < clusterCount ? n : clusterCount;
}

// the first pass of the exFAT tree loader over a directory's clusters ('bytes' bytes, read whole): counts
// the file entry sets (type 0x05 / 0x85) into *fileSets and returns the offset where the second pass
// stops - never past 'bytes'. The scan ends at an entry of type 0 (the end of the directory), after an
// entry type it does not know, or after a root-only entry (bitmap, up-case table, label, GUID) outside
// the root; a file entry skips its secondary entries, which can carry it past the buffer (review of 489:
// the second pass then read up to 255 entries past the directory).
inline size_t SalExFatScanDirectory(const BYTE* buf, size_t bytes, bool isRoot, DWORD* fileSets)
{
    DWORD sets = 0;
    size_t off = 0;
    while (buf != NULL && off + 32 <= bytes)
    {
        BYTE type = buf[off];
        if (type == 0)
            break; // the end of the directory; the second pass stops here too
        bool stop = false;
        switch (type & 0x7F)
        {
        case 0x01: // allocation bitmap
        case 0x02: // up-case table
        case 0x03: // volume label
        case 0x20: // volume GUID
            stop = !isRoot;
            break;
        case 0x21: // TexFAT padding
        case 0x62: // Windows CE access control table
        case 0x40: // stream extension
        case 0x41: // file name extension
            break;
        case 0x05: // file: its secondary entries follow
            sets++;
            off += 32 * (size_t)buf[off + 1];
            break;
        default:
            stop = true;
        }
        off += 32;
        if (stop)
            break;
    }
    if (fileSets != NULL)
        *fileSets = sets;
    return off < bytes ? off : bytes;
}

// the directory bytes the exFAT tree loader holds at once along the path it descends (each directory
// keeps its scanned entries while its subdirectories load): 1 GB. A directory that would not fit is
// listed empty (review 2 of 489: 200 nested directories of 256 MB each asked for 51 GB).
const unsigned __int64 SALEXFAT_MAX_DIR_BYTES_HELD = 4 * SALEXFAT_MAX_DIR_BYTES;

// the most clusters the next directory may occupy when 'held' bytes are already held: the directory
// limit, and no more than what is left of SALEXFAT_MAX_DIR_BYTES_HELD (0: nothing is left)
inline unsigned __int64 SalExFatDirClusterBudget(DWORD bytesPerCluster, DWORD clusterCount, unsigned __int64 held)
{
    if (bytesPerCluster == 0)
        return 0;
    unsigned __int64 left = held < SALEXFAT_MAX_DIR_BYTES_HELD ? SALEXFAT_MAX_DIR_BYTES_HELD - held : 0;
    unsigned __int64 n = left / bytesPerCluster;
    unsigned __int64 limit = SalExFatDirClusterLimit(bytesPerCluster, clusterCount);
    return n < limit ? n : limit;
}

// the clusters of a data area (cluster 2 at sector 'firstDataSector') an image of 'imageBytes' bytes
// holds at least in part, at most 'clusterCount'; 'clusterCount' when the size is not known (0: a
// volume). A cluster past the image's end cannot be read: a directory is not read past it (review 2 of
// 489: a 1 MB image made the exFAT loader allocate 256 MB for each of 200 nested directories).
inline DWORD SalReadableClusters(unsigned __int64 imageBytes, DWORD bytesPerSector, unsigned __int64 firstDataSector,
                                 DWORD sectorsPerCluster, DWORD clusterCount)
{
    if (imageBytes == 0 || bytesPerSector == 0 || sectorsPerCluster == 0)
        return clusterCount;
    unsigned __int64 sectors = imageBytes / bytesPerSector + (imageBytes % bytesPerSector ? 1 : 0);
    if (sectors <= firstDataSector)
        return 0;
    unsigned __int64 n = (sectors - firstDataSector) / sectorsPerCluster + ((sectors - firstDataSector) % sectorsPerCluster ? 1 : 0);
    return n < clusterCount ? (DWORD)n : clusterCount;
}

// the deepest directory nesting the exFAT tree loader follows (as the NTFS tree's Mark): deeper
// directories are listed empty
const DWORD SALEXFAT_MAX_DIR_DEPTH = 200;

// how many times the FAT tree loader reads one directory (by its first cluster): a deleted directory
// may legitimately point to a cluster another directory now uses, but a directory that contains itself,
// or two entries of a directory that point to the same directory at every level, made the loading
// endless or exponential. Past this count the directory is listed empty. (FAT drops a deleted directory
// whose cluster is in use before counting; the copies a deleted folder's renames leave are counted, and
// one reached along more than 8 paths is empty on the later ones - review 7 of 489, an Inbox item. The
// exFAT loader counts nothing since review 6 of 489: it
// finds cycles by the path - SalClusterOnPath - and a directory reached along many paths, as the copies
// renames and moves leave, is read along each until SalDirClustersTotal ends the listing's reads.)
const BYTE SALEXFAT_MAX_DIR_VISITS = 8;

// the directory clusters one listing reads in all (FAT and exFAT): SALEXFAT_MAX_DIR_VISITS times the
// volume's clusters - those the image or volume really holds (SalReadableClusters), never the boot
// sector's count alone (review 5 of 489: a 10 MB image claiming 2^30 clusters, with directories that
// name the next one twice through live entry sets, made the budget 8.6 billion reads). Every cluster of
// a healthy volume belongs to one live directory at most, so its live tree never meets the budget; the
// copies renames leave multiply the reads (one leftover per level: 2^d at depth d), and a deep tree of
// them can meet it - the path read last is then empty (review 7 of 489, an Inbox item); a crafted image
// whose directories all start at successive clusters of one long chain read about 8 x N directories of
// N clusters each (review 3 of 489: 16 GB of reads from a 1.44 MB image). Past the budget a directory
// is listed empty, or ends where the budget ended.
inline unsigned __int64 SalDirClustersTotal(DWORD clusterCount)
{
    return (unsigned __int64)SALEXFAT_MAX_DIR_VISITS * clusterCount + SALEXFAT_MAX_DIR_VISITS;
}

// the clusters the next directory may take: its own limit, and no more than is left of the budget
inline unsigned __int64 SalDirClustersCap(unsigned __int64 limit, unsigned __int64 left)
{
    return limit < left ? limit : left;
}

// whether 'cluster' is the first cluster of one of the 'depth' directories on the path being loaded
// (review 4 of 489: a directory that contains itself or an ancestor is a cycle - found by the path, not
// by counting reads: a renamed directory leaves deleted entry sets pointing to the live directory, and
// counting those hid the live one)
inline bool SalClusterOnPath(const DWORD* path, DWORD depth, DWORD cluster)
{
    for (DWORD i = 0; path != NULL && i < depth; i++)
        if (path[i] == cluster)
            return true;
    return false;
}

// counts of DWORD keys (key 0 is not allowed: cluster numbers start at 2); open addressing, grows by
// doubling. Visit() returns the key's count after this visit (saturating at 255), or -1 when memory
// for the table could not be allocated.
class CSalVisitCounter
{
public:
    CSalVisitCounter() : Keys(NULL), Counts(NULL), Capacity(0), Used(0) {}
    ~CSalVisitCounter() { Clear(); }
    void Clear()
    {
        free(Keys);
        free(Counts);
        Keys = NULL;
        Counts = NULL;
        Capacity = 0;
        Used = 0;
    }
    int Visit(DWORD key)
    {
        if (key == 0)
            return -1;
        if ((Used + 1) * 2 > Capacity && !Grow())
            return -1;
        size_t i = Slot(Keys, Capacity, key);
        if (Keys[i] == 0)
        {
            Keys[i] = key;
            Counts[i] = 0;
            Used++;
        }
        if (Counts[i] < 255)
            Counts[i]++;
        return Counts[i];
    }

private:
    static size_t Slot(const DWORD* keys, size_t capacity, DWORD key)
    {
        size_t i = (size_t)((key * 2654435761u) & (capacity - 1));
        while (keys[i] != 0 && keys[i] != key)
            i = (i + 1) & (capacity - 1);
        return i;
    }
    bool Grow()
    {
        size_t newCapacity = Capacity == 0 ? 64 : Capacity * 2;
        DWORD* newKeys = (DWORD*)calloc(newCapacity, sizeof(DWORD));
        BYTE* newCounts = (BYTE*)calloc(newCapacity, sizeof(BYTE));
        if (newKeys == NULL || newCounts == NULL)
        {
            free(newKeys);
            free(newCounts);
            return false;
        }
        for (size_t k = 0; k < Capacity; k++)
        {
            if (Keys[k] != 0)
            {
                size_t i = Slot(newKeys, newCapacity, Keys[k]);
                newKeys[i] = Keys[k];
                newCounts[i] = Counts[k];
            }
        }
        free(Keys);
        free(Counts);
        Keys = newKeys;
        Counts = newCounts;
        Capacity = newCapacity;
        return true;
    }

    DWORD* Keys;
    BYTE* Counts;
    size_t Capacity;
    size_t Used;
};

// a contiguous (no FAT chain) run of 'size' bytes from 'firstCluster': TRUE and its cluster count when
// it starts on a valid cluster, holds at least one cluster, at most 'maxClusters' and ends inside the
// volume's 'clusterCount' clusters
inline bool SalExFatContiguousFits(DWORD firstCluster, unsigned __int64 size, DWORD bytesPerCluster, DWORD clusterCount,
                                   unsigned __int64 maxClusters, unsigned __int64* clusters)
{
    if (bytesPerCluster == 0 || firstCluster < 2 || (unsigned __int64)firstCluster >= (unsigned __int64)clusterCount + 2)
        return false;
    unsigned __int64 n = size / bytesPerCluster + (size % bytesPerCluster != 0 ? 1 : 0);
    if (n == 0 || n > maxClusters || (unsigned __int64)(firstCluster - 2) + n > clusterCount)
        return false;
    *clusters = n;
    return true;
}

// ---------------------------------------------------------------------------- names (feature 491)

// Undelete writes a deleted file's named NTFS stream to "<target>:<name>" (F3 into the disk cache, Copy /
// Move into the chosen folder). The name is read from the volume or image as it is: a crafted record named
// a stream "\..\..\Startup\x.bat", and "<target>:\..\..\Startup\x.bat" was normalized to a file two folders
// up - the stream was written outside the cache or the target folder; ":$DATA" named the file's own data.
// Refused: NULL, an empty name, any '\', '/' or ':' (NTFS never stores them in a stream name). Accepted:
// every other name, also one only of dots and spaces - every route that writes a stream opens it in the
// "\\?\" form (the core's SafeFileCreate: SalPathToWExtAlloc collapses only whole "." / ".." components and
// trims nothing; the plug-in's SplU8ToWExtAlloc), so "<file>:.. " stays a stream of <file>, and NTFS stores
// such names (review 1 of 491: "...", " ", ". ." created and listed by "dir /r").
inline BOOL SalUndeleteStreamNameUsableU8(const char* name)
{
    if (name == NULL || name[0] == 0)
        return FALSE;
    for (const char* s = name; *s != 0; s++)
    {
        if (*s == '\\' || *s == '/' || *s == ':')
            return FALSE;
    }
    return TRUE;
}

// Feature 506: Undelete restores (Copy / Move out of its panel) a deleted file or folder as
// "<target>\<name>", with the name read from the volume or image as it is - a crafted "..\..\x.txt" or
// "a/../../../x.txt" was written two folders up, a folder ".." was the target's parent (every nested ".."
// one level more), "x:y" made a file "x" with a stream "y". The name must be ONE name: the core's rule of
// feature 477 - refused NULL, "", any '\', '/' or ':', and a name only of dots and spaces. Unlike a stream
// name (SalUndeleteStreamNameUsableU8 keeps ".. ": it always follows "<file>:"), an item's name is a whole
// path component: "." / ".." collapse in every path form, and the core's folder creation reports ".. " as
// an invalid name (error 123 measured). Other characters Windows forbids stay accepted: the file system
// refuses them with its own error, they cannot leave the target folder.
inline BOOL SalUndeleteItemNameUsableU8(const char* name)
{
    return SalCacheTmpNameIsOneComponentU8(name);
}
