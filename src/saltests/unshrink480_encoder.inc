// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// unshrink480_encoder.inc - feature 480: a reference Shrink (ZIP method 1) encoder for the tests of
// src/common/salunshrink.h and for the probe's archives (specs/480-zip-unshrink-bounds/probe/mkshrink480.cpp).
// Needs salunshrink.h, <vector> and <cstring> before it.
//
// It mirrors the decoder's dictionary exactly: every emitted code but the last adds the node
// (code, next byte) to the lowest free slot above the last one assigned since the last clear - the node
// the decoder adds when it reads the next code. A code that no longer fits is preceded by 256,1; when no
// slot is free (or every 'forcedClearEvery' codes) it emits 256,2 and clears the leaves of its model with
// the decoder's own rule. It only matches strings the decoder can rebuild: never a node whose parent is
// free (an orphan) or a self-linked node, which a partial clear can leave behind (the decoder refuses
// them, as Info-ZIP 6.0 and 7-Zip do).

struct ShrinkEncoder480
{
    std::vector<unsigned char> out;
    unsigned long long acc = 0;
    int nacc = 0;
    int codesize = 9;
    unsigned lastfree = 256;
    std::vector<unsigned short> parent;
    std::vector<unsigned char> value;
    std::vector<unsigned short> child; // (parent << 8 | byte) -> code, validated on use
    int forcedClearEvery = 0;          // 0 = clear only when the dictionary is full
    int maxCodesize = 9;
    int clears = 0;
    int kwkwk = 0;   // codes emitted the decoder will read as KwKwK
    bool failed = false; // a full dictionary without a leaf to clear (never for ordinary data)

    ShrinkEncoder480() : parent(SAL_UNSHRINK_HSIZE), value(SAL_UNSHRINK_HSIZE), child(SAL_UNSHRINK_HSIZE * 256, 0)
    {
        for (int c = 0; c < 256; c++)
        {
            parent[c] = 256;
            value[c] = (unsigned char)c;
        }
        parent[256] = 256;
        for (int c = 257; c < SAL_UNSHRINK_HSIZE; c++)
            parent[c] = SAL_UNSHRINK_HSIZE; // free
    }

    void Put(unsigned code, int size)
    {
        acc |= (unsigned long long)code << nacc;
        nacc += size;
        while (nacc >= 8)
        {
            out.push_back((unsigned char)(acc & 0xFF));
            acc >>= 8;
            nacc -= 8;
        }
    }

    void Emit(unsigned code)
    {
        while (code >= (1u << codesize))
        {
            Put(256, codesize);
            Put(1, codesize);
            codesize++;
            if (codesize > maxCodesize)
                maxCodesize = codesize;
        }
        Put(code, codesize);
    }

    bool Lookup(unsigned w, unsigned c, unsigned* x) const
    {
        unsigned cand = child[(w << 8) | c];
        if (cand <= 256 || cand == w || parent[cand] != w || value[cand] != c)
            return false;
        *x = cand;
        return true;
    }

    unsigned FindFree() const
    {
        unsigned f = lastfree + 1;
        while (f < (unsigned)SAL_UNSHRINK_HSIZE && parent[f] != SAL_UNSHRINK_HSIZE)
            f++;
        return f;
    }

    void Clear()
    {
        Put(256, codesize);
        Put(2, codesize);
        SalUnshrinkDetail::PartialClear(parent.data());
        lastfree = 256;
        clears++;
    }

    // adds the node (w, c) after w was emitted, as the decoder will when it reads the next code
    void AddNode(unsigned w, unsigned c, int* sinceClear)
    {
        if (forcedClearEvery > 0 && ++*sinceClear >= forcedClearEvery)
        {
            Clear();
            *sinceClear = 0;
        }
        unsigned f = FindFree();
        if (f >= (unsigned)SAL_UNSHRINK_HSIZE)
        {
            Clear();
            *sinceClear = 0;
            f = FindFree();
            if (f >= (unsigned)SAL_UNSHRINK_HSIZE)
            {
                failed = true;
                return;
            }
        }
        lastfree = f;
        parent[f] = (unsigned short)w;
        value[f] = (unsigned char)c;
        child[(w << 8) | c] = (unsigned short)f; // a self-linked or orphan node fails Lookup's checks
        pendingNew = f;
    }

    unsigned pendingNew = 0; // the node the decoder does not have yet (a KwKwK reference to it)

    std::vector<unsigned char> Encode(const unsigned char* data, size_t n)
    {
        if (n > 0)
        {
            unsigned w = data[0];
            int sinceClear = 0;
            for (size_t i = 1; i < n && !failed; i++)
            {
                unsigned c = data[i];
                unsigned x;
                // w was reached from a root since the last clear, so its chain is valid; Lookup checks the
                // last link (a node whose parent is not w - stale, orphaned or self-linked - is not used)
                if (Lookup(w, c, &x))
                {
                    w = x;
                    continue;
                }
                if (w == pendingNew)
                    kwkwk++;
                Emit(w);
                AddNode(w, c, &sinceClear);
                w = c;
            }
            if (w == pendingNew)
                kwkwk++;
            Emit(w);
        }
        if (nacc > 0)
            out.push_back((unsigned char)(acc & 0xFF));
        nacc = 0;
        acc = 0;
        return out;
    }
};
