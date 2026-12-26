// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// arcmark.h
//
// Feature 554: files unpacked from an archive get its Mark of the Web (rules: src/common/salzonemark.h).
//
//*****************************************************************************

// While it exists, a plug-in unpacks 'archiveFileName' into 'targetDir': every file it creates by
// SafeFileCreate gets the archive's mark, before any data are in it. A file belongs to the unpack when
// it is created on the thread that called the plug-in, or below the target folder (a worker thread).
class CArchiveMarkScope
{
public:
    CArchiveMarkScope(const char* archiveFileName, const char* targetDir);
    ~CArchiveMarkScope();
    CArchiveMarkScope(const CArchiveMarkScope&) = delete;
    CArchiveMarkScope& operator=(const CArchiveMarkScope&) = delete;

    // called by SafeFileCreate for the file it has just created; does nothing outside an unpack
    static void FileCreated(HANDLE file, const char* fileName);

private:
    struct CScope* Scope;
};

// an external archiver has unpacked 'archiveFileName' into our temporary folder 'dir': marks its files
void MarkFilesOfArchive(const char* archiveFileName, const char* dir);

// feature 555: for a program that unpacks 'archiveFileName' and writes straight into 'targetDir': the files written there from
// Start to Finish get the mark the archive had when this was made (rules: src/common/salzonewatch.h)
class CArchiveTargetWatch
{
public:
    CArchiveTargetWatch(const char* archiveFileName, const char* targetDir);
    ~CArchiveTargetWatch();
    void Start();  // right before the program runs
    void Finish(); // it has ended; also called by the destructor, once is enough
    CArchiveTargetWatch(const CArchiveTargetWatch&) = delete;
    CArchiveTargetWatch& operator=(const CArchiveTargetWatch&) = delete;

private:
    struct CWatchData* Data;
};
