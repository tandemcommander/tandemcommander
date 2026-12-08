// VERBATIM COPY of gccred.cpp (HEAD 25a60858) lines 26-49, 66-111, 137-138, 177-678 - extracted by sed for the R2 harness
void GcWipe(std::string& s)
{
    if (!s.empty())
        SecureZeroMemory(&s[0], s.size());
    s.clear();
}

void GcWipe(std::wstring& s)
{
    if (!s.empty())
        SecureZeroMemory(&s[0], s.size() * sizeof(WCHAR));
    s.clear();
}

void GcWipeRecords(std::vector<CSalGitCredRecord>& recs)
{
    for (CSalGitCredRecord& r : recs)
    {
        GcWipe(r.Secret);
        for (std::string& x : r.Extra)
            GcWipe(x);
    }
    recs.clear();
}
// the user SID of a process token (empty = unknown)
static std::vector<BYTE> GcTokenUser(HANDLE process)
{
    std::vector<BYTE> r;
    HANDLE token = NULL;
    if (!OpenProcessToken(process, TOKEN_QUERY, &token))
        return r;
    DWORD len = 0;
    GetTokenInformation(token, TokenUser, NULL, 0, &len);
    if (len > 0 && len < 4096)
    {
        std::vector<BYTE> buf(len);
        if (GetTokenInformation(token, TokenUser, buf.data(), len, &len))
        {
            PSID sid = ((TOKEN_USER*)buf.data())->User.Sid;
            if (IsValidSid(sid))
                r.assign((BYTE*)sid, (BYTE*)sid + GetLengthSid(sid));
        }
    }
    CloseHandle(token);
    return r;
}

static const std::vector<BYTE>& GcOwnSid()
{
    static std::vector<BYTE> sid = GcTokenUser(GetCurrentProcess());
    return sid;
}

// a security descriptor whose protected DACL grants 'access' to the current user only (the pipe,
// the store file - security round 1, F2 / F11); NULL when it cannot be built
static PSECURITY_DESCRIPTOR GcOwnerOnlySd(const WCHAR* access)
{
    const std::vector<BYTE>& sid = GcOwnSid();
    if (sid.empty())
        return NULL;
    LPWSTR sidText = NULL;
    if (!ConvertSidToStringSidW((PSID)sid.data(), &sidText))
        return NULL;
    std::wstring sddl = std::wstring(L"D:P(A;;") + access + L";;;" + sidText + L")";
    LocalFree(sidText);
    PSECURITY_DESCRIPTOR sd = NULL;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(), SDDL_REVISION_1, &sd, NULL))
        return NULL;
    return sd;
}
static const char GcStoreHeader[] = "TCGITCRED 1\r\n";
static const WCHAR GcStoreEntropyText[] = L"Tandem Commander Git Client credentials 1";
// the NTSTATUS behind the thread's last Win32 error (ntdll's RtlGetLastNtStatus; 0 when it is
// missing): STATUS_DELETE_PENDING tells a file being deleted by its last holder from a folder that
// refuses the create - both are ERROR_ACCESS_DENIED (refute-first round 5, S1 / N1)
static LONG GcLastNtStatus()
{
    typedef LONG(NTAPI * FRtlGetLastNtStatus)();
    static FRtlGetLastNtStatus f = (FRtlGetLastNtStatus)(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetLastNtStatus");
    return f != NULL ? f() : 0;
}

// the lock around a read - change - write: "<store>.lock" opened without sharing and deleted when
// closed. A file, not a named kernel object: every session of the account and every copy using
// this store file share it, and no other account can take it first (security round 2, S2-7 and
// review 457 #14 - the former "Local\" mutex was per session and could be created by anybody)
class CGcStoreLock
{
public:
    explicit CGcStoreLock(const std::wstring& storePath)
    {
        std::wstring lp = storePath + L".lock";
        DWORD t0 = GetTickCount();
        DWORD tGone = 0; // (fallback without the status: when an unbroken run of "access denied" with no
                         // lock file began; 0 - not in one)
        for (;;)
        {
            // (a link is opened as itself: a link someone placed there is never followed - its
            // target is never deleted at the close; security round 3, R3-5)
            File = CreateFileW(lp.c_str(), GENERIC_READ | GENERIC_WRITE | DELETE, 0, NULL, OPEN_ALWAYS,
                               FILE_ATTRIBUTE_HIDDEN | FILE_FLAG_DELETE_ON_CLOSE | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
            if (File != INVALID_HANDLE_VALUE)
            {
                BY_HANDLE_FILE_INFORMATION bi;
                if (GetFileInformationByHandle(File, &bi) &&
                    (bi.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) == 0)
                {
                    Held = true;
                    break;
                }
                CloseHandle(File); // (removes the link itself)
                File = INVALID_HANDLE_VALUE;
                Error = ERROR_ACCESS_DENIED;
                break;
            }
            DWORD e = GetLastError();
            LONG ns = e == ERROR_ACCESS_DENIED ? GcLastNtStatus() : 0;
            Error = e;
            // in use, or being deleted by its last holder: wait; anything else fails at once - also
            // "access denied" while no lock file exists: the folder refuses (read-only media), and
            // waiting 10 s at every helper call would only delay the answer (refute-first N3); a
            // directory or link of that name is never a holder (CreateFileW refuses a directory
            // before the check above: refute-first round 3, N1). The last holder's file being
            // deleted refuses the open with STATUS_DELETE_PENDING: waited for like a holder; any
            // other refusal with no lock file there is the folder's (read-only media): it fails at
            // once (refute-first rounds 4 and 5, S1 / N1 - the attribute call usually found the
            // file already gone, and a time window from the first such answer failed a waiter that
            // met a second deleting holder later). Without the status (no ntdll export): an
            // unbroken 300 ms of such answers fails
            const LONG statusDeletePending = (LONG)0xC0000056L;
            bool busy = e == ERROR_SHARING_VIOLATION || e == ERROR_LOCK_VIOLATION;
            bool gone = false;
            if (e == ERROR_ACCESS_DENIED)
            {
                DWORD at = GetFileAttributesW(lp.c_str());
                if (ns == statusDeletePending)
                    busy = true;
                else if (at != INVALID_FILE_ATTRIBUTES)
                    busy = (at & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) == 0;
                else if (ns == 0)
                {
                    gone = true;
                    DWORD now = GetTickCount();
                    if (tGone == 0)
                        tGone = now != 0 ? now : 1;
                    busy = now - tGone < 300;
                }
            }
            if (!gone)
                tGone = 0;
            if (!busy)
                break;
            if (GetTickCount() - t0 >= 10000)
            {
                Busy = true;
                break;
            }
            Sleep(15);
        }
    }
    ~CGcStoreLock()
    {
        if (File != INVALID_HANDLE_VALUE)
            CloseHandle(File);
    }
    // the reason for a caller's message: another copy holds it, or the system's own error
    std::wstring Why() const;
    bool Held = false;
    bool Busy = false; // another session held it for 10 s
    DWORD Error = 0;

private:
    HANDLE File = INVALID_HANDLE_VALUE;
};

static std::wstring GcSysError(DWORD e)
{
    WCHAR* buf = NULL;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, e, 0,
                   (LPWSTR)&buf, 0, NULL);
    std::wstring m = buf != NULL ? buf : L"";
    if (buf != NULL)
        LocalFree(buf);
    while (!m.empty() && (m.back() == L'\n' || m.back() == L'\r' || m.back() == L' ' || m.back() == L'.'))
        m.pop_back();
    return m.empty() ? GcFormat(L"error %u", e) : m;
}

std::wstring CGcStoreLock::Why() const { return Busy ? GcStr(IDS_CS_ERR_LOCK) : GcSysError(Error != 0 ? Error : ERROR_ACCESS_DENIED); }

static CGcStoreState GcStoreReadFile(const std::wstring& path, std::vector<CSalGitCredRecord>* recs, std::wstring* error,
                                     bool* damaged, DWORD* openError);

// the copies an interrupted write left beside the store ("<store>.new-<hex>"), newest first: plain
// files owned by this account (or by the Administrators group - an elevated copy of the program),
// never a link (security round 3, R3-5)
static std::vector<std::pair<FILETIME, std::wstring>> GcStoreLeftCopies(const std::wstring& path)
{
    std::vector<std::pair<FILETIME, std::wstring>> r;
    WIN32_FIND_DATAW fd;
    std::wstring dir = path.substr(0, path.find_last_of(L'\\') + 1);
    HANDLE f = FindFirstFileW((path + L".new-*").c_str(), &fd);
    if (f == INVALID_HANDLE_VALUE)
        return r;
    do
        if (!(fd.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
            r.push_back({fd.ftLastWriteTime, dir + fd.cFileName});
    while (FindNextFileW(f, &fd));
    FindClose(f);
    std::sort(r.begin(), r.end(), [](const std::pair<FILETIME, std::wstring>& a, const std::pair<FILETIME, std::wstring>& b)
              { return CompareFileTime(&a.first, &b.first) > 0; });
    return r;
}

static bool GcOwnedHere(const std::wstring& file)
{
    PSID owner = NULL;
    PSECURITY_DESCRIPTOR sd = NULL;
    if (GetNamedSecurityInfoW(file.c_str(), SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION, &owner, NULL, NULL, NULL, &sd) != ERROR_SUCCESS)
        return true; // (a file system without owners - FAT: nothing to tell; DPAPI still decides)
    bool ok = false;
    const std::vector<BYTE>& own = GcOwnSid();
    if (owner != NULL && IsValidSid(owner))
    {
        BYTE admins[SECURITY_MAX_SID_SIZE];
        DWORD n = sizeof(admins);
        ok = (!own.empty() && EqualSid(owner, (PSID)own.data())) ||
             (CreateWellKnownSid(WinBuiltinAdministratorsSid, NULL, admins, &n) && EqualSid(owner, admins));
    }
    LocalFree(sd);
    return ok;
}

// a write left its content in a copy (srrLeftAtTemp, review 457 #17; or it ended between writing
// the copy and replacing the store): every write holds the lock and writes the whole store, so a
// copy newer than the store ('storeTime'; NULL - the store is missing) is the newest content. The
// newest such copy this account can decrypt and read becomes the store. Its move failing is an
// unreadable store, never a missing one - a new store would hide the copy and a later write could
// remove it (refute-first M1); a newer copy left beside the store was otherwise kept by the next
// write and deleted by the one after it, its content never in the store (refute-first round 3 S1).
// Copies none of which can be read leave the store as it is (they are kept: nothing deletes a copy
// newer than the store). Returns gcsMissing when no copy became the store
static CGcStoreState GcStoreRecoverLocked(const std::wstring& path, std::wstring* error, const FILETIME* storeTime)
{
    for (const auto& c : GcStoreLeftCopies(path))
    {
        // (a copy as new as the store counts: FAT keeps times in 2 s steps - refute-first round 4,
        // N2; every read takes such a copy before any write, so none is ever superseded by one)
        if (storeTime != nullptr && CompareFileTime(&c.first, storeTime) < 0)
            break; // (newest first: the rest are older than the store)
        if (!GcOwnedHere(c.second))
            continue;
        std::vector<CSalGitCredRecord> probe;
        std::wstring why;
        bool damaged = false;
        DWORD openError = 0;
        CGcStoreState st = GcStoreReadFile(c.second, &probe, &why, &damaged, &openError);
        GcWipeRecords(probe);
        if (st != gcsOk)
        {
            if (damaged)
                continue;                           // (not this account's, or damaged: the next older one)
            *error = why + L" (" + c.second + L")"; // (in use: it may be the newest content)
            return gcsUnreadable;
        }
        if (storeTime == nullptr)
        {
            if (!MoveFileExW(c.second.c_str(), path.c_str(), 0)) // (never replaces)
            {
                *error = GcSysError(GetLastError()) + L" (" + c.second + L")";
                return gcsUnreadable;
            }
            return gcsOk;
        }
        // (the older store is replaced as a write replaces it - only a store that reads: one the
        // plug-in cannot read is kept as it is, and the copy is taken once Start a New Store set it
        // aside (refute-first round 4, N1); left at the copy - a scanner holding it - the store is
        // unreadable for now and the next read tries again)
        {
            std::vector<CSalGitCredRecord> cur;
            std::wstring curWhy;
            DWORD curOpen = 0;
            CGcStoreState cs = GcStoreReadFile(path, &cur, &curWhy, nullptr, &curOpen);
            GcWipeRecords(cur);
            if (cs != gcsOk)
                return gcsMissing; // (the read that follows reports the store's own state)
        }
        DWORD err = 0;
        CSalReplaceResult rr = SalReplaceWithTempW(path.c_str(), c.second.c_str(), TRUE, FALSE, &err);
        if (rr != srrDone)
        {
            *error = GcSysError(err != 0 ? err : ERROR_ACCESS_DENIED) + L" (" + c.second + L")";
            return gcsUnreadable;
        }
        return gcsOk;
    }
    return gcsMissing;
}

// '*damaged' (optional): TRUE when the file was read but is not a store this version can use (too
// large, another format, not decryptable) - FALSE for a failure to open or read it (in use, no
// access), which may pass
static CGcStoreState GcStoreReadLocked(const std::wstring& path, std::vector<CSalGitCredRecord>* recs, std::wstring* error,
                                       bool* damaged = nullptr, bool recover = true)
{
    DWORD openError = 0;
    if (recover)
    {
        // a copy newer than the store (or any, while the store is missing) is taken first
        WIN32_FILE_ATTRIBUTE_DATA a;
        bool exists = GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &a) != FALSE;
        DWORD ae = exists ? 0 : GetLastError();
        if (exists || ae == ERROR_FILE_NOT_FOUND)
        {
            CGcStoreState rs = GcStoreRecoverLocked(path, error, exists ? &a.ftLastWriteTime : nullptr);
            if (rs == gcsUnreadable)
            {
                recs->clear();
                if (damaged != nullptr)
                    *damaged = false; // (not the store's own damage: it is never set aside for this)
                return gcsUnreadable;
            }
        }
    }
    return GcStoreReadFile(path, recs, error, damaged, &openError);
}

static CGcStoreState GcStoreReadFile(const std::wstring& path, std::vector<CSalGitCredRecord>* recs, std::wstring* error,
                                     bool* damaged, DWORD* openError)
{
    recs->clear();
    if (damaged != nullptr)
        *damaged = false;
    *openError = 0;
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
    {
        DWORD e = GetLastError();
        *openError = e;
        if (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND)
            return gcsMissing;
        *error = GcSysError(e);
        return gcsUnreadable;
    }
    LARGE_INTEGER size;
    if (!GetFileSizeEx(h, &size) || size.QuadPart > 16 * 1024 * 1024)
    {
        CloseHandle(h);
        *error = GcStr(IDS_CS_ERR_TOOBIG);
        if (damaged != nullptr)
            *damaged = true;
        return gcsUnreadable;
    }
    std::string data((size_t)size.QuadPart, '\0');
    DWORD got = 0;
    BOOL ok = data.empty() || ReadFile(h, &data[0], (DWORD)data.size(), &got, NULL);
    DWORD e = GetLastError();
    CloseHandle(h);
    if (!ok || got != data.size())
    {
        *error = GcSysError(ok ? ERROR_HANDLE_EOF : e);
        return gcsUnreadable;
    }
    size_t hl = sizeof(GcStoreHeader) - 1;
    if (data.compare(0, hl, GcStoreHeader) != 0)
    {
        *error = GcStr(IDS_CS_ERR_FORMAT);
        if (damaged != nullptr)
            *damaged = true;
        return gcsUnreadable;
    }
    DATA_BLOB in = {(DWORD)(data.size() - hl), (BYTE*)&data[hl]}, out = {0, NULL};
    DATA_BLOB ent = {(DWORD)(sizeof(GcStoreEntropyText) - sizeof(WCHAR)), (BYTE*)GcStoreEntropyText};
    if (!CryptUnprotectData(&in, NULL, &ent, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &out))
    {
        *error = GcStr(IDS_CS_ERR_DECRYPT);
        if (damaged != nullptr)
            *damaged = true;
        return gcsUnreadable;
    }
    std::string plain((const char*)out.pbData, out.cbData);
    SecureZeroMemory(out.pbData, out.cbData);
    LocalFree(out.pbData);
    bool parsed = SalGitCredParse(plain, recs);
    GcWipe(plain);
    if (!parsed)
    {
        GcWipeRecords(*recs);
        *error = GcStr(IDS_CS_ERR_FORMAT);
        if (damaged != nullptr)
            *damaged = true;
        return gcsUnreadable;
    }
    return gcsOk;
}

static bool GcStoreWriteLocked(const std::wstring& path, const std::vector<CSalGitCredRecord>& recs, std::wstring* error)
{
    // a record the format cannot carry is never written: the whole file would stop being readable
    // (security round 2, S2-1 - a line break in a host)
    for (const CSalGitCredRecord& r : recs)
        if (!SalGitCredRecordOk(r))
        {
            *error = GcStr(IDS_CS_ERR_BADENTRY);
            return false;
        }
    std::string plain = SalGitCredSerialize(recs);
    DATA_BLOB in = {(DWORD)plain.size(), (BYTE*)&plain[0]}, out = {0, NULL};
    DATA_BLOB ent = {(DWORD)(sizeof(GcStoreEntropyText) - sizeof(WCHAR)), (BYTE*)GcStoreEntropyText};
    BOOL enc = CryptProtectData(&in, L"Tandem Commander Git Client credentials", &ent, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &out);
    DWORD encErr = GetLastError();
    GcWipe(plain);
    if (!enc)
    {
        *error = GcSysError(encErr);
        return false;
    }
    std::string data(GcStoreHeader, sizeof(GcStoreHeader) - 1);
    data.append((const char*)out.pbData, out.cbData);
    LocalFree(out.pbData);

    // F11: the current user only (where the file system keeps permissions; FAT keeps none) - from
    // its creation: nobody else can open it in the moment before its content is in (security
    // round 2, S2-7); a descriptor that cannot be built fails the write
    DWORD err = 0;
    unsigned char rnd[8];
    PSECURITY_DESCRIPTOR sd = GcOwnerOnlySd(L"FA");
    if (sd == NULL || !SalGenRandom(rnd, sizeof(rnd)))
    {
        err = GetLastError();
        if (sd != NULL)
            LocalFree(sd);
        *error = GcSysError(err != 0 ? err : ERROR_ACCESS_DENIED);
        return false;
    }
    std::wstring temp = path + L".new-" + GcW(SalGitHex(rnd, sizeof(rnd)));
    SECURITY_ATTRIBUTES sa = {sizeof(sa), sd, FALSE};
    HANDLE h = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, &sa, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    err = GetLastError();
    LocalFree(sd);
    if (h == INVALID_HANDLE_VALUE)
    {
        *error = GcSysError(err);
        return false;
    }
    DWORD put = 0;
    BOOL ok = WriteFile(h, data.data(), (DWORD)data.size(), &put, NULL) && put == data.size() && FlushFileBuffers(h);
    err = GetLastError();
    CloseHandle(h);
    if (!ok)
    {
        DeleteFileW(temp.c_str());
        *error = GcSysError(err);
        return false;
    }
    // the store as it was read (under the lock): copies older than it are superseded
    WIN32_FILE_ATTRIBUTE_DATA before;
    BOOL existed = GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &before);
    CSalReplaceResult rr = SalReplaceWithTempW(path.c_str(), temp.c_str(), existed, FALSE, &err);
    // the old file is gone and the new content waits in the temporary file: moved into place again
    // (a scanner may hold it for a moment); still there, the next read takes it (GcStoreRecoverLocked)
    for (int i = 0; i < 10 && rr == srrLeftAtTemp; i++)
    {
        Sleep(50);
        if (MoveFileExW(temp.c_str(), path.c_str(), 0))
            rr = srrDone;
    }
    bool done = rr == srrDone;
    if (rr == srrFailedKept)
        DeleteFileW(temp.c_str());
    if (done && existed)
    {
        // a copy an interrupted write left that is older than the store this write read holds an
        // earlier state of it: removed. A newer one, or any copy while there was no store, is
        // kept - only a provably superseded copy is deleted (refute-first M1)
        for (const auto& c : GcStoreLeftCopies(path))
            if (CompareFileTime(&c.first, &before.ftLastWriteTime) < 0 && c.second != temp)
                DeleteFileW(c.second.c_str());
    }
    if (!done)
    {
        *error = GcSysError(err);
        if (rr == srrLeftAtTemp)
            *error += L" (" + temp + L")";
    }
    return done;
}

CGcStoreState GcCredStoreRead(std::vector<CSalGitCredRecord>* recs, std::wstring* error)
{
    std::wstring path = GcCredStorePath();
    if (path.empty())
    {
        *error = GcStr(IDS_CS_ERR_NOFOLDER);
        return gcsUnreadable;
    }
    CGcStoreLock lock(path);
    if (!lock.Held)
    {
        // a folder that refuses the lock (read-only media) can still be read: nothing can write
        // there, so there is nothing to wait for (refute-first N3)
        if (!lock.Busy)
            return GcStoreReadLocked(path, recs, error, nullptr, false);
        *error = lock.Why();
        return gcsUnreadable;
    }
    return GcStoreReadLocked(path, recs, error);
}

bool GcCredStoreUpdate(const std::function<bool(std::vector<CSalGitCredRecord>& recs)>& change, std::wstring* error)
{
    std::wstring path = GcCredStorePath();
    if (path.empty())
    {
        *error = GcStr(IDS_CS_ERR_NOFOLDER);
        return false;
    }
    CGcStoreLock lock(path);
    if (!lock.Held)
    {
        *error = lock.Why();
        return false;
    }
    std::vector<CSalGitCredRecord> recs;
    if (GcStoreReadLocked(path, &recs, error) == gcsUnreadable)
        return false; // an unreadable file is never overwritten
    bool ok = true;
    if (change(recs))
        ok = GcStoreWriteLocked(path, recs, error);
    GcWipeRecords(recs);
    return ok;
}

bool GcCredStoreStartNew(std::wstring* error)
{
    std::wstring path = GcCredStorePath();
    if (path.empty())
    {
        *error = GcStr(IDS_CS_ERR_NOFOLDER);
        return false;
    }
    CGcStoreLock lock(path);
    if (!lock.Held)
    {
        *error = lock.Why();
        return false;
    }
    // only a file that is still damaged is set aside: one readable again (or written meanwhile by
    // another copy) stays, and one that cannot be opened now (in use, no access) is refused - the
    // page's "unreadable" may have been a moment's state (review 457 #6)
    {
        std::vector<CSalGitCredRecord> recs;
        std::wstring why;
        bool damaged = false;
        CGcStoreState st = GcStoreReadLocked(path, &recs, &why, &damaged);
        GcWipeRecords(recs);
        if (st != gcsUnreadable)
            return true;
        if (!damaged)
        {
            *error = why;
            return false;
        }
    }
    SYSTEMTIME t;
    GetLocalTime(&t);
    std::wstring aside = path + GcFormat(L".unreadable-%04u%02u%02u-%02u%02u%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    if (!MoveFileExW(path.c_str(), aside.c_str(), 0)) // never replaces: the file is set aside, not deleted
    {
        *error = GcSysError(GetLastError());
        return false;
    }
    return true;
}
