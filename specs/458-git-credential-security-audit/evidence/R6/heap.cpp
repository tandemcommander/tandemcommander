// R6 harness: which freed heap blocks still hold a secret after the Git Client's own wipe steps.
// Every operator delete scans the block (its _msize) for the secret's bytes (UTF-8, and the secret
// without its first byte - a moved-from small string keeps bytes 1..15) before it is released.
// The pattern is kept XOR-masked so the scanner never finds itself.
#include <windows.h>
#include <malloc.h>
#include <cstdio>
#include <new>
#include <string>
#include <vector>
#include "salgitcred.h"

static unsigned char gMask = 0x5A;
static unsigned char gPat[64];
static size_t gPatLen = 0;
static int gHits = 0;
static bool gScan = false;
static const char* gStep = "";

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

static void Check(void* p)
{
    if (gScan && p != nullptr && Find((const unsigned char*)p, _msize(p)))
    {
        gHits++;
        printf("    FREED WITH SECRET: block of %zu bytes (%s)\n", _msize(p), gStep);
    }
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
    Check(p);
    free(p);
}
void operator delete(void* p, size_t) noexcept
{
    Check(p);
    free(p);
}

// the plug-in's GcWipe (gccred.cpp:26)
static void GcWipe(std::string& s)
{
    if (!s.empty())
        SecureZeroMemory(&s[0], s.size());
    s.clear();
}
static void GcWipe(std::wstring& s)
{
    if (!s.empty())
        SecureZeroMemory(&s[0], s.size() * sizeof(WCHAR));
    s.clear();
}
static void GcWipeRecords(std::vector<CSalGitCredRecord>& recs)
{
    for (CSalGitCredRecord& r : recs)
    {
        GcWipe(r.Secret);
        for (std::string& x : r.Extra)
            GcWipe(x);
    }
    recs.clear();
}
// GcU8 (gitclient.cpp:179) with WideCharToMultiByte in place of SplUnicodeDetail::WToWtf8 (same buffers)
static std::string GcU8(const std::wstring& w)
{
    if (w.empty())
        return std::string();
    std::vector<char> buf(w.size() * 3 + 4);
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, buf.data(), (int)buf.size(), NULL, NULL);
    if (n <= 0)
        return std::string();
    return std::string(buf.data());
}

// a secret built at run time from masked bytes (one reserved buffer)
static std::string Secret(const char* masked, size_t n)
{
    std::string s;
    s.reserve(n);
    for (size_t i = 0; i < n; i++)
        s.push_back((char)(masked[i] ^ gMask));
    return s;
}
static void SetPattern(const std::string& s, size_t from)
{
    gPatLen = 0;
    for (size_t i = from; i < s.size() && gPatLen < sizeof(gPat); i++)
        gPat[gPatLen++] = (unsigned char)(s[i] ^ gMask);
}
static void Mask(char* out, const char* plain)
{
    size_t i = 0;
    for (; plain[i]; i++)
        out[i] = (char)(plain[i] ^ gMask);
    out[i] = 0;
}

static int Report(const char* name, int expectHits)
{
    printf("%-70s hits=%d %s\n", name, gHits, gHits == expectHits ? "" : "(UNEXPECTED)");
    int h = gHits;
    gHits = 0;
    return h;
}

int main()
{
    char longM[40], shortM[16], short2M[16];
    // the plaintext literals live only in this function's frame as masked copies after Mask()
    {
        char a[] = "LongTokenSecret_0123456789abcdef"; // 32 bytes: a heap string
        char b[] = "Pw4short!x";                       // 10 bytes: a small (SSO) string
        char c[] = "Zz9short?y";
        Mask(longM, a);
        Mask(shortM, b);
        Mask(short2M, c);
        SecureZeroMemory(a, sizeof(a));
        SecureZeroMemory(b, sizeof(b));
        SecureZeroMemory(c, sizeof(c));
    }
    size_t longN = strlen(longM), shortN = 10;
    int fails = 0;

    // ---- C0 control: a block that is wiped before release must not be found
    {
        std::string s = Secret(longM, longN);
        SetPattern(s, 0);
        gScan = true;
        gStep = "control";
        GcWipe(s);
        s.shrink_to_fit();
        gScan = false;
        Report("C0 control: GcWipe then free (expect 0)", 0);
    }
    // ---- C1 negative control: a block freed without a wipe must be found
    {
        std::string s = Secret(longM, longN);
        SetPattern(s, 0);
        gScan = true;
        gStep = "negative control";
        { std::string copy = s; }
        GcWipe(s);
        gScan = false;
        fails += Report("C1 negative control: an unwiped copy freed (expect 1)", 1) == 1 ? 0 : 1;
    }

    // ---- T1 CGcForm::Store for a Secret field (gcform.cpp:670-684): v -> GcU8 -> SecretU8, v wiped
    {
        std::string s = Secret(longM, longN);
        SetPattern(s, 0);
        std::wstring v(s.begin(), s.end()); // (GetWindowTextW's result; ASCII)
        GcWipe(s);
        std::string secretU8;
        gScan = true;
        gStep = "GcU8's std::vector<char> buf";
        GcWipe(secretU8);
        secretU8 = GcU8(v);
        GcWipe(v);
        GcWipe(secretU8); // (~CGcForm)
        gScan = false;
        Report("T1 CGcForm::Store secret: GcU8 (contract: no copy left)", 0);
    }
    // ---- T2 vector<CSalGitCredRecord>::erase (gcsignin.cpp:954, 1482; small secrets)
    {
        std::string sec1 = Secret(shortM, shortN), sec2 = Secret(short2M, shortN);
        SetPattern(sec2, 1); // the last record's secret without its first byte
        std::vector<CSalGitCredRecord> recs;
        recs.reserve(4);
        CSalGitCredRecord r;
        r.Protocol = "https", r.Host = "a.example", r.User = "u";
        r.Secret = sec1;
        recs.push_back(r);
        GcWipe(r.Secret);
        r.Secret = sec2;
        recs.push_back(r);
        GcWipe(r.Secret);
        GcWipe(sec1);
        GcWipe(sec2);
        gScan = true;
        gStep = "vector<CSalGitCredRecord> storage after erase";
        GcWipe(recs[0].Secret);
        recs.erase(recs.begin()); // the remove / Apply pattern
        GcWipeRecords(recs);      // the caller's wipe
        { std::vector<CSalGitCredRecord> gone; gone.swap(recs); }
        gScan = false;
        Report("T2 recs.erase then GcWipeRecords (small secret of a later record)", 0);
    }
    // ---- T3 SalGitCredParse of a decrypted store (claims: no copy left)
    {
        std::string s = Secret(longM, longN), t = Secret(shortM, shortN);
        std::string text;
        text.reserve(512);
        text.append("version=1\n\nprotocol=https\nhost=a.example\nusername=u\nsecret=").append(s);
        text.append("\ncreated=1\nlastused=1\nrefused=0\n\nprotocol=https\nhost=b.example\nusername=v\nsecret=").append(t);
        text.append("\ncreated=1\nlastused=1\nrefused=0\n");
        SetPattern(s, 0);
        GcWipe(t);
        std::vector<CSalGitCredRecord> recs;
        gScan = true;
        gStep = "SalGitCredParse";
        bool ok = SalGitCredParse(text, &recs);
        GcWipe(text);
        GcWipeRecords(recs);
        { std::vector<CSalGitCredRecord> gone; gone.swap(recs); }
        gScan = false;
        GcWipe(s);
        printf("    (parsed %d)\n", ok);
        Report("T3 SalGitCredParse (long secret)", 0);
    }
    // ---- T3b the same, the short secret
    {
        std::string s = Secret(longM, longN), t = Secret(shortM, shortN);
        std::string text;
        text.reserve(512);
        text.append("version=1\n\nprotocol=https\nhost=a.example\nusername=u\nsecret=").append(s);
        text.append("\ncreated=1\nlastused=1\nrefused=0\n\nprotocol=https\nhost=b.example\nusername=v\nsecret=").append(t);
        text.append("\ncreated=1\nlastused=1\nrefused=0\n");
        SetPattern(t, 1);
        GcWipe(s);
        std::vector<CSalGitCredRecord> recs;
        gScan = true;
        gStep = "SalGitCredParse";
        SalGitCredParse(text, &recs);
        GcWipe(text);
        GcWipeRecords(recs);
        { std::vector<CSalGitCredRecord> gone; gone.swap(recs); }
        gScan = false;
        GcWipe(t);
        Report("T3b SalGitCredParse (short secret, tail)", 0);
    }
    // ---- T4 SalGitCredSerialize + GcWipe (GcStoreWriteLocked)
    {
        std::vector<CSalGitCredRecord> recs(1);
        recs[0].Protocol = "https", recs[0].Host = "a.example", recs[0].User = "u";
        recs[0].Secret = Secret(longM, longN);
        SetPattern(recs[0].Secret, 0);
        gScan = true;
        gStep = "SalGitCredSerialize";
        std::string plain = SalGitCredSerialize(recs);
        GcWipe(plain);
        GcWipeRecords(recs);
        gScan = false;
        Report("T4 SalGitCredSerialize", 0);
    }
    // ---- T5 SalGitCredParseFields of a channel message with a password (GcHandleHelper)
    {
        std::string s = Secret(longM, longN);
        std::string msg;
        msg.reserve(256);
        msg.append("token=00\nop=store\nphase=2\nprotocol=https\nhost=a.example\nusername=u\npassword=").append(s).append("\n");
        SetPattern(s, 0);
        GcWipe(s);
        CSalGitCredFields f;
        gScan = true;
        gStep = "SalGitCredParseFields";
        SalGitCredParseFields(msg, &f);
        CSalGitCredFields last = f; // (GcHandleHelper's get copy)
        GcWipe(last.Password);
        GcWipe(f.Password);
        GcWipe(msg);
        gScan = false;
        Report("T5 SalGitCredParseFields + copy", 0);
    }
    // ---- T6 the askpass answer (GcHandleAskpass) + frame (GcSendFrame)
    {
        std::string answer = Secret(longM, longN);
        SetPattern(answer, 0);
        gScan = true;
        gStep = "askpass response";
        std::string resp = "ok=0\n";
        std::string esc = SalGitCredEscape(answer), r2;
        r2.reserve(esc.size() + 32);
        r2.append("ok=1\nanswer=").append(esc).append("\n");
        GcWipe(esc);
        resp.swap(r2);
        std::string fr = SalGitFrame(resp);
        GcWipe(fr);
        GcWipe(resp);
        GcWipe(answer);
        gScan = false;
        Report("T6 askpass response and frame", 0);
    }
    // ---- T7 the client side of tcgitaskpass: SalGitMsgValue + SalGitCredUnescape
    {
        std::string s = Secret(longM, longN);
        std::string resp;
        resp.reserve(128);
        resp.append("ok=1\nanswer=").append(s).append("\n");
        SetPattern(s, 0);
        GcWipe(s);
        gScan = true;
        gStep = "tcgitaskpass answer";
        bool found = false;
        std::string esc = SalGitMsgValue(resp, "answer", &found), answer;
        SalGitCredUnescape(esc, &answer);
        GcWipe(esc);
        GcWipe(answer);
        GcWipe(resp);
        gScan = false;
        Report("T7 tcgitaskpass answer", 0);
    }
    // ---- T8 a record copied as a lookup key (gccred.cpp:1303, 1383: CSalGitCredRecord key = e)
    {
        CSalGitCredRecord e;
        e.Protocol = "https", e.Host = "a.example", e.User = "u";
        e.Secret = Secret(longM, longN);
        std::string ex;
        ex.reserve(64);
        ex.append("token2=").append(e.Secret); // an unknown key of a later version: "may hold secrets"
        e.Extra.push_back(ex);
        SetPattern(e.Secret, 0);
        GcWipe(ex);
        gScan = true;
        gStep = "key copy's Extra";
        {
            CSalGitCredRecord key = e;
            GcWipe(key.Secret);
        }
        gScan = false;
        GcWipe(e.Secret);
        GcWipe(e.Extra[0]);
        Report("T8 CSalGitCredRecord key = e (Extra not wiped)", 0);
    }
    printf("negative-control failures: %d\n", fails);
    return 0;
}
