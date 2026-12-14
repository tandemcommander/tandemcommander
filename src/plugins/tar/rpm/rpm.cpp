// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include "../dlldefs.h"
#include "../fileio.h"
#include "../gzip/gzip.h"
#include "../../../common/dep/bzip2/bzlib.h" // feature 471: the one vendored libbzip2
#include "../bzip/bzip.h"
#include "rpm.h"

CRPM::CRPM(const char* filename, HANDLE file, unsigned char* buffer, unsigned long read, FILE* fContents) : CDecompressFile(filename, file, buffer, 0, read, CQuadWord(0, 0)), Stream(NULL)
{
    CALL_STACK_MESSAGE2("CRPM::CRPM(%s, , , , )", filename);

    // if the parent constructor failed, bail out immediately
    if (!Ok)
        return;

    short signatureType;

    // read the RPM lead
    if (!RPMDumpLead(fContents, signatureType) || !Ok)
    {
        // if an error occurs, do not report it; simply set the error flag
        Ok = FALSE;
        FreeBufAndFile = FALSE;
        return;
    }
    // read the RPM signature
    if (!RPMReadSignature(fContents, signatureType) || !Ok)
    {
        Ok = FALSE;
        FreeBufAndFile = FALSE;
        return;
    }
    // read the header
    if (!RPMReadSection(fContents) || !Ok)
    {
        Ok = FALSE;
        FreeBufAndFile = FALSE;
        return;
    }
    // create a gzip-compressed stream over the data section
    read = (unsigned long)(DataEnd - DataStart);
    memmove(buffer, DataStart, read);
    // feature 488: the header can end near the end of the read buffer, leaving only a few bytes of the
    // payload in it (a debug assertion "read > 512" fired; with fewer bytes than a gzip header the payload
    // was not recognised). Top the buffer up from the file - its position is right after DataEnd (all
    // reads so far were sequential).
    if (read < BUFSIZE)
    {
        DWORD more = 0;
        if (ReadFile(file, buffer + read, BUFSIZE - read, &more, NULL))
            read += more;
    }
    Stream = new CGZip(filename, file, buffer, GetStreamPos().LoDWord, read, CQuadWord(0, 0));
    if (Stream)
    {
        if (!Stream->IsOk())
        {
            delete Stream;
            Stream = NULL;
        }
    }
    if (!Stream)
    {
        Stream = new CBZip(filename, file, buffer, GetStreamPos().LoDWord, read, CQuadWord(0, 0));
        if (Stream)
        {
            if (!Stream->IsOk())
            {
                delete Stream;
                Stream = NULL;
            }
        }
    }
    if (!Stream)
    {
        Ok = FALSE;
        FreeBufAndFile = FALSE;
    }
    else
    {
        // Kludge: prevent freeing in our destructor: will be freed in Stream destructor
        File = INVALID_HANDLE_VALUE;
        Buffer = NULL;
        FreeBufAndFile = FALSE;
    }
    // done
}

CRPM::~CRPM(void)
{
    if (Stream)
    {
        delete Stream;
    }
}

const unsigned char* CRPM::GetBlock(unsigned short size, unsigned short* read)
{
    if (Stream)
    {
        const unsigned char* ret = Stream->GetBlock(size, read);
        if (!Stream->IsOk())
            Ok = FALSE;
        return ret;
    }
    return CDecompressFile::GetBlock(size, read);
}

void CRPM::Rewind(unsigned short size)
{
    if (Stream)
    {
        Stream->Rewind(size);
        if (!Stream->IsOk())
            Ok = FALSE;
        return;
    }
    CDecompressFile::Rewind(size);
}

void CRPM::GetFileInfo(FILETIME& lastWrite, CQuadWord& fileSize, DWORD& fileAttr)
{
    if (Stream)
    {
        Stream->GetFileInfo(lastWrite, fileSize, fileAttr);
        if (!Stream->IsOk())
            Ok = FALSE;
        return;
    }
    CDecompressFile::GetFileInfo(lastWrite, fileSize, fileAttr);
}

// Should other functions be forwarded to Stream?????

/*const unsigned char *CRPM::FReadBlock(unsigned int number)
{
  if (Stream) {
     const unsigned char *ret = Stream->FReadBlock(number);
     if (!Stream->IsOk()) Ok = FALSE;
     return ret;
  }
  return CDecompressFile::FReadBlock(number);
}*/