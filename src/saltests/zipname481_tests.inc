// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// zipname481_tests.inc - feature 481 (a ZIP member name never leads outside the target folder):
// saltests of SalZipCleanMemberName / SalZipMemberPathIsSafe in src/common/salzipname.h
// (contract specs/481-zip-dotdot-member-names/contracts/zip-member-names.md). Included by saltests.cpp.

// ---- the old pass, as a reference ----------------------------------------------------------------
//
// CZipCommon::ProcessName's text pass exactly as src/plugins/zip/common.cpp had it before feature 481
// (from "char* end = sour + len;" to "*dest = 0;"), with the folder mark returned instead of written
// into the header. Used to show that safe names are unchanged and what the old code produced.
static std::string OldPass481(const char* sour, size_t len, bool* dir)
{
    std::vector<char> buf(len + 2);
    char* outputName = buf.data();
    const char* end = sour + len;
    char* dest = outputName;
    *dir = false;

    while ((sour < end) && (*sour == '/' || *sour == '\\'))
        sour++;
    while ((sour < end) && *sour == ' ')
    {
        *dest++ = '_';
        sour++;
    }
    while ((sour < end) && *sour != 0)
    {
        if (*sour == '/' || *sour == '\\')
        {
            sour++;
            while ((sour < end) && (*sour == '/' || *sour == '\\'))
                sour++;
            char* iter = dest - 1;
            while ((iter >= outputName) && *iter == ' ')
                *iter-- = '_';
            *dest++ = '\\';
            while ((sour < end) && *sour == ' ')
            {
                *dest++ = '_';
                sour++;
            }
        }
        else if (((unsigned char)*sour < 32) || strchr("*?<>|\":", *sour))
        {
            *dest++ = '_';
            sour++;
        }
        else
        {
            *dest++ = *sour++;
        }
    }
    if (dest > outputName && *(dest - 1) == '\\')
    {
        dest--;
        *dir = true;
    }
    char* iter = dest - 1;
    while ((iter >= outputName) && *iter == ' ')
        *iter-- = '_';
    *dest = 0;
    return std::string(outputName, dest - outputName);
}

// the new rule on 'len' bytes of 'src'; "<FAIL>" when it returns -1
static std::string Clean481(const char* src, size_t len, bool* dir = NULL)
{
    std::vector<char> out(SALZIP_CLEAN_NAME_SIZE(len));
    bool d = false;
    int n = SalZipCleanMemberName(src, len, out.data(), out.size(), &d);
    if (dir != NULL)
        *dir = d;
    if (n < 0)
        return "<FAIL>";
    if ((size_t)n != strlen(out.data()))
        return "<BADLEN>";
    return std::string(out.data(), n);
}
static std::string Clean481(const char* src, bool* dir = NULL) { return Clean481(src, strlen(src), dir); }

static bool IsSafe481(const std::string& s) // SalArcCleanItemPath leaves it unchanged
{
    std::vector<char> b(2 * s.size() + 8);
    return SalArcCleanItemPath(s.c_str(), b.data(), (int)b.size()) && s == b.data();
}

// does step 2 (087's rule) have anything to change in the old pass's output 'o'?
static bool Step2Touches481(const std::string& o)
{
    if (o.empty())
        return true;
    size_t i = 0;
    while (i <= o.size())
    {
        size_t j = o.find('\\', i);
        if (j == std::string::npos)
            j = o.size();
        std::string c = o.substr(i, j - i);
        if (c.empty() || c == "." || c == ".." || c.back() == '.' || c.back() == ' ' ||
            SalArcNameDetail::IsReservedDeviceName(c.data(), (int)c.size()))
            return true;
        i = j + 1;
    }
    return false;
}

static void TestZipNames481()
{
    bool dir = false;

    // --- the crafted names of the item and the probe
    CHECK(Clean481("../../escape1.txt") == "escape1.txt");
    CHECK(Clean481("..\\..\\escape2.txt") == "escape2.txt");
    CHECK(Clean481("x/../../../escape3.txt") == "x\\escape3.txt");
    CHECK(Clean481("sub/./a.txt") == "sub\\a.txt");
    CHECK(Clean481("trail.") == "trail_");
    CHECK(Clean481("CON") == "_CON");
    CHECK(Clean481("con.txt") == "_con.txt");
    CHECK(Clean481("nul.") == "_nul_");
    CHECK(Clean481("COM1/x") == "_COM1\\x");
    CHECK(Clean481("a.../b") == "a___\\b");
    CHECK(Clean481("a/b/../../../../c") == "a\\b\\c");
    CHECK(Clean481("..") == "_");
    CHECK(Clean481(".") == "_");
    CHECK(Clean481("...") == "___"); // not a ".." component: trailing dots replaced
    CHECK(Clean481("..x/y") == "..x\\y"); // a name that starts with dots stays
    // what the old code produced for them (the defect)
    CHECK(OldPass481("../../escape1.txt", 17, &dir) == "..\\..\\escape1.txt");
    CHECK(OldPass481("trail.", 6, &dir) == "trail.");
    CHECK(OldPass481("CON", 3, &dir) == "CON");

    // --- the folder mark
    CHECK(Clean481("dir/", &dir) == "dir" && dir);
    CHECK(Clean481("dir//", &dir) == "dir" && dir);
    CHECK(Clean481("dir", &dir) == "dir" && !dir);
    CHECK(Clean481("a/../", &dir) == "a" && dir);
    CHECK(Clean481("./", &dir) == "_" && dir);
    CHECK(Clean481("/", &dir) == "_" && !dir); // as before: no mark for a name of separators only
    CHECK(Clean481("", &dir) == "_" && !dir);
    CHECK(Clean481("a/..", &dir) == "a" && !dir);

    // --- forms already handled before 481 (unchanged behaviour)
    CHECK(Clean481("C:\\x") == "C_\\x");
    CHECK(Clean481("\\\\srv\\sh\\x") == "srv\\sh\\x");
    CHECK(Clean481("\\\\?\\C:\\x") == "_\\C_\\x");
    CHECK(Clean481("/etc/passwd") == "etc\\passwd");
    CHECK(Clean481("a:b") == "a_b");
    CHECK(Clean481("x::$DATA") == "x__$DATA");
    CHECK(Clean481("a\x01" "b\x1F" "c") == "a_b_c");
    CHECK(Clean481("a*?<>|\"b") == "a______b");
    CHECK(Clean481(" a /b ") == "_a_\\b_");
    CHECK(Clean481("  x") == "__x");
    CHECK(Clean481("a//b\\\\c") == "a\\b\\c");
    CHECK(Clean481("readme.txt") == "readme.txt");
    CHECK(Clean481(".cvspass") == ".cvspass");
    CHECK(Clean481("dir/sub/file.txt") == "dir\\sub\\file.txt");
    // UTF-8 bytes are copied unchanged
    CHECK(Clean481(U8_C_CARON_NFC "/" U8_CAP_C_CARON_NFC ".txt") == U8_C_CARON_NFC "\\" U8_CAP_C_CARON_NFC ".txt");
    CHECK(Clean481("\xF0\x9F\x93\x81/../x") == "\xF0\x9F\x93\x81\\x");
    // a NUL inside the stored bytes ends the name (as before)
    {
        const char n[] = {'a', '/', 'b', 0, 'c'};
        CHECK(Clean481(n, sizeof(n)) == "a\\b");
        const char d[] = {'.', '.', '/', 'x', 0, '.', '.'};
        CHECK(Clean481(d, sizeof(d)) == "x");
    }

    // --- bad arguments and the buffer bound
    {
        char out[64];
        bool d = true;
        CHECK(SalZipCleanMemberName(NULL, 0, out, sizeof(out), &d) == -1 && out[0] == 0 && !d);
        CHECK(SalZipCleanMemberName("a", 1, NULL, 10, &d) == -1);
        CHECK(SalZipCleanMemberName("a", 1, out, 0, &d) == -1);
        CHECK(SalZipCleanMemberName("abc", 3, out, SALZIP_CLEAN_NAME_SIZE(3) - 1, &d) == -1 && out[0] == 0);
        CHECK(SalZipCleanMemberName("abc", 3, out, SALZIP_CLEAN_NAME_SIZE(3), NULL) == 3 && strcmp(out, "abc") == 0);
        CHECK(SalZipCleanMemberName("", 0, out, SALZIP_CLEAN_NAME_SIZE(0), &d) == 1 && strcmp(out, "_") == 0);
        CHECK(SALZIP_CLEAN_NAME_SIZE(65535) == 3 * 65536); // ZIP_NAME_BUFFER_SIZE holds the longest stored name
    }
    {
        // the longest growth: 16,383 device-name components in a 65,532-byte name - kept whole, never cut
        std::string s;
        for (int i = 0; i < 16383; i++)
            s += "con/";
        std::string c = Clean481(s.c_str(), s.size(), &dir);
        CHECK(c.size() == (size_t)16383 * 5 - 1);
        CHECK(dir);
        CHECK(c.compare(0, 9, "_con\\_con") == 0);
        CHECK(IsSafe481(c));
        std::string m(65535, 'c'); // the longest stored name, no growth
        CHECK(Clean481(m.c_str(), m.size()) == m);
        std::string e(65535, '.'); // dots only: one component of dots -> all replaced
        CHECK(Clean481(e.c_str(), e.size()) == std::string(65535, '_'));
    }

    // --- SalZipMemberPathIsSafe (the join check)
    CHECK(SalZipMemberPathIsSafe("a.txt"));
    CHECK(SalZipMemberPathIsSafe("x\\escape3.txt"));
    CHECK(SalZipMemberPathIsSafe("_CON"));
    CHECK(SalZipMemberPathIsSafe("trail_"));
    CHECK(SalZipMemberPathIsSafe(U8_C_CARON_NFC "\\b"));
    CHECK(!SalZipMemberPathIsSafe(NULL));
    CHECK(!SalZipMemberPathIsSafe(""));
    CHECK(!SalZipMemberPathIsSafe("..\\x"));
    CHECK(!SalZipMemberPathIsSafe("a\\..\\..\\b"));
    CHECK(!SalZipMemberPathIsSafe("a\\.\\b"));
    CHECK(!SalZipMemberPathIsSafe(".."));
    CHECK(!SalZipMemberPathIsSafe("CON"));
    CHECK(!SalZipMemberPathIsSafe("con.txt"));
    CHECK(!SalZipMemberPathIsSafe("a."));
    CHECK(!SalZipMemberPathIsSafe("a "));
    CHECK(!SalZipMemberPathIsSafe("a:b"));
    CHECK(!SalZipMemberPathIsSafe("a/b"));
    CHECK(!SalZipMemberPathIsSafe("\\x"));
    CHECK(!SalZipMemberPathIsSafe("x\\"));
    CHECK(!SalZipMemberPathIsSafe("a\\\\b"));
    CHECK(!SalZipMemberPathIsSafe("C:\\x"));
    CHECK(!SalZipMemberPathIsSafe("\\\\srv\\sh\\x"));

    // --- random names: safe, idempotent, the old folder mark, the old output when step 2 has nothing to do,
    // nothing cut; every output accepted by the join check
    {
        static const char alphabet[] = {'a', 'b', 'C', 'O', 'N', 'n', 'u', 'l', 'x', '1', '.', '.', '.', ' ', '/',
                                        '/', '\\', ':', '*', '\x01', 0, '\xC4', '\x8D', '$', '_'};
        unsigned int seed = 481;
        int unsafeOld = 0, parity = 0, notSafe = 0, notIdem = 0, badDir = 0, notParity = 0, cut = 0, joinRefused = 0;
        for (int n = 0; n < 200000; n++)
        {
            seed = seed * 1103515245u + 12345u;
            size_t len = (seed >> 16) % 14;
            char src[16];
            for (size_t i = 0; i < len; i++)
            {
                seed = seed * 1103515245u + 12345u;
                src[i] = alphabet[(seed >> 16) % sizeof(alphabet)];
            }
            bool oldDir = false, newDir = false;
            std::string o = OldPass481(src, len, &oldDir);
            std::string c = Clean481(src, len, &newDir);
            if (!IsSafe481(o))
                unsafeOld++;
            if (!IsSafe481(c))
                notSafe++;
            if (!SalZipMemberPathIsSafe(c.c_str()))
                joinRefused++;
            bool d2 = true;
            if (Clean481(c.c_str(), c.size(), &d2) != c || d2)
                notIdem++;
            if (newDir != oldDir)
                badDir++;
            if (!Step2Touches481(o))
            {
                parity++;
                if (c != o)
                    notParity++;
            }
            // nothing cut: every kept component of the old output is in the new one, at least as long
            size_t kept = 0, comps = 0, i = 0;
            while (i <= o.size())
            {
                size_t j = o.find('\\', i);
                if (j == std::string::npos)
                    j = o.size();
                size_t l = j - i;
                if (!(l == 0 || (l == 1 && o[i] == '.') || (l == 2 && o[i] == '.' && o[i + 1] == '.')))
                {
                    kept += l;
                    comps++;
                }
                i = j + 1;
            }
            if (c.size() < kept + (comps ? comps - 1 : 0))
                cut++;
        }
        printf("  zipname481: 200000 random names, %d unsafe under the old pass, %d left unchanged by step 2\n",
               unsafeOld, parity);
        CHECK(unsafeOld > 1000); // the corpus does exercise the defect
        CHECK(parity > 10000);   // and plain names
        CHECK(notSafe == 0);
        CHECK(joinRefused == 0);
        CHECK(notIdem == 0);
        CHECK(badDir == 0);
        CHECK(notParity == 0);
        CHECK(cut == 0);
    }
}
