// 458 G3: the Passwords page's Apply and the lookup keys, before and after.
//  - "before" (/DHEAD_SHAPE): TestGitApplyEdits458 of src/saltests/git458_tests.inc runs against the
//    Apply operation of gcsignin.cpp at a8916bd1 (the lambda copied verbatim below as HeadApply) and
//    the key copy of gccred.cpp at a8916bd1 ("CSalGitCredRecord key = e; GcWipe(key.Secret)");
//  - "after": the same rows against SalGitCredApplyEdits / SalGitCredKeyOf of salgitcred.h.
//  - heap rows (evidence/R6/heap.cpp T2 / T8 shapes): every operator delete scans the freed block for
//    a secret (kept XOR-masked so the scanner never finds itself). T2: the Passwords page deletes the
//    first of two entries (before: GcWipe + recs.erase, as Apply / Remove did; after: the real
//    SalGitCredApplyEdits); T8: the lookup key of a record whose Extra line holds a secret.
#include <windows.h>
#include <malloc.h>
#include <cstdio>
#include <new>
#include <string>
#include <vector>
#include <algorithm>
#include <functional>
#include "salgitcred.h"

static unsigned char gMask = 0x5A;
static unsigned char gPat[64];
static size_t gPatLen = 0;
static int gHits = 0;
static bool gScan = false;

static bool Find(const unsigned char* p, size_t n)
{
    if (gPatLen == 0 || n < gPatLen)
        return false;
    for (size_t i = 0; i + gPatLen <= n; i++)
    {
        size_t k = 0;
        while (k < gPatLen && p[i + k] == (unsigned char)(gPat[k] ^ gMask))
            k++;
        if (k == gPatLen)
            return true;
    }
    return false;
}
void* operator new(size_t n)
{
    void* p = malloc(n ? n : 1);
    if (!p)
        throw std::bad_alloc();
    return p;
}
void operator delete(void* p) noexcept
{
    if (gScan && p != nullptr && Find((const unsigned char*)p, _msize(p)))
        gHits++;
    free(p);
}
void operator delete(void* p, size_t) noexcept { operator delete(p); }
static void SetPattern(const std::string& s, size_t from)
{
    gPatLen = s.size() - from;
    for (size_t i = 0; i < gPatLen; i++)
        gPat[i] = (unsigned char)(s[from + i] ^ gMask);
}
static std::string Secret(const char* masked, size_t n) // builds the secret without a literal of it
{
    std::string s;
    for (size_t i = 0; i < n; i++)
        s += (char)(masked[i] ^ 1);
    return s;
}

static void GcWipe(std::string& s)
{
    if (!s.empty())
        SecureZeroMemory(&s[0], s.size());
    s.clear();
}

#ifdef HEAD_SHAPE
static unsigned long long gNow = 0;
static unsigned long long GcCredNow() { return gNow; }
// gcsignin.cpp a8916bd1, CGcPasswordsPage::Apply's operation (verbatim but for the signature)
template <class E>
static bool HeadApply(std::vector<CSalGitCredRecord>& recs, std::vector<E>& Entries, unsigned long long now)
{
    gNow = now;
    std::vector<std::string> kept(Entries.size()); // the secret of a moved entry
    for (size_t k = 0; k < Entries.size(); k++)
    {
        E& e = Entries[k];
        if (!e.Original)
            continue;
        bool moved = e.Protocol != e.OProtocol || SalGitLower(e.Host) != SalGitLower(e.OHost) || e.User != e.OUser;
        if (!e.Deleted && !moved)
            continue;
        int i = SalGitCredFind(recs, e.OProtocol, e.OHost, e.OPath, e.OUser);
        if (i >= 0)
        {
            if (!e.Deleted)
                kept[k] = recs[i].Secret;
            GcWipe(recs[i].Secret);
            recs.erase(recs.begin() + i);
        }
    }
    for (size_t k = 0; k < Entries.size(); k++)
    {
        E& e = Entries[k];
        if (e.Deleted)
            continue;
        bool moved = e.Original && (e.Protocol != e.OProtocol || SalGitLower(e.Host) != SalGitLower(e.OHost) || e.User != e.OUser);
        if (e.Original && !moved && !e.NewSecret)
            continue;
        std::string secret = e.NewSecret ? e.Secret : kept[k];
        if (secret.empty())
            continue; // (an entry moved meanwhile by another copy: nothing to keep)
        int i = SalGitCredFind(recs, e.Protocol, e.Host, e.Path, e.User);
        if (i < 0)
        {
            CSalGitCredRecord n;
            n.Protocol = e.Protocol;
            n.Host = e.Host;
            n.Path = e.Path;
            n.User = e.User;
            n.Created = GcCredNow();
            SalGitCredPush(recs, n);
            i = (int)recs.size() - 1;
        }
        GcWipe(recs[i].Secret);
        recs[i].Secret = secret;
        recs[i].Refused = false;
        GcWipe(secret);
    }
    for (std::string& s : kept)
        GcWipe(s);
    return true;
}
template <class E>
static bool HeadApplyC(std::vector<CSalGitCredRecord>& recs, const std::vector<E>& edits, unsigned long long now)
{
    std::vector<E> copy = edits;
    return HeadApply(recs, copy, now);
}
static CSalGitCredRecord HeadKeyOf(const CSalGitCredRecord& e)
{
    CSalGitCredRecord key = e; // gccred.cpp a8916bd1 (get touch, erase mark)
    GcWipe(key.Secret);
    return key;
}
#define SalGitCredApplyEdits HeadApplyC
#define SalGitCredKeyOf HeadKeyOf
#endif

static int g_checks = 0, g_failures = 0;
#define CHECK(cond) \
    do \
    { \
        g_checks++; \
        if (!(cond)) \
        { \
            g_failures++; \
            printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
        } \
    } while (0)

// only the G3 rows of the saltests file (the others need nothing of this driver)
#define TestGit458 TestGit458_unused
#include "git458_tests.inc"
#undef TestGit458

int main()
{
    TestGitApplyEdits458();
    printf("rows: %d checks, %d failed\n", g_checks, g_failures);

    int fails = 0;
    // T2: delete the first of two entries whose secrets are short (inside the string object)
    {
        std::string sec1 = Secret("TdbsfuBB", 8), sec2 = Secret("TdbsfuCC", 8); // "SecretAA" / "SecretBB" shifted
        SetPattern(sec2, 1);
        std::vector<CSalGitCredRecord> recs;
        recs.reserve(4);
        CSalGitCredRecord r;
        r.Protocol = "https", r.Host = "a.example", r.User = "u";
        r.Secret = sec1;
        recs.push_back(r);
        GcWipe(r.Secret);
        r.User = "v";
        r.Secret = sec2;
        recs.push_back(r);
        GcWipe(r.Secret);
        std::vector<CSalGitCredEdit> ed(1);
        ed[0].Original = true, ed[0].Deleted = true;
        ed[0].Protocol = ed[0].OProtocol = "https", ed[0].Host = ed[0].OHost = "a.example", ed[0].User = ed[0].OUser = "u";
        gHits = 0;
        gScan = true;
        SalGitCredApplyEdits(recs, ed, 1);
        for (CSalGitCredRecord& x : recs) // (the caller's GcWipeRecords)
            SalGitCredWipeRecord(x);
        {
            std::vector<CSalGitCredRecord> gone;
            gone.swap(recs);
        }
        gScan = false;
        printf("T2 delete one of two entries: freed blocks holding the other secret: %d\n", gHits);
        fails += gHits != 0;
        GcWipe(sec1);
        GcWipe(sec2);
    }
    // T8: the lookup key of a record whose Extra line holds a secret
    {
        CSalGitCredRecord e;
        e.Protocol = "https", e.Host = "a.example", e.User = "u";
        e.Secret = Secret("mpohtfdsfuwbmvf.uibu.jt.mpohfs.uibo.tjyuffo", 43);
        std::string ex;
        ex.reserve(64);
        ex.append("token2=").append(e.Secret);
        e.Extra.push_back(ex);
        SetPattern(e.Secret, 0);
        GcWipe(ex);
        gHits = 0;
        gScan = true;
        {
            CSalGitCredRecord key = SalGitCredKeyOf(e);
        }
        gScan = false;
        printf("T8 lookup key of a record: freed blocks holding the Extra line's secret: %d\n", gHits);
        fails += gHits != 0;
        GcWipe(e.Secret);
        GcWipe(e.Extra[0]);
    }
    printf("heap rows failed: %d\n", fails);
    return g_failures + fails;
}
