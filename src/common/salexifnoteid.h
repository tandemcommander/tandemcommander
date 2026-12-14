// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salexifnoteid.h
//
// The numbers PictView's Exif window gives to the entries of a maker's block
// (MakerNote), kept across the update of libexif 0.6.20 -> 0.6.26 (feature
// 485). Plain C (EXIF.DLL's exif.c includes it) and C++ (saltests); no globals.
//
// The window lets the user highlight entries; the highlighted entries are
// stored in the plug-in's configuration by number. EXIF.DLL numbers a MakerNote
// entry as its tag + 0x5678; an entry with the same tag as the entry listed
// before it (a Canon "Settings" array is one tag with dozens of values) gets
// the next number of a counter that starts at 0x1000 and runs over the whole
// block. Only entries that have a title are listed and counted.
//
// libexif 0.6.26 names more Canon array values than 0.6.20 did, so with the
// same rule a value named only by the new library would take a counter number
// and every later array value would move by one: a stored highlight would mark
// another entry ("Photo Effect" -> "Spot Metering Mode", measured on the real
// sample set). So the counter keeps running exactly as the 0.6.20 library
// made it run - over the Canon values 0.6.20 named (its tables are copied
// below) - and a value only the new library names gets a number of its own,
// SALEXIFNOTE_NEW | tag << 13 | position in the array, which no old number can
// be. Every number stays below 2^31 (at most 0x5FFFFFFF): PictView stores the
// numbers as decimal text and reads them back with _ttoi, which clamps a larger
// one to INT_MAX - the highlight would be lost at the next start (review of
// 485). A value 0.6.20 named and 0.6.26 does not is not listed, but still
// advances the counter. Other makers' blocks have no arrays of one tag; their
// numbering is the old rule unchanged.
//
//*****************************************************************************

#include <stddef.h>

#define SALEXIFNOTE_BASE 0x5678u         // added to a MakerNote tag (EXIF.DLL since Open Salamander)
#define SALEXIFNOTE_REPEAT 0x1000u       // the first number of the counter of repeated tags
#define SALEXIFNOTE_NEW 0x40000000u      // values named only by libexif 0.6.26 (feature 485)
#define SALEXIFNOTE_MAX_POSITION 0x1FFFu // positions past 8,191 share the last number

typedef struct
{
    unsigned int PrevId;   // the last listed (old rule) number before the counter, or ~0
    unsigned int Count;    // the counter of repeated tags
    unsigned int PrevTag;  // the tag of the previous entry (listed or not)
    unsigned int RunStart; // the index of the first entry of the current tag
    int Started;
} SalExifNoteNumbering;

static void SalExifNoteNumberingInit(SalExifNoteNumbering* n)
{
    n->PrevId = (unsigned int)-1;
    n->Count = SALEXIFNOTE_REPEAT;
    n->PrevTag = 0;
    n->RunStart = 0;
    n->Started = 0;
}

// Did libexif 0.6.20 give a title to value 'position' of the Canon tag 'tag' (with the option
// "ignore unknown tags", which EXIF.DLL's loads use)? Its mnote_canon_tag_get_title_sub: a tag with
// a table of named values -> only those values; any other tag of its tag table -> every value.
static int SalExifCanonTitledV020(unsigned int tag, unsigned int position)
{
    // table_sub of libexif 0.6.20 (canon/mnote-canon-tag.c): the named positions per tag
    static const unsigned char settings1[] = {0, 1, 2, 3, 4, 6, 8, 9, 10, 11, 12, 13,
                                              14, 15, 16, 17, 18, 19, 21, 22, 23, 24, 25, 26,
                                              27, 28, 31, 32, 33, 34, 35, 36, 39, 40, 41};
    static const unsigned char focalLength[] = {0, 1, 2, 3};
    static const unsigned char settings2[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 13, 14,
                                              15, 16, 18, 19, 20, 21, 23, 25, 26, 27, 28, 32};
    static const unsigned char panorama[] = {2, 5};
    static const unsigned char colorInformation[] = {0, 2, 7, 9};
    const unsigned char* list = NULL;
    size_t count = 0, i;

    switch (tag)
    {
    case 0x0001:
        list = settings1;
        count = sizeof(settings1);
        break;
    case 0x0002:
        list = focalLength;
        count = sizeof(focalLength);
        break;
    case 0x0004:
        list = settings2;
        count = sizeof(settings2);
        break;
    case 0x0005:
        list = panorama;
        count = sizeof(panorama);
        break;
    case 0x00a0:
        list = colorInformation;
        count = sizeof(colorInformation);
        break;
    // the rest of its tag table: Image Type, Firmware Version, Image Number, Owner Name,
    // Serial Number, Custom Functions - every value titled
    case 0x0006:
    case 0x0007:
    case 0x0008:
    case 0x0009:
    case 0x000c:
    case 0x000f:
        return 1;
    default:
        return 0;
    }
    for (i = 0; i < count; i++)
        if (list[i] == position)
            return 1;
    return 0;
}

// The number of maker note entry 'index' (entries are visited in order 0, 1, 2, ...).
// 'tag': exif_mnote_data_get_id of the entry; 'canon': the block is Canon's; 'titled': the
// library gives the entry a title (only titled entries are listed). Returns 1 and '*number'
// for an entry to list, 0 for an entry not listed.
static int SalExifNoteNumber(SalExifNoteNumbering* n, unsigned int index, unsigned int tag, int canon,
                             int titled, unsigned int* number)
{
    unsigned int position;
    int counted;

    if (!n->Started || tag != n->PrevTag || index < n->RunStart)
    {
        n->Started = 1;
        n->PrevTag = tag;
        n->RunStart = index;
    }
    position = index - n->RunStart;
    counted = canon ? SalExifCanonTitledV020(tag, position) : titled;
    if (counted)
    {
        // the rule of EXIF.DLL before 485, run over the entries the old library listed
        unsigned int id = tag + SALEXIFNOTE_BASE;
        if (id == n->PrevId)
            id += n->Count++;
        else
            n->PrevId = id;
        if (!titled)
            return 0;
        *number = id;
        return 1;
    }
    if (!titled)
        return 0;
    *number = SALEXIFNOTE_NEW | ((tag & 0xFFFFu) << 13) |
              (position > SALEXIFNOTE_MAX_POSITION ? SALEXIFNOTE_MAX_POSITION : position);
    return 1;
}
