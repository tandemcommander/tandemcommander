// SPDX-FileCopyrightText: 2026 Tandem Commander contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// ASan harness for the vendored libexif of PictView's EXIF.DLL. It does with a file exactly
// what EXIF.DLL does for the Exif information command (EnumExifData in exif.c: every tag's
// title, description and value into a 256-byte stack buffer, then every MakerNote entry) and
// for EXIFGetOrientationInfo (the "no fixups" load), through both loaders the DLL uses
// (exif_data_new_from_data for a memory block, the ExifLoader for a file).
//
//   harness file <path> [<path> ...]          parse each file; exit 0 = no crash
//   harness fuzz <list> <iterations> <seed>   mutate the files named in <list> (one path per
//                                             line) and parse each mutant; a crash ends the
//                                             process (ASan report / exception code), the last
//                                             line printed names the iteration
//   harness replay <list> <iteration> <seed> <out>   write the mutant of one iteration to <out>
//   harness list <path> [<path> ...]          print every entry as the Exif window gets it
//                                             (number, title, value), for comparing libraries -
//                                             numbered by EXIF.DLL's rule before feature 485
//   harness list485 <path> [<path> ...]       the same, numbered by 485's rule (salexifnoteid.h;
//                                             only in a build with -Rule485)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libexif/exif-data.h>
#include <libexif/exif-loader.h>
#include <libexif/exif-utils.h>
#include <libexif/exif-mnote-data.h>

#include <windows.h>

const char* TranslateText(const char* txt) { return txt; }

// the iteration being parsed, printed by the crash hooks
static long long currentIter = -1;

// ASan calls this before it prints a report and ends the process
void __asan_on_error(void)
{
    printf("CRASH (ASan) at iteration %lld\n", currentIter);
    fflush(stdout);
}

static LONG WINAPI on_exception(EXCEPTION_POINTERS* ep)
{
    printf("CRASH (exception 0x%08lX) at iteration %lld\n", ep->ExceptionRecord->ExceptionCode, currentIter);
    fflush(stdout);
    return EXCEPTION_CONTINUE_SEARCH;
}

static void show_entry(ExifEntry* entry, void* data)
{
    char value[256];
    ExifIfd ifd = exif_entry_get_ifd(entry);
    const char* t = exif_tag_get_title_in_ifd(entry->tag, ifd);
    const char* d = exif_tag_get_description_in_ifd(entry->tag, ifd);
    const char* v = exif_entry_get_value(entry, value, sizeof(value));
    // touch the strings as the callback of the plug-in does
    size_t* sum = (size_t*)data;
    *sum += (t ? strlen(t) : 0) + (d ? strlen(d) : 0) + (v ? strlen(v) : 0);
}

static void show_ifd(ExifContent* content, void* data)
{
    exif_content_foreach_entry(content, show_entry, data);
}

static size_t enum_exif_data(ExifData* ed)
{
    size_t sum = 0;
    ExifMnoteData* md;
    if (ed == NULL)
        return 0;
    md = exif_data_get_mnote_data(ed);
    exif_data_foreach_content(ed, show_ifd, &sum);
    if (md)
    {
        int c = exif_mnote_data_count(md), i;
        for (i = 0; i < c; i++)
        {
            char val[256];
            const char* title;
            const char* descr;
            exif_mnote_data_get_value(md, i, val, sizeof(val));
            sum += strlen(val);
            title = exif_mnote_data_get_title(md, i);
            if (title)
            {
                sum += strlen(title) + exif_mnote_data_get_id(md, i);
                descr = exif_mnote_data_get_description(md, i);
                if (descr)
                    sum += strlen(descr);
            }
        }
    }
    exif_data_unref(ed);
    return sum;
}

// get_exif_data_no_fixups of exif.c, from memory
static ExifData* no_fixups(const unsigned char* buf, size_t size)
{
    ExifLoader* el = exif_loader_new();
    ExifData* ed;
    const unsigned char* b;
    unsigned int bs;
    if (!el)
        return NULL;
    exif_loader_write(el, (unsigned char*)buf, (unsigned int)size);
    exif_loader_get_buf(el, &b, &bs);
    if (!bs)
    {
        exif_loader_unref(el);
        return NULL;
    }
    ed = exif_data_new();
    if (!ed)
    {
        exif_loader_unref(el);
        return NULL;
    }
    exif_data_unset_option(ed, ~0);
    exif_data_set_data_type(ed, EXIF_DATA_TYPE_UNKNOWN);
    exif_data_load_data(ed, b, bs);
    exif_loader_unref(el);
    return ed;
}

static size_t parse_all(const unsigned char* buf, size_t size)
{
    size_t sum = 0;
    ExifLoader* l;
    // 1. a memory block (EXIFGetInfo with dataLen != 0)
    sum += enum_exif_data(exif_data_new_from_data(buf, (unsigned int)size));
    // 2. a file through the streaming loader (EXIFGetInfoW)
    l = exif_loader_new();
    if (l)
    {
        exif_loader_write(l, (unsigned char*)buf, (unsigned int)size);
        sum += enum_exif_data(exif_loader_get_data(l));
        exif_loader_unref(l);
    }
    // 3. the orientation reader's load without fixups
    sum += enum_exif_data(no_fixups(buf, size));
    return sum;
}

// "list" mode: the entries exactly as EXIF.DLL's EnumExifData hands them to the Exif window -
// the number (tag, or MakerNote id + 0x5678 with the counter of repeated ids), title, value -
// for a file read through the ExifLoader (EXIFGetInfoW)
static void list_entry(ExifEntry* entry, void* data)
{
    char value[256];
    ExifIfd ifd = exif_entry_get_ifd(entry);
    const char* t = exif_tag_get_title_in_ifd(entry->tag, ifd);
    const char* v = exif_entry_get_value(entry, value, sizeof(value));
    (void)data;
    printf("%u\t%s\t%s\n", (unsigned)entry->tag, t ? t : "(null)", v ? v : "(null)");
}

static void list_ifd(ExifContent* content, void* data)
{
    exif_content_foreach_entry(content, list_entry, data);
}

#ifdef HARNESS_485
// "list485": the numbering of EXIF.DLL after feature 485 (salexifnoteid.h), as exif.c does it
#include <libexif/canon/exif-mnote-data-canon.h>
#include <libexif/olympus/exif-mnote-data-olympus.h>
#include "salexifnoteid.h"

static void list_file_485(const unsigned char* buf, size_t size)
{
    ExifLoader* l = exif_loader_new();
    ExifData* ed;
    ExifMnoteData* md;
    if (!l)
        return;
    exif_loader_write(l, (unsigned char*)buf, (unsigned int)size);
    ed = exif_loader_get_data(l);
    exif_loader_unref(l);
    if (!ed)
        return;
    md = exif_data_get_mnote_data(ed);
    exif_data_foreach_content(ed, list_ifd, NULL);
    if (md)
    {
        int c = exif_mnote_data_count(md), i;
        SalExifNoteNumbering numbering;
        ExifEntry* noteEntry = exif_data_get_entry(ed, EXIF_TAG_MAKER_NOTE);
        int canon = noteEntry != NULL && !exif_mnote_data_olympus_identify(ed, noteEntry) &&
                    exif_mnote_data_canon_identify(ed, noteEntry);
        SalExifNoteNumberingInit(&numbering);
        for (i = 0; i < c; i++)
        {
            char val[256];
            const char* title = exif_mnote_data_get_title(md, i);
            unsigned int id;
            if (SalExifNoteNumber(&numbering, (unsigned int)i, exif_mnote_data_get_id(md, i), canon,
                                  title != NULL, &id))
            {
                exif_mnote_data_get_value(md, i, val, sizeof(val));
                printf("%u\t%s\t%s\n", id, title, val);
            }
        }
    }
    exif_data_unref(ed);
}
#endif

static void list_file(const unsigned char* buf, size_t size)
{
    ExifLoader* l = exif_loader_new();
    ExifData* ed;
    ExifMnoteData* md;
    if (!l)
        return;
    exif_loader_write(l, (unsigned char*)buf, (unsigned int)size);
    ed = exif_loader_get_data(l);
    exif_loader_unref(l);
    if (!ed)
        return;
    md = exif_data_get_mnote_data(ed);
    exif_data_foreach_content(ed, list_ifd, NULL);
    if (md)
    {
        int c = exif_mnote_data_count(md), i;
        unsigned prevId = (unsigned)-1, cnt = 0x1000;
        for (i = 0; i < c; i++)
        {
            char val[256];
            const char* title;
            exif_mnote_data_get_value(md, i, val, sizeof(val));
            title = exif_mnote_data_get_title(md, i);
            if (title)
            {
                unsigned int id = exif_mnote_data_get_id(md, i) + 0x5678;
                if (id == prevId)
                    id += cnt++;
                else
                    prevId = id;
                printf("%u\t%s\t%s\n", id, title, val);
            }
        }
    }
    exif_data_unref(ed);
}

static unsigned char* read_file(const char* path, size_t* size)
{
    FILE* f = fopen(path, "rb");
    unsigned char* b;
    long n;
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    b = (unsigned char*)malloc(n > 0 ? (size_t)n : 1);
    if (b && n > 0 && fread(b, 1, (size_t)n, f) != (size_t)n)
    {
        free(b);
        b = NULL;
    }
    fclose(f);
    *size = n > 0 ? (size_t)n : 0;
    return b;
}

// xorshift64*: the same mutants on every run for the same seed
static unsigned long long rng_state;
static unsigned int rnd(void)
{
    rng_state ^= rng_state >> 12;
    rng_state ^= rng_state << 25;
    rng_state ^= rng_state >> 27;
    return (unsigned int)((rng_state * 2685821657736338717ULL) >> 32);
}

#define MAX_SEEDS 512
#define MAX_PREFIX (96 * 1024) // the Exif block lives in the first 64 KB of a JPEG

static unsigned char* seeds[MAX_SEEDS];
static size_t seedSizes[MAX_SEEDS];
static int seedCount;

static int load_list(const char* list)
{
    char line[1024];
    FILE* f = fopen(list, "r");
    if (!f)
        return 0;
    while (seedCount < MAX_SEEDS && fgets(line, sizeof(line), f))
    {
        size_t n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r'))
            line[--n] = 0;
        if (!n)
            continue;
        seeds[seedCount] = read_file(line, &seedSizes[seedCount]);
        if (seeds[seedCount] && seedSizes[seedCount] > 0)
        {
            if (seedSizes[seedCount] > MAX_PREFIX)
                seedSizes[seedCount] = MAX_PREFIX;
            seedCount++;
        }
    }
    fclose(f);
    return seedCount;
}

// one mutant into 'out'; returns its size
static size_t mutate(unsigned char* out)
{
    int s = rnd() % seedCount;
    size_t size = seedSizes[s];
    int n, k;
    memcpy(out, seeds[s], size);
    n = 1 + rnd() % 8;
    for (k = 0; k < n; k++)
    {
        // most mutations hit the first 4 KB (the IFDs and the MakerNote header live there)
        size_t span = (rnd() % 4) ? (size < 4096 ? size : 4096) : size;
        size_t pos = rnd() % span;
        switch (rnd() % 6)
        {
        case 0: out[pos] ^= (unsigned char)(1u << (rnd() % 8)); break;
        case 1: out[pos] = (unsigned char)rnd(); break;
        case 2: out[pos] = 0x00; break;
        case 3: out[pos] = 0xFF; break;
        case 4: // a 16-bit count or a 32-bit offset of an interesting value
            if (pos + 4 <= size)
            {
                static const unsigned int v[] = {0, 1, 2, 0x7F, 0x80, 0xFF, 0x100, 0x7FFF, 0x8000, 0xFFFF,
                                                 0x10000, 0x7FFFFFFF, 0x80000000u, 0xFFFFFFFFu, 0xFFFFFFF8u};
                unsigned int x = v[rnd() % (sizeof(v) / sizeof(v[0]))];
                memcpy(out + pos, &x, (rnd() & 1) ? 2 : 4);
            }
            break;
        default: // truncate
            if (rnd() % 4 == 0 && pos > 16)
                size = pos;
            break;
        }
    }
    return size;
}

int main(int argc, char** argv)
{
    SetUnhandledExceptionFilter(on_exception);
    if (argc >= 3 && (strcmp(argv[1], "list") == 0 || strcmp(argv[1], "list485") == 0))
    {
        int i;
        for (i = 2; i < argc; i++)
        {
            size_t size;
            unsigned char* b = read_file(argv[i], &size);
            printf("### %s\n", argv[i]);
#ifdef HARNESS_485
            if (b && strcmp(argv[1], "list485") == 0)
                list_file_485(b, size);
            else
#endif
            if (b)
                list_file(b, size);
            free(b);
        }
        return 0;
    }
    if (argc >= 3 && strcmp(argv[1], "file") == 0)
    {
        int i;
        for (i = 2; i < argc; i++)
        {
            size_t size;
            unsigned char* b = read_file(argv[i], &size);
            if (!b)
            {
                printf("cannot read %s\n", argv[i]);
                return 2;
            }
            printf("parsing %s (%u bytes)\n", argv[i], (unsigned)size);
            fflush(stdout);
            printf("  ok, %u chars of text\n", (unsigned)parse_all(b, size));
            fflush(stdout);
            free(b);
        }
        return 0;
    }
    if (argc >= 5 && (strcmp(argv[1], "fuzz") == 0 || strcmp(argv[1], "replay") == 0))
    {
        long long iters = _atoi64(argv[3]), it;
        unsigned char* buf = (unsigned char*)malloc(MAX_PREFIX);
        int replay = strcmp(argv[1], "replay") == 0;
        if (!load_list(argv[2]) || !buf)
        {
            printf("no seeds\n");
            return 2;
        }
        rng_state = 0x9E3779B97F4A7C15ULL ^ (unsigned long long)_atoi64(argv[4]);
        for (it = 0; it < (replay ? iters + 1 : iters); it++)
        {
            size_t size = mutate(buf);
            // the mutant goes into its own heap block of its exact size: an over-read
            // past the data is then a heap-buffer-overflow ASan reports
            unsigned char* m = (unsigned char*)malloc(size);
            memcpy(m, buf, size);
            if (replay)
            {
                if (it == iters)
                {
                    FILE* f = fopen(argv[5], "wb");
                    if (f)
                    {
                        fwrite(m, 1, size, f);
                        fclose(f);
                    }
                    printf("wrote iteration %lld (%u bytes)\n", it, (unsigned)size);
                }
                free(m);
                continue;
            }
            if (it % 5000 == 0)
            {
                printf("iteration %lld\n", it);
                fflush(stdout);
            }
            currentIter = it;
            parse_all(m, size);
            free(m);
        }
        printf("done: %lld iterations, %d seeds, no crash\n", iters, seedCount);
        return 0;
    }
    printf("usage: harness file <path>... | fuzz <list> <iterations> <seed> | replay <list> <iteration> <seed> <out>\n");
    return 2;
}
