// Measurement harness for backlog item db-viewer-reads-past-a-dbf-record-when-field-lengths-exceed.
// Opens a DBF with the plug-in's own cDBF (dbflib.cpp compiled in), allocates the record buffer exactly
// as CParserInterfaceDBF::OpenFile does (malloc(recordSize)), fetches record 0 and touches, for every
// field, the bytes CParserInterfaceDBF::GetCellText reads at Record + posInRecord. Built with
// /fsanitize=address, a read past the record is reported as heap-buffer-overflow.
// Usage: harness.exe <file.dbf>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include "dbflib.h"

// the bytes GetCellText reads at Record + posInRecord (parser.cpp at the measured HEAD)
static unsigned long BytesRead(const DBF_FIELD* f, unsigned long version)
{
    switch (f->type)
    {
    case DBF_FTYPE_DATE: return 8;          // lstrcpyn text, text + 4, text + 6
    case DBF_FTYPE_LOGIC: return 1;         // *text
    case DBF_FTYPE_INT: return 4;           // *(int*)text
    case DBF_FTYPE_AUTOINC:
    case DBF_FTYPE_INT_V7: return 4;        // *(int*)text
    case DBF_FTYPE_CUR: return 8;           // *(__int64*)text
    case DBF_FTYPE_BIN: return version == DBF_FOXPRO ? 8 : 0;
    case DBF_FTYPE_DOUBLE: return 8;
    case DBF_FTYPE_DTIME: return 8;
    case DBF_FTYPE_GEN:
    case DBF_FTYPE_MEMO: return 0;
    case DBF_FTYPE_TSTAMP: return 8;
    default: return f->len;                 // CHAR (memchr over len) and the default branch (len)
    }
}

int main(int argc, char** argv)
{
    if (argc < 2)
        return 2;
    cDBF* dbf = new cDBF(argv[1], TRUE);
    printf("status=%d\n", (int)dbf->GetStatus());
    if (dbf->GetStatus() != DBFE_OK)
    {
        delete dbf;
        printf("refused\n");
        return 0;
    }
    DBF_HEADER* hdr = dbf->GetHeader();
    printf("recordSize=%lu fieldsCnt=%lu headerSize=%lu\n", hdr->recordSize, hdr->fieldsCnt, hdr->headerSize);
    char* record = (char*)malloc(hdr->recordSize);
    if (record == NULL)
        return 3;
    int st = dbf->GetRecord(0, record);
    printf("GetRecord=%d\n", st);
    volatile unsigned sum = 0;
    for (unsigned long i = 0; i < hdr->fieldsCnt; i++)
    {
        DBF_FIELD* f = dbf->GetFields() + i;
        unsigned long n = BytesRead(f, hdr->version);
        printf("field %lu type=%c pos=%lu len=%lu reads=%lu end=%lu\n", i, f->type >= 32 ? f->type : '?',
               f->posInRecord, f->len, n, f->posInRecord + n);
        fflush(stdout);
        printf("  bytes:");
        for (unsigned long k = 0; k < n; k++)
        {
            sum += (unsigned char)record[f->posInRecord + k];
            printf(" %02x", (unsigned char)record[f->posInRecord + k]);
        }
        printf("\n");
    }
    printf("opened, all reads done\n");
    free(record);
    delete dbf;
    return 0;
}
