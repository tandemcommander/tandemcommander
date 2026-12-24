// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include "dlldefs.h"
#include "fileio.h"

#include "gzip/gzip.h"
#include "../../common/salarcname.h"      // feature 478: the stored name made one safe name
#include "../../common/dep/bzip2/bzlib.h" // feature 471: the one vendored libbzip2
#include "bzip/bzip.h"
#include "compress/compress.h"
#include "rpm/rpm.h"
#include "lzh/lzh.h"

#include "tar.rh"
#include "tar.rh2"
#include "lang\lang.rh"

//********************************************************
//
//  CDecompressFile
//

CDecompressFile*
CDecompressFile::CreateInstance(LPCTSTR fileName, DWORD inputOffset, CQuadWord inputSize)
{
    CALL_STACK_MESSAGE2("CDecompressFile::CreateInstance(%s)", fileName);
    // open the input file ('fileName' is the archive path from the interface:
    // UTF-8 since interface 104 -> W API with the \\?\ prefix)
    HANDLE file = CreateFileU8(fileName, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING,
                               FILE_FLAG_SEQUENTIAL_SCAN);
    if (file == INVALID_HANDLE_VALUE)
    {
        char txtbuf[1000];
        int err = GetLastError();
        // feature 130: GetErrorText() is UTF-8, so is the text in front of it
        _snprintf_s(txtbuf, _TRUNCATE, "%s%s", LoadStrU8(IDS_GZERR_FOPEN), SalamanderGeneral->GetErrorText(err));
        SalamanderGeneral->ShowMessageBox(txtbuf, LoadStrU8(IDS_GZERR_TITLE), MSGBOX_ERROR);
        return NULL;
    }
    if (inputOffset != 0)
    {
        if (SetFilePointer(file, inputOffset, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER)
        {
            char txtbuf[1000];
            int err = GetLastError();
            CloseHandle(file);
            _snprintf_s(txtbuf, _TRUNCATE, "%s%s", LoadStrU8(IDS_GZERR_SEEK), SalamanderGeneral->GetErrorText(err));
            SalamanderGeneral->ShowMessageBox(txtbuf, LoadStrU8(IDS_GZERR_TITLE), MSGBOX_ERROR);
            return NULL;
        }
    }
    // allocate a buffer for reading the file
    unsigned char* buffer = (unsigned char*)malloc(BUFSIZE);
    if (buffer == NULL)
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_ERR_MEMORY), LoadStrU8(IDS_GZERR_TITLE),
                                          MSGBOX_ERROR);
        CloseHandle(file);
        return NULL;
    }
    // read the first block of data
    DWORD read;
    if (!ReadFile(file, buffer, BUFSIZE, &read, NULL))
    {
        // read error
        char txtbuf[1000];
        int err = GetLastError();
        _snprintf_s(txtbuf, _TRUNCATE, "%s%s", LoadStrU8(IDS_ERR_FREAD), SalamanderGeneral->GetErrorText(err));
        SalamanderGeneral->ShowMessageBox(txtbuf, LoadStrU8(IDS_GZERR_TITLE), MSGBOX_ERROR);
        free(buffer);
        CloseHandle(file);
        return NULL;
    }
    //
    // detect the compression algorithm
    //

    // try RPM
    CDecompressFile* archive = new CRPM(fileName, file, buffer, read);
    if (archive != NULL && !archive->IsOk() && archive->GetErrorCode() == 0)
    {
        delete archive;
        // then gzip
        archive = new CGZip(fileName, file, buffer, inputOffset, read, inputSize);
        if (archive != NULL && !archive->IsOk() && archive->GetErrorCode() == 0)
        {
            // not gzip, try compress
            delete archive;
            archive = new CCompress(fileName, file, buffer, read, inputSize);
            if (archive != NULL && !archive->IsOk() && archive->GetErrorCode() == 0)
            {
                // not compress, try bzip
                delete archive;
                archive = new CBZip(fileName, file, buffer, inputOffset, read, inputSize);
                if (archive != NULL && !archive->IsOk() && archive->GetErrorCode() == 0)
                {
                    // not compress, try lzh
                    delete archive;
                    archive = new CLZH(fileName, file, buffer, read);
                    if (archive != NULL && !archive->IsOk() && archive->GetErrorCode() == 0)
                    {
                        // not compressed, fall back to the base class
                        delete archive;
                        archive = new CDecompressFile(fileName, file, buffer, inputOffset, read, inputSize);
                    }
                }
            }
        }
    }
    if (archive == NULL || !archive->IsOk())
    {
        if (archive == NULL)
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_ERR_MEMORY), LoadStrU8(IDS_GZERR_TITLE),
                                              MSGBOX_ERROR);
        else
        {
            SalamanderGeneral->ShowMessageBox(LoadErr(archive->GetErrorCode(), archive->GetLastErr()),
                                              LoadStrU8(IDS_GZERR_TITLE), MSGBOX_ERROR);
            delete archive;
        }
        CloseHandle(file);
        free(buffer);
        return NULL;
    }
    return archive;
}

// class constructor
CDecompressFile::CDecompressFile(const char* filename, HANDLE file, unsigned char* buffer, unsigned long start, unsigned long read, CQuadWord inputSize) : FileName(filename), File(file), Buffer(buffer), DataStart(buffer), DataEnd(buffer + read),
                                                                                                                                                           OldName(NULL), OldNameTooLong(FALSE), Ok(TRUE), StreamPos(start, 0), ErrorCode(0), LastError(0), FreeBufAndFile(TRUE)
{
    CALL_STACK_MESSAGE3("CDecompressFile::CDecompressFile(%s, , %u)", filename, read);

    if (CQuadWord(0, 0) == inputSize)
    {
        // determine the file size
        DWORD SizeLow, SizeHigh;
        SizeLow = GetFileSize(File, &SizeHigh);
        InputSize.Set(SizeLow, SizeHigh);
    }
    else
    {
        InputSize = inputSize;
    }
}

CDecompressFile::~CDecompressFile()
{
    CALL_STACK_MESSAGE1("CDecompressFile::~CDecompressFile()");
    if (FreeBufAndFile)
    {
        if (File != INVALID_HANDLE_VALUE)
            CloseHandle(File);
        if (Buffer != NULL)
            free(Buffer);
    }
    if (OldName != NULL)
        free(OldName);
}

void CDecompressFile::SetOldName(const char* oldName, BOOL tooLong)
{
    if (OldName != NULL)
        free(OldName);
    OldName = _strdup(oldName);
    OldNameTooLong = tooLong;
    // format boundary (interface 104): the name stored in a stream header (the gzip
    // ORIG_NAME field, ...) carries no encoding tag - decode it like an archive name.
    // GetOldName() below builds the fallback name from the archive path, which the
    // interface already hands us as UTF-8, so that path needs no conversion.
    if (OldName != NULL)
        ConvertNameToU8(OldName);
    // feature 478: the stored name is chosen by whoever made the file and is joined to the target
    // folder - "..\..\Startup\x" was written two folders above it. Only its last component is kept
    // (after decoding: in UTF-8 the byte '\' is never part of a letter, in a DBCS code page it can
    // be), made safe like any archive item name (SalArcCleanItemName: no ':' stream, no trailing dot,
    // no device name); a stored name with no usable last component (empty, ".", "..") is dropped, so
    // GetOldName() uses the archive's own name as for a stream that stores none
    if (OldName != NULL)
    {
        size_t size = strlen(OldName) + 2; // room for the '_' before a device name
        char* bigger = (char*)realloc(OldName, size);
        if (bigger == NULL)
        {
            free(OldName); // low memory: the archive's own name (as when _strdup failed)
            OldName = NULL;
            return;
        }
        OldName = bigger;
        if (!SalArcStoredFileNameU8(OldName, size))
        {
            free(OldName);
            OldName = NULL;
        }
    }
}

// reads a block from the input file
const unsigned char*
CDecompressFile::FReadBlock(unsigned int number)
{
    if (!Ok)
    {
        TRACE_E("ReadBlock called on a broken stream.");
        return NULL;
    }

    // do we have a large enough buffer?
    if (number > BUFSIZE)
    {
        TRACE_E("Requested block is too large.");
        Ok = FALSE;
        ErrorCode = IDS_ERR_INTERNAL;
        return NULL;
    }
    // if we are at the end of the buffer, reinitialize it
    if (DataEnd == DataStart && DataStart == Buffer + BUFSIZE)
    {
        DataEnd = Buffer;
        DataStart = Buffer;
    }
    // if there is not enough contiguous space, compact the buffer
    if (BUFSIZE - (DataStart - Buffer) < (int)number)
    {
        memmove(Buffer, DataStart, DataEnd - DataStart);
        DataEnd = Buffer + (DataEnd - DataStart);
        DataStart = Buffer;
    }
    // if there is not enough data available, refill the buffer
    if (DataEnd == DataStart || (unsigned int)(DataEnd - DataStart) < number)
    {
        DWORD read = (DWORD)(Buffer + BUFSIZE - DataEnd);

        if (StreamPos.Value + read > InputSize.Value)
        {
            read = (DWORD)(InputSize.Value - StreamPos.Value);
        }

        if (!ReadFile(File, DataEnd, read, &read, NULL))
        {
            // read error
            Ok = FALSE;
            ErrorCode = IDS_ERR_FREAD;
            LastError = GetLastError();
            return NULL;
        }
        DataEnd += read;
        // did we read enough data?
        if ((unsigned int)(DataEnd - DataStart) < number)
        {
            ErrorCode = IDS_ERR_EOF;
            LastError = 0;
            return NULL;
        }
    }
    unsigned char* ret = DataStart;
    // adjust the pointers
    DataStart += number;
    StreamPos += CQuadWord(number, 0);
    // and return the result
    return ret;
}

// reads one byte from the input file
unsigned char
CDecompressFile::FReadByte()
{
    if (!Ok)
    {
        TRACE_E("ReadByte called on a broken stream.");
        return 0;
    }
    // if the buffer is empty, fill it
    if (DataEnd - DataStart < 1)
    {
        DataStart = Buffer;
        DWORD read;
        if (StreamPos >= InputSize)
        {
            Ok = FALSE;
            ErrorCode = IDS_ERR_EOF;
            return 0;
        }
        if (!ReadFile(File, DataStart, BUFSIZE, &read, NULL))
        {
            // read error
            Ok = FALSE;
            ErrorCode = IDS_ERR_FREAD;
            LastError = GetLastError();
            return 0;
        }
        DataEnd = Buffer + read;
        // did we read enough data?
        if (read < 1)
        {
            // we still have less than required - error
            Ok = FALSE;
            ErrorCode = IDS_ERR_EOF;
            return 0;
        }
    }
    // adjust the pointers
    ++StreamPos;
    return *(DataStart++);
}

const char*
CDecompressFile::GetOldName()
{
    if (OldName == NULL)
    {
        // create the original file name - use only the name without the path
        const char* begin = FileName + strlen(FileName);
        while (begin >= FileName && *begin != '\\' && *begin != '/')
            begin--;
        begin++;
        // cut off the extension
        const char* end = strrchr(begin, '.');
        if (end == NULL) // ".cvspass" counts as an extension in Windows
            end = begin + strlen(begin);
        OldName = (char*)malloc(end - begin + 2); // + the '_' before a device name (feature 478)
        if (OldName == NULL)
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_ERR_MEMORY), LoadStrU8(IDS_GZERR_TITLE),
                                              MSGBOX_ERROR);
            return NULL;
        }
        memcpy(OldName, begin, end - begin);
        OldName[end - begin] = '\0';
        // feature 478 (review 1): made a safe name too - "..gz" gave ".", the target folder itself,
        // ".gz" an empty name; an ordinary archive name is left byte for byte
        SalArcCleanItemName(OldName, end - begin + 2);
    }
    return OldName;
}

// returns the last read data for reuse with the compressed stream
// it cannot return more than the last loaded block (earlier data may
// no longer be in memory)
void CDecompressFile::Rewind(unsigned short size)
{
    if (DataStart - size >= Buffer)
    {
        DataStart -= size;
        StreamPos.Value -= size;
    }
    else
    {
        TRACE_E("Rewind - requested rewind by too large a portion.");
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_ERR_INTERNAL), LoadStrU8(IDS_GZERR_TITLE),
                                          MSGBOX_ERROR);
        Ok = FALSE;
        ErrorCode = IDS_ERR_INTERNAL;
    }
}

// public function for reading from the input (with optional decompression)
const unsigned char*
CDecompressFile::GetBlock(unsigned short size, unsigned short* read /* = NULL*/)
{
    const unsigned char* src = FReadBlock(size);
    if (read != NULL)
        *read = (unsigned short)(DataEnd - DataStart);
    return src;
}

void CDecompressFile::GetFileInfo(FILETIME& lastWrite, CQuadWord& fileSize, DWORD& fileAttr)
{
    TRACE_E("GetFileInfo called on an uncompressed stream.");
    memset(&lastWrite, 0, sizeof(FILETIME));
    fileSize.Set(0, 0);
    fileAttr = 0;
}

//********************************************************
//
//  CZippedFile
//

CZippedFile::CZippedFile(const char* filename, HANDLE file, unsigned char* buffer, unsigned long start, unsigned long read, CQuadWord inputSize) : CDecompressFile(filename, file, buffer, start, read, inputSize), Window(NULL), ExtrStart(NULL), ExtrEnd(NULL)
{
    // if the parent constructor failed, bail out immediately
    if (!Ok)
        return;

    // allocate a circular buffer
    Window = (unsigned char*)malloc(BUFSIZE);
    if (Window == NULL)
    {
        FreeBufAndFile = FALSE;
        Ok = FALSE;
        ErrorCode = IDS_ERR_MEMORY;
        return;
    }
    ExtrStart = Window;
    ExtrEnd = Window;
}

CZippedFile::~CZippedFile()
{
    CALL_STACK_MESSAGE1("CZippedFile::~CZippedFile()");
    if (Window)
        free(Window);
}

// returns the last read data for reuse with the compressed stream
// it cannot return more than the last loaded block (earlier data may
// no longer be in memory)
void CZippedFile::Rewind(unsigned short size)
{
    if (ExtrStart - size >= Window)
        ExtrStart -= size;
    else
    {
        TRACE_E("Rewind - requested rewind by too large a portion.");
        Ok = FALSE;
        ErrorCode = IDS_ERR_INTERNAL;
    }
}

BOOL CZippedFile::CompactBuffer()
{
    CALL_STACK_MESSAGE1("CZippedFile::CompactBuffer()");
    unsigned int old = (unsigned int)(ExtrStart - Window);
    // we have to shift the data so that we have enough space
    memmove(Window, ExtrStart, BUFSIZE - old);
    // and update the pointers
    ExtrEnd -= old;
    ExtrStart = Window;
    return TRUE;
}

// public function for reading from the input (with optional decompression)
const unsigned char*
CZippedFile::GetBlock(unsigned short size, unsigned short* read /* = NULL*/)
{
    if (size > BUFSIZE)
    {
        TRACE_E("GetBlock - pozadovan prilis velky blok.");
        ErrorCode = IDS_ERR_INTERNAL;
        Ok = FALSE;
        return NULL;
    }
    // do we have the required number of bytes in the buffer?
    if (ExtrStart == ExtrEnd || ExtrEnd - ExtrStart < size)
    {
        // we emptied the entire buffer...
        if (ExtrStart == ExtrEnd && ExtrStart == Window + BUFSIZE)
        {
            ExtrStart = Window;
            ExtrEnd = Window;
        }
        // do we have enough contiguous space?
        if (Window + BUFSIZE - ExtrStart < size)
            if (!CompactBuffer())
                return NULL;
        // decompress the block into the buffer
        if (!DecompressBlock(size) || ExtrEnd - ExtrStart < size)
        {
            if (read != NULL)
                *read = (unsigned short)(ExtrEnd - ExtrStart);
            return NULL;
        }
    }
    if (read != NULL)
        *read = (unsigned short)(ExtrEnd - ExtrStart);
    unsigned char* ret = ExtrStart;
    // size bytes will be consumed...
    ExtrStart += size;
    return ret;
}

void CZippedFile::GetFileInfo(FILETIME& lastWrite, CQuadWord& fileSize, DWORD& fileAttr)
{
    CALL_STACK_MESSAGE1("CZippedFile::GetFileInfo(,,)");

    // there is no way to determine the file size in the archive without decompression - return zero
    fileSize.Set(0, 0);
    // take the rest from the archive file
    BY_HANDLE_FILE_INFORMATION fileinfo;
    if (GetFileInformationByHandle(File, &fileinfo))
    {
        lastWrite = fileinfo.ftLastWriteTime;
        fileAttr = fileinfo.dwFileAttributes;
    }
    else
    {
        fileAttr = FILE_ATTRIBUTE_ARCHIVE;
        lastWrite.dwLowDateTime = 0;
        lastWrite.dwHighDateTime = 0;
    }
}
