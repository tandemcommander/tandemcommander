// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include "dlldefs.h"
#include "fileio.h"
#include "tar.h"
#include "deb/deb.h"
#include "../../common/salmaskname.h" // feature 260: SalNameTooLongForFileSystemU8
#include "../../common/salsamefile.h" // feature 309: a hard link's copy never writes the file it names
#include "../../common/salnameorder.h" // feature 325: "the same name" by the file system's rule
#include "../../common/salarcname.h"   // feature 478: member names made safe per component
#include "../../common/salpathfits.h"  // feature 528: a target path is measured as Windows counts it

#include "tar.rh"
#include "tar.rh2"
#include "lang\lang.rh"

//
// ****************************************************************************
//
// Helper functions
//
// ****************************************************************************
//

// feature 478: a name normalized by SalTarNormalizeNameU8 (malloc'd), every component made a safe
// name by SalArcCleanPathComponentsU8; 'name' is replaced by the cleaned copy. FALSE only when out
// of memory ('name' then unchanged). 'grew' (optional): TRUE when the cleaned name is longer (a '_'
// before a device name) - it may then exceed a bound the name kept before (review 1 of 478).
static BOOL CleanNormalizedName(char*& name, BOOL* grew = NULL)
{
    size_t oldLen = strlen(name);
    size_t size = 2 * strlen(name) + 2; // a component grows by at most its '_' prefix
    char* clean = (char*)malloc(size);
    if (clean == NULL)
        return FALSE;
    if (!SalArcCleanPathComponentsU8(name, clean, size)) // never with this size
    {
        free(clean);
        return FALSE;
    }
    if (grew != NULL)
        *grew = strlen(clean) > oldLen;
    free(name);
    name = clean;
    return TRUE;
}

int TxtToShort(const unsigned char* txt, unsigned long& result)
{
    CALL_STACK_MESSAGE2("TxtToShort(%s, )", txt);
    result = 0;
    unsigned long i;
    for (i = 0; i < 4; i++)
    {
        if ((*txt >= '0' && *txt <= '9') || (tolower(*txt) >= 'a' && tolower(*txt) <= 'f'))
        {
            result *= 16;
            if (*txt >= '0' && *txt <= '9')
                result += *txt - '0';
            else
                result += tolower(*txt) - 'a' + 10;
            txt++;
        }
        else
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_CPIOERR_HEADER), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            return TAR_ERROR;
        }
    }
    return TAR_OK;
}

int TxtToLong(const unsigned char* txt, unsigned long& result)
{
    CALL_STACK_MESSAGE2("TxtToLong(%s, )", txt);
    result = 0;
    unsigned long i;
    for (i = 0; i < 8; i++)
    {
        if ((*txt >= '0' && *txt <= '9') || (tolower(*txt) >= 'a' && tolower(*txt) <= 'f'))
        {
            result *= 16;
            if (*txt >= '0' && *txt <= '9')
                result += *txt - '0';
            else
                result += tolower(*txt) - 'a' + 10;
            txt++;
        }
        else
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_CPIOERR_HEADER), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            return TAR_ERROR;
        }
    }
    return TAR_OK;
}

// feature 310: an 8-digit hexadecimal cpio field without a message (FALSE = not a number)
static BOOL CpioHex8(const unsigned char* txt, unsigned long& result)
{
    result = 0;
    for (int i = 0; i < 8; i++)
    {
        int c = txt[i];
        if (c >= '0' && c <= '9')
            result = result * 16 + (c - '0');
        else if (c >= 'a' && c <= 'f')
            result = result * 16 + (c - 'a' + 10);
        else if (c >= 'A' && c <= 'F')
            result = result * 16 + (c - 'A' + 10);
        else
            return FALSE;
    }
    return TRUE;
}

// feature 310: malloc'd copy of 's' (NULL when out of memory)
static char* DupU8(const char* s)
{
    char* d = (char*)malloc(strlen(s) + 1);
    if (d != NULL)
        strcpy(d, s);
    return d;
}

// feature 325: a member that carries data an extraction writes (a regular file) - the same test in every
// pass, so the n-th data member of a name is the same member in each
static bool IsTarDataMember(const SCommonHeader& h)
{
    return !h.Ignored && !h.IsDir && h.LinkType == 0 && h.Name != NULL;
}

// feature 325: feeds a member read in archive order to 'resolver'; for a hard link: the data member it
// stands for (invalid: none - a ".." or empty link name is never matched, feature 309)
static CSalTarLinkTarget FeedLinkResolver(CSalTarLinkResolver& resolver, const SCommonHeader& h)
{
    try
    {
        if (h.Name == NULL || h.Finished)
            return CSalTarLinkTarget();
        if (h.LinkType == SAL_TAR_TYPE_HARDLINK)
        {
            if (h.LinkName != NULL && *h.LinkName != '\0' && !SalTarPathHasDotDotU8(h.LinkName))
                return resolver.AddLink(h.Name, h.LinkName);
            resolver.AddOther(h.Name);
        }
        else if (IsTarDataMember(h))
            resolver.AddData(h.Name, h.FileInfo.Size.Value);
        else
            resolver.AddOther(h.Name);
    }
    catch (...)
    {
    }
    return CSalTarLinkTarget();
}

int TxtToQuad(const unsigned char* txt, CQuadWord& result)
{
    CALL_STACK_MESSAGE2("TxtToQuad(%s, )", txt);
    result = CQuadWord(0, 0);
    unsigned long i;
    for (i = 0; i < 8; i++)
    {
        if ((*txt >= '0' && *txt <= '9') || (tolower(*txt) >= 'a' && tolower(*txt) <= 'f'))
        {
            result <<= 4;
            if (*txt >= '0' && *txt <= '9')
                result += CQuadWord(*txt - '0', 0);
            else
                result += CQuadWord(tolower(*txt) - 'a' + 10, 0);
            txt++;
        }
        else
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_CPIOERR_HEADER), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            return TAR_ERROR;
        }
    }
    return TAR_OK;
}

// conversion from the octal numeral system
BOOL FromOctalQ(const unsigned char* ptr, const int length, CQuadWord& result)
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE2("FromOctalQ(, %d,)", length);
    int i = 0;
    while (i < length && isspace(*ptr))
    {
        i++;
        ptr++;
    }
    result.Set(0, 0);
    while (i < length && *ptr >= '0' && *ptr <= '7')
    {
        result.Value = (result.Value << 3) | (*ptr++ - '0');
        i++;
    }
    if (i < length && *ptr && !isspace(*ptr))
        return FALSE;
    return TRUE;
}

//
// ****************************************************************************
//
// SCommonHeader
//
// ****************************************************************************
//
SCommonHeader::SCommonHeader()
{
    Path = NULL;
    ;
    Name = NULL;
    LinkName = NULL;
    FileInfo.Name = NULL;
    Initialize();
}

SCommonHeader::~SCommonHeader()
{
    Initialize();
}

void SCommonHeader::Initialize()
{
    if (Path != NULL)
        free(Path);
    Path = NULL;
    if (Name != NULL)
        free(Name);
    Name = NULL;
    if (LinkName != NULL)
        free(LinkName);
    LinkName = NULL;
    LinkType = 0;
    if (FileInfo.Name != NULL)
        SalamanderGeneral->Free(FileInfo.Name);
    memset(&FileInfo, 0, sizeof(FileInfo));
    IsDir = FALSE;
    Finished = FALSE;
    Ignored = FALSE;
    Checksum.Set(0, 0);
    Mode.Set(0, 0);
    MTime.Set(0, 0);
    MTimeFrac = 0;
    NameFromPax = FALSE;
    NameFromGnu = FALSE;
    NameRefused = FALSE;
    NameEmpty = FALSE;
    NameEmptyRegular = FALSE;
    Format = e_Unknown;
    IsExtendedTar = FALSE;
    CpioIno = 0;
    CpioNLink = 0;
    CpioDevMajor = 0;
    CpioDevMinor = 0;
}

//
// ****************************************************************************
//
// Public functions
//
// ****************************************************************************
//

CArchive::CArchive(const char* fileName, CSalamanderForOperationsAbstract* salamander, DWORD offset, CQuadWord inputSize)
{
    CALL_STACK_MESSAGE2("CArchive::CArchive(%s, )", fileName);

    // initialization
    Offset.Set(0, 0);
    Silent = 0;
    Ok = TRUE;
    Stream = NULL;
    SalPaxInit(&GlobalPax);
    Listing = FALSE;
    RefusedNameShown = FALSE;
    LinkReportShown = FALSE;
    EmptyNameShown = FALSE;
    RepeatPass = FALSE;
    TargetRefused = FALSE;
    SalamanderIf = salamander;
    InputOffset = offset;
    InputSize = inputSize;
    if (fileName == NULL || salamander == NULL)
    {
        Ok = FALSE;
        return;
    }
    // feature 325: kept for ReopenStream; the stream keeps a pointer to this copy
    try
    {
        ArchiveFileName = fileName;
    }
    catch (...)
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        Ok = FALSE;
        return;
    }
    // open the input file and determine whether it is compressed
    Stream = CDecompressFile::CreateInstance(ArchiveFileName.c_str(), offset, inputSize);
    // verify the stream
    if (Stream == NULL || !Stream->IsOk())
    {
        Ok = FALSE;
        return;
    }
}

CArchive::~CArchive()
{
    CALL_STACK_MESSAGE1("CArchive::~CArchive()");
    // we can now close the archive
    if (Stream != NULL)
        delete Stream;
    SalPaxClear(&GlobalPax);
}

BOOL CArchive::ReopenStream()
{
    CALL_STACK_MESSAGE1("CArchive::ReopenStream()");
    // feature 325: the stream cannot seek back (gzip, bzip2 ... decode forward) - open it anew
    CDecompressFile* stream = CDecompressFile::CreateInstance(ArchiveFileName.c_str(), InputOffset, InputSize);
    if (stream == NULL) // the error was shown
        return FALSE;
    if (!stream->IsOk())
    {
        SalamanderGeneral->ShowMessageBox(LoadErr(stream->GetErrorCode(), stream->GetLastErr()),
                                          LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        delete stream;
        return FALSE;
    }
    delete Stream;
    Stream = stream;
    Offset.Set(0, 0);
    RepeatPass = TRUE; // what the first pass reported is not reported again
    return TRUE;
}

BOOL CArchive::ListArchive(const char* prefix, CSalamanderDirectoryAbstract* dir)
{
    CALL_STACK_MESSAGE1("CArchive::ListArchive( )");

    if (!IsOk())
        return FALSE;

    // first try to detect the archive and read the first header
    Silent = 0;
    Offset.Set(0, 0);
    // feature 306: the user learns here which members are not listed
    Listing = TRUE;
    SCommonHeader header;
    int ret = ReadArchiveHeader(header, TRUE);

    // if this is not a supported format, unpack only the outer compression when present
    if (ret == TAR_NOTAR)
        if (Stream->IsCompressed())
            return ListStream(dir);
        else
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_UNKNOWN), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            return FALSE;
        }

    if (ret != TAR_OK)
        return FALSE;

    if (header.Finished)
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_NOTFOUND), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        return FALSE;
    }

    // feature 325: a hard-link member is listed as a file with the size of the data member it stands
    // for (the latest earlier member of the name it refers to); none / out of memory: size 0
    CSalTarLinkResolver resolver;
    // we have an archive, so proceed - decode all files from the archive
    for (;;)
    {
        CSalTarLinkTarget linkTarget = FeedLinkResolver(resolver, header);
        BOOL hardLink = header.LinkType == SAL_TAR_TYPE_HARDLINK && !header.NameRefused && !header.IsDir &&
                        header.LinkName != NULL && header.Name != NULL;
        CQuadWord listedSize = header.FileInfo.Size;
        if (hardLink)
            listedSize.Value = linkTarget.Valid ? linkTarget.Size : 0;
        // ignore entries we cannot interpret
        if (!header.Ignored || hardLink)
        {
            // header.Path is a UTF-8 path inside the archive and is not bounded by
            // MAX_PATH (GNU long names, interface 104) -> build the string on the heap
            char* path = NULL;
            if (prefix)
            {
                size_t pathSize = strlen(prefix) + (header.Path ? strlen(header.Path) : 0) + 1;
                path = (char*)malloc(pathSize);
                if (path == NULL)
                {
                    SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                                      MSGBOX_ERROR);
                    return FALSE;
                }
                strcpy(path, prefix);
                if (header.Path)
                    strcat(path, header.Path);
            }
            // add either a new file or a directory
            BOOL added;
            DWORD addErr; // feature 528 (interface 113): why the listing refused the item
            if (!header.IsDir)
            {
                // TODO: also add user data with the file position inside the archive to separate identically named files
                // this is a file, add the file (feature 325: a hard link with its target's size; the
                // header keeps its own size 0 - no data follows it)
                CFileData fileInfo = header.FileInfo;
                fileInfo.Size = listedSize;
                added = dir->AddFile(prefix ? path : header.Path, fileInfo, NULL);
                addErr = added ? NO_ERROR : GetLastError();
            }
            else
            {
                // TODO: also add user data with the file position inside the archive to separate identically named files
                // this is a directory, add the directory
                added = dir->AddDir(prefix ? path : header.Path, header.FileInfo, NULL);
                addErr = added ? NO_ERROR : GetLastError();
            }
            free(path);
            if (!added && addErr == ERROR_FILENAME_EXCED_RANGE)
                ReportRefusedName(header.Name); // too long or too deep: left out, the rest is listed
            else if (!added)
            {
                SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_FDATA), LoadStrU8(IDS_TARERR_TITLE),
                                                  MSGBOX_ERROR);
                return FALSE;
            }
            // set to null so we do not accidentally free the passed memory
            if (added)
                header.FileInfo.Name = NULL;
        }

        // read the data so that we advance to the next file
        ret = WriteOutData(header, NULL, NULL, TRUE, FALSE);

        if (ret != TAR_OK)
        {
            // Patera 2004.03.02: Return TRUE if TAR file ended exactly at the end
            // of last stream
            return (ret == TAR_EOF) ? TRUE : FALSE;
        }

        // prepare a new header for the next iteration
        if (ReadArchiveHeader(header, FALSE) != TAR_OK)
            return FALSE;

        // reached the end of the archive; finish appropriately
        if (header.Finished)
            return TRUE;
    }
}

// feature 309: the archive names of the files an extraction wrote (a hard link may copy one of them);
// out of memory leaves a name unrecorded - a link to it is then reported (the safe side)
typedef std::unordered_set<std::string> CWrittenNames;

static bool IsNameWritten(const CWrittenNames& written, const char* name)
{
    try
    {
        return name != NULL && written.count(name) != 0;
    }
    catch (...)
    {
        return false;
    }
}

static void RecordNameWritten(CWrittenNames& written, const char* name)
{
    try
    {
        written.insert(name);
    }
    catch (...)
    {
    }
}

// feature 325: archive paths ordered as the file system tells names apart (case ignored, rule 092) -
// a later member whose name differs only in case writes the same file as a deferred link
struct CTarNameLessCI
{
    bool operator()(const std::string& a, const std::string& b) const
    {
        return SalNameOrderCompareCI(a.c_str(), (int)a.size(), b.c_str(), (int)b.size()) < 0;
    }
};

// feature 325: CArchive::UnpackOneFilePass - the asked name is a hard link whose data member passed
#define UNPACK_ONE_LINK 2

BOOL CArchive::UnpackOneFile(const char* nameInArchive, const CFileData* fileData,
                             const char* targetPath, const char* newFileName)
{
    CALL_STACK_MESSAGE4("CArchive::UnpackOneFile(%s, , %s, %s)", nameInArchive, targetPath, newFileName);

    if (!IsOk())
        return FALSE;

    CSalTarLinkTarget linkTarget;
    std::string linkFileName;
    int ret = UnpackOneFilePass(nameInArchive, targetPath, newFileName, 0, &linkTarget, &linkFileName);
    if (ret != UNPACK_ONE_LINK)
        return ret == TRUE;
    // feature 325: a listed hard link - the data member it stands for passed before it; read the archive
    // again and extract that member under the link's name
    if (!ReopenStream())
        return FALSE;
    return UnpackOneFilePass(linkTarget.DataName.c_str(), targetPath, linkFileName.c_str(), linkTarget.Ordinal,
                             NULL, NULL) == TRUE;
}

// TRUE / FALSE as UnpackOneFile, or UNPACK_ONE_LINK (only with 'linkTarget'): see tar.h
int CArchive::UnpackOneFilePass(const char* nameInArchive, const char* targetPath, const char* newFileName,
                                unsigned dataOrdinal, CSalTarLinkTarget* linkTarget, std::string* linkFileName)
{
    CALL_STACK_MESSAGE4("CArchive::UnpackOneFilePass(%s, %s, %s, , )", nameInArchive, targetPath, newFileName);

    // first try to detect the archive and read the first header
    Silent = 0;
    Offset.Set(0, 0);
    Listing = FALSE; // feature 308: an extraction takes every name a file system takes
    SCommonHeader header;
    int ret = ReadArchiveHeader(header, TRUE);
    // if this is not a supported format, unpack only the outer compression when present
    if (ret == TAR_NOTAR && Stream->IsCompressed())
        return UnpackStream(targetPath, FALSE, nameInArchive, NULL, newFileName);
    if (ret != TAR_OK)
        return FALSE;
    if (header.Finished)
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_NOTFOUND), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        return FALSE;
    }
    BOOL found = FALSE;
    // feature 310: the cpio hard-link groups whose data passed before the name asked for (data-first
    // layout): the member that carried it, for the report
    std::map<std::pair<unsigned __int64, DWORD>, std::string> cpioDataSeen;
    // feature 325: what each name holds so far (a listed hard link stands for the latest earlier data
    // member of the name it refers to); in the pass for that member, the data members of its name seen
    CSalTarLinkResolver resolver;
    unsigned dataSeen = 0;
    // we have an archive, so proceed - decode all files from the archive
    for (;;)
    {
        if (dataOrdinal != 0) // feature 325: the dataOrdinal-th data member of the name
            found = IsTarDataMember(header) && !strcmp(header.Name, nameInArchive) && ++dataSeen == dataOrdinal;
        else
            found = !strcmp(header.Name, nameInArchive);
        if (header.NameEmpty)
            found = FALSE; // feature 394: never listed - nothing can ask for it (its raw name is ".")
        CSalTarLinkTarget memberTarget;
        if (linkTarget != NULL)
            memberTarget = FeedLinkResolver(resolver, header);
        // feature 308: the member asked for cannot be extracted under its name - say so and fail
        // (it was "extracted" as nothing with success)
        if (found && header.NameRefused)
        {
            ReportRefusedName(header.Name);
            return FALSE;
        }
        // feature 309: a link member is never "extracted" as nothing with success. Feature 325: a hard
        // link is listed - the data member it stands for passed earlier: the caller reads the archive again
        if (found && header.LinkType != 0)
        {
            if (linkTarget != NULL && header.LinkType == SAL_TAR_TYPE_HARDLINK && memberTarget.Valid &&
                (newFileName != NULL || header.FileInfo.Name != NULL))
            {
                try
                {
                    *linkTarget = memberTarget;
                    *linkFileName = newFileName != NULL ? newFileName : header.FileInfo.Name;
                    return UNPACK_ONE_LINK;
                }
                catch (...)
                {
                    SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                                      MSGBOX_ERROR);
                    return FALSE;
                }
            }
            ReportLinkMember(header, SalTarLinkDecide(header.LinkType, false) == SAL_TAR_LINK_REPORT_MISSING
                                         ? ERROR_FILE_NOT_FOUND
                                         : ERROR_NOT_SUPPORTED);
            return FALSE;
        }
        // feature 310: a name of a hard-linked file stored with size 0 gets the data stored with a later
        // name; when the data came earlier (passed - the archive is read once) it is reported, never
        // written as an empty file
        if (IsCpioGroupMember(header))
        {
            BOOL hasData = header.FileInfo.Size > CQuadWord(0, 0);
            try
            {
                if (found && !hasData)
                {
                    std::map<std::pair<unsigned __int64, DWORD>, std::string>::iterator seen =
                        cpioDataSeen.find(CpioGroupKey(header));
                    if (seen == cpioDataSeen.end())
                        return UnpackOneCpioGroupName(header, targetPath,
                                                      newFileName ? newFileName : header.FileInfo.Name);
                    free(header.LinkName);
                    header.LinkName = DupU8(seen->second.c_str());
                    ReportLinkMember(header, ERROR_FILE_NOT_FOUND);
                    return FALSE;
                }
                if (!found && hasData)
                    cpioDataSeen[CpioGroupKey(header)] = header.Name;
            }
            catch (...)
            {
                SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                                  MSGBOX_ERROR);
                return FALSE;
            }
        }
        // if we cannot interpret what we found, skip it; otherwise extract the file
        // What we don't support (everything except files & dirs) has zero size and Ignored set.
        // This new condition unlike the old one also extracts empty files.
        ret = WriteOutData(header, targetPath, newFileName ? newFileName : header.FileInfo.Name,
                           (header.Ignored || !found), FALSE);
        if (ret != TAR_OK)
        {
            if (ret == TAR_EOF)
            {
                if (found)
                    return !TargetRefused;

                SalamanderGeneral->ShowMessageBox(LoadErr(Stream->GetErrorCode(), Stream->GetLastErr()),
                                                  LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            }
            return FALSE;
        }
        // if we found it, we can finish
        if (found)
            return !TargetRefused; // feature 528: left out = not extracted
        // prepare a new header for the next iteration
        if (ReadArchiveHeader(header, FALSE) != TAR_OK)
            return FALSE;
        // reached the end of the archive; finish appropriately
        if (header.Finished)
            return FALSE;
    }
}

// extraction of selected files
BOOL CArchive::UnpackArchive(const char* targetPath, const char* archiveRoot,
                             SalEnumSelection next, void* param)
{
    CALL_STACK_MESSAGE3("CArchive::UnpackArchive(%s, %s, , )", targetPath, archiveRoot);

    if (!IsOk())
        return FALSE;

    // initialize the names to extract
    const char* curName;
    BOOL isDir;
    CQuadWord size;
    CQuadWord totalSize(0, 0);
    CNames names;
    int enumErr = SALENUM_SUCCESS; // feature 528: the enumeration can end with low memory
    while ((curName = next(NULL, 0, &isDir, &size, NULL, param, &enumErr)) != NULL)
    {
        if (archiveRoot != NULL && *archiveRoot != '\0')
        {
            char* tmpName = (char*)malloc(strlen(archiveRoot) + 1 + strlen(curName) + 1);
            if (tmpName == NULL)
            {
                SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_ERR_MEMORY), LoadStrU8(IDS_GZERR_TITLE),
                                                  MSGBOX_ERROR);
                return FALSE;
            }
            strcpy(tmpName, archiveRoot);
            if (tmpName[strlen(tmpName) - 1] != '\\')
                strcat(tmpName, "\\");
            strcat(tmpName, curName);
            names.AddName(tmpName, isDir, NULL, NULL);
            free(tmpName);
        }
        else
            names.AddName(curName, isDir, NULL, NULL);
        totalSize = totalSize + size;
    }
    if (enumErr == SALENUM_CANCEL)
        return FALSE;
    // check free space; assume TestFreeSpace displays an appropriate message
    if (!SalamanderGeneral->TestFreeSpace(SalamanderGeneral->GetMsgBoxParent(),
                                          targetPath, totalSize, LoadStrU8(IDS_TARERR_HEADER)))
        return FALSE;

    // perform the actual extraction by the collected names
    return DoUnpackArchive(targetPath, archiveRoot, names);
}

BOOL CArchive::UnpackWholeArchive(const char* mask, const char* targetPath)
{
    CALL_STACK_MESSAGE3("CArchive::UnpackWholeArchive(%s, %s)", mask, targetPath);

    if (!IsOk())
        return FALSE;

    // initialize the list of names to extract according to the provided mask list
    CNames names;
    char* tmp = (char*)malloc(strlen(mask) + 1);
    if (tmp == NULL)
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_ERR_MEMORY), LoadStrU8(IDS_GZERR_TITLE),
                                          MSGBOX_ERROR);
        return TAR_ERROR;
    }
    strcpy(tmp, mask);
    char* ptr = tmp + strlen(tmp) - 1;
    for (;;)
    {
        while (ptr > tmp && *ptr != ';')
            ptr--;
        if (*ptr == ';')
        {
            if (strlen(ptr + 1) > 0)
                names.AddName(ptr + 1, FALSE, NULL, NULL);
            *ptr = '\0';
            ptr--;
        }
        else if (strlen(ptr) > 0)
            names.AddName(ptr, FALSE, NULL, NULL);
        if (ptr <= tmp)
            break;
    }
    free(tmp);

    // and now perform the actual extraction
    return DoUnpackArchive(targetPath, NULL, names);
}

//
// ****************************************************************************
//
// Internal functions
//
// ****************************************************************************
//

BOOL CArchive::DoUnpackArchive(const char* targetPath, const char* archiveRoot, CNames& names)
{
    CALL_STACK_MESSAGE3("CArchive::DoUnpackArchive(%s, %s, )", targetPath, archiveRoot);

    if (!IsOk())
        return FALSE;

    CQuadWord filePos, sizeDelta;
    filePos = Stream->GetStreamPos();
    // first try to detect the archive and read the first header
    Silent = 0;
    Offset.Set(0, 0);
    Listing = FALSE; // feature 308: an extraction takes every name a file system takes
    // feature 308: a member asked for (mask / selection) that cannot be extracted under its name
    // fails the whole operation after the rest is extracted - the core then neither reports success
    // nor deletes the archive ("Delete archive after unpacking")
    BOOL refused = FALSE;
    CWrittenNames writtenNames; // feature 309
    CCpioGroups cpioGroups;     // feature 310
    CCpioGroups cpioRepeats;    // feature 395: odc / binary hard-linked files (SalCpioRepeatsLinkedData)
    // feature 325: what each name holds (the data member a hard link stands for), and the asked links
    // whose data member passed unwritten (written by further passes, ExtractDeferredLinks)
    CSalTarLinkResolver resolver;
    std::vector<SDeferredLink> deferred;
    std::map<std::string, size_t, CTarNameLessCI> deferredIndex; // a deferred link's name (as the file system
                                                                 // tells names apart) -> its entry
    SCommonHeader header;
    int ret = ReadArchiveHeader(header, TRUE);
    // if this is not a supported format, unpack only the outer compression when present
    if (ret == TAR_NOTAR && Stream->IsCompressed())
        return UnpackStream(targetPath, TRUE, NULL, &names, NULL);
    if (ret != TAR_OK)
        return FALSE;
    if (header.Finished)
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_NOTFOUND), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        return FALSE;
    }
    // open the progress dialog
    SalamanderIf->OpenProgressDialog(LoadStrU8(IDS_UNPACKPROGRESS_TITLE), FALSE, NULL, FALSE);
    SalamanderIf->ProgressSetTotalSize(Stream->GetStreamSize(), CQuadWord(-1, -1));
    // update the progress after reading the header
    sizeDelta = filePos;
    filePos = Stream->GetStreamPos();
    sizeDelta = filePos - sizeDelta;
    if (!SalamanderIf->ProgressAddSize((int)sizeDelta.Value, TRUE))
    {
        // handle cancel
        SalamanderIf->CloseProgressDialog();
        return FALSE;
    }
    // we have an archive, so proceed - decode all files from the archive
    for (;;)
    {
        // determine whether this is "our" file
        BOOL found = names.IsNamePresent(header.Name);
        // feature 395: a regular file stored under a name that normalizes to nothing, matched under its raw
        // name (only a whole Unpack's mask can: it is never listed) - its data must reach an extracted
        // name, else it is reported and the operation fails (the archive is kept)
        BOOL emptyAsked = found && header.NameEmptyRegular;
        if (header.NameEmpty)
            found = FALSE; // feature 394: never listed - nothing can ask for it (a mask may match the raw ".")
        if (found && header.NameRefused)
        {
            ReportRefusedName(header.Name);
            refused = TRUE;
        }
        // what should be the name of the created file? (relative path)
        char* ptr = header.Name;
        if (found && !header.Ignored && archiveRoot != NULL)
            ptr += strlen(archiveRoot);

        // feature 325: what this member makes its name hold; for a hard link, the data member it stands
        // for (the latest earlier member of the name it refers to - as tar extracts it)
        CSalTarLinkTarget memberTarget = FeedLinkResolver(resolver, header);
        BOOL targetDeferred = FALSE;
        try
        {
            // a later asked member of a deferred link's name replaces it (tar keeps the last one)
            if (found && !deferredIndex.empty())
            {
                std::map<std::string, size_t, CTarNameLessCI>::iterator it = deferredIndex.find(header.Name);
                if (it != deferredIndex.end())
                {
                    deferred[it->second].Superseded = true;
                    deferredIndex.erase(it);
                }
            }
            if (found && header.LinkType == SAL_TAR_TYPE_HARDLINK && header.LinkName != NULL)
                targetDeferred = deferredIndex.count(header.LinkName) != 0;
        }
        catch (...)
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            SalamanderIf->CloseProgressDialog();
            return FALSE;
        }

        // feature 309: a link member asked for - a hard link to a file written above is extracted as
        // a copy of it; any other link is reported and fails the operation after the rest is extracted.
        // Feature 325: a hard link whose target was not asked for (a listed link copied without it) is
        // written from its data member by a further pass
        BOOL linkHandled = FALSE;
        if (found && !header.NameRefused && header.LinkType != 0)
        {
            linkHandled = TRUE;
            const char* linkName = header.LinkName != NULL ? header.LinkName : "";
            BOOL hardLink = header.LinkType == SAL_TAR_TYPE_HARDLINK;
            switch (SalTarLinkDecideAsked(header.LinkType, IsNameWritten(writtenNames, linkName),
                                          hardLink && targetDeferred,
                                          hardLink && *linkName != '\0' && names.IsNamePresent(linkName),
                                          *linkName == '\0' || SalTarPathHasDotDotU8(linkName)))
            {
            case SAL_TAR_LINK_DEFER:
            {
                if (!memberTarget.Valid) // no earlier member of that name holds data: nothing to write
                {
                    ReportLinkMember(header, ERROR_FILE_NOT_FOUND);
                    refused = TRUE;
                    break;
                }
                // asked, so it lies below the archive root
                size_t rootLen = archiveRoot != NULL ? strlen(archiveRoot) : 0;
                try
                {
                    SDeferredLink d;
                    d.Name = header.Name;
                    d.LinkName = linkName;
                    d.Target = header.Name + rootLen;
                    d.DataName = memberTarget.DataName;
                    d.Ordinal = memberTarget.Ordinal;
                    deferred.push_back(d);
                    deferredIndex[header.Name] = deferred.size() - 1;
                }
                catch (...)
                {
                    SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                                      MSGBOX_ERROR);
                    SalamanderIf->CloseProgressDialog();
                    return FALSE;
                }
                break;
            }
            case SAL_TAR_LINK_COPY:
            {
                // both names were asked for, so both lie below the archive root
                size_t rootLen = archiveRoot != NULL ? strlen(archiveRoot) : 0;
                BOOL linkWritten, linkRefused;
                if (WriteOutLinkCopy(header, targetPath, header.Name + rootLen, header.LinkName + rootLen,
                                     &linkWritten, &linkRefused) != TAR_OK)
                {
                    SalamanderIf->CloseProgressDialog();
                    return FALSE;
                }
                if (linkRefused)
                    refused = TRUE;
                if (linkWritten)
                    RecordNameWritten(writtenNames, header.Name);
                break;
            }
            case SAL_TAR_LINK_REPORT_MISSING:
                ReportLinkMember(header, ERROR_FILE_NOT_FOUND);
                refused = TRUE;
                break;
            default: // a symbolic link: never created
                ReportLinkMember(header, ERROR_NOT_SUPPORTED);
                refused = TRUE;
                break;
            }
        }

        // if we cannot interpret what we found, skip it; otherwise extract the file
        // What we don't support (everything except files & dirs) has zero size and Ignored set.
        // This new condition unlike the old one also extracts empty files.
        BOOL written = FALSE;
        if (IsCpioGroupMember(header)) // feature 310: a name of a hard-linked file in a newc / crc cpio
            // feature 393: a refused name (reported above when asked) is never written under its name -
            // for the group it is not asked, so a name waiting for its data gets it
            ret = WriteOutCpioGroupMember(header, targetPath, ptr, found && !header.NameRefused, cpioGroups, refused,
                                          emptyAsked);
        else
        {
            // feature 395: an empty-named file's data - no other name can get it (one name, tar), or, in odc /
            // binary, another name of the file gets it when that name is extracted (the data repeated)
            BOOL hasData = header.FileInfo.Size > CQuadWord(0, 0);
            SCpioGroup* repeat = NULL;
            if (SalCpioRepeatsLinkedData(header.Format == e_OldASCII || header.Format == e_Binary,
                                         header.Mode.LoDWord, header.CpioNLink) &&
                !header.IsDir)
            {
                try
                {
                    repeat = &cpioRepeats[CpioGroupKey(header)];
                }
                catch (...)
                {
                    SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                                      MSGBOX_ERROR);
                    SalamanderIf->CloseProgressDialog();
                    return FALSE;
                }
            }
            switch (SalEmptyNameDataDecide(header.NameEmptyRegular != FALSE, hasData != FALSE, emptyAsked != FALSE,
                                           repeat != NULL, SAL_CPIO_LINK_SKIP,
                                           repeat != NULL ? repeat->State : SAL_CPIO_GROUP_NONE))
            {
            case SAL_EMPTY_NAME_REPORT:
                ReportEmptyName(header.Name);
                refused = TRUE;
                break;
            case SAL_EMPTY_NAME_PENDING: // reported at the end unless another name of the file is extracted
                try
                {
                    repeat->EmptyLostName = header.Name;
                    repeat->EmptyLost = true;
                }
                catch (...)
                {
                    SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                                      MSGBOX_ERROR);
                    SalamanderIf->CloseProgressDialog();
                    return FALSE;
                }
                break;
            }
            // another name of the file asked for, with the data: the file's data reaches a name (an overwrite
            // the user declines is the user's choice, as for a newc group's waiting name)
            if (repeat != NULL && found && !header.Ignored && hasData)
            {
                repeat->State = SAL_CPIO_GROUP_WRITTEN;
                repeat->EmptyLost = false;
            }
            ret = WriteOutData(header, targetPath, ptr, (header.Ignored || !found), !linkHandled, &written);
        }
        if (written && !header.IsDir)
            RecordNameWritten(writtenNames, header.Name);
        // feature 310: at the end of the data, the names of files that never carried data are empty
        if (ret == TAR_EOF && WriteOutCpioEmptyNames(cpioGroups, targetPath) != TAR_OK)
            ret = TAR_ERROR;
        if (ret == TAR_EOF) // feature 395: empty-named data no name got
        {
            ReportCpioEmptyLost(cpioGroups, refused);
            ReportCpioEmptyLost(cpioRepeats, refused);
        }
        // feature 325: the deferred hard links from further passes
        if (ret == TAR_EOF && !deferred.empty() && ExtractDeferredLinks(targetPath, deferred, refused) != TAR_OK)
            ret = TAR_ERROR;
        if (ret != TAR_OK)
        {
            SalamanderIf->CloseProgressDialog();
            return (ret == TAR_EOF) ? !refused && !TargetRefused : FALSE;
        }

        // progress was advanced during extraction, just acknowledge it here
        filePos = Stream->GetStreamPos();
        // prepare a new header for the next iteration
        if (ReadArchiveHeader(header, FALSE) != TAR_OK)
        {
            SalamanderIf->CloseProgressDialog();
            return FALSE;
        }
        // advance the progress by the size of the read header
        sizeDelta = filePos;
        filePos = Stream->GetStreamPos();
        sizeDelta = filePos - sizeDelta;
        if (!SalamanderIf->ProgressAddSize((int)sizeDelta.Value, TRUE))
        {
            // handle cancel
            SalamanderIf->CloseProgressDialog();
            return FALSE;
        }
        // reached the end of the archive, stop
        if (header.Finished)
        {
            // feature 310: the names of files that never carried data are empty
            BOOL emptyOk = WriteOutCpioEmptyNames(cpioGroups, targetPath) == TAR_OK;
            if (emptyOk) // feature 395: empty-named data no name got
            {
                ReportCpioEmptyLost(cpioGroups, refused);
                ReportCpioEmptyLost(cpioRepeats, refused);
            }
            // feature 325: the deferred hard links from further passes
            if (emptyOk && !deferred.empty() && ExtractDeferredLinks(targetPath, deferred, refused) != TAR_OK)
                emptyOk = FALSE;
            SalamanderIf->CloseProgressDialog();
            return emptyOk && !refused && !TargetRefused;
        }
    }
}

// allocates a buffer able to hold "<archive path>\<name in archive>"; both parts are
// UTF-8 and unbounded in practice (long paths, GNU long names) -> heap (interface 104)
char* CArchive::AllocArcFileName(const SCommonHeader& header, int& size)
{
    CALL_STACK_MESSAGE1("CArchive::AllocArcFileName( , )");
    size = (int)strlen(Stream->GetArchiveName()) + 2 +
           (int)(header.Name != NULL ? strlen(header.Name) : 0) + 1;
    char* buf = (char*)malloc(size);
    if (buf == NULL)
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_ERR_MEMORY), LoadStrU8(IDS_GZERR_TITLE), MSGBOX_ERROR);
    return buf;
}

void CArchive::MakeFileInfo(const SCommonHeader& header, char* arcfiledata, char* arcfilename,
                            int arcfilenameSize, const CQuadWord* size)
{
    CALL_STACK_MESSAGE1("CArchive::MakeFileInfo( , , , )");

    if (header.IsDir)
    {
        // this does not matter for directories
        arcfiledata[0] = '\0';
        arcfilename[0] = '\0';
    }
    else
    {
        // filedata
        FILETIME ft;
        FileTimeToLocalFileTime(&header.FileInfo.LastWrite, &ft);
        SYSTEMTIME st;
        FileTimeToSystemTime(&ft, &st);
        char date[50], time[50], number[50];
        if (SalGetTimeFormatU8(LOCALE_USER_DEFAULT, 0, &st, NULL, time, 50) == 0)
            sprintf(time, "%u:%02u:%02u", st.wHour, st.wMinute, st.wSecond);
        if (SalGetDateFormatU8(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &st, NULL, date, 50) == 0)
            sprintf(date, "%u.%u.%u", st.wDay, st.wMonth, st.wYear);
        sprintf(arcfiledata, "%s, %s, %s", SalamanderGeneral->NumberToStr(number, size != NULL ? *size : header.FileInfo.Size),
                date, time);
        // filename - the buffer is sized by AllocArcFileName(), so this always fits
        _snprintf_s(arcfilename, arcfilenameSize, _TRUNCATE, "%s\\%s",
                    Stream->GetArchiveName(), header.Name);
    }
}

int CArchive::WriteOutData(const SCommonHeader& header, const char* targetPath,
                           const char* targetName, BOOL simulate, BOOL doProgress, BOOL* written,
                           HANDLE openedFile)
{
    SLOW_CALL_STACK_MESSAGE5("CArchive::WriteOutData( , %s, %s, %d, %d)",
                             targetPath, targetName, simulate, doProgress);

    if (written != NULL)
        *written = FALSE;
    BOOL toSkip = TRUE;
    char* extractedName = NULL;
    HANDLE file;
    if (!simulate || doProgress)
    {
        // construct the name of the extracted item
        extractedName = (char*)malloc(strlen(targetPath) + 1 + strlen(targetName) + 1);
        if (extractedName == NULL)
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_ERR_MEMORY), LoadStrU8(IDS_GZERR_TITLE),
                                              MSGBOX_ERROR);
            if (openedFile != INVALID_HANDLE_VALUE)
                CloseHandle(openedFile);
            return TAR_ERROR;
        }
        strcpy(extractedName, targetPath);
        if (extractedName[strlen(extractedName) - 1] != '\\')
            strcat(extractedName, "\\");
        strcat(extractedName, (targetName[0] == '\\' ? 1 : 0) + targetName);
        // create the new file
        char arcfiledata[500];
        int arcfilenameSize;
        char* arcfilename = AllocArcFileName(header, arcfilenameSize);
        if (arcfilename == NULL)
        {
            if (openedFile != INVALID_HANDLE_VALUE)
                CloseHandle(openedFile);
            free(extractedName);
            return TAR_ERROR;
        }
        MakeFileInfo(header, arcfiledata, arcfilename, arcfilenameSize);
        if (!simulate && openedFile != INVALID_HANDLE_VALUE)
        {
            file = openedFile; // feature 325: the caller asked the overwrite question already
            toSkip = FALSE;
        }
        else if (!simulate && !CheckTargetFits(extractedName))
            simulate = TRUE; // feature 528: reported; no folder of it is created
        else if (!simulate)
        {
            file = SalamanderSafeFile->SafeFileCreate(extractedName, GENERIC_WRITE, 0, FILE_ATTRIBUTE_NORMAL,
                                                      header.IsDir, SalamanderGeneral->GetMainWindowHWND(),
                                                      arcfilename, arcfiledata, &Silent, TRUE, &toSkip, NULL, 0, NULL, NULL);
            // abort on any problem
            if (file == INVALID_HANDLE_VALUE)
            {
                if (toSkip)
                    simulate = TRUE;
                else
                {
                    free(arcfilename);
                    free(extractedName);
                    return TAR_ERROR;
                }
            }
        }
        free(arcfilename);
        // update the file name in the progress dialog
        if (doProgress)
        {
            // header.Name is UTF-8 and can be long (GNU long names) -> bounded append
            char progresstxt[1000];
            _snprintf_s(progresstxt, _TRUNCATE, "%s%s",
                        LoadStrU8(toSkip ? IDS_SKIPPROGRESS_TEXT : IDS_UNPACKPROGRESS_TEXT), // UTF-8 as the name (feature 130)
                        header.Name != NULL ? header.Name : "");
            SplU8TrimTornTail(progresstxt);
            SalamanderIf->ProgressDialogAddText(progresstxt, TRUE);
        }
    }
    unsigned long checksum = 0;
    CQuadWord size(0, 0);
    CQuadWord filePos, sizeDelta;
    filePos = Stream->GetStreamPos();
    // if this is a tar archive with an extended header, process the extensions
    // TODO: if the extended header contains a long name we must handle it
    //   while reading the header; only sparse files should remain here
    // TODO: in general extend tar type detection too
    if (header.IsExtendedTar)
    {
        // TODO: this still needs more thorough handling
        const TTarBlock* tarHeader;
        do
        {
            // read the next block
            tarHeader = (const TTarBlock*)Stream->GetBlock(BLOCKSIZE);
            if (tarHeader == NULL)
            {
                SalamanderGeneral->ShowMessageBox(LoadErr(Stream->GetErrorCode(), Stream->GetLastErr()),
                                                  LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
                if (!simulate)
                {
                    CloseHandle(file);
                    DeleteFileU8(extractedName);
                    free(extractedName);
                }
                return TAR_ERROR;
            }
            EArchiveFormat format;
            BOOL finished;
            if (!IsTarHeader(tarHeader->RawBlock, finished, format))
            {
                SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_HEADER), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
                if (!simulate)
                {
                    CloseHandle(file);
                    DeleteFileU8(extractedName);
                    free(extractedName);
                }
                return TAR_ERROR;
            }
            if (!simulate)
            {
                // TODO: process extended headers according to their specific type here
                /*
        DWORD written;
        if (!WriteFile(file, buffer, toRead, &written, NULL) || written != toRead)
        {
          char message[1000];
          DWORD err = GetLastError();
          strcpy(message, LoadStrU8(IDS_TARERR_FWRITE));
          if (written != toRead)
            strcat(message, LoadStrU8(IDS_TARERR_WRSIZE));
          else
            strcat(message, SalamanderGeneral->GetErrorText(err));
          SalamanderGeneral->ShowMessageBox(message, LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
          CloseHandle(file);
          DeleteFile(extractedName);
          free(extractedName);
          return TAR_ERROR;
        }
        */
            }
            // update the progress if necessary
            if (doProgress)
            {
                sizeDelta = filePos;
                filePos = Stream->GetStreamPos();
                sizeDelta = filePos - sizeDelta;
                // advance the progress and handle cancellation
                if (!SalamanderIf->ProgressAddSize((int)sizeDelta.Value, TRUE))
                {
                    // handle cancellation
                    if (!simulate)
                    {
                        CloseHandle(file);
                        DeleteFileU8(extractedName);
                        free(extractedName);
                    }
                    return TAR_ERROR;
                }
            }
            size += CQuadWord(BLOCKSIZE, 0);
            Offset += CQuadWord(BLOCKSIZE, 0);
        } while (tarHeader->SparseHeader.isextended);
    }
    // TODO: verify once more how the size should be processed here
    size.Set(0, 0);
    while (size < header.FileInfo.Size)
    {
        unsigned short toRead = (unsigned short)(header.FileInfo.Size - size > CQuadWord(BUFSIZE, 0) ? BUFSIZE : (header.FileInfo.Size - size).Value);
        const unsigned char* buffer = Stream->GetBlock(toRead);

        if (buffer == NULL)
        {
            if (!Stream->IsOk())
                SalamanderGeneral->ShowMessageBox(LoadErr(Stream->GetErrorCode(), Stream->GetLastErr()),
                                                  LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            else
                SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_ERR_EOF), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            if (!simulate)
            {
                CloseHandle(file);
                DeleteFileU8(extractedName);
                free(extractedName);
            }
            return TAR_ERROR;
        }
        if (!simulate)
        {
            DWORD written;
            if (!WriteFile(file, buffer, toRead, &written, NULL) || written != toRead)
            {
                char message[1000];
                // feature 130: GetErrorText() is UTF-8, so is the text in front of it
                DWORD writeErr = GetLastError();
                _snprintf_s(message, _TRUNCATE, "%s%s", LoadStrU8(IDS_TARERR_FWRITE),
                            written != toRead ? LoadStrU8(IDS_TARERR_WRSIZE) : SalamanderGeneral->GetErrorText(writeErr));
                SalamanderGeneral->ShowMessageBox(message, LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
                CloseHandle(file);
                DeleteFileU8(extractedName);
                free(extractedName);
                return TAR_ERROR;
            }
        }
        // update the progress if necessary
        if (doProgress)
        {
            sizeDelta = filePos;
            filePos = Stream->GetStreamPos();
            sizeDelta = filePos - sizeDelta;
            // advance the progress and handle cancellation
            if (!SalamanderIf->ProgressAddSize((int)sizeDelta.Value, TRUE))
            {
                // handle cancellation
                if (!simulate)
                {
                    CloseHandle(file);
                    DeleteFileU8(extractedName);
                    free(extractedName);
                }
                return TAR_ERROR;
            }
        }
        // compute the checksum when needed
        if (header.Format == e_CRCASCII)
        {
            unsigned long k;
            for (k = 0; k < toRead; k++)
                checksum += buffer[k];
        }
        size += CQuadWord(toRead, 0);
        Offset += CQuadWord(toRead, 0);
    }
    // if possible, verify the checksums; feature 394: also when the data of a member that is itself
    // not extracted (a refused or an empty name carrying a hard-linked file's data) is written
    if (header.Format == e_CRCASCII && (!header.Ignored || !simulate) &&
        CQuadWord(checksum, 0) != header.Checksum)
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_CHECKSUM), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        if (!simulate)
        {
            CloseHandle(file);
            DeleteFileU8(extractedName);
            free(extractedName);
        }
        return TAR_ERROR;
    }
    // set the properties of the created file
    if (!simulate)
    {
        if (!header.IsDir)
        {
            SetFileTime(file, &header.FileInfo.LastWrite, &header.FileInfo.LastWrite, &header.FileInfo.LastWrite);
            if (!CloseHandle(file))
            {
                char buffer[1000];
                DWORD err = GetLastError();
                _snprintf_s(buffer, _TRUNCATE, "%s%s", LoadStrU8(IDS_TARERR_FWRITE), SalamanderGeneral->GetErrorText(err)); // UTF-8 (feature 130)
                SalamanderGeneral->ShowMessageBox(buffer, LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
                DeleteFileU8(extractedName);
                free(extractedName);
                return TAR_ERROR;
            }
            if (written != NULL)
                *written = TRUE; // feature 309: a hard link to this member may copy it
        }
        SetFileAttributesU8(extractedName, header.FileInfo.Attr);
    }
    // the name is no longer needed
    free(extractedName);

    // align the input to whole blocks
    int ret = SkipBlockPadding(header);

    // update the progress if necessary
    if (doProgress)
    {
        sizeDelta = filePos;
        filePos = Stream->GetStreamPos();
        sizeDelta = filePos - sizeDelta;
        // advance the progress and handle cancel
        if (!SalamanderIf->ProgressAddSize((int)sizeDelta.Value, TRUE))
            return TAR_ERROR;
    }

    if (ret != TAR_OK)
    {
        if (ret == TAR_EOF)
        {
            // Patera 2004.03.02:
            // We're at the end of the TAR file just at the end of the last stream.
            // Such files are created by bugreporting system of Kerio Personal Firewall
        }
        else if (ret == TAR_PREMATURE_END)
        {
            // all other errors reported inside SkipBlockPadding()
            SalamanderGeneral->ShowMessageBox(LoadErr(Stream->GetErrorCode(), Stream->GetLastErr()),
                                              LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            return TAR_ERROR;
        }
    }
    return ret;
} /* CArchive::WriteOutData */

// feature 306: the system's "(206) file name too long" text with the refused member's whole name,
// once per operation (the rest of the archive stays usable)
void CArchive::ReportRefusedName(const char* name)
{
    CALL_STACK_MESSAGE1("CArchive::ReportRefusedName()");
    if (RefusedNameShown)
        return;
    RefusedNameShown = TRUE;
    const char* err = SalamanderGeneral->GetErrorText(ERROR_FILENAME_EXCED_RANGE);
    size_t msgSize = strlen(err) + 2 + strlen(name) + 1;
    char* msg = (char*)malloc(msgSize);
    if (msg != NULL)
    {
        strcpy(msg, err); // sized for the whole text
        strcat(msg, "\n\n");
        // feature 528: a name may have a megabyte - over 1,000 bytes its middle is shown as "..." (cut at whole
        // characters, as the disc images do); a box with all of it would be far larger than the screen
        const size_t len = strlen(name);
        if (len > 1000)
        {
            size_t head = 400, tail = len - 400;
            while (head > 0 && ((unsigned char)name[head] & 0xC0) == 0x80)
                head--;
            while (tail < len && ((unsigned char)name[tail] & 0xC0) == 0x80)
                tail++;
            strncat(msg, name, head);
            strcat(msg, "...");
            strcat(msg, name + tail);
        }
        else
            strcat(msg, name);
        SalamanderGeneral->ShowMessageBox(msg, LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        free(msg);
    }
    else
        SalamanderGeneral->ShowMessageBox(err, LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
}

BOOL CArchive::CheckTargetFits(const char* targetName)
{
    CALL_STACK_MESSAGE1("CArchive::CheckTargetFits()");
    if (SalPathFitsU8(targetName, SAL_PATHFIT_EXTENDED))
        return TRUE;
    ReportRefusedName(targetName);
    TargetRefused = TRUE;
    return FALSE;
}

// feature 395: a regular file whose data is stored under a name that normalizes to nothing ("." ...) and
// reaches no extracted name - the system's "(123)" text (the name syntax is incorrect) with the raw name
// in quotes (an empty name stays visible), once per operation; the operation then fails
void CArchive::ReportEmptyName(const char* rawName)
{
    CALL_STACK_MESSAGE1("CArchive::ReportEmptyName()");
    if (EmptyNameShown)
        return;
    EmptyNameShown = TRUE;
    const char* err = SalamanderGeneral->GetErrorText(ERROR_INVALID_NAME);
    const char* name = rawName != NULL ? rawName : "";
    size_t msgSize = strlen(err) + 3 + strlen(name) + 2;
    char* msg = (char*)malloc(msgSize);
    if (msg != NULL)
    {
        strcpy(msg, err); // sized for the whole text: the name is shown whole
        strcat(msg, "\n\n\"");
        strcat(msg, name);
        strcat(msg, "\"");
        SalamanderGeneral->ShowMessageBox(msg, LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        free(msg);
    }
    else
        SalamanderGeneral->ShowMessageBox(err, LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
}

// feature 309: a link member the operation was asked for but does not reproduce (a symbolic link, a
// hard link to a file this operation did not write) - the system's text for 'err' with the member's
// whole name and the name it refers to, once per operation; the operation then fails
void CArchive::ReportLinkMember(const SCommonHeader& header, DWORD err)
{
    CALL_STACK_MESSAGE1("CArchive::ReportLinkMember()");
    if (LinkReportShown)
        return;
    LinkReportShown = TRUE;
    const char* text = SalamanderGeneral->GetErrorText(err);
    const char* name = header.Name != NULL ? header.Name : "";
    const char* link = header.LinkName != NULL ? header.LinkName : "";
    size_t msgSize = strlen(text) + 2 + strlen(name) + 4 + strlen(link) + 1;
    char* msg = (char*)malloc(msgSize);
    if (msg != NULL)
    {
        strcpy(msg, text); // sized for the whole text: the names are shown whole
        strcat(msg, "\n\n");
        strcat(msg, name);
        strcat(msg, " -> ");
        strcat(msg, link);
        SalamanderGeneral->ShowMessageBox(msg, LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        free(msg);
    }
    else
        SalamanderGeneral->ShowMessageBox(text, LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
}

// "<targetPath>\<name>" as WriteOutData builds it (a leading separator of 'name' dropped); free() it
static char* AllocExtractedName(const char* targetPath, const char* name)
{
    char* path = (char*)malloc(strlen(targetPath) + 1 + strlen(name) + 1);
    if (path == NULL)
        return NULL;
    strcpy(path, targetPath);
    if (path[0] == '\0' || path[strlen(path) - 1] != '\\')
        strcat(path, "\\");
    strcat(path, (name[0] == '\\' ? 1 : 0) + name);
    return path;
}

int CArchive::WriteOutLinkCopy(const SCommonHeader& header, const char* targetPath, const char* targetName,
                               const char* sourceName, BOOL* written, BOOL* refused)
{
    SLOW_CALL_STACK_MESSAGE4("CArchive::WriteOutLinkCopy( , %s, %s, %s, , )", targetPath, targetName, sourceName);

    *written = FALSE;
    *refused = FALSE;
    char* extractedName = AllocExtractedName(targetPath, targetName);
    char* sourcePath = AllocExtractedName(targetPath, sourceName);
    WCHAR* sourceW = sourcePath != NULL ? SplU8ToWExtAlloc(sourcePath) : NULL;
    WCHAR* extractedW = extractedName != NULL ? SplU8ToWExtAlloc(extractedName) : NULL;
    int arcfilenameSize = 0;
    char* arcfilename = AllocArcFileName(header, arcfilenameSize);
    char* buffer = (char*)malloc(BUFSIZE);
    HANDLE source = INVALID_HANDLE_VALUE;
    HANDLE file = INVALID_HANDLE_VALUE;
    int ret = TAR_OK;
    if (extractedName == NULL || sourcePath == NULL || sourceW == NULL || extractedW == NULL ||
        arcfilename == NULL || buffer == NULL)
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_ERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        ret = TAR_ERROR;
        goto DONE;
    }
    if (!CheckTargetFits(extractedName)) // feature 528
    {
        *refused = TRUE;
        goto DONE;
    }
    // the file the link names, written earlier in this operation: read-only and nobody may write it
    // meanwhile - not even SafeFileCreate below when the destination is that file under another name
    source = CreateFileW(sourceW, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (source == INVALID_HANDLE_VALUE)
    {
        ReportLinkMember(header, GetLastError()); // it disappeared or became unreadable: not reproduced
        *refused = TRUE;
        goto DONE;
    }
    {
        // the destination is that very file (archive names differing only in case, an alias): the
        // link already has its content - nothing to write (never truncate the source)
        CSalFileIdentity sourceId, destId;
        if (SalFileIdentityFromHandle(source, &sourceId) && SalGetFileIdentityW(extractedW, FALSE, &destId) &&
            SalFileIdMatch(sourceId, destId) == simEqual)
        {
            *written = TRUE;
            goto DONE;
        }
        LARGE_INTEGER sourceSize;
        CQuadWord size(0, 0);
        if (GetFileSizeEx(source, &sourceSize))
            size.Value = (unsigned __int64)sourceSize.QuadPart;
        char arcfiledata[500];
        MakeFileInfo(header, arcfiledata, arcfilename, arcfilenameSize, &size);
        BOOL toSkip = TRUE;
        file = SalamanderSafeFile->SafeFileCreate(extractedName, GENERIC_WRITE, 0, FILE_ATTRIBUTE_NORMAL,
                                                  FALSE, SalamanderGeneral->GetMainWindowHWND(), arcfilename,
                                                  arcfiledata, &Silent, TRUE, &toSkip, NULL, 0, NULL, NULL);
        // the progress line as for every extracted member
        char progresstxt[1000];
        _snprintf_s(progresstxt, _TRUNCATE, "%s%s",
                    LoadStrU8(file == INVALID_HANDLE_VALUE ? IDS_SKIPPROGRESS_TEXT : IDS_UNPACKPROGRESS_TEXT),
                    header.Name != NULL ? header.Name : "");
        SplU8TrimTornTail(progresstxt);
        SalamanderIf->ProgressDialogAddText(progresstxt, TRUE);
        if (file == INVALID_HANDLE_VALUE)
        {
            if (!toSkip)
                ret = TAR_ERROR; // Cancel or an error the user was already shown
            goto DONE;           // Skip: the user's choice, as for any member
        }
        for (;;)
        {
            DWORD read;
            if (!ReadFile(source, buffer, BUFSIZE, &read, NULL))
            {
                DWORD readErr = GetLastError();
                const char* text = SalamanderGeneral->GetErrorText(readErr);
                char* message = (char*)malloc(strlen(text) + 2 + strlen(sourcePath) + 1);
                if (message != NULL)
                {
                    strcpy(message, text); // sized for the whole path: it is shown whole
                    strcat(message, "\n\n");
                    strcat(message, sourcePath);
                }
                SalamanderGeneral->ShowMessageBox(message != NULL ? message : text, LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
                free(message);
                ret = TAR_ERROR;
                break;
            }
            if (read == 0)
                break;
            DWORD wr;
            if (!WriteFile(file, buffer, read, &wr, NULL) || wr != read)
            {
                char message[1000];
                DWORD writeErr = GetLastError();
                _snprintf_s(message, _TRUNCATE, "%s%s", LoadStrU8(IDS_TARERR_FWRITE),
                            wr != read ? LoadStrU8(IDS_TARERR_WRSIZE) : SalamanderGeneral->GetErrorText(writeErr));
                SalamanderGeneral->ShowMessageBox(message, LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
                ret = TAR_ERROR;
                break;
            }
        }
        if (ret == TAR_OK)
        {
            SetFileTime(file, &header.FileInfo.LastWrite, &header.FileInfo.LastWrite, &header.FileInfo.LastWrite);
            BOOL closed = CloseHandle(file);
            file = INVALID_HANDLE_VALUE;
            if (!closed)
            {
                char message[1000];
                DWORD err = GetLastError();
                _snprintf_s(message, _TRUNCATE, "%s%s", LoadStrU8(IDS_TARERR_FWRITE), SalamanderGeneral->GetErrorText(err));
                SalamanderGeneral->ShowMessageBox(message, LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
                DeleteFileU8(extractedName);
                ret = TAR_ERROR;
            }
            else
            {
                SetFileAttributesU8(extractedName, header.FileInfo.Attr);
                *written = TRUE;
            }
        }
        else
        {
            CloseHandle(file);
            file = INVALID_HANDLE_VALUE;
            DeleteFileU8(extractedName); // an incomplete copy is not left behind (as WriteOutData does)
        }
    }
DONE:
    if (file != INVALID_HANDLE_VALUE)
        CloseHandle(file);
    if (source != INVALID_HANDLE_VALUE)
        CloseHandle(source);
    free(buffer);
    free(arcfilename);
    free(extractedW);
    free(sourceW);
    free(sourcePath);
    free(extractedName);
    return ret;
}

// feature 325: a header standing for a deferred link (no data) for WriteOutLinkCopy / ReportLinkMember;
// the time and attributes of the data member 'data' (NULL: none); FALSE = out of memory (shown)
static BOOL MakeDeferredLinkHeader(SCommonHeader& h, const std::string& name, const std::string& linkName,
                                   const SCommonHeader* data)
{
    h.Initialize();
    h.Name = DupU8(name.c_str());
    h.LinkName = DupU8(linkName.c_str());
    if (data != NULL)
    {
        h.FileInfo.LastWrite = data->FileInfo.LastWrite;
        h.FileInfo.Attr = data->FileInfo.Attr;
    }
    if (h.Name == NULL || h.LinkName == NULL)
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        return FALSE;
    }
    return TRUE;
}

int CArchive::ExtractDeferredLinks(const char* targetPath, const std::vector<SDeferredLink>& deferred, BOOL& refused)
{
    CALL_STACK_MESSAGE2("CArchive::ExtractDeferredLinks(%s, , )", targetPath);

    // the links waiting for one data member (the Ordinal-th data member named DataName), in archive order
    typedef std::map<std::pair<std::string, unsigned>, std::vector<size_t>> CLinkGroups;
    CLinkGroups groups;
    std::vector<BOOL> handled;
    try
    {
        handled.assign(deferred.size(), FALSE);
        for (size_t i = 0; i < deferred.size(); i++)
        {
            if (deferred[i].Superseded)
                handled[i] = TRUE; // a later member of its name was extracted instead
            else
                groups[std::make_pair(deferred[i].DataName, deferred[i].Ordinal)].push_back(i);
        }
    }
    catch (...)
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        return TAR_ERROR;
    }

    // one more pass over the archive: each group's data written under one of its links, the others copied
    // from that file; a group whose data member the pass does not meet is reported below
    if (!groups.empty())
    {
        if (!ReopenStream())
            return TAR_ERROR;
        SalamanderIf->ProgressSetTotalSize(Stream->GetStreamSize(), CQuadWord(-1, -1));
        SalamanderIf->ProgressSetSize(CQuadWord(0, 0), CQuadWord(-1, -1), TRUE);
        std::unordered_map<std::string, unsigned> seen; // data members of the wanted names met so far
        try
        {
            for (CLinkGroups::const_iterator g = groups.begin(); g != groups.end(); ++g)
                seen.emplace(g->first.first, 0);
        }
        catch (...)
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            return TAR_ERROR;
        }
        CQuadWord filePos = Stream->GetStreamPos();
        SCommonHeader header;
        if (ReadArchiveHeader(header, TRUE) != TAR_OK)
            return TAR_ERROR;
        for (;;)
        {
            CQuadWord sizeDelta = Stream->GetStreamPos() - filePos;
            if (!SalamanderIf->ProgressAddSize((int)sizeDelta.Value, TRUE))
                return TAR_ERROR; // Cancel
            if (header.Finished)
                break;
            std::vector<size_t> group; // the links waiting for this member (empty: none)
            if (IsTarDataMember(header)) // the same test as the pass that deferred the links
            {
                try
                {
                    std::unordered_map<std::string, unsigned>::iterator s = seen.find(header.Name);
                    if (s != seen.end())
                    {
                        CLinkGroups::iterator g = groups.find(std::make_pair(s->first, ++s->second));
                        if (g != groups.end())
                        {
                            group.swap(g->second);
                            groups.erase(g);
                        }
                    }
                }
                catch (...)
                {
                    SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                                      MSGBOX_ERROR);
                    return TAR_ERROR;
                }
            }
            int ret;
            if (!group.empty())
            {
                // review 2 (S2): the overwrite question for each waiting link in turn BEFORE the data is
                // read, so one pass serves the group whatever the user skips - the data goes under the
                // first link the user lets be written, the later links are copies of that file
                // (identity-safe, feature 309); a skipped link is the user's choice, as for any member
                size_t writtenAt = group.size();
                HANDLE opened = INVALID_HANDLE_VALUE;
                char* dataName = header.Name;
                for (size_t k = 0; k < group.size() && writtenAt == group.size(); k++)
                {
                    const SDeferredLink& d = deferred[group[k]];
                    header.Name = const_cast<char*>(d.Name.c_str()); // the question names the link
                    char* extractedName = AllocExtractedName(targetPath, d.Target.c_str());
                    int arcfilenameSize = 0;
                    char* arcfilename = AllocArcFileName(header, arcfilenameSize);
                    if (extractedName == NULL || arcfilename == NULL)
                    {
                        header.Name = dataName;
                        free(extractedName);
                        free(arcfilename);
                        if (extractedName == NULL)
                            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_ERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                                              MSGBOX_ERROR);
                        return TAR_ERROR;
                    }
                    if (!CheckTargetFits(extractedName)) // feature 528: this link is left out, the next one asked
                    {
                        free(arcfilename);
                        free(extractedName);
                        handled[group[k]] = TRUE;
                        continue;
                    }
                    char arcfiledata[500];
                    MakeFileInfo(header, arcfiledata, arcfilename, arcfilenameSize);
                    BOOL toSkip = TRUE;
                    HANDLE file = SalamanderSafeFile->SafeFileCreate(extractedName, GENERIC_WRITE, 0, FILE_ATTRIBUTE_NORMAL,
                                                                     FALSE, SalamanderGeneral->GetMainWindowHWND(),
                                                                     arcfilename, arcfiledata, &Silent, TRUE, &toSkip,
                                                                     NULL, 0, NULL, NULL);
                    free(arcfilename);
                    free(extractedName);
                    handled[group[k]] = TRUE; // written below, or skipped by the user
                    if (file != INVALID_HANDLE_VALUE)
                    {
                        opened = file;
                        writtenAt = k;
                    }
                    else if (!toSkip)
                    {
                        header.Name = dataName;
                        return TAR_ERROR; // Cancel or an error the user was already shown
                    }
                    else
                    {
                        char progresstxt[1000];
                        _snprintf_s(progresstxt, _TRUNCATE, "%s%s", LoadStrU8(IDS_SKIPPROGRESS_TEXT), d.Name.c_str());
                        SplU8TrimTornTail(progresstxt);
                        SalamanderIf->ProgressDialogAddText(progresstxt, TRUE);
                    }
                }
                BOOL written = FALSE;
                if (opened != INVALID_HANDLE_VALUE) // the data into that file (closed, or deleted on an error)
                    ret = WriteOutData(header, targetPath, deferred[group[writtenAt]].Target.c_str(), FALSE, TRUE,
                                       &written, opened);
                else // every link of the group skipped: only read past the data
                    ret = WriteOutData(header, targetPath, deferred[group[0]].Target.c_str(), TRUE, TRUE);
                header.Name = dataName;
                if (ret != TAR_OK && ret != TAR_EOF)
                    return TAR_ERROR;
                if (written)
                {
                    const SDeferredLink& source = deferred[group[writtenAt]];
                    for (size_t k = writtenAt + 1; k < group.size(); k++)
                    {
                        const SDeferredLink& d = deferred[group[k]];
                        SCommonHeader h;
                        if (!MakeDeferredLinkHeader(h, d.Name, d.LinkName, &header))
                            return TAR_ERROR;
                        BOOL linkWritten, linkRefused;
                        if (WriteOutLinkCopy(h, targetPath, d.Target.c_str(), source.Target.c_str(), &linkWritten,
                                             &linkRefused) != TAR_OK)
                            return TAR_ERROR;
                        if (linkRefused)
                            refused = TRUE;
                        handled[group[k]] = TRUE;
                    }
                }
            }
            else
            {
                ret = WriteOutData(header, targetPath, header.Name != NULL ? header.Name : "", TRUE, TRUE);
                if (ret != TAR_OK && ret != TAR_EOF)
                    return TAR_ERROR;
            }
            if (ret == TAR_EOF || groups.empty())
                break;
            filePos = Stream->GetStreamPos();
            if (ReadArchiveHeader(header, FALSE) != TAR_OK)
                return TAR_ERROR;
        }
    }

    // links no data member was met for (no such member, an archive changed meanwhile): reported once, the
    // operation fails (a name the user skipped counts as handled, as for any member)
    for (size_t i = 0; i < deferred.size(); i++)
    {
        if (!handled[i])
        {
            SCommonHeader h;
            if (!MakeDeferredLinkHeader(h, deferred[i].Name, deferred[i].LinkName, NULL))
                return TAR_ERROR;
            ReportLinkMember(h, ERROR_FILE_NOT_FOUND);
            refused = TRUE;
            break; // the report is shown once per operation
        }
    }
    return TAR_OK;
}

// feature 310: a header standing for a waiting name (no data, no padding: format unknown) for
// WriteOutData / WriteOutLinkCopy / ReportLinkMember; FALSE = out of memory (shown)
BOOL CArchive::MakeCpioWaitingHeader(SCommonHeader& h, const SCpioWaiting& w, const char* linkName)
{
    h.Initialize();
    h.Name = DupU8(w.Name.c_str());
    h.LinkName = linkName != NULL ? DupU8(linkName) : NULL;
    h.FileInfo.LastWrite = w.LastWrite;
    h.FileInfo.Attr = w.Attr;
    if (h.Name == NULL || (linkName != NULL && h.LinkName == NULL))
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        return FALSE;
    }
    return TRUE;
}

BOOL CArchive::IsCpioGroupMember(const SCommonHeader& header)
{
    // feature 393: a refused name (Ignored) stays in its group - it may carry the file's data, which
    // the group's other names then get (an extraction treats it as not asked; never written itself).
    // Feature 394: the same for a name that normalizes to nothing (".")
    return SalCpioKeepsGroupMember(header.Format == e_NewASCII || header.Format == e_CRCASCII,
                                   header.Mode.LoDWord, header.CpioNLink, header.IsDir != FALSE,
                                   header.Ignored != FALSE, header.NameRefused || header.NameEmpty);
}

std::pair<unsigned __int64, DWORD> CArchive::CpioGroupKey(const SCommonHeader& header)
{
    return std::make_pair(((unsigned __int64)header.CpioDevMajor << 32) | header.CpioDevMinor, header.CpioIno);
}

BOOL CArchive::UnpackOneCpioGroupName(SCommonHeader& header, const char* targetPath, const char* targetName)
{
    SLOW_CALL_STACK_MESSAGE3("CArchive::UnpackOneCpioGroupName( , %s, %s)", targetPath, targetName);
    SCpioWaiting w;
    try
    {
        w.Name = header.Name;
        w.Target = targetName; // it may lie in the header, which the next member replaces
    }
    catch (...)
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        return FALSE;
    }
    w.LastWrite = header.FileInfo.LastWrite;
    w.Attr = header.FileInfo.Attr;
    std::pair<unsigned __int64, DWORD> key = CpioGroupKey(header);
    int ret = WriteOutData(header, targetPath, w.Target.c_str(), TRUE, FALSE); // nothing to read but the padding
    while (ret == TAR_OK)
    {
        if (ReadArchiveHeader(header, FALSE) != TAR_OK)
            return FALSE;
        if (header.Finished)
            break;
        if (IsCpioGroupMember(header) && CpioGroupKey(header) == key && header.FileInfo.Size > CQuadWord(0, 0))
        {
            // the group's data, written under the name asked for (the header names it meanwhile - the
            // overwrite question)
            char* dataName = header.Name;
            header.Name = &w.Name[0];
            ret = WriteOutData(header, targetPath, w.Target.c_str(), FALSE, FALSE);
            header.Name = dataName;
            return (ret == TAR_OK || ret == TAR_EOF) && !TargetRefused;
        }
        ret = WriteOutData(header, targetPath, w.Target.c_str(), TRUE, FALSE);
    }
    if (ret != TAR_OK && ret != TAR_EOF)
        return FALSE;
    // no member of the file carried data: it is empty
    SCommonHeader h;
    if (!MakeCpioWaitingHeader(h, w, NULL))
        return FALSE;
    return WriteOutData(h, targetPath, w.Target.c_str(), FALSE, FALSE) == TAR_OK && !TargetRefused;
}

int CArchive::FinishCpioWaiting(SCpioGroup& group, const char* targetPath, BOOL& refused)
{
    CALL_STACK_MESSAGE2("CArchive::FinishCpioWaiting( , %s, )", targetPath);
    for (size_t i = 0; i < group.Waiting.size(); i++)
    {
        SCommonHeader h;
        if (!MakeCpioWaitingHeader(h, group.Waiting[i], group.DataName.c_str()))
            return TAR_ERROR;
        if (group.State != SAL_CPIO_GROUP_WRITTEN)
        {
            // the data was not written (Skip, an error): the names waiting for it are left out
            ReportLinkMember(h, ERROR_FILE_NOT_FOUND);
            refused = TRUE;
            break;
        }
        BOOL linkWritten, linkRefused;
        if (WriteOutLinkCopy(h, targetPath, group.Waiting[i].Target.c_str(), group.WrittenTarget.c_str(),
                             &linkWritten, &linkRefused) != TAR_OK)
            return TAR_ERROR;
        if (linkRefused)
            refused = TRUE;
    }
    group.Waiting.clear();
    return TAR_OK;
}

void CArchive::ReportCpioEmptyLost(const CCpioGroups& groups, BOOL& refused)
{
    CALL_STACK_MESSAGE1("CArchive::ReportCpioEmptyLost( , )");
    for (CCpioGroups::const_iterator it = groups.begin(); it != groups.end(); ++it)
    {
        if (it->second.EmptyLost)
        {
            ReportEmptyName(it->second.EmptyLostName.c_str());
            refused = TRUE;
        }
    }
}

int CArchive::WriteOutCpioGroupMember(SCommonHeader& header, const char* targetPath, const char* targetName,
                                      BOOL found, CCpioGroups& groups, BOOL& refused, BOOL emptyAsked)
{
    SLOW_CALL_STACK_MESSAGE3("CArchive::WriteOutCpioGroupMember( , %s, %s, , , )", targetPath, targetName);
    SCpioGroup* group;
    try
    {
        group = &groups[std::make_pair(((unsigned __int64)header.CpioDevMajor << 32) | header.CpioDevMinor,
                                       header.CpioIno)];
    }
    catch (...)
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        return TAR_ERROR;
    }
    BOOL hasData = header.FileInfo.Size > CQuadWord(0, 0);
    int ret;
    BOOL written = FALSE;
    int action = SalCpioLinkDecide(found != FALSE, hasData != FALSE, group->State, !group->Waiting.empty());
    // feature 395: the data of an asked member whose name normalizes to nothing must reach a name of the
    // group; a later member settles a pending loss by writing the data or reporting the loss ("(2)")
    if (group->EmptyLost && SalEmptyNamePendingCleared(action))
        group->EmptyLost = false;
    if (emptyAsked && SalEmptyNameDataDecide(header.NameEmptyRegular != FALSE, hasData != FALSE, true, true, action,
                                             group->State) == SAL_EMPTY_NAME_PENDING)
    {
        try
        {
            group->EmptyLostName = header.Name;
            group->EmptyLost = true;
        }
        catch (...)
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            return TAR_ERROR;
        }
    }
    switch (action)
    {
    case SAL_CPIO_LINK_WAIT:
    {
        try
        {
            SCpioWaiting w;
            w.Name = header.Name;
            w.Target = targetName;
            w.LastWrite = header.FileInfo.LastWrite;
            w.Attr = header.FileInfo.Attr;
            group->Waiting.push_back(w);
        }
        catch (...)
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            return TAR_ERROR;
        }
        return WriteOutData(header, targetPath, targetName, TRUE, FALSE); // nothing to read but the padding
    }

    case SAL_CPIO_LINK_COPY:
    case SAL_CPIO_LINK_REPORT:
    {
        free(header.LinkName); // the report names the member that carried the data
        header.LinkName = DupU8(group->DataName.c_str());
        if (header.LinkName == NULL)
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            return TAR_ERROR;
        }
        if (group->State == SAL_CPIO_GROUP_WRITTEN)
        {
            BOOL linkWritten, linkRefused;
            if (WriteOutLinkCopy(header, targetPath, targetName, group->WrittenTarget.c_str(), &linkWritten,
                                 &linkRefused) != TAR_OK)
                return TAR_ERROR;
            if (linkRefused)
                refused = TRUE;
        }
        else
        {
            ReportLinkMember(header, ERROR_FILE_NOT_FOUND);
            refused = TRUE;
        }
        return WriteOutData(header, targetPath, targetName, TRUE, FALSE);
    }

    case SAL_CPIO_LINK_WRITE:
    {
        ret = WriteOutData(header, targetPath, targetName, FALSE, TRUE, &written);
        if (ret == TAR_ERROR || group->State == SAL_CPIO_GROUP_WRITTEN)
            return ret; // stop, or the data stored once more (the copies were made from the first)
        try
        {
            group->DataName = header.Name;
            if (written)
                group->WrittenTarget = targetName;
        }
        catch (...)
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            return TAR_ERROR;
        }
        break;
    }

    case SAL_CPIO_LINK_WRITE_FOR_WAITING:
    {
        // the member carrying the data was not asked for, a name waiting for it was: the data goes
        // there (the header names that member meanwhile - the overwrite question, the progress)
        SCpioWaiting w;
        try
        {
            w = group->Waiting.front();
            group->Waiting.erase(group->Waiting.begin());
            group->DataName = header.Name;
        }
        catch (...)
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            return TAR_ERROR;
        }
        char* dataName = header.Name;
        header.Name = &w.Name[0];
        ret = WriteOutData(header, targetPath, w.Target.c_str(), FALSE, TRUE, &written);
        header.Name = dataName;
        if (ret == TAR_ERROR)
            return ret;
        if (written)
        {
            try
            {
                group->WrittenTarget = w.Target;
            }
            catch (...)
            {
                SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                                  MSGBOX_ERROR);
                return TAR_ERROR;
            }
        }
        break;
    }

    default: // SAL_CPIO_LINK_SKIP
        ret = WriteOutData(header, targetPath, targetName, TRUE, TRUE);
        if (hasData && group->State != SAL_CPIO_GROUP_WRITTEN)
        {
            group->State = SAL_CPIO_GROUP_LOST; // a name asked for later cannot get the data
            try
            {
                group->DataName = header.Name;
            }
            catch (...)
            {
            }
        }
        return ret;
    }
    // the group's data was handled (WRITE / WRITE_FOR_WAITING): the waiting names follow it
    group->State = written ? SAL_CPIO_GROUP_WRITTEN : SAL_CPIO_GROUP_LOST;
    if (FinishCpioWaiting(*group, targetPath, refused) != TAR_OK)
        return TAR_ERROR;
    return ret;
}

int CArchive::WriteOutCpioEmptyNames(CCpioGroups& groups, const char* targetPath)
{
    CALL_STACK_MESSAGE2("CArchive::WriteOutCpioEmptyNames( , %s)", targetPath);
    for (CCpioGroups::iterator it = groups.begin(); it != groups.end(); ++it)
    {
        if (it->second.State != SAL_CPIO_GROUP_NONE)
            continue;
        // no member of the file carried data: it is empty under every name
        for (size_t i = 0; i < it->second.Waiting.size(); i++)
        {
            SCommonHeader h;
            if (!MakeCpioWaitingHeader(h, it->second.Waiting[i], NULL))
                return TAR_ERROR;
            if (WriteOutData(h, targetPath, it->second.Waiting[i].Target.c_str(), FALSE, TRUE) == TAR_ERROR)
                return TAR_ERROR;
        }
        it->second.Waiting.clear();
    }
    return TAR_OK;
}

// skip the unused remainder of the block to reach the next valid one
int CArchive::SkipBlockPadding(const SCommonHeader& header)
{
    CALL_STACK_MESSAGE_NONE
    // CALL_STACK_MESSAGE1("CArchive::SkipBlockPadding( )");
    unsigned short pad;

    if (header.Format == e_CRCASCII || header.Format == e_NewASCII)
        pad = (unsigned short)((4 - (Offset.Value % 4)) % 4);
    else if (header.Format == e_Binary || header.Format == e_SwapBinary)
        pad = (unsigned short)((2 - (Offset.Value % 2)) % 2);
    else if (header.Format == e_TarPosix ||
             header.Format == e_TarOldGnu ||
             header.Format == e_TarV7)
        pad = (unsigned short)((BLOCKSIZE - (Offset.Value % BLOCKSIZE)) % BLOCKSIZE);
    else
        pad = 0;

    if (pad != 0)
    {
        unsigned short read;
        const unsigned char* buffer = Stream->GetBlock(pad, &read);

        if (buffer == NULL)
        {
            // TAR_EOF indicates there is nowhere to seek at all
            // TAR_PREMATURE_END indicates there were some bytes to skip but less than expected
            return read ? TAR_PREMATURE_END : TAR_EOF;
        }
        Offset += CQuadWord(pad, 0);
    }
    return TAR_OK;
} /* CArchive::SkipBlockPadding */

// reads a block header in the archive (with type auto-detection)
int CArchive::ReadArchiveHeader(SCommonHeader& header, BOOL probe)
{
    SLOW_CALL_STACK_MESSAGE2("CArchive::ReadArchiveHeader(, %d)", probe);

    // clear the structure right away
    header.Initialize();
    // feature 306: every pass over the archive starts with its first header read with 'probe'
    // -> the values of global PAX headers apply from their header to the end of that pass only
    if (probe)
        SalPaxClear(&GlobalPax);
    // try to read the maximum size - the tar header
    unsigned short preRead = BLOCKSIZE;
    const unsigned char* buffer = Stream->GetBlock(preRead);

    if (buffer == NULL)
    {
        // apparently we do not have enough data; settle for the size of the cpio "magic" number
        if (Stream->IsOk())
        {
            unsigned short available = 0;
            preRead = 6;

            buffer = Stream->GetBlock(preRead, &available);
            if (available < 6)
            {
                preRead = available;
                buffer = Stream->GetBlock(available);
                if (buffer)
                {
                    memset((char*)buffer + available, 0, 6 - available);
                }
            }
            if (!available)
            {
                // Patera 2005.04.28: Fix of bug #183 (phphomework-alpha2.tar.gz)
                // Not able to read anything: try some heuristics
                if ((Stream->GetStreamSize() == Stream->GetStreamPos()) && (Stream->GetStreamSize() > CQuadWord(0, 0)))
                {
                    // TAR: parsed everything; looks like the terminating empty block is missing
                    header.Finished = TRUE;
                    return TAR_OK;
                }
                FILETIME lastWrite;
                CQuadWord fileSize;
                DWORD fileAttr;
                Stream->GetFileInfo(lastWrite, fileSize, fileAttr);
                if (fileSize == Offset)
                {
                    // TAR+GZIP: decompressed as much data as stated at the end
                    header.Finished = TRUE;
                    return TAR_OK;
                }
            }
        }
        // if we cannot read even that, it is time to give up
        if (buffer == NULL)
        {
            if (!Stream->IsOk())
                SalamanderGeneral->ShowMessageBox(LoadErr(Stream->GetErrorCode(), Stream->GetLastErr()),
                                                  LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            else
                SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_ERR_EOF),
                                                  LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            return TAR_ERROR;
        }
    }

    // determine the archive type (after this step the header structure contains a valid Format and, for tar, Finished)
    GetArchiveType(buffer, preRead, header);

    // File starting with 512 zeros is automatically recognized by IsTarHeader as finished e_TarPosix.
    // Unless the TAR contains just one empty sector, it is not a TAR file.
    if (probe && (header.Format == e_TarPosix) && header.Finished)
        header.Format = e_Unknown;

    // unknown archive - abort processing
    if (header.Format == e_Unknown)
    {
        // return the data we should not consume
        Stream->Rewind(preRead);
        if (!Stream->IsOk())
        {
            SalamanderGeneral->ShowMessageBox(LoadErr(Stream->GetErrorCode(), Stream->GetLastErr()),
                                              LoadStrU8(IDS_GZERR_TITLE), MSGBOX_ERROR);
            return TAR_ERROR;
        }
        // and exit
        if (!probe)
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_UNKNOWN), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        return TAR_NOTAR;
    }
    // if the tar archive has ended, stop processing
    if (header.Finished)
        return TAR_OK;
    // feature 395: a binary cpio's c_dev and c_ino lie in the 6 bytes read here (ReadBinaryHeader reads on)
    if (header.Format == e_Binary)
    {
        header.CpioDevMinor = *(const unsigned short*)(buffer + 2);
        header.CpioIno = *(const unsigned short*)(buffer + 4);
    }
    // for non-tar formats we must return the rest of the header
    if (header.Format != e_TarPosix &&
        header.Format != e_TarOldGnu &&
        header.Format != e_TarV7)
        Stream->Rewind(preRead - 6);

    // and read the header
    int ret;
    switch (header.Format)
    {
    case e_NewASCII:
    case e_CRCASCII:
        ret = ReadNewASCIIHeader(header);
        break;
    case e_OldASCII:
        ret = ReadOldASCIIHeader(header);
        break;
    case e_Binary:
    case e_SwapBinary:
        ret = ReadBinaryHeader(header);
        break;
    case e_TarPosix:
    case e_TarOldGnu:
    case e_TarV7:
        ret = ReadTarHeader(buffer, header);
        break;
    default:
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_CPIOERR_FORMAT), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        ret = TAR_ERROR;
    }
    // abort when an error occurs
    if (ret != TAR_OK)
        return ret;
    // align the block
    ret = SkipBlockPadding(header);
    if (ret != TAR_OK)
    {
        if ((ret == TAR_PREMATURE_END) || (ret == TAR_EOF))
        {
            SalamanderGeneral->ShowMessageBox(LoadErr(Stream->GetErrorCode(), Stream->GetLastErr()),
                                              LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            return TAR_ERROR;
        }
        return ret;
    }

    // tar already handled end-of-archive detection; for cpio wait until the name is known
    if (header.Format != e_TarPosix && header.Format != e_TarOldGnu &&
        header.Format != e_TarV7 && header.Name != NULL &&
        !strcmp((char*)header.Name, "TRAILER!!!"))
    {
        header.Finished = TRUE;
        return TAR_OK;
    }
    // feature 310: a cpio symbolic link - its target is the member's data; read here (the data pass then
    // reads nothing; a target over 4096 bytes - Linux allows 4095 - is not read and stays unnamed) so an
    // extraction asked for it reports "name -> target" and fails, as for a tar symlink (feature 309)
    if (header.Format != e_TarPosix && header.Format != e_TarOldGnu && header.Format != e_TarV7 &&
        (header.Mode.LoDWord & CP_IFMT) == CP_IFLNK)
    {
        header.LinkType = SAL_TAR_TYPE_SYMLINK;
        if (header.FileInfo.Size > CQuadWord(0, 0) && header.FileInfo.Size <= CQuadWord(4096, 0))
        {
            unsigned short targetSize = (unsigned short)header.FileInfo.Size.Value;
            const unsigned char* target = Stream->GetBlock(targetSize);
            if (target == NULL)
            {
                if (!Stream->IsOk())
                    SalamanderGeneral->ShowMessageBox(LoadErr(Stream->GetErrorCode(), Stream->GetLastErr()),
                                                      LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
                else
                    SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_ERR_EOF), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
                return TAR_ERROR;
            }
            header.LinkName = (char*)malloc(targetSize + 1);
            if (header.LinkName == NULL)
            {
                SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                                  MSGBOX_ERROR);
                return TAR_ERROR;
            }
            memcpy(header.LinkName, target, targetSize);
            header.LinkName[targetSize] = '\0';
            Offset += CQuadWord(targetSize, 0); // the padding after the data counts these bytes
            header.FileInfo.Size.Set(0, 0);
        }
    }
    // format boundary (interface 104): this is the single point where a name read from
    // the archive enters the plugin, so decode it to UTF-8 here and stay UTF-8 afterwards
    if (!ConvertNameToU8(header.Name))
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                          MSGBOX_ERROR);
        return TAR_ERROR;
    }
    // normalize the path: remove "." and ".." and convert everything to backslashes
    char* tmpName = (char*)malloc(strlen(header.Name) + 1);
    if (tmpName == NULL)
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                          MSGBOX_ERROR);
        return TAR_ERROR;
    }
    // feature 309: the rule lives in saltarlink.h - link names are normalized by it too
    SalTarNormalizeNameU8(header.Name, tmpName);
    // feature 478: every component made a safe name (salarcname.h) - "a.txt:hid" wrote an NTFS
    // stream of a.txt, "t.txt." and "CON" created names Windows programs cannot open; listing,
    // matching and extraction all read this name, so they stay consistent
    BOOL nameGrew = FALSE;
    if (!CleanNormalizedName(tmpName, &nameGrew))
    {
        free(tmpName);
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                          MSGBOX_ERROR);
        return TAR_ERROR;
    }
    char* dst = tmpName + strlen(tmpName);
    // skip invalid names
    if (tmpName[0] == '\0')
    {
        free(tmpName);
        BOOL emptyCpio = header.Format == e_NewASCII || header.Format == e_CRCASCII ||
                         header.Format == e_OldASCII || header.Format == e_Binary || header.Format == e_SwapBinary;
        // feature 395: a regular file stored under such a name - its data reaches no name of its own, so
        // an extraction asked for it reports it (DoUnpackArchive); a folder, link or device stays silent.
        // cpio knows the type by its mode, tar by the type ReadTarHeader read (a regular file: not
        // Ignored, not a folder, no link)
        header.NameEmptyRegular = emptyCpio ? (header.Mode.LoDWord & CP_IFMT) == CP_IFREG
                                            : !header.Ignored && !header.IsDir && header.LinkType == 0;
        header.Ignored = TRUE;
        header.LinkType = 0; // feature 309: such a member stays without effect, as before
        // feature 394: a cpio member named "." (or "./", "") may still carry the data of a hard-linked
        // file whose other names wait for it (newc / crc): it stays in its group as not asked, and its
        // data is written under such a name - with the time and attributes any member gets below
        if (emptyCpio)
        {
            header.NameEmpty = TRUE;
            CQuadWord mtime = header.MTime;
            mtime.Value += 11644473600;      // zero corresponds to 1 Jan 1601
            mtime.Value *= 1000 * 1000 * 10; // and convert to 100-nanosecond units
            header.FileInfo.LastWrite.dwLowDateTime = mtime.LoDWord;
            header.FileInfo.LastWrite.dwHighDateTime = mtime.HiDWord;
            header.FileInfo.Attr = FILE_ATTRIBUTE_ARCHIVE;
            if ((header.Mode.LoDWord & 0200) == 0)
                header.FileInfo.Attr |= FILE_ATTRIBUTE_READONLY;
        }
        return TAR_OK;
    }
    // skip the trailing slash but remember it was there
    if (dst > tmpName && *(dst - 1) == '\\')
    {
        header.IsDir = TRUE;
        dst--;
        *dst = '\0';
    }

    // store the new name instead of the old one
    free(header.Name);
    header.Name = (char*)malloc(strlen(tmpName) + 1);
    if (header.Name == NULL)
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                          MSGBOX_ERROR);
        free(tmpName);
        return TAR_ERROR;
    }
    strcpy(header.Name, tmpName);
    free(tmpName);
    // feature 309: the name a link member refers to - decoded and normalized like the member's name,
    // so "./a.txt" names the member "a.txt"; a name with a ".." component stays as written (309: the
    // normalization then resolved ".." wrongly; feature 396 fixed it and kept this rule - the safe
    // side): it matches no written member, so the link is reported
    if (header.LinkType != 0 && header.LinkName != NULL)
    {
        if (!ConvertNameToU8(header.LinkName))
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                              MSGBOX_ERROR);
            return TAR_ERROR;
        }
        if (!SalTarPathHasDotDotU8(header.LinkName))
        {
            char* linkName = (char*)malloc(strlen(header.LinkName) + 1);
            if (linkName == NULL)
            {
                SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                                  MSGBOX_ERROR);
                return TAR_ERROR;
            }
            SalTarNormalizeNameU8(header.LinkName, linkName);
            free(header.LinkName);
            header.LinkName = linkName;
            // feature 478: cleaned like the member names, so "b.txt -> c:x.txt" names member "c_x.txt"
            if (!CleanNormalizedName(header.LinkName))
            {
                SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                                  MSGBOX_ERROR);
                return TAR_ERROR;
            }
        }
    }
    // feature 306: a PAX path with a component no file system takes (over 255 UTF-16 units) is
    // refused - not listed, not extracted, never shortened or replaced by the ustar fallback name
    // (the whole name of such a member crashed the listing, measured with a GNU long name). Feature 308:
    // an extraction asked for a refused member reports it and fails (DoUnpackArchive, UnpackOneFile).
    // Feature 321: the same for a GNU long name, feature 393: for every cpio name (newc, crc, odc, binary -
    // and the payload of an rpm), feature 478 (review 1): for a ustar name the cleaning made longer.
    // Feature 528: a path too long or too deep for the listing is refused by AddFile / AddDir
    // (ListArchive), one too long for the disk by CheckTargetFits - no bound of this reader's own
    BOOL cpioName = header.Format == e_NewASCII || header.Format == e_CRCASCII || header.Format == e_OldASCII ||
                    header.Format == e_Binary || header.Format == e_SwapBinary;
    if ((header.NameFromPax || header.NameFromGnu || cpioName || nameGrew) &&
        SalPaxPathHasTooLongComponentU8(header.Name))
    {
        header.Ignored = TRUE;
        header.NameRefused = TRUE;
        if (Listing)
            ReportRefusedName(header.Name);
    }
    // now analyze the name
    const char* ptr = header.Name + strlen(header.Name) - 1;
    // find the next separator - split name and path
    while (ptr > header.Name && *ptr != '\\')
        ptr--;
    if (ptr == header.Name)
    {
        // nothing found, we only have the name
        header.Path = NULL;
        header.FileInfo.NameLen = strlen(header.Name);
        header.FileInfo.Name = SalamanderGeneral->DupStr(header.Name);
        if (header.FileInfo.Name == NULL)
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                              MSGBOX_ERROR);
            return TAR_ERROR;
        }
    }
    else
    {
        // separator found; copy both the name and the path
        header.Path = (char*)malloc(ptr - header.Name + 1);
        if (header.Path == NULL)
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                              MSGBOX_ERROR);
            return TAR_ERROR;
        }
        strncpy_s(header.Path, ptr - header.Name + 1, header.Name, _TRUNCATE);
        ptr++;
        header.FileInfo.NameLen = strlen(ptr);
        header.FileInfo.Name = SalamanderGeneral->DupStr(ptr);
        if (header.FileInfo.Name == NULL)
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                              MSGBOX_ERROR);
            return TAR_ERROR;
        }
    }
    // determine the extension
    int sortByExtDirsAsFiles;
    SalamanderGeneral->GetConfigParameter(SALCFG_SORTBYEXTDIRSASFILES, &sortByExtDirsAsFiles,
                                          sizeof(sortByExtDirsAsFiles), NULL);
    if (sortByExtDirsAsFiles || !header.IsDir)
    {
        char* s = header.FileInfo.Name + header.FileInfo.NameLen - 1;
        while (s >= header.FileInfo.Name && *s != '.')
            s--;
        //    if (s > header.FileInfo.Name)   // ".cvspass" in Windows counts as an extension...
        if (s >= header.FileInfo.Name)
            header.FileInfo.Ext = s + 1;
        else
            header.FileInfo.Ext = header.FileInfo.Name + header.FileInfo.NameLen;
    }
    else
        header.FileInfo.Ext = header.FileInfo.Name + header.FileInfo.NameLen; // directories have no extension
    // convert file information from UNIX to Windows format
    // date and time
    header.MTime.Value += 11644473600;      // zero corresponds to 1 Jan 1601
    header.MTime.Value *= 1000 * 1000 * 10; // and convert to 100-nanosecond units
    header.MTime.Value += header.MTimeFrac; // feature 306: the fraction of a PAX mtime (0 otherwise)
    header.FileInfo.LastWrite.dwLowDateTime = header.MTime.LoDWord;
    header.FileInfo.LastWrite.dwHighDateTime = header.MTime.HiDWord;
    // we already have the type from tar, now handle cpio
    if (header.Format != e_TarPosix && header.Format != e_TarOldGnu &&
        header.Format != e_TarV7)
        if ((header.Mode.LoDWord & CP_IFMT) == CP_IFDIR)
            header.IsDir = TRUE;
        else if ((header.Mode.LoDWord & CP_IFMT) != CP_IFREG)
            header.Ignored = TRUE;
    // attributes
    header.FileInfo.Attr = FILE_ATTRIBUTE_ARCHIVE;
    if ((header.Mode.LoDWord & 0200) == 0)
        header.FileInfo.Attr |= FILE_ATTRIBUTE_READONLY;
    if (header.IsDir)
        header.FileInfo.Attr |= FILE_ATTRIBUTE_DIRECTORY;
    // and the rest
    header.FileInfo.DosName = NULL;
    header.FileInfo.Hidden = header.FileInfo.Attr & FILE_ATTRIBUTE_HIDDEN ? 1 : 0;
    if (header.IsDir)
        header.FileInfo.IsLink = 0;
    else
        header.FileInfo.IsLink = SalamanderGeneral->IsFileLink(header.FileInfo.Ext);
    header.FileInfo.IsOffline = 0;
    // TODO: store an unambiguous file identifier in PluginData, e.g. the offset...
    header.FileInfo.PluginData = -1; // unnecessary, just for formality
    return TAR_OK;
} /* CArchive::ReadArchiveHeader */

// auto-detect the block type in the archive based on the header contents
void CArchive::GetArchiveType(const unsigned char* buffer, const unsigned short preRead, SCommonHeader& header)
{
    CALL_STACK_MESSAGE_NONE
    // CALL_STACK_MESSAGE2("CArchive::GetArchiveType(, %hu, )", preRead);

    header.Finished = FALSE;
    // compare the signature in the buffer with known patterns
    if (!strncmp((const char*)buffer, "070701", 6))
        header.Format = e_NewASCII;
    else if (!strncmp((const char*)buffer, "070702", 6))
        header.Format = e_CRCASCII;
    else if (!strncmp((const char*)buffer, "070707", 6))
        header.Format = e_OldASCII;
    else if ((*(unsigned short*)buffer == 070707) && (preRead >= 26))
        header.Format = e_Binary;
    else if (*(unsigned short*)buffer == 0707070)
        header.Format = e_SwapBinary;
    else if ((preRead >= BLOCKSIZE) &&
             IsTarHeader(buffer, header.Finished, header.Format))
        ;
    else
        header.Format = e_Unknown;
}

// read the file name from the cpio header
int CArchive::ReadCpioName(unsigned long namesize, SCommonHeader& header)
{
    CALL_STACK_MESSAGE_NONE
    // CALL_STACK_MESSAGE2("CArchive::ReadCpioName(%lu, )", namesize);
    // sanity-check the name length; feature 488: the stored size counts the terminating NUL, so 0 is
    // damaged too (it read the byte at buffer + 4 GB below and copied into a 0-byte block)
    if (!SalCpioNameSizeValid(namesize))
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_CPIOERR_HEADER), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        return TAR_ERROR;
    }
    // allocate space for the name
    header.Name = (char*)malloc(namesize);
    if (header.Name == NULL)
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        return TAR_ERROR;
    }
    // read the name
    const unsigned char* buffer = Stream->GetBlock((unsigned short)namesize);
    if (buffer == NULL)
    {
        SalamanderGeneral->ShowMessageBox(LoadErr(Stream->GetErrorCode(), Stream->GetLastErr()),
                                          LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        return TAR_ERROR;
    }
    // ensure the length matches
    if (buffer[namesize - 1] != '\0')
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_CPIOERR_HEADER), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        return TAR_ERROR;
    }
    // update the offset for alignment
    Offset += CQuadWord(namesize, 0);
    // copy the name into the structure: exactly the namesize bytes read (its last byte is the NUL checked above)
    memcpy(header.Name, buffer, namesize);
    // and finish
    return TAR_OK;
}

int CArchive::ReadNewASCIIHeader(SCommonHeader& header)
{
    CALL_STACK_MESSAGE1("CArchive::ReadNewASCIIHeader( )");

    // read the remainder of the header
    const unsigned char* buffer = Stream->GetBlock(13 * 8);
    if (buffer == NULL)
    {
        SalamanderGeneral->ShowMessageBox(LoadErr(Stream->GetErrorCode(), Stream->GetLastErr()),
                                          LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        return TAR_ERROR;
    }

    // update the offset for alignment
    Offset += CQuadWord(6 + 13 * 8, 0);
    // extract the name length
    unsigned long namesize;
    if (TxtToLong(buffer + 11 * 8, namesize) != TAR_OK)
        return TAR_ERROR;
    // and extract the file details we care about
    if (TxtToQuad(buffer + 1 * 8, header.Mode) != TAR_OK)
        return TAR_ERROR;
    if (TxtToQuad(buffer + 5 * 8, header.MTime) != TAR_OK)
        return TAR_ERROR;
    if (TxtToQuad(buffer + 6 * 8, header.FileInfo.Size) != TAR_OK)
        return TAR_ERROR;
    if (TxtToQuad(buffer + 12 * 8, header.Checksum) != TAR_OK)
        return TAR_ERROR;
    // feature 310: what makes members names of one file (c_ino, c_nlink, c_devmajor, c_devminor)
    // - read silently: fields the reader never needed must not refuse an archive that opened before; a
    // field that is not hexadecimal leaves the member ungrouped (link count 0), extracted as before
    unsigned long ino, nlink, devMajor, devMinor;
    if (CpioHex8(buffer + 0 * 8, ino) && CpioHex8(buffer + 4 * 8, nlink) &&
        CpioHex8(buffer + 7 * 8, devMajor) && CpioHex8(buffer + 8 * 8, devMinor))
    {
        header.CpioIno = ino;
        header.CpioNLink = nlink;
        header.CpioDevMajor = devMajor;
        header.CpioDevMinor = devMinor;
    }
    // read the name
    return ReadCpioName(namesize, header);
}

int CArchive::ReadOldASCIIHeader(SCommonHeader& header)
{
    CALL_STACK_MESSAGE_NONE
    // CALL_STACK_MESSAGE1("CArchive::ReadOldASCIIHeader( )");
    // read the remainder of the header
    const unsigned char* buffer = Stream->GetBlock(70);
    if (buffer == NULL)
    {
        SalamanderGeneral->ShowMessageBox(LoadErr(Stream->GetErrorCode(), Stream->GetLastErr()),
                                          LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        return TAR_ERROR;
    }

    // update the offset for alignment
    Offset += CQuadWord(6 + 70, 0);
    // extract the name length
    CQuadWord qnamesize;
    if (!FromOctalQ(buffer + 6 * 7 + 11, 6, qnamesize))
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_CPIOERR_HEADER), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        return TAR_ERROR;
    }
    unsigned long namesize;
    namesize = qnamesize.LoDWord;
    // and extract the file details we care about
    if (!FromOctalQ(buffer + 6 * 2, 6, header.Mode))
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_CPIOERR_HEADER), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        return TAR_ERROR;
    }
    if (!FromOctalQ(buffer + 6 * 7, 11, header.MTime))
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_CPIOERR_HEADER), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        return TAR_ERROR;
    }
    if (!FromOctalQ(buffer + 6 * 8 + 11, 11, header.FileInfo.Size))
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_CPIOERR_HEADER), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        return TAR_ERROR;
    }
    header.Checksum.Set(0, 0);
    // feature 395: what makes members names of one file (c_dev, c_ino, c_nlink) - the data is repeated
    // with every name; read silently as 310 reads newc (a field that is not octal: no link count)
    CQuadWord dev, ino, nlink;
    if (FromOctalQ(buffer + 6 * 0, 6, dev) && FromOctalQ(buffer + 6 * 1, 6, ino) &&
        FromOctalQ(buffer + 6 * 5, 6, nlink))
    {
        header.CpioDevMinor = dev.LoDWord;
        header.CpioIno = ino.LoDWord;
        header.CpioNLink = nlink.LoDWord;
    }

    // read the name
    return ReadCpioName(namesize, header);
}

int CArchive::ReadBinaryHeader(SCommonHeader& header)
{
    CALL_STACK_MESSAGE1("CArchive::ReadBinaryHeader( )");
    // read the remainder of the header
    const unsigned char* buffer = Stream->GetBlock(20);
    if (buffer == NULL)
    {
        SalamanderGeneral->ShowMessageBox(LoadErr(Stream->GetErrorCode(), Stream->GetLastErr()),
                                          LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        return TAR_ERROR;
    }

    // update the offset for alignment
    Offset += CQuadWord(6 + 20, 0);
    unsigned long namesize;
    if (header.Format == e_Binary)
    {
        // extract the name length
        namesize = *(unsigned short*)(buffer + 2 * 7);
        header.Mode.Set(*(unsigned short*)(buffer + 2 * 0), 0);
        header.MTime.Set((*(unsigned short*)(buffer + 2 * 5) << 16) + *(unsigned short*)(buffer + 2 * 6), 0);
        header.FileInfo.Size.Set((*(unsigned short*)(buffer + 2 * 8) << 16) + *(unsigned short*)(buffer + 2 * 9), 0);
        header.CpioNLink = *(unsigned short*)(buffer + 2 * 3); // feature 395 (dev / ino: ReadArchiveHeader)
    }
    else
    {
        // extract the name length
        if (!TxtToShort(buffer + 2 * 7, namesize))
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_CPIOERR_HEADER), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            return TAR_ERROR;
        }
        // and extract the file details we care about
        unsigned long mode;
        if (!TxtToShort(buffer + 2 * 0, mode))
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_CPIOERR_HEADER), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            return TAR_ERROR;
        }
        header.Mode.Set(mode, 0);
        if (!TxtToQuad(buffer + 2 * 5, header.MTime))
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_CPIOERR_HEADER), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            return TAR_ERROR;
        }
        if (!TxtToQuad(buffer + 2 * 8, header.FileInfo.Size))
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_CPIOERR_HEADER), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            return TAR_ERROR;
        }
    }
    header.Checksum.Set(0, 0);

    // read the name
    return ReadCpioName(namesize, header);
}

// detect a valid TAR header
BOOL CArchive::IsTarHeader(const unsigned char* buffer, BOOL& finished, EArchiveFormat& format)
{
    SLOW_CALL_STACK_MESSAGE1("CArchive::IsTarHeader(, )");
    const TTarBlock* header = (const TTarBlock*)buffer;
    finished = FALSE;

    // check the checksum (both signed and unsigned; the format is messy)
    long int signed_checksum = 0;
    long int unsigned_checksum = 0;
    int i;
    for (i = 0; i < sizeof(TPosixHeader); i++)
    {
        signed_checksum += (signed char)(header->RawBlock[i]);
        unsigned_checksum += (unsigned char)(header->RawBlock[i]);
    }
    // if the block is filled with zeros it marks the end of the archive
    if (unsigned_checksum == 0)
    {
        // assign at least some format so the output stays valid
        format = e_TarPosix;
        finished = TRUE;
        return TRUE;
    }
    // checksum fields must be treated as spaces
    for (i = 0; i < 8; i++)
    {
        signed_checksum -= (signed char)(header->Header.chksum[i]);
        unsigned_checksum -= (unsigned char)(header->Header.chksum[i]);
    }
    int s = sizeof(header->Header.chksum);
    signed_checksum += ' ' * s;
    unsigned_checksum += ' ' * s;

    // verify that it matches
    CQuadWord recorded_checksum;
    if (!FromOctalQ((const unsigned char*)header->Header.chksum, s, recorded_checksum))
        return FALSE;
    if (CQuadWord(signed_checksum, 0) != recorded_checksum &&
        CQuadWord(unsigned_checksum, 0) != recorded_checksum)
        return FALSE;
    // determine the archive format
    if (!strncmp(header->Header.magic, TMAGIC, TMAGLEN))
        format = e_TarPosix;
    else if (!strncmp(header->Header.magic, OLDGNU_MAGIC, OLDGNU_MAGLEN))
        format = e_TarOldGnu;
    else
        format = e_TarV7;
    return TRUE;
}

int CArchive::ReadTarHeader(const unsigned char* buffer, SCommonHeader& header)
{
    CALL_STACK_MESSAGE1("CArchive::ReadTarHeader(, )");

    // the first header block is already read and validated
    const TTarBlock* tarHeader = (const TTarBlock*)buffer;
    Offset += CQuadWord(BLOCKSIZE, 0);
    // feature 306: values of the PAX 'x' header(s) of this member (the 'x' header and its member
    // are read in this one call, as a GNU long name and its member are)
    CSalPaxValuesHolder memberPax;

    for (;;)
    {
        // extract the data size (TODO: in the original tar only LNKTYPE uses zero while the rest are read; check the others for correctness
        // verify the remaining cases to ensure they are correct)
        if (tarHeader->Header.typeflag == LNKTYPE ||
            tarHeader->Header.typeflag == SYMTYPE ||
            tarHeader->Header.typeflag == DIRTYPE)
            header.FileInfo.Size.Set(0, 0);
        else if (!FromOctalQ((const unsigned char*)tarHeader->Header.size, 1 + 12, header.FileInfo.Size))
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_HEADER), LoadStrU8(IDS_TARERR_TITLE),
                                              MSGBOX_ERROR);
            return TAR_ERROR;
        }

        // feature 306: PAX extended headers - 'x' for the next member, 'g' for every following
        // member of this pass; their records (path, size, mtime) override the ustar header that
        // keeps only a fallback (a name cut at 100 bytes, '?' for non-ASCII letters, size 0 ...)
        if (tarHeader->Header.typeflag == XHDTYPE || tarHeader->Header.typeflag == XGLTYPE)
        {
            // a malformed or oversized header refuses the archive: reading on would list the
            // members under the fallback names, or misread the data after a wrong size
            if (header.FileInfo.Size > CQuadWord(SAL_PAX_MAX_HEADER_BYTES, 0))
            {
                SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_HEADER), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
                return TAR_ERROR;
            }
            BOOL global = tarHeader->Header.typeflag == XGLTYPE; // tarHeader is invalid after GetBlock
            DWORD dataSize = header.FileInfo.Size.LoDWord;
            char* data = (char*)malloc(dataSize + 1);
            if (data == NULL)
            {
                SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                                  MSGBOX_ERROR);
                return TAR_ERROR;
            }
            DWORD toread = dataSize;
            DWORD offs = 0;
            while (toread > 0)
            {
                const unsigned char* ptr = Stream->GetBlock(BLOCKSIZE);
                if (ptr == NULL)
                {
                    free(data);
                    SalamanderGeneral->ShowMessageBox(LoadErr(Stream->GetErrorCode(), Stream->GetLastErr()),
                                                      LoadStrU8(IDS_GZERR_TITLE), MSGBOX_ERROR);
                    return TAR_ERROR;
                }
                Offset += CQuadWord(BLOCKSIZE, 0);
                DWORD rest = BLOCKSIZE < toread ? BLOCKSIZE : toread;
                memcpy(data + offs, ptr, rest);
                offs += rest;
                toread -= rest;
            }
            int paxRet = SalPaxApply(data, dataSize, global ? &GlobalPax : &memberPax.V);
            free(data);
            if (paxRet != SAL_PAX_OK)
            {
                SalamanderGeneral->ShowMessageBox(LoadStrU8(paxRet == SAL_PAX_NOMEM ? IDS_TARERR_MEMORY : IDS_TARERR_HEADER),
                                                  LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
                return TAR_ERROR;
            }
            // and read the next block for further processing (as after a GNU long name)
            tarHeader = (const TTarBlock*)Stream->GetBlock(BLOCKSIZE);
            if (tarHeader == NULL)
            {
                SalamanderGeneral->ShowMessageBox(LoadErr(Stream->GetErrorCode(), Stream->GetLastErr()),
                                                  LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
                return TAR_ERROR;
            }
            Offset += CQuadWord(BLOCKSIZE, 0);
            if (!IsTarHeader(tarHeader->RawBlock, header.Finished, header.Format))
            {
                SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_HEADER), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
                return TAR_ERROR;
            }
            // and loop again
            continue;
        }

        // handle long GNU names
        if (tarHeader->Header.typeflag == GNUTYPE_LONGNAME ||
            tarHeader->Header.typeflag == GNUTYPE_LONGLINK)
        {
            // sanity checking (feature 528: 10000 bytes refused the whole archive for one long path; the
            // bound of a PAX header, a name over the limits of the listing or the disk is refused alone)
            if (header.FileInfo.Size > CQuadWord(SAL_PAX_MAX_HEADER_BYTES, 0))
            {
                SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_HEADER), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
                return TAR_ERROR;
            }
            // a long member name, or (feature 309) the long name a link member refers to
            char** longName = tarHeader->Header.typeflag == GNUTYPE_LONGNAME ? &header.Name : &header.LinkName;
            if (*longName != NULL)
                free(*longName);
            *longName = (char*)malloc(header.FileInfo.Size.LoDWord + 1);
            if (*longName == NULL)
            {
                SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                                  MSGBOX_ERROR);
                return TAR_ERROR;
            }
            DWORD toread = header.FileInfo.Size.LoDWord;
            DWORD offs = 0;
            while (toread > 0)
            {
                const unsigned char* ptr = Stream->GetBlock(BLOCKSIZE);
                if (ptr == NULL)
                {
                    SalamanderGeneral->ShowMessageBox(LoadErr(Stream->GetErrorCode(), Stream->GetLastErr()),
                                                      LoadStrU8(IDS_GZERR_TITLE), MSGBOX_ERROR);
                    return TAR_ERROR;
                }
                Offset += CQuadWord(BLOCKSIZE, 0);
                DWORD rest = BLOCKSIZE < toread ? BLOCKSIZE : toread;
                memcpy(*longName + offs, ptr, rest);
                offs += rest;
                toread -= rest;
            }
            // terminate with a null character...
            *(*longName + offs) = '\0';
            if (longName == &header.Name)
                header.NameFromGnu = TRUE; // feature 321: not bounded like a ustar name
            // and read the next block for further processing
            tarHeader = (const TTarBlock*)Stream->GetBlock(BLOCKSIZE);
            if (tarHeader == NULL)
            {
                SalamanderGeneral->ShowMessageBox(LoadErr(Stream->GetErrorCode(), Stream->GetLastErr()),
                                                  LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
                return TAR_ERROR;
            }
            Offset += CQuadWord(BLOCKSIZE, 0);
            if (!IsTarHeader(tarHeader->RawBlock, header.Finished, header.Format))
            {
                SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_HEADER), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
                return TAR_ERROR;
            }
            // and loop again
            continue;
        }
        // feature 306: the member's PAX values (its own 'x' header, else the global 'g' ones) beat
        // the ustar header and a GNU long name; nothing applies to the end-of-archive block
        if (!header.Finished)
        {
            const char* paxPath = SalPaxEffectivePath(&GlobalPax, &memberPax.V);
            if (paxPath != NULL)
            {
                char* name = (char*)malloc(strlen(paxPath) + 1); // header.Name is malloc'd / free'd
                if (name == NULL)
                {
                    SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                                      MSGBOX_ERROR);
                    return TAR_ERROR;
                }
                strcpy(name, paxPath);
                if (header.Name != NULL)
                    free(header.Name); // a GNU long name
                header.Name = name;
                header.NameFromPax = TRUE;
            }
            // feature 309: the name a link member refers to - a PAX linkpath beats a GNU long link name
            const char* paxLink = SalPaxEffectiveLinkPath(&GlobalPax, &memberPax.V);
            if (paxLink != NULL && (tarHeader->Header.typeflag == LNKTYPE || tarHeader->Header.typeflag == SYMTYPE))
            {
                char* link = (char*)malloc(strlen(paxLink) + 1);
                if (link == NULL)
                {
                    SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                                      MSGBOX_ERROR);
                    return TAR_ERROR;
                }
                strcpy(link, paxLink);
                if (header.LinkName != NULL)
                    free(header.LinkName);
                header.LinkName = link;
            }
            // the data size: not for links and directories, whose data is never read (size 0 above)
            unsigned __int64 paxSize;
            if (tarHeader->Header.typeflag != LNKTYPE && tarHeader->Header.typeflag != SYMTYPE &&
                tarHeader->Header.typeflag != DIRTYPE && SalPaxEffectiveSize(&GlobalPax, &memberPax.V, &paxSize))
            {
                header.FileInfo.Size.Value = paxSize;
            }
        }
        // if no long name was read, use the name from the header
        if (header.Name == NULL)
        {
            // TODO: name matching in the original TAR ignores the prefix. That probably should not hurt us
            // but it should probably be verified :-)
            char tmpName[101], tmpPrefix[156];
            strncpy_s(tmpName, tarHeader->Header.name, _TRUNCATE);
            // the old GNU header used the prefix field differently, so we must not read it
            if (header.Format != e_TarOldGnu)
                strncpy_s(tmpPrefix, tarHeader->Header.prefix, _TRUNCATE);
            else
                tmpPrefix[0] = '\0';
            size_t len = strlen(tmpName);
            if (tmpPrefix[0] != '\0')
                len += 1 + strlen(tmpPrefix);
            header.Name = (char*)malloc(len + 1);
            if (header.Name == NULL)
            {
                SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                                  MSGBOX_ERROR);
                return TAR_ERROR;
            }
            if (tmpPrefix[0] != '\0')
            {
                strcpy(header.Name, tmpPrefix);
                strcat(header.Name, "/");
            }
            else
                header.Name[0] = '\0';
            strcat(header.Name, tmpName);
        }
        // assume a regular file
        header.IsDir = FALSE;
        // inspect the file type
        switch (tarHeader->Header.typeflag)
        {
        case LNKTYPE:
        case SYMTYPE:
            // feature 309: not listed (Ignored as before); an extraction asked for it copies a hard link
            // whose target it wrote and reports every other link (DoUnpackArchive). The name it refers
            // to: a PAX linkpath or a GNU long link name read above, else the ustar field (100 bytes,
            // not terminated when full)
            header.Ignored = TRUE;
            header.LinkType = tarHeader->Header.typeflag;
            if (header.LinkName == NULL)
            {
                header.LinkName = (char*)malloc(sizeof(tarHeader->Header.linkname) + 1);
                if (header.LinkName == NULL)
                {
                    SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_MEMORY), LoadStrU8(IDS_TARERR_TITLE),
                                                      MSGBOX_ERROR);
                    return TAR_ERROR;
                }
                memcpy(header.LinkName, tarHeader->Header.linkname, sizeof(tarHeader->Header.linkname));
                header.LinkName[sizeof(tarHeader->Header.linkname)] = '\0';
            }
            break;
        case CHRTYPE:
        case BLKTYPE:
        case FIFOTYPE:
        case CHRSPEC:
            // types we cannot handle (feature 306: XHDTYPE / XGLTYPE are read above, never here)
            header.Ignored = TRUE;
            break;
        case AREGTYPE:
        case REGTYPE:
        case CONTTYPE: // according to the tar sources this counts as a file for some reason...
            // files to extract
            header.IsDir = FALSE;
            header.Ignored = FALSE;
            break;
        case DIRTYPE:
            // directories
            header.IsDir = TRUE;
            header.Ignored = FALSE;
            break;
        case GNUTYPE_VOLHDR:
        case GNUTYPE_MULTIVOL: // TODO: continuation of a file from a previous archive...
        case GNUTYPE_NAMES:    // TODO: the original extracts this through extract_mangle. It is reportedly unused now, but we could review it...
            // information irrelevant for extraction
            header.Ignored = TRUE;
            break;
        case GNUTYPE_DUMPDIR:
            // directory dump in an incremental archive
            //   tar iterates the dump in the archive and removes files that are not present
            //   which probably is not meaningful for us, so we do nothing.
            header.Ignored = TRUE;
            break;
        default:
            // error (feature 325: shown by the first pass only - a further pass meets the member again)
            if (!RepeatPass)
            {
                SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_BADSIG), LoadStrU8(IDS_TARERR_TITLE),
                                                  MSGBOX_ERROR);
            }
            header.Ignored = TRUE;
            break;
        }
        // load the file information
        if (!FromOctalQ((const unsigned char*)tarHeader->Header.mtime, sizeof(tarHeader->Header.mtime) + 1, header.MTime))
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_HEADER), LoadStrU8(IDS_TARERR_TITLE),
                                              MSGBOX_ERROR);
            return TAR_ERROR;
        }
        // feature 306: a PAX mtime (seconds since 1970, possibly negative - the unsigned
        // conversion in ReadArchiveHeader wraps back into range - and a 100-ns fraction)
        __int64 paxSec;
        unsigned int paxFrac;
        if (!header.Finished && SalPaxEffectiveMTime(&GlobalPax, &memberPax.V, &paxSec, &paxFrac))
        {
            header.MTime.Value = (unsigned __int64)paxSec;
            header.MTimeFrac = paxFrac;
        }
        if (!FromOctalQ((const unsigned char*)tarHeader->Header.mode, sizeof(tarHeader->Header.mode), header.Mode))
        {
            SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_HEADER), LoadStrU8(IDS_TARERR_TITLE),
                                              MSGBOX_ERROR);
            return TAR_ERROR;
        }
        if (header.Format == e_TarOldGnu &&
            tarHeader->OldGnuHeader.isextended)
            header.IsExtendedTar = TRUE;
        // TODO: if the header contains an extension other than sparse blocks,
        //   such as a long name, it needs to be handled here
        return TAR_OK;
    }
}

BOOL CArchive::GetStreamHeader(SCommonHeader& header)
{
    CALL_STACK_MESSAGE1("CArchive::GetStreamHeader( )");

    if (Stream->GetOldName() == NULL) // low memory, already reported
        return FALSE;
    // feature 260: a stored name (gzip) no file system takes - over 255 UTF-16 units, or longer than
    // the reader collects - refuses the stream: never listed or extracted under a cut name
    if (Stream->IsOldNameTooLong() || SalNameTooLongForFileSystemU8(Stream->GetOldName()))
    {
        SalamanderGeneral->ShowMessageBox(SalamanderGeneral->GetErrorText(ERROR_FILENAME_EXCED_RANGE),
                                          LoadStrU8(IDS_GZERR_TITLE), MSGBOX_ERROR);
        return FALSE;
    }

    // create a "fake" stream header
    header.FileInfo.NameLen = strlen(Stream->GetOldName());
    header.FileInfo.Name = SalamanderGeneral->DupStr(Stream->GetOldName());
    header.Name = (char*)malloc(header.FileInfo.NameLen + 1);
    if (header.FileInfo.Name == NULL || header.Name == NULL)
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_ERR_MEMORY), LoadStrU8(IDS_GZERR_TITLE), MSGBOX_ERROR);
        return FALSE;
    }
    strcpy(header.FileInfo.Name, Stream->GetOldName());
    strcpy(header.Name, Stream->GetOldName());
    // determine the extension
    char* s = header.FileInfo.Name + header.FileInfo.NameLen - 1;
    while (s >= header.FileInfo.Name && *s != '.')
        s--;
    //  if (s > header.FileInfo.Name)   // ".cvspass" is considered an extension in Windows...
    if (s >= header.FileInfo.Name)
        header.FileInfo.Ext = s + 1;
    else
        header.FileInfo.Ext = header.FileInfo.Name + header.FileInfo.NameLen;
    // copy the parameters from the current file
    Stream->GetFileInfo(header.FileInfo.LastWrite, header.FileInfo.Size,
                        header.FileInfo.Attr);
    if (!Stream->IsOk())
    {
        SalamanderGeneral->ShowMessageBox(LoadErr(Stream->GetErrorCode(), Stream->GetLastErr()),
                                          LoadStrU8(IDS_GZERR_TITLE), MSGBOX_ERROR);
        return FALSE;
    }
    // and the remaining attributes
    header.FileInfo.Hidden = header.FileInfo.Attr & FILE_ATTRIBUTE_HIDDEN ? 1 : 0;
    header.FileInfo.IsLink = SalamanderGeneral->IsFileLink(header.FileInfo.Ext);
    header.FileInfo.IsOffline = 0;
    header.FileInfo.PluginData = -1; // unnecessary, merely for completeness
    return TRUE;
} /* CArchive::GetStreamHeader */

BOOL CArchive::ListStream(CSalamanderDirectoryAbstract* dir)
{
    CALL_STACK_MESSAGE1("CArchive::ListStream( )");

    // prepare a structure with file information
    SCommonHeader header;
    if (!GetStreamHeader(header))
        return FALSE;
    // an unpacked raw stream is always a file, so add it as one
    if (!dir->AddFile(NULL, header.FileInfo, NULL))
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_FDATA), LoadStrU8(IDS_TARERR_TITLE),
                                          MSGBOX_ERROR);
        return FALSE;
    }
    // prevent the destructor from deallocating it
    header.FileInfo.Name = NULL;
    return TRUE;
}

BOOL CArchive::UnpackStream(const char* targetPath, BOOL doProgress,
                            const char* nameInArchive, CNames* names, const char* newName)
{
    CALL_STACK_MESSAGE3("CArchive::UnpackStream(%s, %d)", targetPath, doProgress);

    CQuadWord filePos, sizeDelta;
    if (doProgress)
    {
        filePos = Stream->GetStreamPos();
        // open the progress dialog
        SalamanderIf->OpenProgressDialog(LoadStrU8(IDS_UNPACKPROGRESS_TITLE), FALSE, NULL, FALSE);
        SalamanderIf->ProgressSetTotalSize(Stream->GetStreamSize(), CQuadWord(-1, -1));
    }
    SCommonHeader header;
    if (!GetStreamHeader(header))
    {
        SalamanderIf->CloseProgressDialog();
        return FALSE;
    }
    if (!(nameInArchive != NULL && !strcmp(header.Name, nameInArchive)) &&
        !(names != NULL && names->IsNamePresent(header.Name)))
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_TARERR_NOTFOUND), LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        SalamanderIf->CloseProgressDialog();
        return FALSE;
    }
    BOOL toSkip = TRUE;
    char* extractedName;
    HANDLE file;

    // construct the target name
    if (!newName)
        newName = header.Name;
    extractedName = (char*)malloc(strlen(targetPath) + 1 +
                                  strlen(newName) + 1);
    if (extractedName == NULL)
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_ERR_MEMORY), LoadStrU8(IDS_GZERR_TITLE),
                                          MSGBOX_ERROR);
        SalamanderIf->CloseProgressDialog();
        return FALSE;
    }
    strcpy(extractedName, targetPath);
    if (extractedName[strlen(extractedName) - 1] != '\\')
        strcat(extractedName, "\\");
    strcat(extractedName, (newName[0] == '\\' ? 1 : 0) + newName);
    // create the new file
    char arcfiledata[500];
    int arcfilenameSize;
    char* arcfilename = AllocArcFileName(header, arcfilenameSize);
    if (arcfilename == NULL)
    {
        SalamanderIf->CloseProgressDialog();
        free(extractedName);
        return FALSE;
    }
    MakeFileInfo(header, arcfiledata, arcfilename, arcfilenameSize);
    file = SalamanderSafeFile->SafeFileCreate(extractedName, GENERIC_WRITE, 0, FILE_ATTRIBUTE_NORMAL,
                                              header.IsDir, SalamanderGeneral->GetMainWindowHWND(),
                                              arcfilename, arcfiledata, &Silent, TRUE, &toSkip, NULL, 0, NULL, NULL);
    free(arcfilename);
    // abort on any problem
    if (file == INVALID_HANDLE_VALUE)
    {
        SalamanderIf->CloseProgressDialog();
        free(extractedName);
        // if the user wishes to skip, our work here is done
        if (toSkip)
            return TRUE;
        return FALSE;
    }
    // update the file name in the progress dialog
    if (doProgress)
    {
        // header.Name is UTF-8 and can be long (GNU long names) -> bounded append
        char progresstxt[1000];
        _snprintf_s(progresstxt, _TRUNCATE, "%s%s", LoadStrU8(IDS_UNPACKPROGRESS_TEXT), // UTF-8 as the name (feature 130)
                    header.Name != NULL ? header.Name : "");
        SplU8TrimTornTail(progresstxt);
        SalamanderIf->ProgressDialogAddText(progresstxt, TRUE);
    }
    // the size field in the header may not be reliable; keep unpacking while data remains
    for (;;)
    {
        // read an entire block
        unsigned short read;
        const unsigned char* buffer = Stream->GetBlock(BUFSIZE, &read);
        // if a full block is not available, read whatever remains
        if (buffer == NULL && read > 0)
            buffer = Stream->GetBlock(read);
        if (!Stream->IsOk())
        {
            SalamanderGeneral->ShowMessageBox(LoadErr(Stream->GetErrorCode(), Stream->GetLastErr()),
                                              LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            CloseHandle(file);
            DeleteFileU8(extractedName);
            free(extractedName);
            SalamanderIf->CloseProgressDialog();
            return FALSE;
        }
        // if the stream is fine yet returns nothing, we are at the end
        if (buffer == NULL)
            break;
        // and write it out
        DWORD written;
        if (!WriteFile(file, buffer, read, &written, NULL) || written != read)
        {
            char message[1000];
            DWORD err = GetLastError();
            // feature 130: GetErrorText() is UTF-8, so is the text in front of it
            _snprintf_s(message, _TRUNCATE, "%s%s", LoadStrU8(IDS_TARERR_FWRITE),
                        written != read ? LoadStrU8(IDS_TARERR_WRSIZE) : SalamanderGeneral->GetErrorText(err));
            SalamanderGeneral->ShowMessageBox(message, LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
            CloseHandle(file);
            DeleteFileU8(extractedName);
            free(extractedName);
            SalamanderIf->CloseProgressDialog();
            return FALSE;
        }
        // update the progress if necessary
        if (doProgress)
        {
            sizeDelta = filePos;
            filePos = Stream->GetStreamPos();
            sizeDelta = filePos - sizeDelta;
            // advance the progress and handle cancellation
            if (!SalamanderIf->ProgressAddSize((int)sizeDelta.Value, TRUE))
            {
                // handle cancellation
                CloseHandle(file);
                DeleteFileU8(extractedName);
                free(extractedName);
                SalamanderIf->CloseProgressDialog();
                return FALSE;
            }
        }
    }
    // set the properties of the created file
    SetFileTime(file, &header.FileInfo.LastWrite, &header.FileInfo.LastWrite, &header.FileInfo.LastWrite);
    if (!CloseHandle(file))
    {
        char buffer[1000];
        DWORD err = GetLastError();
        _snprintf_s(buffer, _TRUNCATE, "%s%s", LoadStrU8(IDS_TARERR_FWRITE), SalamanderGeneral->GetErrorText(err)); // UTF-8 (feature 130)
        SalamanderGeneral->ShowMessageBox(buffer, LoadStrU8(IDS_TARERR_TITLE), MSGBOX_ERROR);
        DeleteFileU8(extractedName);
        free(extractedName);
        SalamanderIf->CloseProgressDialog();
        return FALSE;
    }
    SetFileAttributesU8(extractedName, header.FileInfo.Attr);
    // the name is no longer needed
    free(extractedName);
    SalamanderIf->CloseProgressDialog();
    return TRUE;
}

CArchiveAbstract* CreateArchive(LPCTSTR fileName, CSalamanderForOperationsAbstract* salamander)
{
    CArchiveAbstract* archive = new CDEBArchive(fileName, salamander);

    if (archive && archive->IsOk())
        return archive;
    delete archive;

    archive = new CArchive(fileName, salamander, 0, CQuadWord(0, 0));

    if (archive && archive->IsOk())
        return archive;
    delete archive;

    return NULL;
}
