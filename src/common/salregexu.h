// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salregexu.h (feature 530)
//
// Regular expressions on characters (code points) for the content the byte engine of regexp.cpp
// cannot read: UTF-16, UTF-8 letters outside ASCII and the Unicode cells of the DB Viewer.
//
// The syntax, the errors and the choice of the match are those of CRegularExpression:
//   ^ $ . [abc] [a-z] [^abc] ( ) | * + ? \x   at most 9 pairs of parentheses, "[...]" without
//   escapes, no repetition of what may be empty (except ?), no nested repetition.
// Without regard to case: letters of all languages (SalTextFold).
//
//   CSalRegExpU::Set       compiles; returns 0 or an error with the value of CRegExpErrors
//   CSalRegExpU::Search    forward: the first match that begins at or behind 'pos';
//                          backward: the last match that ends at or before 'pos'. ^ and $ are the
//                          ends of the line in both directions. -1 = none, -2 = low memory
//
// The matcher tries the alternatives in the order of the byte engine but remembers every state that
// failed, so the time and the memory are bounded by the expression x the line and nothing recurses
// over the text (the byte engine recurses for every repetition of a group).
//
// Header-only; an object is used by one thread at a time.
//
//*****************************************************************************

#include "saltextenc.h"
#include <stdlib.h>

// the values of CRegExpErrors (regexp.h)
#define SREU_OK 0
#define SREU_LOWMEMORY 1
#define SREU_EMPTY 2
#define SREU_TOOBIG 3
#define SREU_TOOMANYPARENS 4
#define SREU_UNMATCHEDPAREN 5
#define SREU_COULDBEEMPTY 6
#define SREU_NESTED 7
#define SREU_INVALIDRANGE 8
#define SREU_UNMATCHEDBRACKET 9
#define SREU_FOLLOWSNOTHING 10
#define SREU_TRAILINGBACKSLASH 11
#define SREU_INTERNAL 12

class CSalRegExpU
{
protected:
    enum COp
    {
        opChar,  // A = the character (folded without regard to case)
        opAny,   //
        opClass, // A = the first range, B = their number, Not
        opBol,   //
        opEol,   //
        opSplit, // continue at A, then at B
        opJump,  // continue at A
        opMatch
    };
    enum
    {
        SetSize = 0x10000 / 8
    };
    struct CInst
    {
        BYTE Op;
        BYTE Not;
        uint32_t A, B;
        int Set; // opClass without regard to case: the index of its set in Sets
    };
    enum CNodeType
    {
        ntChar,
        ntAny,
        ntClass,
        ntBol,
        ntEol,
        ntEmpty,
        ntCat, // L, then R
        ntAlt, // L or R
        ntStar,
        ntPlus,
        ntOpt
    };
    struct CNode
    {
        BYTE Type;
        BYTE Not;
        uint32_t A, B; // the character / the first range and their number
        int L, R;
    };
    struct CState
    {
        int Pc, Pos;
    };

    bool CaseSensitive;
    bool ForwardSearch;
    CInst* Prog;
    int ProgLen;
    CSalTextRange* Ranges;
    int RangesLen;
    BYTE* Sets;    // for every class the capital forms of its characters (basic plane), SetSize bytes each
    int FirstChar; // the character every match begins with (index of its instruction), -1 = not known

    // compiler
    const uint32_t* Pat;
    int PatLen;
    int P;
    CNode* Nodes;
    int NodesLen;
    int Parens;
    int Depth;
    int Error;

    // matcher
    DWORD* Visited;
    size_t VisitedCap;
    CState* Stack;
    int StackCap;

public:
    CSalRegExpU()
    {
        Prog = NULL;
        Ranges = NULL;
        Sets = NULL;
        Nodes = NULL;
        Visited = NULL;
        VisitedCap = 0;
        Stack = NULL;
        StackCap = 0;
        ProgLen = RangesLen = 0;
        CaseSensitive = ForwardSearch = true;
        FirstChar = -1;
    }
    ~CSalRegExpU()
    {
        Clear();
        free(Visited);
        free(Stack);
    }
    CSalRegExpU(const CSalRegExpU&) = delete;
    CSalRegExpU& operator=(const CSalRegExpU&) = delete;

    void Clear()
    {
        free(Prog);
        free(Ranges);
        free(Sets);
        Sets = NULL;
        Prog = NULL;
        Ranges = NULL;
        ProgLen = RangesLen = 0;
    }

    bool IsGood() const { return Prog != NULL; }
    bool IsForward() const { return ForwardSearch; }

    int Set(const uint32_t* pattern, int len, bool caseSensitive, bool forward)
    {
        Clear();
        CaseSensitive = caseSensitive;
        ForwardSearch = forward;
        Pat = pattern;
        PatLen = len;
        P = 0;
        NodesLen = 0;
        Parens = Depth = 0;
        Error = SREU_OK;
        if (len < 0)
            return SREU_EMPTY;
        if (len > 32767)
            return SREU_TOOBIG;
        // a character makes at most two nodes (itself and a concatenation), an empty branch one more
        Nodes = (CNode*)malloc((3 * (size_t)len + 4) * sizeof(CNode));
        Ranges = (CSalTextRange*)malloc(((size_t)len + 1) * sizeof(CSalTextRange));
        Prog = (CInst*)malloc((4 * (size_t)len + 8) * sizeof(CInst));
        if (Nodes == NULL || Ranges == NULL || Prog == NULL)
            Error = SREU_LOWMEMORY;
        else
        {
            bool width;
            int root = ParseAlt(&width);
            if (Error == SREU_OK && P < PatLen)
                Error = SREU_UNMATCHEDPAREN; // only ')' stops the top level
            if (Error == SREU_OK)
            {
                Emit(root);
                Add(opMatch);
                FirstChar = Prog[0].Op == opChar ? 0 : -1;
                if (!CaseSensitive && !MakeSets())
                    Error = SREU_LOWMEMORY;
            }
        }
        free(Nodes);
        Nodes = NULL;
        if (Error != SREU_OK)
            Clear();
        return Error;
    }

    int Search(const uint32_t* line, int len, int pos, int* foundLen)
    {
        *foundLen = 0;
        if (Prog == NULL || pos < 0 || pos > len)
            return -1;
        size_t need = ((size_t)ProgLen * ((size_t)len + 1) + 31) / 32;
        if (need > VisitedCap)
        {
            free(Visited);
            VisitedCap = 0;
            Visited = (DWORD*)malloc(need * sizeof(DWORD));
            if (Visited == NULL)
                return -2;
            VisitedCap = need;
        }
        memset(Visited, 0, need * sizeof(DWORD));
        for (int s = pos; s >= 0 && s <= len; s += ForwardSearch ? 1 : -1)
        {
            if (FirstChar >= 0)
            {
                if (ForwardSearch ? s >= len : s <= 0)
                    break; // the match needs a character
                if (!CharIs(Prog + FirstChar, line[ForwardSearch ? s : s - 1]))
                    continue;
            }
            int end = MatchAt(line, len, s);
            if (end == -2)
                return -2;
            if (end >= 0)
            {
                *foundLen = ForwardSearch ? end - s : s - end;
                return ForwardSearch ? s : end;
            }
        }
        return -1;
    }

protected:
    static bool IsMult(uint32_t c) { return c == '*' || c == '+' || c == '?'; }

    int NewNode(int type, int l = -1, int r = -1)
    {
        CNode* n = Nodes + NodesLen;
        n->Type = (BYTE)type;
        n->Not = 0;
        n->A = n->B = 0;
        n->L = l;
        n->R = r;
        return NodesLen++;
    }

    int Fail(int error)
    {
        if (Error == SREU_OK)
            Error = error;
        return -1;
    }

    int ParseAlt(bool* width)
    {
        int left = ParseCat(width);
        while (Error == SREU_OK && P < PatLen && Pat[P] == '|')
        {
            P++;
            bool w;
            int right = ParseCat(&w);
            *width = *width && w;
            if (Error == SREU_OK)
                left = NewNode(ntAlt, left, right);
        }
        return left;
    }

    int ParseCat(bool* width)
    {
        *width = false;
        int left = -1;
        while (Error == SREU_OK && P < PatLen && Pat[P] != '|' && Pat[P] != ')')
        {
            bool w;
            int right = ParsePiece(&w);
            if (Error != SREU_OK)
                return -1;
            *width = *width || w;
            left = left < 0 ? right : NewNode(ntCat, left, right);
        }
        return left < 0 ? NewNode(ntEmpty) : left;
    }

    int ParsePiece(bool* width)
    {
        int atom = ParseAtom(width);
        if (Error != SREU_OK || P >= PatLen || !IsMult(Pat[P]))
            return atom;
        uint32_t op = Pat[P];
        if (!*width && op != '?')
            return Fail(SREU_COULDBEEMPTY);
        *width = op == '+';
        P++;
        if (P < PatLen && IsMult(Pat[P]))
            return Fail(SREU_NESTED);
        return NewNode(op == '*' ? ntStar : op == '+' ? ntPlus
                                                      : ntOpt,
                       atom);
    }

    int CharNode(uint32_t c, bool* width)
    {
        *width = true;
        int n = NewNode(ntChar);
        Nodes[n].A = CaseSensitive ? c : SalTextFold(c);
        return n;
    }

    int ParseAtom(bool* width)
    {
        *width = false;
        uint32_t c = Pat[P++];
        switch (c)
        {
        case '^':
            return NewNode(ntBol);
        case '$':
            return NewNode(ntEol);
        case '.':
            *width = true;
            return NewNode(ntAny);
        case '[':
            *width = true;
            return ParseClass();
        case '(':
        {
            if (++Parens > 9)
                return Fail(SREU_TOOMANYPARENS);
            int n = ParseAlt(width);
            if (Error != SREU_OK)
                return -1;
            if (P >= PatLen || Pat[P] != ')')
                return Fail(SREU_UNMATCHEDPAREN);
            P++;
            return n;
        }
        case '*':
        case '+':
        case '?':
            return Fail(SREU_FOLLOWSNOTHING);
        case '\\':
            if (P >= PatLen)
                return Fail(SREU_TRAILINGBACKSLASH);
            return CharNode(Pat[P++], width);
        default:
            return CharNode(c, width);
        }
    }

    void AddRange(uint32_t first, uint32_t last)
    {
        Ranges[RangesLen].First = first;
        Ranges[RangesLen++].Last = last;
    }

    int ParseClass()
    {
        int n = NewNode(ntClass);
        Nodes[n].A = RangesLen;
        if (P < PatLen && Pat[P] == '^')
        {
            Nodes[n].Not = 1;
            P++;
        }
        if (P < PatLen && (Pat[P] == ']' || Pat[P] == '-'))
        {
            AddRange(Pat[P], Pat[P]);
            P++;
        }
        while (P < PatLen && Pat[P] != ']')
        {
            if (Pat[P] == '-')
            {
                P++;
                if (P >= PatLen || Pat[P] == ']')
                    AddRange('-', '-');
                else
                {
                    if (Pat[P - 2] > Pat[P])
                        return Fail(SREU_INVALIDRANGE);
                    AddRange(Pat[P - 2], Pat[P]);
                    P++;
                }
            }
            else
            {
                AddRange(Pat[P], Pat[P]);
                P++;
            }
        }
        if (P >= PatLen)
            return Fail(SREU_UNMATCHEDBRACKET);
        P++;
        Nodes[n].B = RangesLen - Nodes[n].A;
        return n;
    }

    int Add(int op, uint32_t a = 0, uint32_t b = 0, int not_ = 0)
    {
        CInst* i = Prog + ProgLen;
        i->Op = (BYTE)op;
        i->Not = (BYTE)not_;
        i->A = a;
        i->B = b;
        i->Set = 0;
        return ProgLen++;
    }

    // Concatenations form a chain to the left as long as the expression: walked by a loop. The
    // recursion is bounded by the parentheses (at most 9 levels) and by the alternatives' chain,
    // which is a loop, too.
    void Emit(int node)
    {
        const CNode* n = Nodes + node;
        switch (n->Type)
        {
        case ntChar:
            Add(opChar, n->A);
            break;
        case ntAny:
            Add(opAny);
            break;
        case ntClass:
            Add(opClass, n->A, n->B, n->Not);
            break;
        case ntBol:
            Add(opBol);
            break;
        case ntEol:
            Add(opEol);
            break;
        case ntEmpty:
            break;
        case ntCat:
            if (!ForwardSearch) // the text is read from its end
            {
                while (Nodes[node].Type == ntCat)
                {
                    Emit(Nodes[node].R);
                    node = Nodes[node].L;
                }
                Emit(node);
            }
            else
                EmitChain(node);
            break;
        case ntAlt:
            EmitAlt(node);
            break;
        case ntStar:
        {
            int split = Add(opSplit);
            Emit(n->L);
            Add(opJump, split);
            Prog[split].A = split + 1;
            Prog[split].B = ProgLen;
            break;
        }
        case ntPlus:
        {
            int start = ProgLen;
            Emit(n->L);
            int split = Add(opSplit, start);
            Prog[split].B = ProgLen;
            break;
        }
        case ntOpt:
        {
            int split = Add(opSplit);
            Emit(n->L);
            Prog[split].A = split + 1;
            Prog[split].B = ProgLen;
            break;
        }
        }
    }

    // the elements of a chain to the left in the order of the expression; the L links are turned to
    // lead back up (every node is emitted once)
    void EmitChain(int node)
    {
        int up = -1;
        while (Nodes[node].Type == ntCat)
        {
            int l = Nodes[node].L;
            Nodes[node].L = up;
            up = node;
            node = l;
        }
        Emit(node);
        while (up >= 0)
        {
            Emit(Nodes[up].R);
            up = Nodes[up].L;
        }
    }

    // x|y|z: split x, (split y, z). Backward the byte engine tries the alternatives from the last one
    // (its expression is written from the end), so the choice stays the same here.
    void EmitAlt(int node)
    {
        int up = -1;
        int jumps = -1; // chain of the jumps to the end, linked by their A
        int count = 0;
        if (ForwardSearch)
        {
            while (Nodes[node].Type == ntAlt)
            {
                int l = Nodes[node].L;
                Nodes[node].L = up;
                up = node;
                node = l;
            }
        }
        for (;;)
        {
            int branch;
            bool last;
            if (ForwardSearch)
            {
                branch = count == 0 ? node : Nodes[up].R;
                if (count > 0)
                    up = Nodes[up].L;
                last = up < 0;
            }
            else
            {
                last = Nodes[node].Type != ntAlt;
                branch = last ? node : Nodes[node].R;
                node = last ? node : Nodes[node].L;
            }
            count++;
            if (last)
            {
                Emit(branch);
                break;
            }
            int split = Add(opSplit);
            Emit(branch);
            jumps = Add(opJump, (uint32_t)jumps);
            Prog[split].A = split + 1;
            Prog[split].B = ProgLen;
        }
        while (jumps >= 0)
        {
            int next = (int)Prog[jumps].A;
            Prog[jumps].A = ProgLen;
            jumps = next;
        }
    }

    bool InRanges(const CInst* i, uint32_t c) const
    {
        const CSalTextRange* r = Ranges + i->A;
        for (uint32_t k = 0; k < i->B; k++)
            if (c >= r[k].First && c <= r[k].Last)
                return true;
        return false;
    }

    // Without regard to case a class holds a character when it holds any letter equal to it: the sets
    // answer that by the capital form.
    bool MakeSets()
    {
        int classes = 0;
        for (int i = 0; i < ProgLen; i++)
            classes += Prog[i].Op == opClass;
        if (classes == 0)
            return true;
        Sets = (BYTE*)calloc(classes, SetSize);
        if (Sets == NULL)
            return false;
        classes = 0;
        for (int i = 0; i < ProgLen; i++)
        {
            if (Prog[i].Op != opClass)
                continue;
            BYTE* set = Sets + (size_t)classes * SetSize;
            for (uint32_t k = 0; k < Prog[i].B; k++)
            {
                const CSalTextRange* r = Ranges + Prog[i].A + k;
                for (uint32_t c = r->First; c <= r->Last && c < 0x10000; c++)
                {
                    uint32_t f = SalTextFold(c);
                    set[f >> 3] |= 1 << (f & 7);
                }
            }
            Prog[i].Set = classes++;
        }
        return true;
    }

    bool InClass(const CInst* i, uint32_t c) const
    {
        bool in;
        if (CaseSensitive || c >= 0x10000)
        {
            in = InRanges(i, c);
            if (!in && !CaseSensitive)
            {
                uint32_t f = SalTextFold(c);
                static const BYTE distance[] = {0x28, 0x27, 0x40, 0x20, 0x22}; // capital to small letter, see SalTextFold
                in = f != c && InRanges(i, f);
                for (int k = 0; k < (int)_countof(distance) && !in; k++)
                    in = SalTextFold(f + distance[k]) == f && InRanges(i, f + distance[k]);
            }
        }
        else
        {
            uint32_t f = SalTextFold(c);
            in = ((Sets[(size_t)i->Set * SetSize + (f >> 3)] >> (f & 7)) & 1) != 0;
        }
        return in != (i->Not != 0);
    }

    bool CharIs(const CInst* i, uint32_t c) const
    {
        return c == i->A || (!CaseSensitive && SalTextFold(c) == i->A);
    }

    bool Push(int* count, int pc, int pos)
    {
        if (*count == StackCap)
        {
            int cap = StackCap == 0 ? 1024 : StackCap * 2;
            CState* s = (CState*)realloc(Stack, cap * sizeof(CState));
            if (s == NULL)
                return false;
            Stack = s;
            StackCap = cap;
        }
        Stack[*count].Pc = pc;
        Stack[(*count)++].Pos = pos;
        return true;
    }

    // returns the other end of the match, -1 = none, -2 = low memory
    int MatchAt(const uint32_t* line, int len, int start)
    {
        int count = 0;
        int pc = 0, pos = start;
        int step = ForwardSearch ? 1 : -1;
        for (;;)
        {
            const CInst* i = Prog + pc;
            bool ok = true;
            if (i->Op == opSplit || i->Op == opJump)
            {
                size_t bit = (size_t)pos * ProgLen + pc;
                if (Visited[bit >> 5] & (1u << (bit & 31)))
                    ok = false; // failed before
                else
                {
                    Visited[bit >> 5] |= 1u << (bit & 31);
                    if (i->Op == opSplit && !Push(&count, i->B, pos))
                        return -2;
                    pc = i->A;
                    continue;
                }
            }
            else if (i->Op == opMatch)
                return pos;
            else if (i->Op == opBol)
                ok = pos == 0;
            else if (i->Op == opEol)
                ok = pos == len;
            else if (ForwardSearch ? pos >= len : pos <= 0)
                ok = false;
            else
            {
                uint32_t c = line[ForwardSearch ? pos : pos - 1];
                ok = i->Op == opAny || (i->Op == opChar ? CharIs(i, c) : InClass(i, c));
                if (ok)
                    pos += step;
            }
            if (ok)
                pc++;
            else
            {
                if (count == 0)
                    return -1;
                count--;
                pc = Stack[count].Pc;
                pos = Stack[count].Pos;
            }
        }
    }
};
