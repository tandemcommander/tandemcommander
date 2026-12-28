// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"
#include <assert.h>
#include "dbg.h"

#include "Common/MyInitGuid.h"

#include "7zip.h"
#include "7zclient.h"
#include "open.h"
#include "7zthreads.h"
#include "FStreams.h"
#include "../../common/salarcname.h" // feature 087: safe item names, signatures
#include "../../common/salarcpwd.h"  // feature 093: the two forms of a typed password
#include "../../common/salcasetwins.h" // feature 252: names that differ only in case
#include "../../common/salsafereplace.h" // feature 528: the archive is replaced only by a complete file

#include "7zip.rh"
#include "7zip.rh2"
#include "lang\lang.rh"

// ****************************************************************************
//
// C7zClient
//

#ifndef _UNICODE
// feature 087: every supported Windows is NT - CLibrary::Load (the only reader)
// then takes LoadLibraryW, so an install folder outside the code page works
bool g_IsNT = true;
#endif

HINSTANCE g_hInstance;

// {23170F69-40C1-278A-1000-000110070000}

//DEFINE_GUID(CLSID_CFormat7z,
//  0x23170F69, 0x40C1, 0x278A, 0x10, 0x00, 0x00, 0x01, 0x10, 0x07, 0x00, 0x00);
const CLSID CLSID_CFormat7z = {0x23170F69, 0x40C1, 0x278A, {0x10, 0x00, 0x00, 0x01, 0x10, 0x07, 0x00, 0x00}};
// feature 087: the RAR handlers of the 26.03 engine (RarHandler.cpp 0x03, Rar5Handler.cpp 0xCC)
const CLSID CLSID_CFormatRar = {0x23170F69, 0x40C1, 0x278A, {0x10, 0x00, 0x00, 0x01, 0x10, 0x03, 0x00, 0x00}};
const CLSID CLSID_CFormatRar5 = {0x23170F69, 0x40C1, 0x278A, {0x10, 0x00, 0x00, 0x01, 0x10, 0xCC, 0x00, 0x00}};

static const CLSID* FormatClsid(int format)
{
    switch (format)
    {
    case SALARC_FORMAT_RAR: return &CLSID_CFormatRar;
    case SALARC_FORMAT_RAR5: return &CLSID_CFormatRar5;
    default: return &CLSID_CFormat7z;
    }
}
//const CLSID CLSID_CFormatZIP = {0x23170F69, 0x40C1, 0x278A, {0x10, 0x00, 0x00, 0x01, 0x10, 0x01, 0x00, 0x00}};

/*
char *C7zClient::CItemData::GetMethodStr() {
  static char name[64];

  switch (Method) {
    case mUnknown: strcpy(name, "Unknown"); break;
    case mNone:    strcpy(name, "None"); break;
    case mCopy:    strcpy(name, "Copy"); break;
    case mLZMA:    strcpy(name, "LZMA"); break;
    case mBCJ:     strcpy(name, "BJC"); break;
    case mBCJ2:    strcpy(name, "BJC2"); break;
    case mPPMD:    strcpy(name, "PPMD"); break;
    case mDeflate: strcpy(name, "Deflete"); break;
    case mBZip2:   strcpy(name, "BZip2"); break;
    default:       strcpy(name, "Unknown"); break;
  }

  return name;
}
*/

C7zClient::CItemData::CItemData()
{
    Method = NULL;
}

C7zClient::CItemData::~CItemData()
{
    delete[] Method;
}

void C7zClient::CItemData::SetMethod(const char* method)
{
    delete[] Method;
    Method = new char[strlen(method) + 1];
    if (Method == NULL)
        return;
    strcpy(Method, method);
}

///////////////////////////////////////////////////////////////////////////////////////////////////

C7zClient::C7zClient()
{
    ListingIncomplete = FALSE;
    OpenedFormat = SALARC_FORMAT_UNKNOWN;
    OpenAskedPassword = FALSE;
}

C7zClient::~C7zClient()
{
    WipeUString(PasswordOther); // feature 093
}

// feature 093: wipes a password on every way out of a function
struct CWipeOnExit
{
    UString& S;
    CWipeOnExit(UString& s) : S(s) {}
    ~CWipeOnExit() { WipeUString(S); }
};

BOOL C7zClient::CreateObject(const GUID* interfaceID, void** object, int format, BOOL keepLoaded)
{
    if (keepLoaded && IsLoaded())
    {
        TCreateObjectFunc create = (TCreateObjectFunc)(void*)GetProcAddress(Get_HMODULE(), "CreateObject");
        return create != 0 && create(FormatClsid(format), interfaceID, object) == S_OK;
    }

    // feature 087: the 26.03 engine's file layer is wide (FString == UString),
    // so the engine is loaded by its wide path - which also works when the
    // installation folder is not representable in the ANSI code page
    WCHAR dllPath[MAX_PATH];
    DWORD len = GetModuleFileNameW(DLLInstance, dllPath, MAX_PATH);
    WCHAR* slash = (len > 0 && len < MAX_PATH) ? wcsrchr(dllPath, L'\\') : NULL;
    if (slash == NULL || (slash - dllPath) + 1 + 7 + 1 > MAX_PATH)
        return FALSE;
    wcscpy(slash + 1, L"7za.dll");

    if (!LoadEx(dllPath, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32)) // feature 560
        return Error(IDS_CANT_LOAD_LIBRARY);

    TCreateObjectFunc createObjectFunc = (TCreateObjectFunc)(void*)GetProcAddress(Get_HMODULE(), "CreateObject");
    if (createObjectFunc == 0)
        return Error(IDS_CANT_GET_CRATEOBJECT);

    if (createObjectFunc(FormatClsid(format), interfaceID, object) != S_OK)
    {
        Free();
        return Error(IDS_CANT_GET_CLASS_OBJECT);
    }

    return TRUE;
}

// ---------------------------------------------------------------------------
// feature 093 (contract P1): which form of a typed password an existing 7z
// archive is encrypted with. 7z cannot say "wrong password" before it decodes
// data, and the extract callback cannot restart an extraction - so the
// question is answered beforehand by a test (no output) of one item, on a
// second handler object with its own file stream.

class CQuietOpenCallback Z7_final : public IArchiveOpenCallback,
                                    public ICryptoGetTextPassword,
                                    public IArchiveRequestMemoryUseCallback,
                                    public CMyUnknownImp
{
    Z7_COM_UNKNOWN_IMP_2(ICryptoGetTextPassword, IArchiveRequestMemoryUseCallback)
    Z7_IFACE_COM7_IMP(IArchiveOpenCallback)
    Z7_IFACE_COM7_IMP(ICryptoGetTextPassword)
    Z7_IFACE_COM7_IMP(IArchiveRequestMemoryUseCallback)

public:
    const UString* Password;
    bool Asked;
    CQuietOpenCallback(const UString* password) : Password(password), Asked(false) {}
};

Z7_COM7F_IMF(CQuietOpenCallback::SetTotal(const UInt64* /*files*/, const UInt64* /*bytes*/))
{
    return S_OK;
}

Z7_COM7F_IMF(CQuietOpenCallback::SetCompleted(const UInt64* /*files*/, const UInt64* /*bytes*/))
{
    return S_OK;
}

Z7_COM7F_IMF(CQuietOpenCallback::CryptoGetTextPassword(BSTR* password))
{
    Asked = true;
    return StringToBstr(*Password, password);
}

Z7_COM7F_IMF(CQuietOpenCallback::RequestMemoryUse(UInt32 /*flags*/, UInt32 /*indexType*/, UInt32 /*index*/,
                                                  const wchar_t* /*path*/, UInt64 requiredSize,
                                                  UInt64* allowedSize, UInt32* answerFlags))
{
    return AnswerArchiveMemoryRequest(requiredSize, allowedSize, answerFlags);
}

class CPasswordTestCallback Z7_final : public IArchiveExtractCallback,
                                       public ICryptoGetTextPassword,
                                       public IArchiveRequestMemoryUseCallback,
                                       public CMyUnknownImp
{
    Z7_COM_UNKNOWN_IMP_2(ICryptoGetTextPassword, IArchiveRequestMemoryUseCallback)
    Z7_IFACE_COM7_IMP(IProgress)
    Z7_IFACE_COM7_IMP(IArchiveExtractCallback)
    Z7_IFACE_COM7_IMP(ICryptoGetTextPassword)
    Z7_IFACE_COM7_IMP(IArchiveRequestMemoryUseCallback)

public:
    const UString* Password;
    HWND ProgressWnd;                             // cancel poll from a worker thread (may be NULL)
    CSalamanderForOperationsAbstract* Salamander; // cancel poll on the thread that owns it (may be NULL)
    DWORD OwnerThread;
    bool HaveResult;
    Int32 Result;
    bool Cancelled;

    CPasswordTestCallback(const UString* password, HWND progressWnd, CSalamanderForOperationsAbstract* salamander)
        : Password(password), ProgressWnd(progressWnd), Salamander(salamander), OwnerThread(GetCurrentThreadId()),
          HaveResult(false), Result(0), Cancelled(false) {}
};

Z7_COM7F_IMF(CPasswordTestCallback::SetTotal(UInt64 /*size*/))
{
    return S_OK;
}

Z7_COM7F_IMF(CPasswordTestCallback::SetCompleted(const UInt64* /*completeValue*/))
{
    // the test moves no progress bar; it only lets the user cancel
    bool goOn = true;
    if (Salamander != NULL)
    {
        if (GetCurrentThreadId() == OwnerThread)
            goOn = Salamander->ProgressAddSize(0, TRUE) != FALSE;
    }
    else if (ProgressWnd != NULL)
        goOn = (HRESULT)SendMessage(ProgressWnd, WM_7ZIP, WM_7ZIP_POLLCANCEL, 0) != E_ABORT; // the procedure returns 32 bits
    if (!goOn)
    {
        Cancelled = true;
        return E_ABORT;
    }
    return S_OK;
}

Z7_COM7F_IMF(CPasswordTestCallback::GetStream(UInt32 /*index*/, ISequentialOutStream** outStream, Int32 /*askExtractMode*/))
{
    *outStream = NULL; // a test: nothing is written
    return S_OK;
}

Z7_COM7F_IMF(CPasswordTestCallback::PrepareOperation(Int32 /*askExtractMode*/))
{
    return S_OK;
}

Z7_COM7F_IMF(CPasswordTestCallback::SetOperationResult(Int32 opRes))
{
    if (!HaveResult || opRes != NArchive::NExtract::NOperationResult::kOK)
        Result = opRes; // a failure is never replaced by a later success
    HaveResult = true;
    return S_OK;
}

Z7_COM7F_IMF(CPasswordTestCallback::CryptoGetTextPassword(BSTR* password))
{
    return StringToBstr(*Password, password);
}

Z7_COM7F_IMF(CPasswordTestCallback::RequestMemoryUse(UInt32 /*flags*/, UInt32 /*indexType*/, UInt32 /*index*/,
                                                     const wchar_t* /*path*/, UInt64 requiredSize,
                                                     UInt64* allowedSize, UInt32* answerFlags))
{
    return AnswerArchiveMemoryRequest(requiredSize, allowedSize, answerFlags);
}

int C7zClient::TestPassword(const char* fileName, const UString& password, int which, HWND progressWnd,
                            CSalamanderForOperationsAbstract* salamander)
{
    CRetryableInFileStream* fileSpec = new CRetryableInFileStream(NULL);
    CMyComPtr<IInStream> file = fileSpec;
    if (!fileSpec->Open(fileName))
        return PWDTEST_UNKNOWN;

    CMyComPtr<IInArchive> a;
    if (!CreateObject(&IID_IInArchive, (void**)&a, SALARC_FORMAT_7Z, TRUE))
        return PWDTEST_UNKNOWN;

    CQuietOpenCallback* openSpec = new CQuietOpenCallback(&password);
    CMyComPtr<IArchiveOpenCallback> openCallback(openSpec);
    if (a->Open(file, 0, openCallback) != S_OK)
        return openSpec->Asked ? PWDTEST_REFUSED : PWDTEST_UNKNOWN;

    // one candidate per block (solid folder): its first encrypted file. To
    // decode an item the engine decodes its block from the start, so the cost
    // is the size of the block up to and including the item. The candidates
    // are taken cheapest first; 'which' picks one of the first PWDTEST_BLOCKS.
    UInt32 numItems = 0;
    a->GetNumberOfItems(&numItems);
    UInt32 bestIdx[PWDTEST_BLOCKS];
    UInt64 bestCost[PWDTEST_BLOCKS];
    int bestCount = 0;
    UInt32 curBlock = (UInt32)-1;
    UInt64 run = 0;
    bool blockDone = false;
    for (UInt32 i = 0; i < numItems; i++)
    {
        NWindows::NCOM::CPropVariant block, size, enc, isDir;
        if (a->GetProperty(i, kpidBlock, &block) != S_OK || block.vt != VT_UI4)
            continue; // no data of its own (a directory, an empty file)
        if (a->GetProperty(i, kpidIsDir, &isDir) == S_OK && isDir.vt == VT_BOOL && isDir.boolVal != VARIANT_FALSE)
            continue;
        if (block.ulVal != curBlock)
        {
            curBlock = block.ulVal;
            run = 0;
            blockDone = false;
        }
        if (a->GetProperty(i, kpidSize, &size) == S_OK)
        {
            if (size.vt == VT_UI8)
                run += size.uhVal.QuadPart;
            else if (size.vt == VT_UI4)
                run += size.ulVal;
        }
        if (!blockDone && a->GetProperty(i, kpidEncrypted, &enc) == S_OK && enc.vt == VT_BOOL &&
            enc.boolVal != VARIANT_FALSE)
        {
            blockDone = true;
            // insert into the sorted list of the cheapest PWDTEST_BLOCKS
            int pos = bestCount;
            while (pos > 0 && bestCost[pos - 1] > run)
                pos--;
            if (pos < PWDTEST_BLOCKS)
            {
                int last = bestCount < PWDTEST_BLOCKS ? bestCount : PWDTEST_BLOCKS - 1;
                for (int m = last; m > pos; m--)
                {
                    bestIdx[m] = bestIdx[m - 1];
                    bestCost[m] = bestCost[m - 1];
                }
                bestIdx[pos] = i;
                bestCost[pos] = run;
                if (bestCount < PWDTEST_BLOCKS)
                    bestCount++;
            }
        }
    }

    int ret = PWDTEST_UNKNOWN;
    if (which >= 0 && which < bestCount)
    {
        UInt32 index = bestIdx[which];
        CPasswordTestCallback* testSpec = new CPasswordTestCallback(&password, progressWnd, salamander);
        CMyComPtr<IArchiveExtractCallback> testCallback(testSpec);
        HRESULT res = a->Extract(&index, 1, 1 /* test */, testCallback);
        if (testSpec->Cancelled || res == E_ABORT)
            ret = PWDTEST_CANCEL;
        else
            ret = (res == S_OK && testSpec->HaveResult &&
                   testSpec->Result == NArchive::NExtract::NOperationResult::kOK)
                      ? PWDTEST_OK
                      : PWDTEST_REFUSED;
    }
    a->Close();
    return ret;
}

// The PREFERRED form of a typed password: the one that decodes a test item.
// A refusal by both forms may be a damaged item, so up to PWDTEST_BLOCKS
// blocks are asked. The answer is a preference only - the extraction itself
// tries the other form for every item the preferred one does not open - so a
// wrong preference costs time, never a file.
// On return 'password' is the preferred form and 'other' the other one
// ('other' is empty when the password has one form only).
int C7zClient::ChooseForm(const char* fileName, UString& password, UString& other, HWND progressWnd,
                          CSalamanderForOperationsAbstract* salamander)
{
    WipeUString(other);
    WCHAR legacyBuf[SALARCPWD_OLD_BUFFER];
    if (!SalArcPwdHasLegacy(password.Ptr()) || !SalArcPwdLegacy(password.Ptr(), legacyBuf, SALARCPWD_OLD_BUFFER))
        return PWDTEST_UNKNOWN;
    UString legacy(legacyBuf);
    SecureZeroMemory(legacyBuf, sizeof(legacyBuf));

    int res = PWDTEST_UNKNOWN;
    bool refused = false;
    bool useLegacy = false;
    for (int which = 0; which < PWDTEST_BLOCKS; which++)
    {
        res = TestPassword(fileName, password, which, progressWnd, salamander);
        if (res != PWDTEST_REFUSED)
            break; // it works, there is no such block, or the user cancelled
        refused = true;
        res = TestPassword(fileName, legacy, which, progressWnd, salamander);
        if (res == PWDTEST_OK)
        {
            useLegacy = true; // made by a version up to 0.1.8
            break;
        }
        if (res == PWDTEST_CANCEL)
            break;
    }
    if (res == PWDTEST_UNKNOWN && refused)
        res = PWDTEST_REFUSED;

    if (useLegacy)
    {
        other = password;
        WipeUString(password);
        password = legacy;
    }
    else
        other = legacy;
    WipeUString(legacy);
    return res;
}

BOOL C7zClient::ChoosePasswordForm(UString& password, HWND progressWnd)
{
    // RAR is never written by the plug-in: no legacy form there. An ASCII
    // password has one form only. Then there is no other form and the
    // extraction behaves exactly as it always did.
    WipeUString(PasswordOther);
    if (OpenedFormat != SALARC_FORMAT_7Z || OpenedName.IsEmpty())
        return TRUE;
    return ChooseForm(OpenedName, password, PasswordOther, progressWnd, NULL) != PWDTEST_CANCEL;
}

BOOL C7zClient::OpenArchive(const char* fileName, IInArchive** archive, UString& password, BOOL quiet /* = FALSE*/,
                            BOOL freshPassword /* = FALSE*/)
{
    OpenedName.Empty();
    OpenedFormat = SALARC_FORMAT_UNKNOWN;
    OpenAskedPassword = FALSE;
    if (password.IsEmpty())
        WipeUString(PasswordOther); // no session password: no other form of it either

    CRetryableInFileStream* fileSpec = new CRetryableInFileStream(NULL);
    CMyComPtr<IInStream> file = fileSpec;

    if (!fileSpec->Open(fileName))
        return Error(IDS_CANT_OPEN_ARCHIVE, quiet, fileName);

    // feature 087: the handler comes from the file's signature (7z, RAR 1.5-4,
    // RAR5); the extension only decided that the plugin was asked. A file whose
    // signature is none of them is reported as an unsupported archive.
    BYTE head[8] = {0};
    UInt32 headLen = 0;
    if (file->Read(head, sizeof(head), &headLen) != S_OK || file->Seek(0, STREAM_SEEK_SET, NULL) != S_OK)
        return Error(IDS_CANT_READ_ARCHIVE, quiet);
    int format = SalArcDetectFormat(head, (int)headLen);
    if (format == SALARC_FORMAT_UNKNOWN)
        return Error(IDS_UNSUPPORTED_ARCHIVE, quiet, fileName);
    OpenedVolumes.Clear();

    CMyComPtr<IInArchive> a;
    if (!CreateObject(&IID_IInArchive, (void**)&a, format))
        return FALSE;

    CArchiveOpenCallbackImp* openCallbackSpec = new CArchiveOpenCallbackImp(password, fileName, &OpenedVolumes);
    CMyComPtr<IArchiveOpenCallback> openCallback(openCallbackSpec);

    HRESULT ret = a->Open(file, 0, openCallback);
    OpenAskedPassword = openCallbackSpec->PasswordAsked;
    if (E_ABORT == ret)
    {
        // E_ABORT returned on Canceled Password dialog
        return FALSE;
    }
    // feature 093 (contract P1): encrypted headers did not open with a password
    // typed for this operation - before the user is told, the form a version up
    // to 0.1.8 derived from the same text is tried, once and silently. Not for
    // a remembered password (it was checked when it was typed) and not for RAR.
    if (S_OK != ret && format == SALARC_FORMAT_7Z && openCallbackSpec->PasswordAsked &&
        (openCallbackSpec->PasswordTyped || freshPassword) && SalArcPwdHasLegacy(password.Ptr()))
    {
        WCHAR legacyBuf[SALARCPWD_OLD_BUFFER];
        UString legacy;
        if (SalArcPwdLegacy(password.Ptr(), legacyBuf, SALARCPWD_OLD_BUFFER))
            legacy = legacyBuf;
        SecureZeroMemory(legacyBuf, sizeof(legacyBuf));
        CMyComPtr<IInArchive> a2;
        if (!legacy.IsEmpty() && file->Seek(0, STREAM_SEEK_SET, NULL) == S_OK &&
            CreateObject(&IID_IInArchive, (void**)&a2, format, TRUE))
        {
            OpenedVolumes.Clear();
            CArchiveOpenCallbackImp* spec2 = new CArchiveOpenCallbackImp(legacy, fileName, &OpenedVolumes);
            CMyComPtr<IArchiveOpenCallback> openCallback2(spec2);
            if (a2->Open(file, 0, openCallback2) == S_OK)
            {
                PasswordOther = password; // the typed text: tried per item when unpacking
                WipeUString(password);
                password = legacy; // the preferred form for this archive
                a = a2;
                ret = S_OK;
            }
        }
        WipeUString(legacy);
    }
    else if (S_OK == ret && format == SALARC_FORMAT_7Z && openCallbackSpec->PasswordAsked &&
             (openCallbackSpec->PasswordTyped || freshPassword))
    {
        // the typed text opened the headers; an item an older version added may
        // still need the legacy form
        WCHAR legacyBuf[SALARCPWD_OLD_BUFFER];
        WipeUString(PasswordOther);
        if (SalArcPwdHasLegacy(password.Ptr()) && SalArcPwdLegacy(password.Ptr(), legacyBuf, SALARCPWD_OLD_BUFFER))
            PasswordOther = legacyBuf;
        SecureZeroMemory(legacyBuf, sizeof(legacyBuf));
    }
    if (S_OK != ret)
    {
        WipeUString(PasswordOther);
        BOOL hadPassword = !password.IsEmpty();
        // feature 087: forget a password the archive did not open with, so that
        // the next attempt asks again instead of failing with the same one
        WipeUString(password);
        return Error(hadPassword ? IDS_CANT_OPEN_ARCHIVE_PWD : IDS_UNSUPPORTED_ARCHIVE, quiet, fileName);
    }

    *archive = a.Detach();
    OpenedName = fileName;
    OpenedFormat = format;

    return TRUE;
}

BOOL C7zClient::ListArchive(const char* fileName, CSalamanderDirectoryAbstract* dir, CPluginDataInterface*& pluginData, UString& password)
{
    CMyComPtr<IInArchive> inArchive;

    if (!OpenArchive(fileName, &inArchive, password))
        return FALSE;

    UINT32 numItems = 0;
    inArchive->GetNumberOfItems(&numItems);
    UINT32 i;
    ListingIncomplete = FALSE;
    BOOL reportTooLongPathErr = TRUE;
    // Get the path-less archive file name
    LPCTSTR archiveName = _tcsrchr(fileName, '\\');
    if (archiveName)
        archiveName++;
    else
        archiveName = fileName;
    // feature 252: built case-sensitively - folders "D" and "d" stay two folders; the flag is
    // kept only when some folder holds names that differ only in case ("a.txt" / "A.txt"),
    // otherwise the listing is exactly the case-insensitive one it always was
    if (dir != NULL)
        dir->SetFlags(SALDIRFLAG_CASESENSITIVE);
    for (i = 0; i < numItems; i++)
    {
        if (!AddFileDir(inArchive, i, dir, pluginData, &reportTooLongPathErr, archiveName))
            break; // feature 528: low memory, told once (it was a box per item)
    }
    if (dir != NULL && !SalDirTreeHasCaseTwins(dir))
        dir->SetFlags(0);

    return TRUE;
}

BOOL C7zClient::FillItemData(IInArchive* archive, UINT32 index, C7zClient::CItemData* itemData)
{
    NWindows::NCOM::CPropVariant propVariant;

    // index in the archive
    itemData->Idx = index;

    // whether the file is password protected
    if (archive->GetProperty(index, kpidEncrypted, &propVariant) != S_OK)
        itemData->Encrypted = FALSE;
    else if (propVariant.vt != VT_BOOL)
        itemData->Encrypted = FALSE;
    else
        itemData->Encrypted = VARIANT_BOOLToBool(propVariant.boolVal);

    // size of the compressed file
    if (archive->GetProperty(index, kpidPackSize, &propVariant) != S_OK)
        itemData->PackedSize = 0;
    else if (propVariant.vt == VT_EMPTY)
        itemData->PackedSize = 0;
    else
        ConvertPropVariantToUInt64(propVariant, itemData->PackedSize);

    // method (shown in a panel column -> must be UTF-8)
    if (archive->GetProperty(index, kpidMethod, &propVariant) != S_OK)
        itemData->SetMethod("Unknown");
    else if (propVariant.vt == VT_EMPTY)
        itemData->SetMethod("None");
    else
        itemData->SetMethod(UStringToU8(propVariant.bstrVal));

    /*  // 06F10701 is the ID for 7zAES, i.e. encryption
//  if (strstr(itemData->Method, "06F10701") != NULL)
  if (strstr(itemData->Method, "7zAES") != NULL)
    itemData->Encrypted = TRUE;
  else
    itemData->Encrypted = FALSE;*/

    return TRUE;
}

BOOL C7zClient::AddFileDir(IInArchive* archive, UINT32 idx,
                           CSalamanderDirectoryAbstract* dir, CPluginDataInterface*& pluginData,
                           BOOL* reportTooLongPathErr, const char* archiveName)
{
    NWindows::NCOM::CPropVariant propVariant;

    // feature 087: an NTFS alternate data stream stored as an item (RAR5, 7z)
    // is metadata of another item, never a file of its own - not listed, so it
    // can never be extracted (contracts/plugin-engine.md P6)
    if (archive->GetProperty(idx, kpidIsAltStream, &propVariant) == S_OK &&
        propVariant.vt == VT_BOOL && VARIANT_BOOLToBool(propVariant.boolVal))
        return TRUE;
    propVariant.Clear();

    // path (7za keeps it in UTF-16, the panel/interface wants UTF-8)
    archive->GetProperty(idx, kpidPath, &propVariant);
    AString path = UStringToU8(propVariant.vt == VT_BSTR ? propVariant.bstrVal : L"");

    BOOL ret = TRUE; // feature 528: FALSE = low memory
    LPTSTR p = NULL;
    C7zClient::CItemData* itemData = NULL;
    CFileData fd;
    fd.Name = NULL; // feature 528: owned here (with 'itemData') until the listing takes the item

    if (path.IsEmpty())
    {
        // kpidPath is empty -> take the archive name w/o the last extension
        assert(!idx);
        path = archiveName;
        int dot = path.ReverseFind('.');
        if (dot >= 0)
        {
            path.Delete(dot, path.Len() - dot);
        }
    }

    // feature 087: the name the panel shows - and that extraction later joins
    // to the target folder - is cleaned: no "..", no drive/UNC/absolute
    // prefix, no ':' (streams), no characters or device names Windows forbids
    // (contracts/item-names.md). Before 087 a crafted archive could write
    // outside the target folder or into an alternate data stream.
    {
        int cleanSize = path.Len() * 2 + 8; // '_' per component at most, plus "_" and NUL
        char* clean = (char*)malloc(cleanSize);
        if (clean == NULL)
        {
            Error(IDS_INSUFFICIENT_MEMORY);
            ListingIncomplete = TRUE; // feature 528
            return FALSE;
        }
        SalArcCleanItemPath(path, clean, cleanSize);
        path = clean;
        free(clean);
    }
    try
    {
        p = new TCHAR[path.Len() + 2]; // lengthof('\\' + '\0') == 2
        // The typecast to LPCTSTR tells the compiler to call operator const T*() on the returned AString object
        _stprintf(p, "\\%s", (LPCTSTR)path);

        // name
        LPTSTR fileName = _tcsrchr(p, '\\');
        if (fileName != NULL)
        {
            *fileName = '\0';
            fileName++;
        }
        LPTSTR filePath = p;

        fd.Name = SalamanderGeneral->DupStr(fileName);
        if (fd.Name == NULL)
            throw std::bad_alloc();

        fd.NameLen = (unsigned)_tcslen(fd.Name); // 087: the 26.03 headers no longer silence C4267
        LPTSTR s = _tcsrchr(fd.Name, '.');
        if (s != NULL)
            fd.Ext = s + 1; // ".cvspass" is treated as an extension on Windows ...
        else
            fd.Ext = fd.Name + fd.NameLen;

        itemData = new C7zClient::CItemData;
        if (!FillItemData(archive, idx, itemData))
            throw std::bad_alloc();
        fd.PluginData = (DWORD_PTR)itemData;

        // Modification Time
        archive->GetProperty(idx, kpidMTime, &propVariant);
        fd.LastWrite = propVariant.filetime;

        fd.DosName = NULL;

        // attributes
        archive->GetProperty(idx, kpidAttrib, &propVariant);
        fd.IsLink = 0;
        fd.Attr = propVariant.ulVal;

        if (fd.Attr & FILE_ATTRIBUTE_UNIX_EXTENSION)
        {
            unsigned short mode = fd.Attr >> 16; // stat.st_mode

            if (S_ISLNK(mode))
            {
                fd.IsLink = TRUE;
            }
            fd.Attr &= 0xFFFF; // Get rid of st_mode
        }

        if (itemData->Encrypted)
            fd.Attr |= FILE_ATTRIBUTE_ENCRYPTED;

        fd.Hidden = (fd.Attr & FILE_ATTRIBUTE_HIDDEN) ? 1 : 0;
        fd.IsOffline = 0;

        // is dir
        archive->GetProperty(idx, kpidIsDir, &propVariant);
        if (VARIANT_BOOLToBool(propVariant.boolVal))
        {
            fd.Size = CQuadWord(0, 0);
            fd.Attr |= FILE_ATTRIBUTE_DIRECTORY;
            fd.IsLink = 0;

            if (!SortByExtDirsAsFiles)
                fd.Ext = fd.Name + fd.NameLen; // directories have no extension

            if (dir && !dir->AddDir(filePath, fd, pluginData))
            {
                DWORD err = GetLastError(); // feature 528 (interface 113): why the listing refused the item
                if (err != ERROR_FILENAME_EXCED_RANGE)
                    throw std::bad_alloc();
                throw (int)IDS_ERRADDDIR_TOOLONG; // too long or too deep: left out, the rest is listed
            }
        }
        else
        {
            // file length
            archive->GetProperty(idx, kpidSize, &propVariant);
            ::ConvertPropVariantToUInt64(propVariant, fd.Size.Value);
            // Which is better? Checking *.lnk/pif/url extensions, Unix flags, or both? We do both.
            fd.IsLink |= SalamanderGeneral->IsFileLink(fd.Ext);

            // file
            if (dir && !dir->AddFile(filePath, fd, pluginData))
            {
                DWORD err = GetLastError(); // feature 528: as above
                if (err != ERROR_FILENAME_EXCED_RANGE)
                    throw std::bad_alloc();
                throw (int)IDS_ERRADDFILE_TOOLONG;
            }
        }
        fd.Name = NULL; // the listing owns both now
        itemData = NULL;
    }
    catch (int tooLongMsg)
    {
        if (*reportTooLongPathErr)
            Error(tooLongMsg);
        *reportTooLongPathErr = FALSE; // Petr: prevent repeated too-long-path reports, there can be many
        ListingIncomplete = TRUE; // feature 087
    }
    catch (const std::bad_alloc&)
    {
        Error(IDS_INSUFFICIENT_MEMORY);
        ListingIncomplete = TRUE;
        ret = FALSE;
    }

    if (fd.Name != NULL)
        SalamanderGeneral->Free(fd.Name);
    delete itemData;
    delete[] p;

    return ret;
}

static int
compare(const void* arg1, const void* arg2)
{
    return *(UINT32*)arg1 - *(UINT32*)arg2;
}

int C7zClient::Decompress(CSalamanderForOperationsAbstract* salamander, const char* archiveName, const char* outDir,
                          TIndirectArray<CArchiveItemInfo>* itemList, UString& password, BOOL silentDelete /* = FALSE*/)
{
    CMyComPtr<IInArchive> inArchive;

    if (!OpenArchive(archiveName, &inArchive, password))
        return OPER_CANCEL;

    UINT32* fileIndex = NULL;
    int ret = OPER_OK;

    try
    {
        if (inArchive == NULL)
        { // Is this test really needed?
            Error(IDS_ERROR);
            throw OPER_CANCEL;
        }

        fileIndex = new UINT32[itemList->Count];
        if (fileIndex == NULL)
        {
            Error(IDS_INSUFFICIENT_MEMORY);
            throw OPER_CANCEL;
        }

        // create an array of indices for extraction
        int count = 0;
        ItemsToExtractMap itemsToExtract;
        int i;
        for (i = 0; i < itemList->Count; i++)
        {
            CArchiveItemInfo* aii = (*itemList)[i];
            if (aii == NULL)
                continue;
            const CFileData* fd = aii->FileData;
            if (fd == NULL)
                continue;
            CItemData* id = (CItemData*)fd->PluginData;
            if (id != NULL)
            {
                try
                {
                    itemsToExtract[id->Idx] = aii;
                    fileIndex[count++] = id->Idx;
                }
                catch (const std::bad_alloc&)
                {
                    Error(IDS_INSUFFICIENT_MEMORY);
                    throw OPER_CANCEL;
                }
            }
            else
                TRACE_I("C7zClient::Decompress(): PluginData == NULL (this should not happen!)");
        }

        // setup callback
        CExtractCallbackImp* extractCallbackSpec = new CExtractCallbackImp(salamander->ProgressGetHWND(), password, itemsToExtract /*, fileIndex, count*/);
        if (extractCallbackSpec == NULL)
        {
            Error(IDS_INSUFFICIENT_MEMORY);
            return OPER_CANCEL;
        }
        CMyComPtr<IArchiveExtractCallback> extractCallback(extractCallbackSpec);

        FILETIME ft;
        extractCallbackSpec->Init(inArchive, outDir /*,&archiveItems*/, ft, 0, silentDelete);
        extractCallbackSpec->FormChooser = this;               // feature 093
        extractCallbackSpec->OtherPassword = &PasswordOther;   // feature 093
        qsort(fileIndex, count, sizeof(fileIndex[0]), compare);

        // start extraction in a thread
        // this craziness is here because 7za.dll is multi-threaded and could not display our message boxes
        CDecompressParamObject dpo;
        dpo.Archive = inArchive;
        dpo.FileIndex = fileIndex;
        dpo.Count = count;
        dpo.Test = FALSE;
        dpo.Callback = extractCallback;

        HRESULT result = DoDecompress(salamander, &dpo);

        // feature 093 (contract P1): items the preferred form of the password did
        // not open are tried once with the other form - the same extraction over
        // exactly those items, the same callback (its overwrite answers and
        // counters go on). Not after a cancel or an error of the first pass.
        if (result == S_OK && extractCallbackSpec->BeginRetryPass())
        {
            dpo.FileIndex = extractCallbackSpec->RetryIndices();
            dpo.Count = extractCallbackSpec->RetryCount();
            result = DoDecompress(salamander, &dpo);
            // a damaged item that only the first form could partly decode: once
            // more with that form, through the ordinary keep-or-delete path
            if (result == S_OK && extractCallbackSpec->BeginRedoPass())
            {
                dpo.FileIndex = extractCallbackSpec->RedoIndices();
                dpo.Count = extractCallbackSpec->RedoCount();
                result = DoDecompress(salamander, &dpo);
            }
            extractCallbackSpec->EndRetryPass();
        }

        // feature 087: a per-item error (wrong password, data or CRC error) is a
        // failed extraction even when Extract() itself returns S_OK - which the
        // 26.03 engine does (the 16.04 engine's local "JRY FIX" made Extract()
        // return the error instead). Without this, "unpack and delete" could
        // delete the archive after a failed item. Same rule as TestArchive. A skipped
        // link entry (P6b) is not unpacked either, so it makes the result incomplete
        // too; the callers report success only for OPER_OK.
        ret = (result == E_ABORT) ? OPER_CANCEL
                                  : ((result == S_OK && extractCallbackSpec->NumErrors == 0 &&
                                      extractCallbackSpec->LinksSkipped == 0)
                                         ? OPER_OK
                                         : OPER_CONTINUE);

        // check the thread's return code
        if (ret == OPER_CANCEL)
            extractCallbackSpec->Cleanup();

        // feature 087: after an error in an operation that used a password, the
        // remembered password is forgotten - it may be the wrong one (7z reports a
        // wrong password as a plain data error), and without this every later
        // operation in the archive would fail the same way without asking
        if (extractCallbackSpec->NumErrors > 0 && !password.IsEmpty())
            WipeUString(password);
        if (password.IsEmpty())
            WipeUString(PasswordOther); // feature 093

        // feature 087: tell the user that link entries were left out (P6b)
        if (ret != OPER_CANCEL && extractCallbackSpec->LinksSkipped > 0)
        {
            // a count after a colon, not a plural form: the text is machine-translated
            char msg[1024];
            _snprintf_s(msg, _TRUNCATE, LoadStrU8(IDS_LINKS_SKIPPED), extractCallbackSpec->LinksSkipped);
            SalamanderGeneral->SalMessageBox(SalamanderGeneral->GetMsgBoxParent(), msg, LoadStrU8(IDS_PLUGINNAME),
                                             MB_OK | MB_ICONINFORMATION);
        }
    }
    catch (int e)
    {
        ret = e;
    }

    delete[] fileIndex;

    return ret;
} /* C7zClient::Decompress */

int C7zClient::TestArchive(CSalamanderForOperationsAbstract* salamander, const char* fileName)
{
    CMyComPtr<IInArchive> inArchive;
    UString Password;

    if (!OpenArchive(fileName, &inArchive, Password, FALSE))
        return OPER_CANCEL;

    int ret = OPER_CONTINUE;

    try
    {

        // setup callback
        ItemsToExtractMap itemsToExtract; // Can stay empty because testing decompresses everything
        CExtractCallbackImp* extractCallbackSpec = new CExtractCallbackImp(salamander->ProgressGetHWND(), Password, itemsToExtract);
        if (extractCallbackSpec == NULL)
        {
            Error(IDS_INSUFFICIENT_MEMORY);
            throw OPER_CANCEL;
        }
        CMyComPtr<IArchiveExtractCallback> extractCallback(extractCallbackSpec);

        extractCallbackSpec->InitTest(inArchive);
        extractCallbackSpec->FormChooser = this;             // feature 093
        extractCallbackSpec->OtherPassword = &PasswordOther; // feature 093

        // start extraction in a thread
        // this craziness is here because 7za.dll is multi-threaded and could not display our message boxes
        CDecompressParamObject dpo;
        dpo.Archive = inArchive;
        dpo.FileIndex = NULL;
        dpo.Count = 0xFFFFFFFF /*this will extract entire archive*/;
        dpo.Test = TRUE;
        dpo.Callback = extractCallback;

        HRESULT result = DoDecompress(salamander, &dpo);

        // feature 093: the second pass with the other form, as in Decompress
        if (result == S_OK && extractCallbackSpec->BeginRetryPass())
        {
            dpo.FileIndex = extractCallbackSpec->RetryIndices();
            dpo.Count = extractCallbackSpec->RetryCount();
            result = DoDecompress(salamander, &dpo);
            // a damaged item that only the first form could partly decode: once
            // more with that form, through the ordinary keep-or-delete path
            if (result == S_OK && extractCallbackSpec->BeginRedoPass())
            {
                dpo.FileIndex = extractCallbackSpec->RedoIndices();
                dpo.Count = extractCallbackSpec->RedoCount();
                result = DoDecompress(salamander, &dpo);
            }
            extractCallbackSpec->EndRetryPass();
        }

        ret = (extractCallbackSpec->NumErrors > 0) ? OPER_CONTINUE : ((result == E_ABORT) ? OPER_CANCEL : ((result == S_OK) ? OPER_OK : OPER_CONTINUE));
    }
    catch (BOOL e)
    {
        ret = e;
    }

    WipeUString(Password); // feature 093
    WipeUString(PasswordOther);

    return ret;
} /* C7zClient::TestArchive */

int C7zClient::GetArchiveItemList(IInArchive* archive, TIndirectArray<CArchiveItem>** archiveItems, UINT32* numItems)
{
    UINT32 itemCount = 0;
    archive->GetNumberOfItems(&itemCount);

    TIndirectArray<CArchiveItem>* items = new TIndirectArray<CArchiveItem>(itemCount, 20, dtDelete);
    if (items == NULL)
    {
        Error(IDS_INSUFFICIENT_MEMORY);
        return OPER_CANCEL;
    }

    int i;
    for (i = 0; i < (signed)itemCount; i++)
    {
        NWindows::NCOM::CPropVariant propVariant;
        // path
        archive->GetProperty(i, kpidPath, &propVariant);
        UString path;
        if (propVariant.vt == VT_BSTR && propVariant.bstrVal != NULL)
            path = propVariant.bstrVal;
        // feature 089: the name files are matched against when the archive is updated is the
        // name the panel shows - the cleaned one (feature 087, salarcname.h). With the stored
        // name, a file added into a folder whose name had to be cleaned ("a:b" shown as "a_b")
        // found no match and became a second item. Items that stay are copied by index and
        // deleting matches by index, so only the matching uses this name.
        bool nameIsStoredName = true;
        if (!path.IsEmpty()) // an empty path (a nameless stream) is left alone, as in the listing
        {
            AString raw = UStringToU8(path);
            int cleanSize = (int)raw.Len() * 2 + 8;
            char* clean = (char*)malloc(cleanSize);
            if (clean != NULL)
            {
                if (SalArcCleanItemPath(raw, clean, cleanSize) && strcmp(clean, raw) != 0)
                {
                    path = U8ToUString(clean);
                    nameIsStoredName = false;
                }
                free(clean);
            }
        }

        // Modification Time
        archive->GetProperty(i, kpidMTime, &propVariant);
        FILETIME lastWrite = propVariant.filetime;

        // attributes
        archive->GetProperty(i, kpidAttrib, &propVariant);
        DWORD attr = propVariant.ulVal;

        // is dir
        archive->GetProperty(i, kpidIsDir, &propVariant);
        bool isDir = VARIANT_BOOLToBool(propVariant.boolVal);

        archive->GetProperty(i, kpidSize, &propVariant);
        UINT64 size;
        ::ConvertPropVariantToUInt64(propVariant, size);

        CArchiveItem* ai = new CArchiveItem(i, path, size, attr, lastWrite, isDir, nameIsStoredName);
        if (ai == NULL)
        {
            Error(IDS_INSUFFICIENT_MEMORY);
            return OPER_CANCEL;
        }
        items->Add(ai);
    }

    *numItems = itemCount;
    *archiveItems = items;

    return OPER_OK;
} /* C7zClient::GetArchiveItemList */

//
// archiveItems - items in the archive
// deleteItems - items that will be removed from the archive
// updateList - the resulting list of items that will remain in the archive
//
int C7zClient::DeleteMakeUpdateList(TIndirectArray<CArchiveItem>* archiveItems, TIndirectArray<CArchiveItemInfo>* deleteList,
                                    TIndirectArray<CUpdateInfo>* updateList)
{
    // produce updateList from archiveItems and deleteList, which is the list of items that will remain in the archive
    int archIdx;
    for (archIdx = 0; archIdx < archiveItems->Count; archIdx++)
    {
        // obtain the index of an item in the archive
        int archItemIdx = (*archiveItems)[archIdx]->Idx;
        bool bToBeDeleted = false;

        int delIdx;
        for (delIdx = 0; delIdx < deleteList->Count; delIdx++)
        {
            CArchiveItemInfo* aii = (*deleteList)[delIdx];
            if (aii != NULL)
            {
                const CFileData* fd = aii->FileData;
                if (fd != NULL)
                {
                    CItemData* id = (CItemData*)fd->PluginData;
                    if (id != NULL)
                    {
                        if ((UINT32)archItemIdx == id->Idx)
                        {
                            bToBeDeleted = true;
                            deleteList->Delete(delIdx);
                            break;
                        }
                    }
                }
            }
        }
        if (!bToBeDeleted)
        {
            CUpdateInfo* ui = new CUpdateInfo;
            if (ui == NULL)
            {
                Error(IDS_INSUFFICIENT_MEMORY);
                return OPER_CANCEL;
            }
            ui->ExistsInArchive = 1;
            ui->ArchiveItemIndex = archItemIdx;
            ui->ExistsOnDisk = 1;
            ui->FileItemIndex = -1;
            ui->IsAnti = false;
            ui->NewData = ui->NewProperties = false;
            ui->Replaces = false; // feature 113
            updateList->Add(ui);
        }
    }

    _ASSERTE(deleteList->Count == 0);
    return OPER_OK;
} /* C7zClient::DeleteMakeUpdateList */

// feature 528: the file to replace when the archive's name is a file symbolic link (rule of feature 399): the
// one the link leads to, UTF-8, free() it; NULL = the archive's own name
static char* ArchiveLinkTarget(const char* archiveName)
{
    char* target = NULL;
    HANDLE h = CreateFileU8(archiveName, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, OPEN_EXISTING);
    WCHAR* wName = h != INVALID_HANDLE_VALUE ? SplU8ToWExtAlloc(archiveName) : NULL;
    WCHAR* wTarget = wName != NULL ? SalReplaceTargetOfLinkW(wName, h) : NULL;
    if (wTarget != NULL)
        target = SplWToU8Alloc(wTarget);
    if (target != NULL && strlen(target) >= U8_MAX_PATH) // never cut: a longer one is not used
    {
        free(target);
        target = NULL;
    }
    free(wTarget);
    free(wName);
    if (h != INVALID_HANDLE_VALUE)
        ::CloseHandle(h);
    return target;
}

// feature 528: the complete, closed temporary file 'tmpName' takes the place of the closed archive 'target' in
// one step. The archive used to be deleted first: when the rename after it failed, the temporary file - the
// only copy left - was deleted too. FALSE = reported ('archiveName' is the name shown); '*keepTmp' = TRUE: the
// archive is gone (another program) and the temporary file must stay
static BOOL ReplaceArchive(const char* archiveName, const char* target, const char* tmpName, BOOL* keepTmp)
{
    DWORD err = ERROR_NOT_ENOUGH_MEMORY;
    CSalReplaceResult res = srrFailedKept;
    WCHAR* wTarget = SplU8ToWExtAlloc(target);
    WCHAR* wTmp = SplU8ToWExtAlloc(tmpName);
    if (wTarget != NULL && wTmp != NULL)
        res = SalReplaceWithTempW(wTarget, wTmp, TRUE, FALSE, &err);
    free(wTarget);
    free(wTmp);
    switch (res)
    {
    case srrDone:
    {
        DWORD attrs = GetFileAttributesU8(target); // the archive's old ones are kept; it was changed
        if (attrs != INVALID_FILE_ATTRIBUTES)
            SetFileAttributesU8(target, attrs | FILE_ATTRIBUTE_ARCHIVE);
        return TRUE;
    }

    case srrLeftAtTemp:
        *keepTmp = TRUE;
        SysError(IDS_CANT_MOVE_TMPARCHIVE, err, FALSE, tmpName);
        return FALSE;

    case srrFailedBothGone:
        SysError(IDS_CANT_MOVE_TMPARCHIVE, err, FALSE, tmpName);
        return FALSE;

    default: // the archive is as it was
        Error(IDS_CANT_UPDATE_ARCHIVE, FALSE, archiveName);
        return FALSE;
    }
}

int C7zClient::Delete(CSalamanderForOperationsAbstract* salamander, const char* archiveName,
                      TIndirectArray<CArchiveItemInfo>* deleteList, bool passwordIsDefined, UString& password)
{
    DWORD err;

    // UTF-8 long paths do not fit into MAX_PATH -> keep both buffers on the heap
    char* tmpName = (char*)malloc(U8_MAX_PATH);
    char* srcPath = (char*)malloc(U8_MAX_PATH);
    if (tmpName == NULL || srcPath == NULL)
    {
        free(tmpName);
        free(srcPath);
        Error(IDS_INSUFFICIENT_MEMORY);
        return OPER_CANCEL;
    }

    char* linkTarget = ArchiveLinkTarget(archiveName); // the temporary file belongs next to the real archive
    BOOL keepTmp = FALSE;
    strcpy(srcPath, linkTarget != NULL ? linkTarget : archiveName);
    char* rbackslash = strrchr(srcPath, '\\');
    if (rbackslash != NULL)
        *rbackslash = '\0';

    if (!SalamanderGeneral->SalGetTempFileName(srcPath, "sal", tmpName, TRUE, &err))
    {
        free(linkTarget);
        free(tmpName);
        free(srcPath);
        SysError(IDS_CANT_CREATE_TMPFILE, err, FALSE);
        return OPER_CANCEL;
    }
    //  TRACE_I("TempName: " << tmpName);

    CMyComPtr<IInArchive> inArchive;

    if (!OpenArchive(archiveName, &inArchive, password))
    {
        DeleteFileU8(tmpName); // feature 528: it was left behind
        free(linkTarget);
        free(tmpName);
        free(srcPath);
        return OPER_CANCEL;
    }

    int ret = OPER_CANCEL;
    TIndirectArray<CArchiveItem>* archiveItems = NULL;

    try
    {
        //    HRESULT result;
        IOutArchive* outArchive;

        CMyComPtr<IInArchive> archive2 = inArchive;
        if (archive2.QueryInterface(IID_IOutArchive, &outArchive) != S_OK)
        {
            Error(IDS_UPDATE_NOT_SUPPORTED);
            throw OPER_CANCEL;
        }

        //
        CRetryableOutFileStream* outStreamSpec = new CRetryableOutFileStream(salamander->ProgressGetHWND());
        if (outStreamSpec == NULL)
        {
            Error(IDS_INSUFFICIENT_MEMORY);
            throw OPER_CANCEL;
        }
        CMyComPtr<IOutStream> outStream(outStreamSpec);

        if (!outStreamSpec->Open(tmpName, OPEN_EXISTING))
        {
            Error(IDS_CANT_CREATE_ARCHIVE);
            throw OPER_CANCEL;
        }

        // list the archive contents
        UINT32 numItems = 0;
        if (GetArchiveItemList(inArchive, &archiveItems, &numItems) == OPER_CANCEL)
            throw OPER_CANCEL;

        TIndirectArray<CUpdateInfo> updateList(numItems, 20, dtDelete);
        if (DeleteMakeUpdateList(archiveItems, deleteList, &updateList) == OPER_CANCEL)
            throw OPER_CANCEL;

        CArchiveUpdateCallback* updateCallbackSpec = new CArchiveUpdateCallback(salamander->ProgressGetHWND());
        if (updateCallbackSpec == NULL)
        {
            Error(IDS_INSUFFICIENT_MEMORY);
            throw OPER_CANCEL;
        }
        CMyComPtr<IArchiveUpdateCallback> updateCallback(updateCallbackSpec);

        //    updateCallbackSpec->Init(NULL, archiveItems, &updateList, passwordIsDefined, password);
        updateCallbackSpec->FileItems = NULL;
        updateCallbackSpec->ArchiveItems = archiveItems;
        updateCallbackSpec->UpdateList = &updateList;

        updateCallbackSpec->PasswordIsDefined = passwordIsDefined;
        updateCallbackSpec->Password = password;
        updateCallbackSpec->AskPassword = passwordIsDefined;

        // TODO: what about delete? Can the compression parameters be loaded, and do they need to be set at all?
        //    SetCompressionParams(outArchive, compr);

        // start update in a thread
        // this craziness is here because 7za.dll is multi-threaded and could not display our message boxes
        CUpdateParamObject upo;
        upo.Archive = outArchive;
        upo.Stream = outStream;
        upo.Count = updateList.Count;
        upo.Callback = updateCallback;

        HRESULT result = DoUpdate(salamander, &upo);

        ret = (result == E_ABORT) ? OPER_CANCEL : ((result == S_OK) ? OPER_OK : OPER_CONTINUE);

        outArchive->Release();
        outStream.Release();

        //    if (result == E_ABORT) throw OPER_CANCEL;
        if (ret == S_OK)
        {
            // close the open archive
            inArchive->Close();
            // the tmp file takes its place
            if (!ReplaceArchive(archiveName, linkTarget != NULL ? linkTarget : archiveName, tmpName, &keepTmp))
                throw OPER_CANCEL;
        }
        else
        {
            if (ret == OPER_CANCEL)
                throw OPER_CANCEL;

            NWindows::NCOM::CPropVariant propVariant;
            inArchive->GetArchiveProperty(kpidSolid, &propVariant);
            // report the error and make it clear it is not our fault
            Error(VARIANT_BOOLToBool(propVariant.boolVal) ? IDS_7Z_SOLID_DELETE_UNSUP : IDS_7Z_UPDATE_ERROR);
            /*
      // delete the temp file
      if (!::DeleteFile(tmpName))
      {
        DWORD err = ::GetLastError();
        // report the error
        SysError(IDS_CANT_DELETE_TMPARCHIVE, err, FALSE, tmpName);
        throw OPER_CANCEL;
      }
*/
        }

        //    ret = (result == S_OK) ? OPER_OK : OPER_CONTINUE;
    }
    catch (int e)
    {
        ret = e;
    }

    delete archiveItems;
    if (!keepTmp)
        DeleteFileU8(tmpName);

    free(linkTarget);
    free(tmpName);
    free(srcPath);

    return ret;
} /* C7zClient::Delete */

struct CSortItem
{
    const UString* String;
    int Index;
};

static int __cdecl CompareStrings(const void* a1, const void* a2)
{
    const UString& s1 = *((CSortItem*)a1)->String;
    const UString& s2 = *((CSortItem*)a2)->String;
    return MyStringCompareNoCase(s1, s2);
}

static void
IndirectSort(UStringVector& strings, CIntVector& indexes)
{
    indexes.Clear();
    if (strings.IsEmpty())
        return;
    int numItems = strings.Size();
    //CPointerVector pointers;
    //pointers.Reserve(numItems);
    indexes.Reserve(numItems);
    TDirectArray<CSortItem> pointers(numItems, 1);
    int i;
    for (i = 0; i < numItems; i++)
    {
        CSortItem si;
        si.String = &strings[i];
        si.Index = i;
        pointers.Add(si);
    }
    qsort(&pointers[0], numItems, sizeof(CSortItem), CompareStrings);
    for (i = 0; i < numItems; i++)
    {
        indexes.Add(pointers[i].Index);
    }
}

// replaces: feature 113 - the file replaces an archived item (CUpdateInfo::Replaces)
static int
AddFileUpdateInfo(TIndirectArray<CUpdateInfo>* updateList, int fileIdx, bool replaces = false)
{
    CUpdateInfo* ui = new CUpdateInfo;
    if (ui == NULL)
    {
        Error(IDS_INSUFFICIENT_MEMORY);
        return OPER_CANCEL;
    }

    ui->NewData = true;
    ui->NewProperties = true;
    ui->ExistsInArchive = false;
    ui->FileItemIndex = fileIdx;
    ui->ExistsOnDisk = true;
    ui->IsAnti = false;
    ui->ExistsInArchive = false;
    ui->Replaces = replaces;
    updateList->Add(ui);

    return OPER_OK;
}

static int
AddArchiveUpdateInfo(TIndirectArray<CUpdateInfo>* updateList, int archiveIdx)
{
    CUpdateInfo* ui = new CUpdateInfo;
    if (ui == NULL)
    {
        Error(IDS_INSUFFICIENT_MEMORY);
        return OPER_CANCEL;
    }
    ui->ExistsInArchive = true;
    ui->ArchiveItemIndex = archiveIdx;
    ui->ExistsOnDisk = true;
    ui->FileItemIndex = -1;
    ui->IsAnti = false;
    ui->NewData = ui->NewProperties = false;
    ui->Replaces = false; // feature 113
    updateList->Add(ui);

    return OPER_OK;
}

int C7zClient::UpdateMakeUpdateList(TIndirectArray<CFileItem>* fileList, TIndirectArray<CArchiveItem>* archiveItems,
                                    TIndirectArray<CUpdateInfo>* updateList)
{
    int i;

    // variables for the overwrite dialog
    BOOL overwriteSilent = FALSE;
    enum EOperationMode
    {
        Ask,
        Overwrite,
        Skip
    } overwriteMode = Ask;

    // logically sort fileList
    CIntVector fileIndexes;
    UStringVector fileNames;
    int fileItemCount = fileList->Count;
    for (i = 0; i < fileItemCount; i++)
        fileNames.Add((*fileList)[i]->Name);
    IndirectSort(fileNames, fileIndexes);

    // logically sort archiveList
    CIntVector archiveIndexes;
    UStringVector archiveNames;
    int archiveItemCount = archiveItems->Count;
    for (i = 0; i < archiveItemCount; i++)
        archiveNames.Add((*archiveItems)[i]->Name);
    IndirectSort(archiveNames, archiveIndexes);

    int fileIterIndex = 0;
    int archiveIterIndex = 0;
    while (fileIterIndex < fileItemCount && archiveIterIndex < archiveItemCount)
    {
        int fileIdx = fileIndexes[fileIterIndex];
        int archiveIdx = archiveIndexes[archiveIterIndex];

        CFileItem* fi = (*fileList)[fileIdx];
        const CArchiveItem* ai = (*archiveItems)[archiveIdx];
        int cmpRes = MyStringCompareNoCase(fi->Name, ai->Name);

        if (cmpRes < 0)
        {
            if (AddFileUpdateInfo(updateList, fileIdx) == OPER_CANCEL)
                return OPER_CANCEL;
            fileIterIndex++;
        }
        else if (cmpRes > 0)
        {
            if (AddArchiveUpdateInfo(updateList, archiveIdx) == OPER_CANCEL)
                return OPER_CANCEL;
            archiveIterIndex++;
        }
        else // cmpRes == 0
        {
            // feature 089: since the archive side uses cleaned names, several items can share
            // one name ("a:b.txt" and "a_b.txt" are both "a_b.txt"; names differing only in case
            // always could). The file replaces the item that is really stored under that name
            // when there is one, else the first; the others stay in the archive.
            int runEnd = archiveIterIndex + 1;
            while (runEnd < archiveItemCount &&
                   MyStringCompareNoCase(fi->Name, (*archiveItems)[archiveIndexes[runEnd]]->Name) == 0)
                runEnd++;
            int target = archiveIterIndex;
            int k;
            for (k = archiveIterIndex; k < runEnd; k++)
            {
                if ((*archiveItems)[archiveIndexes[k]]->NameIsStoredName)
                {
                    target = k;
                    break;
                }
            }
            for (k = archiveIterIndex; k < runEnd; k++)
            {
                if (k != target && AddArchiveUpdateInfo(updateList, archiveIndexes[k]) == OPER_CANCEL)
                    return OPER_CANCEL;
            }
            archiveIdx = archiveIndexes[target];
            ai = (*archiveItems)[archiveIdx];

            if (ai->IsDir)
            {
                // feature 089: the archive's directory item stays. Until now neither side was
                // put on the list, so adding a folder that already existed dropped its item
                // (an empty folder vanished, its time and attributes were lost), and a FILE
                // added under the name of a stored folder removed the folder item.
                if (AddArchiveUpdateInfo(updateList, archiveIdx) == OPER_CANCEL)
                    return OPER_CANCEL;
                if (!fi->IsDir)
                    fi->CanDelete = FALSE; // not packed: the name belongs to a folder
            }
            else
            {
                // overwriting only matters for files
                EOperationMode mode = overwriteMode;

                if (mode == Ask)
                {
                    char fifd[1024], aifd[1024];
                    GetInfo(fifd, &fi->LastWriteTime, fi->Size);
                    GetInfo(aifd, &ai->LastWrite, ai->Size);

                    // Salamander's overwrite dialog expects UTF-8 names
                    int userAct = SalamanderGeneral->DialogOverwrite(SalamanderGeneral->GetMsgBoxParent(), BUTTONS_YESALLSKIPCANCEL,
                                                                     UStringToU8(ai->Name), aifd, UStringToU8(fi->FullPath), fifd);

                    switch (userAct)
                    {
                    case DIALOG_YES:
                        mode = Overwrite;
                        break;
                    case DIALOG_ALL:
                        mode = Overwrite;
                        overwriteSilent = TRUE;
                        break;
                    case DIALOG_SKIP:
                        mode = Skip;
                        break;
                    case DIALOG_SKIPALL:
                        mode = Skip;
                        overwriteSilent = TRUE;
                        break;
                    case DIALOG_CANCEL:
                        return OPER_CANCEL;
                    }

                    if (overwriteSilent)
                        overwriteMode = mode;
                }

                switch (mode)
                {
                case Overwrite:
                    // feature 113: the archived item is left off the list - its file must be stored
                    if (AddFileUpdateInfo(updateList, fileIdx, true) == OPER_CANCEL)
                        return OPER_CANCEL;
                    fi->CanDelete = TRUE;
                    break;

                case Skip:
                    if (AddArchiveUpdateInfo(updateList, archiveIdx) == OPER_CANCEL)
                        return OPER_CANCEL;
                    fi->CanDelete = FALSE;
                    break;
                } // switch
            }

            fileIterIndex++;
            archiveIterIndex = runEnd;
        }
    }
    // finish building the list
    for (; fileIterIndex < fileItemCount; fileIterIndex++)
    {
        if (AddFileUpdateInfo(updateList, fileIndexes[fileIterIndex]) == OPER_CANCEL)
            return OPER_CANCEL;
    }

    for (; archiveIterIndex < archiveItemCount; archiveIterIndex++)
    {
        if (AddArchiveUpdateInfo(updateList, archiveIndexes[archiveIterIndex]) == OPER_CANCEL)
            return OPER_CANCEL;
    }

    return OPER_OK;
} /* C7zClient::UpdateMakeUpdateList */

// set compression parameters according to the plugin configuration
HRESULT
C7zClient::SetCompressionParams(IOutArchive* outArchive, CCompressParams* compressParams)
{
    CMyComPtr<ISetProperties> setProperties;
    if (outArchive->QueryInterface(IID_ISetProperties, (void**)&setProperties) == S_OK)
    {
        std::vector<NWindows::NCOM::CPropVariant> values;
        CRecordVector<const wchar_t*> names;

        // compression level
        names.Add(L"x");
        values.push_back(NWindows::NCOM::CPropVariant((UINT32)compressParams->CompressLevel));

        // solid archive
        names.Add(L"s");
        values.push_back(NWindows::NCOM::CPropVariant(compressParams->SolidArchive ? L"2g" : L"off"));

        // TODO: multi volume options

        // set compression parameters only if we are really compressing
        // set them as the last step
        if (compressParams->CompressLevel != COMPRESS_LEVEL_STORE)
        {
            char dictSizeStr[32];
            NWindows::NCOM::CPropVariant prop;
            switch (compressParams->Method)
            {
            case CCompressParams::LZMA:
                // set method
                names.Add(L"0");
                values.push_back(NWindows::NCOM::CPropVariant(L"LZMA"));

                // set dictionary size
                names.Add(L"0d");
                sprintf(dictSizeStr, "%dB", compressParams->DictSize * 1024); // DictSize is in KB
                values.push_back(NWindows::NCOM::CPropVariant(GetUnicodeString(dictSizeStr).Ptr()));

                // set word size
                names.Add(L"0fb");
                prop = (UInt32)compressParams->WordSize; // 087: CPropVariant has no operator=(int)
                values.push_back(prop);
                break;

            case CCompressParams::LZMA2:
                // set method
                names.Add(L"0");
                values.push_back(NWindows::NCOM::CPropVariant(L"LZMA2"));

                // set dictionary size
                names.Add(L"0d");
                sprintf(dictSizeStr, "%dB", compressParams->DictSize * 1024); // DictSize is provided in KB
                values.push_back(NWindows::NCOM::CPropVariant(GetUnicodeString(dictSizeStr).Ptr()));

                // set word size
                names.Add(L"0fb");
                prop = (UInt32)compressParams->WordSize; // 087: CPropVariant has no operator=(int)
                values.push_back(prop);
                break;

            case CCompressParams::PPMd:
                // set method
                names.Add(L"0");
                values.push_back(NWindows::NCOM::CPropVariant(L"PPMd"));

                // set dictionary size
                names.Add(L"0mem");
                sprintf(dictSizeStr, "%dB", compressParams->DictSize * 1024); // DictSize is provided in KB
                values.push_back(NWindows::NCOM::CPropVariant(GetUnicodeString(dictSizeStr).Ptr()));

                // set word size
                names.Add(L"0o");
                prop = (UInt32)compressParams->WordSize; // 087: CPropVariant has no operator=(int)
                values.push_back(prop);
                break;
            } // switch
        }

        RINOK(setProperties->SetProperties(&names[0], &values.front(), names.Size()));
    }

    return S_OK;
}

int C7zClient::Update(CSalamanderForOperationsAbstract* salamander, const char* archiveName,
                      const char* srcPath, BOOL isNewArchive, TIndirectArray<CFileItem>* fileList,
                      CCompressParams* compressParams, bool passwordIsDefined, UString password)
{
    CWipeOnExit wipePassword(password); // feature 093: this function's own copy, on every exit

    // UTF-8 long paths do not fit into MAX_PATH -> keep the buffer on the heap
    char* tmpName = (char*)malloc(U8_MAX_PATH);
    if (tmpName == NULL)
    {
        Error(IDS_INSUFFICIENT_MEMORY);
        return OPER_CANCEL;
    }

    // strip the filename from archiveName, leaving the target path where we will extract
    char* linkTarget = isNewArchive ? NULL : ArchiveLinkTarget(archiveName); // feature 528: as in Delete
    BOOL keepTmp = FALSE;
    strcpy(tmpName, linkTarget != NULL ? linkTarget : archiveName);
    SalamanderGeneral->CutDirectory(tmpName, NULL);
    DWORD err;
    if (!SalamanderGeneral->SalGetTempFileName(tmpName, "sal", tmpName, TRUE, &err))
    {
        free(linkTarget);
        free(tmpName);
        SysError(IDS_CANT_CREATE_TMPFILE, err, FALSE);
        return OPER_CANCEL;
    }

    TIndirectArray<CArchiveItem>* archiveItems = NULL;
    TIndirectArray<CUpdateInfo>* updateList = NULL;
    int ret = OPER_CANCEL;
    CMyComPtr<IInArchive> inArchive;

    try
    {
        CMyComPtr<IOutArchive> outArchive;
        UINT32 numItems = 0;
        if (isNewArchive)
        {
            // new
            if (!CreateObject(&IID_IOutArchive, (void**)&outArchive))
                throw OPER_CANCEL;

            // create an empty array
            archiveItems = new TIndirectArray<CArchiveItem>(1, 20, dtDelete);
            if (archiveItems == NULL)
            {
                Error(IDS_INSUFFICIENT_MEMORY);
                throw OPER_CANCEL;
            }
        }
        else
        {
            // adding items to an existing archive
            if (!OpenArchive(archiveName, &inArchive, password, FALSE, passwordIsDefined))
                throw OPER_CANCEL;

            // feature 093 (contract P1): the typed password has a second form, the
            // one a version up to 0.1.8 would have encrypted with. When the
            // archive's content opens with that legacy form (and not with the
            // typed text), the new items get it too, so that one archive does not
            // hold both forms of one password. Content that opens with neither is
            // encrypted with another password: the typed text is used, as for an
            // ASCII password (a second password in an archive is legitimate).
            // An archive that already holds both forms stays mixed: the plug-in
            // cannot re-encrypt what is in it; the new items get the form of the
            // first block that answers. (Encrypted headers: OpenArchive decided.)
            if (passwordIsDefined && !OpenAskedPassword && SalArcPwdHasLegacy(password.Ptr()))
            {
                UString notUsed;
                int form = ChooseForm(archiveName, password, notUsed, NULL, salamander);
                WipeUString(notUsed);
                if (form == PWDTEST_CANCEL)
                    throw OPER_CANCEL;
            }

            // update
            CMyComPtr<IInArchive> archive2 = inArchive;
            if (archive2.QueryInterface(IID_IOutArchive, &outArchive) != S_OK)
            {
                Error(IDS_UPDATE_NOT_SUPPORTED);
                throw OPER_CANCEL;
            }

            // list the archive contents
            if (GetArchiveItemList(inArchive, &archiveItems, &numItems) == OPER_CANCEL)
                throw OPER_CANCEL;
        }

        // output stream
        CRetryableOutFileStream* outStreamSpec = new CRetryableOutFileStream(salamander->ProgressGetHWND());
        if (outStreamSpec == NULL)
        {
            Error(IDS_INSUFFICIENT_MEMORY);
            throw OPER_CANCEL;
        }
        CMyComPtr<IOutStream> outStream(outStreamSpec);

        if (!outStreamSpec->Open(tmpName, OPEN_EXISTING))
        {
            Error(IDS_CANT_CREATE_ARCHIVE);
            throw OPER_CANCEL;
        }

        // size is the number of items in the archive + the number of items being added
        updateList = new TIndirectArray<CUpdateInfo>(numItems + fileList->Count, 20, dtDelete);
        if (updateList == NULL)
        {
            Error(IDS_INSUFFICIENT_MEMORY);
            throw OPER_CANCEL;
        }

        // prepare a 'batch' for processing
        if (UpdateMakeUpdateList(fileList, archiveItems, updateList) == OPER_CANCEL)
            throw OPER_CANCEL;

        // process it
        CArchiveUpdateCallback* updateCallbackSpec = new CArchiveUpdateCallback(salamander->ProgressGetHWND());
        if (updateCallbackSpec == NULL)
        {
            Error(IDS_INSUFFICIENT_MEMORY);
            throw OPER_CANCEL;
        }
        CMyComPtr<IArchiveUpdateCallback> updateCallback(updateCallbackSpec);

        //    updateCallbackSpec->Init(fileList, archiveItems, updateList, passwordIsDefined, password);
        updateCallbackSpec->FileItems = fileList;
        updateCallbackSpec->ArchiveItems = archiveItems;
        updateCallbackSpec->UpdateList = updateList;

        updateCallbackSpec->PasswordIsDefined = passwordIsDefined;
        updateCallbackSpec->Password = password;
        updateCallbackSpec->AskPassword = passwordIsDefined;

        // feature 087: the result is checked now - 0.1.8 sent the word size as VT_I4,
        // which the engine rejected, and the ignored error left the level's default
        // in effect; every value the dialog offers is accepted (probe "props")
        if (SetCompressionParams(outArchive, compressParams) != S_OK)
        {
            TRACE_E("7zip: the engine rejected the compression parameters");
            Error(IDS_ERROR);
            throw OPER_CANCEL;
        }

        // start update in a thread
        // this craziness is here because 7za.dll is multi-threaded and could not display our message boxes
        CUpdateParamObject upo;
        upo.Archive = outArchive;
        upo.Stream = outStream;
        upo.Count = updateList->Count;
        upo.Callback = updateCallback;

        HRESULT result = DoUpdate(salamander, &upo);

        ret = (result == E_ABORT) ? OPER_CANCEL : ((result == S_OK) ? OPER_OK : OPER_CONTINUE);

        outStream.Release();
        outArchive.Release();

        if (ret == OPER_OK)
        {
            // finally rename the tmp file
            if (!isNewArchive)
            {
                // close the open archive
                inArchive->Close();
                // the tmp file takes its place
                if (!ReplaceArchive(archiveName, linkTarget != NULL ? linkTarget : archiveName, tmpName, &keepTmp))
                    throw OPER_CANCEL;
            }
            else
            {
                DWORD err2;
                // rename the tmp file to the archive
                if (!SalamanderGeneral->SalMoveFile(tmpName, archiveName, &err2))
                {
                    SysError(IDS_CANT_MOVE_TMPARCHIVE, err2, FALSE, tmpName);
                    throw OPER_CANCEL;
                }
            }
        }
        else
        {
            if (ret == OPER_CANCEL)
                throw OPER_CANCEL;

            //      if (updateCallback.SystemError != 0) {
            //      }
            //      else {
            if (FAILED(result) && ((FACILITY_WIN32 << 16) == (result & 0x7FFF0000)))
            {
                // LastError encoded as HRESULT
                // Oddly, E_OUTOFMEMORY as 0x8007000EL prints as "Not enough storage is available to complete this operation"
                // even without truncating to 16 bits, while 0x80000002L prints as "Ran out of memory"
                SysError(IDS_7Z_FATAL_ERROR, (result == E_OUTOFMEMORY) ? 0x80000002L : (result & 0xFFFF), FALSE);
            }
            else
            {
                int id;

                if (inArchive)
                {
                    // Updating solid archives is supported since some 9.0x version
                    /*          NWindows::NCOM::CPropVariant propVariant;

          inArchive->GetArchiveProperty(kpidSolid, &propVariant);
          id = VARIANT_BOOLToBool(propVariant.boolVal) ? IDS_7Z_SOLID_UPDATE_UNSUP : IDS_7Z_UPDATE_UNKNOWN_ERROR;*/
                    id = IDS_7Z_UPDATE_UNKNOWN_ERROR;
                }
                else
                {
                    id = IDS_7Z_CREATE_UNKNOWN_ERROR;
                }
                Error(id, FALSE, result);
            }
            //      }
            /*
      // delete the temp file
      if (!::DeleteFile(tmpName))
      {
        SysError(IDS_CANT_DELETE_TMPARCHIVE, ::GetLastError(), FALSE, tmpName);
        throw OPER_CANCEL;
      }
*/
        }
    }
    catch (int e)
    {
        ret = e;
    }

    delete archiveItems;
    delete updateList;

    if (!keepTmp)
        DeleteFileU8(tmpName);
    free(linkTarget);
    free(tmpName);

    return ret;
} /* C7zClient::Update */
