// R2 harness: fuzz and round-trip checks of the store's plaintext format, using the product's own
// header src/common/salgitcred.h (HEAD 25a60858) unchanged.
#include <windows.h>
#include <cstdio>
#include <random>
#include <string>
#include <vector>
#include "salgitcred.h"

static int gFail = 0, gChecks = 0;
static void Check(bool c, const char* what, const std::string& input = std::string())
{
    gChecks++;
    if (c)
        return;
    gFail++;
    if (gFail <= 20)
    {
        printf("FAIL %s; input (%zu bytes):", what, input.size());
        for (unsigned char ch : input.substr(0, 200))
            printf(ch >= 0x20 && ch < 0x7f ? "%c" : "\\x%02x", ch);
        printf("\n");
    }
}

static bool SameRecs(const std::vector<CSalGitCredRecord>& a, const std::vector<CSalGitCredRecord>& b)
{
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); i++)
    {
        const auto &x = a[i], &y = b[i];
        if (x.Protocol != y.Protocol || x.Host != y.Host || x.Path != y.Path || x.User != y.User || x.Secret != y.Secret ||
            x.Created != y.Created || x.LastUsed != y.LastUsed || x.Refused != y.Refused || x.Extra != y.Extra)
            return false;
    }
    return true;
}

static size_t Need(const std::vector<CSalGitCredRecord>& recs) // the reservation of SalGitCredSerialize
{
    size_t need = 16;
    for (const CSalGitCredRecord& e : recs)
    {
        need += 128 + 3 * (e.Protocol.size() + e.Host.size() + e.Path.size() + e.User.size() + e.Secret.size());
        for (const std::string& x : e.Extra)
            need += x.size() + 1;
    }
    return need;
}

static void RoundTrip(const std::string& in)
{
    std::vector<CSalGitCredRecord> r1, r2;
    if (!SalGitCredParse(in, &r1))
    {
        Check(r1.empty(), "a refused parse leaves no records", in);
        return;
    }
    std::string s1 = SalGitCredSerialize(r1);
    Check(s1.size() <= Need(r1), "Serialize stays inside its reservation (no reallocation copies secrets)", in);
    Check(SalGitCredParse(s1, &r2), "Serialize(Parse(x)) parses again", in);
    Check(SameRecs(r1, r2), "Parse(Serialize(Parse(x))) == Parse(x)", in);
    Check(SalGitCredSerialize(r2) == s1, "Serialize is stable after one round", in);
}

int main()
{
    std::mt19937 rng(457);
    // P4 escape / unescape on any bytes
    for (int n = 0; n < 200000; n++)
    {
        std::string s(rng() % 12, '\0');
        for (char& c : s)
            c = "%\r\n\0aZ\x7f\xff\xc3"[rng() % 9];
        std::string out;
        Check(SalGitCredUnescape(SalGitCredEscape(s), &out) && out == s, "Unescape(Escape(x)) == x", s);
    }
    // P3 valid records -> Serialize -> Parse
    const char* alpha = "ab%=. :/@\x7f\xc3\xa9\xff#";
    auto rnd = [&](size_t max)
    {
        std::string s(rng() % (max + 1), 'a');
        for (char& c : s)
            c = alpha[rng() % strlen(alpha)];
        return s;
    };
    for (int n = 0; n < 50000; n++)
    {
        std::vector<CSalGitCredRecord> recs;
        int k = rng() % 4;
        for (int i = 0; i < k; i++)
        {
            CSalGitCredRecord r;
            r.Protocol = "https";
            r.Host = "h" + rnd(6);
            r.Path = rnd(4);
            r.User = rnd(5);
            r.Secret = "s" + rnd(8);
            r.Created = ((unsigned long long)rng() << 32) | rng();
            r.LastUsed = rng() % 3 == 0 ? ~0ULL : rng();
            r.Refused = rng() & 1;
            if (rng() % 3 == 0)
                r.Extra.push_back("x" + std::to_string(rng() % 9) + "=" + SalGitCredEscape(rnd(5)));
            recs.push_back(r);
        }
        std::string s = SalGitCredSerialize(recs);
        std::vector<CSalGitCredRecord> back;
        bool ok = SalGitCredParse(s, &back);
        bool allOk = true;
        for (auto& r : recs)
            allOk = allOk && SalGitCredRecordOk(r);
        Check(!allOk || (ok && SameRecs(recs, back)), "Parse(Serialize(valid records)) == records", s);
    }
    // P1/P2 random and mutated texts
    const char* toks[] = {"version=1\n", "\n", "protocol=https\n", "host=x\n", "path=p\n", "username=u\n", "secret=s\n",
                          "created=1\n", "lastused=99999999999999999999\n", "refused=1\n", "refused=2\n", "zz=%25\n",
                          "secret=%\n", "secret=%0", "=v\n", "k\x01=v\n", "secret=a\rb\n", "x=\0\n", "\xff\xfe=1\n",
                          "created=18446744073709551616\n", "created=00012\n", "%", "=", "host=\xc3(\n", "version=1"};
    const int nt = sizeof(toks) / sizeof(toks[0]);
    for (int n = 0; n < 300000; n++)
    {
        std::string s = rng() % 4 ? "version=1\n" : "";
        int k = rng() % 14;
        for (int i = 0; i < k; i++)
        {
            const char* t = toks[rng() % nt];
            s.append(t, strcmp(t, "x=") == 0 ? 4 : strlen(t));
        }
        if (rng() % 3 == 0 && !s.empty())
            s[rng() % s.size()] = (char)(rng() & 0xff);
        RoundTrip(s);
    }
    // named cases
    printf("named cases:\n");
    struct
    {
        const char* name;
        std::string text;
    } cases[] = {
        {"duplicate secret (last wins)", "version=1\n\nprotocol=https\nhost=h\nusername=u\nsecret=A\nsecret=B\ncreated=0\nlastused=0\nrefused=0\n"},
        {"created=20 nines (saturates)", "version=1\n\nprotocol=https\nhost=h\nusername=u\nsecret=A\ncreated=99999999999999999999\n"},
        {"trailing record without empty line or LF", "version=1\n\nprotocol=https\nhost=h\nusername=u\nsecret=A"},
        {"% at the end", "version=1\n\nprotocol=https\nhost=h\nusername=u\nsecret=A%"},
        {"NUL in an unknown key's value", std::string("version=1\n\nprotocol=https\nhost=h\nusername=u\nsecret=A\nfuture=a\0b\n", 61)},
        {"CR in the secret (raw)", "version=1\n\nprotocol=https\nhost=h\nusername=u\nsecret=A\rB\n"},
        {"escaped LF in the secret", "version=1\n\nprotocol=https\nhost=h\nusername=u\nsecret=A%0AB\n"},
        {"invalid UTF-8 host", "version=1\n\nprotocol=https\nhost=\xc3(\nusername=u\nsecret=A\n"},
        {"lower-case escape", "version=1\n\nprotocol=https\nhost=h\nusername=u\nsecret=A%0a\n"},
        {"CRLF lines", "version=1\r\n\r\nprotocol=https\r\nhost=h\r\nusername=u\r\nsecret=A\r\n"},
        {"version=2", "version=2\n"},
        {"16 MiB of empty lines", "version=1\n" + std::string(16 * 1024 * 1024, '\n')},
    };
    for (auto& c : cases)
    {
        std::vector<CSalGitCredRecord> r;
        bool ok = SalGitCredParse(c.text, &r);
        printf("  %-45s parse=%d records=%zu", c.name, ok, r.size());
        if (ok && !r.empty())
            printf(" secret=%zu bytes created=%llu", r[0].Secret.size(), r[0].Created);
        printf("\n");
        RoundTrip(c.text);
    }
    printf("%d checks, %d failed\n", gChecks, gFail);
    return gFail;
}
