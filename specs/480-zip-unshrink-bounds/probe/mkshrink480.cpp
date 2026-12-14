// mkshrink480 - feature 480: writes the probe's ZIP archives with Shrink (method 1) members.
//
//   cl /nologo /EHsc /O2 /std:c++latest /I<repo>\src\common /I<repo>\src\saltests mkshrink480.cpp
//   mkshrink480.exe <output folder>
//
// valid480.zip   - five valid members from the reference encoder (src/saltests/unshrink480_encoder.inc):
//                  text 160 KiB, random 200 KiB, text with a clear every 997 codes, 100,000 x 'x', a short
//                  text; the originals are written next to it (valid480_src\) for comparison
// codesize480.zip, selfloop480.zip, orphan480.zip, full480.zip, loop2_480.zip - one crafted member each
//                  (the streams of the saltests fixtures / the HEAD measurement)
// mixed480.zip   - first a crafted member (self-loop), then a stored member ok.txt
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include <windows.h>
#include "salunshrink.h"
#include "unshrink480_encoder.inc"

static unsigned Crc32(const std::vector<unsigned char>& d)
{
    static unsigned table[256];
    if (table[1] == 0)
        for (unsigned i = 0; i < 256; i++)
        {
            unsigned c = i;
            for (int k = 0; k < 8; k++)
                c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
    unsigned c = 0xFFFFFFFFu;
    for (unsigned char b : d)
        c = table[(c ^ b) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

struct Member
{
    std::string name;
    int method;                         // 0 stored, 1 shrunk
    std::vector<unsigned char> data;    // the stored bytes
    std::vector<unsigned char> plain;   // the uncompressed bytes (for size and CRC)
};

static void Put16(std::vector<unsigned char>& v, unsigned x) { v.push_back((unsigned char)x), v.push_back((unsigned char)(x >> 8)); }
static void Put32(std::vector<unsigned char>& v, unsigned x) { Put16(v, x & 0xFFFF), Put16(v, x >> 16); }

static bool WriteZip(const std::string& path, const std::vector<Member>& members)
{
    std::vector<unsigned char> z, cd;
    for (const Member& m : members)
    {
        unsigned ofs = (unsigned)z.size(), crc = Crc32(m.plain);
        Put32(z, 0x04034b50), Put16(z, 10), Put16(z, 0), Put16(z, m.method), Put16(z, 0), Put16(z, 0x2821);
        Put32(z, crc), Put32(z, (unsigned)m.data.size()), Put32(z, (unsigned)m.plain.size());
        Put16(z, (unsigned)m.name.size()), Put16(z, 0);
        z.insert(z.end(), m.name.begin(), m.name.end());
        z.insert(z.end(), m.data.begin(), m.data.end());
        Put32(cd, 0x02014b50), Put16(cd, 10), Put16(cd, 10), Put16(cd, 0), Put16(cd, m.method), Put16(cd, 0),
            Put16(cd, 0x2821), Put32(cd, crc), Put32(cd, (unsigned)m.data.size()), Put32(cd, (unsigned)m.plain.size());
        Put16(cd, (unsigned)m.name.size()), Put16(cd, 0), Put16(cd, 0), Put16(cd, 0), Put16(cd, 0), Put32(cd, 0x20),
            Put32(cd, ofs);
        cd.insert(cd.end(), m.name.begin(), m.name.end());
    }
    unsigned cdOfs = (unsigned)z.size();
    z.insert(z.end(), cd.begin(), cd.end());
    Put32(z, 0x06054b50), Put16(z, 0), Put16(z, 0), Put16(z, (unsigned)members.size()), Put16(z, (unsigned)members.size());
    Put32(z, (unsigned)cd.size()), Put32(z, cdOfs), Put16(z, 0);
    FILE* f = fopen(path.c_str(), "wb");
    if (!f)
        return false;
    fwrite(z.data(), 1, z.size(), f);
    fclose(f);
    return true;
}

static bool WriteFile480(const std::string& path, const std::vector<unsigned char>& d)
{
    FILE* f = fopen(path.c_str(), "wb");
    if (!f)
        return false;
    fwrite(d.data(), 1, d.size(), f);
    fclose(f);
    return true;
}

struct Lcg
{
    unsigned long long s;
    unsigned Next() { return (unsigned)((s = s * 6364136223846793005ull + 1442695040888963407ull) >> 33); }
};

static std::vector<unsigned char> Text(size_t n, unsigned seed)
{
    static const char* words[] = {"the", "archive", "member", "shrunk", "file", "of", "PKZIP", "and", "code",
                                  "table", "string", "a", "to", "in", "is", "decoder", "1990", "ZIP", "with",
                                  "partial", "clear", "size", "bits", "data", "old", "new", "byte", "\r\n"};
    Lcg r{seed};
    std::vector<unsigned char> v;
    while (v.size() < n)
    {
        const char* w = words[r.Next() % (sizeof(words) / sizeof(words[0]))];
        v.insert(v.end(), w, w + strlen(w));
        v.push_back((r.Next() % 9) == 0 ? ',' : ' ');
    }
    v.resize(n);
    return v;
}

static Member Shrunk(const std::string& name, const std::vector<unsigned char>& plain, int forced = 0)
{
    ShrinkEncoder480* e = new ShrinkEncoder480();
    e->forcedClearEvery = forced;
    Member m{name, 1, e->Encode(plain.data(), plain.size()), plain};
    printf("  %-16s %7zu -> %7zu bytes, code size up to %d, %d clears, %d KwKwK%s\n", name.c_str(), plain.size(),
           m.data.size(), e->maxCodesize, e->clears, e->kwkwk, e->failed ? " FAILED" : "");
    delete e;
    return m;
}

struct Bits
{
    std::vector<unsigned char> v;
    unsigned long long acc = 0;
    int n = 0;
    Bits& Put(unsigned code, int size)
    {
        acc |= (unsigned long long)code << n;
        for (n += size; n >= 8; n -= 8)
            v.push_back((unsigned char)acc), acc >>= 8;
        return *this;
    }
    std::vector<unsigned char> Done()
    {
        std::vector<unsigned char> r = v;
        if (n > 0)
            r.push_back((unsigned char)acc);
        return r;
    }
};

// a crafted member: the stored size claims 'claimed' bytes of 'A' (the CRC does not matter - it is refused)
static Member Crafted(const std::string& name, const std::vector<unsigned char>& stream, size_t claimed)
{
    return Member{name, 1, stream, std::vector<unsigned char>(claimed, 'A')};
}

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        printf("usage: mkshrink480 <output folder>\n");
        return 2;
    }
    std::string dir = argv[1];
    CreateDirectoryA(dir.c_str(), NULL);
    CreateDirectoryA((dir + "\\valid480_src").c_str(), NULL);

    std::vector<unsigned char> text = Text(160 * 1024, 7), rnd(200 * 1024), shortText;
    Lcg r{480};
    for (auto& c : rnd)
        c = (unsigned char)r.Next();
    const char* s = "TOBEORNOTTOBEORTOBEORNOT - a short member\r\n";
    shortText.assign(s, s + strlen(s));
    printf("valid480.zip\n");
    std::vector<Member> valid = {Shrunk("text.txt", text), Shrunk("random.bin", rnd), Shrunk("forced.txt", text, 997),
                                 Shrunk("xxx.txt", std::vector<unsigned char>(100000, 'x')), Shrunk("small.txt", shortText)};
    bool ok = WriteZip(dir + "\\valid480.zip", valid);
    for (const Member& m : valid)
        ok = ok && WriteFile480(dir + "\\valid480_src\\" + m.name, m.plain);

    Bits b;
    b.Put(65, 9);
    int cs = 9;
    for (int i = 0; i < 7; i++)
        b.Put(256, cs).Put(1, cs), cs++;
    b.Put(0x8001, cs).Put(66, cs);
    ok = ok && WriteZip(dir + "\\codesize480.zip", {Crafted("codesize.txt", b.Done(), 100)});

    std::vector<unsigned char> selfloop =
        Bits().Put(65, 9).Put(66, 9).Put(257, 9).Put(256, 9).Put(2, 9).Put(66, 9).Put(257, 9).Done();
    ok = ok && WriteZip(dir + "\\selfloop480.zip", {Crafted("selfloop.txt", selfloop, 100)});

    ok = ok && WriteZip(dir + "\\orphan480.zip",
                        {Crafted("orphan.txt",
                                 Bits().Put(65, 9).Put(66, 9).Put(67, 9).Put(258, 9).Put(256, 9).Put(2, 9).Put(68, 9).Put(257, 9).Done(),
                                 100)});
    ok = ok && WriteZip(dir + "\\loop2_480.zip",
                        {Crafted("loop2.txt",
                                 Bits().Put(65, 9).Put(66, 9).Put(67, 9).Put(258, 9).Put(256, 9).Put(2, 9).Put(257, 9).Put(69, 9).Put(257, 9).Done(),
                                 100)});

    Bits f;
    f.Put(65, 9);
    for (int i = 0; i < 7935 + 40000; i++)
        f.Put(65, 9);
    ok = ok && WriteZip(dir + "\\full480.zip", {Crafted("full.txt", f.Done(), 7936 + 40000)});

    std::vector<unsigned char> okTxt(shortText);
    ok = ok && WriteZip(dir + "\\mixed480.zip", {Crafted("bad.txt", selfloop, 100), Member{"ok.txt", 0, okTxt, okTxt}});
    WriteFile480(dir + "\\valid480_src\\ok.txt", okTxt);

    printf(ok ? "written to %s\n" : "FAILED writing to %s\n", dir.c_str());
    return ok ? 0 : 1;
}
