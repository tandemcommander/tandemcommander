// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// salgitgraph.h - feature 449 (Git Client): the commit graph's lane layout, built incrementally
// while the history streams in (research D7, spec FR-045..FR-047, S46, S47). Pure; the plug-in
// paints the rows, saltests check the invariants.
//
// Model: every row is one commit drawn as a node on lane 'Lane'. A row is split at its middle:
//   - sgsPass   : a lane that only passes the row, top of lane From to bottom of the same lane;
//   - sgsIn     : the upper half, from the top of lane From to the node (lane To = the node);
//   - sgsOut    : the lower half, from the node (lane From) to the bottom of lane To;
// Lanes are never compacted (a passing lane stays straight); a free lane slot is reused by the
// next new lane. A lane keeps one colour from its start to its end. A new lane takes the first
// palette colour that its neighbour lanes at that row do not use.
// Lanes still open after the last loaded row continue to commits not loaded (a capped history,
// a shallow boundary, a filtered view): the painter fades them (OpenLanesAtEnd).

#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <cstdint>

enum CSalGitSegKind : uint8_t
{
    sgsPass = 0,
    sgsIn = 1,
    sgsOut = 2,
};

struct CSalGitSeg
{
    uint16_t From;
    uint16_t To;
    uint8_t Color;
    uint8_t Kind; // CSalGitSegKind
};

struct CSalGitGraphRow
{
    uint32_t SegStart = 0;
    uint16_t SegCount = 0;
    uint16_t Lane = 0;
    uint16_t Width = 0; // lanes used by the row (max lane index + 1)
    uint8_t Color = 0;
    uint8_t Flags = 0; // SALGIT_ROW_xxx
};

#define SALGIT_ROW_TIP 0x01       // nothing above leads to the node (a branch tip)
#define SALGIT_ROW_ROOT 0x02      // no parents (a root commit)
#define SALGIT_ROW_MERGE 0x04     // two or more parents
#define SALGIT_ROW_CONTINUES 0x08 // set by Finish(): a parent lane continues below the last row

// 455 (O2): what the history list shows decides which parents the graph follows
enum CSalGitGraphMode
{
    sggmFull,        // every parent
    sggmFirstParent, // `--first-parent`: the other parents are not listed - not followed
    sggmFiltered,    // an author / message filter: rows are not neighbours in the history - no lines
};

// the lanes a graph uses at most (455 O2): a parent past them gets no lane of its own
#define SALGIT_GRAPH_MAX_LANES 1024

class CSalGitGraph
{
public:
    explicit CSalGitGraph(int paletteSize = 8, int maxLanes = SALGIT_GRAPH_MAX_LANES)
        : Palette(paletteSize < 2 ? 2 : paletteSize), MaxLanes(maxLanes < 2 ? 2 : maxLanes > 60000 ? 60000 : maxLanes)
    {
    }

    void Clear()
    {
        Rows.clear();
        Segs.clear();
        Lanes.clear();
        Index.clear();
    }

    // adds the next commit in display order (children before parents: --date-order or
    // --topo-order); 'parents' in Git's order (first parent first)
    void Add(const std::string& oid, const std::vector<std::string>& parentsIn, CSalGitGraphMode mode = sggmFull)
    {
        static const std::vector<std::string> none;
        std::vector<std::string> firstOnly;
        if (mode == sggmFirstParent && parentsIn.size() > 1)
            firstOnly.push_back(parentsIn[0]);
        const std::vector<std::string>& parents = mode == sggmFiltered ? none : mode == sggmFirstParent && parentsIn.size() > 1 ? firstOnly : parentsIn;
        CSalGitGraphRow row;
        row.SegStart = (uint32_t)Segs.size();
        // 1) lanes that expect this commit
        int node = -1;
        std::vector<int> expecting;
        for (int i = 0; i < (int)Lanes.size(); i++)
            if (Lanes[i].Active && Lanes[i].Oid == oid)
                expecting.push_back(i);
        uint8_t nodeColor;
        if (expecting.empty())
        {
            node = FirstFree();
            if (node >= MaxLanes)
            {
                // every lane is taken: the last one's line ends here and the node takes it
                node = MaxLanes - 1;
                Lanes[node].Active = false;
            }
            nodeColor = PickColor(node);
            Ensure(node);
            Lanes[node].Active = true;
            Lanes[node].Oid = oid;
            Lanes[node].Color = nodeColor;
            row.Flags |= SALGIT_ROW_TIP;
        }
        else
        {
            node = expecting[0];
            nodeColor = Lanes[node].Color;
        }
        for (int i : expecting)
            Seg(sgsIn, i, node, Lanes[i].Color);
        // 2) lanes passing this row
        for (int i = 0; i < (int)Lanes.size(); i++)
            if (Lanes[i].Active && Lanes[i].Oid != oid)
                Seg(sgsPass, i, i, Lanes[i].Color);
        // the expecting lanes end at the node (the node lane is reassigned below)
        for (int i : expecting)
            Lanes[i].Active = false;
        Lanes[node].Active = false;
        // 3) parents
        if (parentsIn.empty())
            row.Flags |= SALGIT_ROW_ROOT;
        if (parentsIn.size() > 1)
            row.Flags |= SALGIT_ROW_MERGE;
        for (size_t p = 0; p < parents.size(); p++)
        {
            const std::string& par = parents[p];
            int existing = FindActive(par);
            if (existing >= 0)
            {
                Seg(sgsOut, node, existing, Lanes[existing].Color);
                continue;
            }
            int lane;
            uint8_t color;
            if (p == 0 && !Lanes[node].Active)
            {
                lane = node; // the first parent continues the node's lane and colour
                color = nodeColor;
            }
            else
            {
                lane = FirstFree();
                if (lane >= MaxLanes)
                    continue; // no lane left (455 O2): this parent's line is not drawn
                color = PickColor(lane);
            }
            Ensure(lane);
            Lanes[lane].Active = true;
            Lanes[lane].Oid = par;
            Lanes[lane].Color = color;
            Seg(sgsOut, node, lane, color);
        }
        row.Lane = (uint16_t)node;
        row.Color = nodeColor;
        row.SegCount = (uint16_t)(Segs.size() - row.SegStart);
        int w = node + 1;
        for (uint32_t s = row.SegStart; s < Segs.size(); s++)
        {
            if (Segs[s].From + 1 > w)
                w = Segs[s].From + 1;
            if (Segs[s].To + 1 > w)
                w = Segs[s].To + 1;
        }
        row.Width = (uint16_t)w;
        Index[oid] = (uint32_t)Rows.size();
        Rows.push_back(row);
        TrimLanes();
    }

    // lanes open after the last row (they continue to commits not loaded)
    std::vector<int> OpenLanes() const
    {
        std::vector<int> r;
        for (int i = 0; i < (int)Lanes.size(); i++)
            if (Lanes[i].Active)
                r.push_back(i);
        return r;
    }

    // marks rows whose lower segments lead into lanes left open at the end (called when the
    // history is complete or capped); returns the number of open lanes
    int Finish()
    {
        int n = (int)OpenLanes().size();
        if (!Rows.empty() && n > 0)
            Rows.back().Flags |= SALGIT_ROW_CONTINUES;
        return n;
    }

    size_t RowCount() const { return Rows.size(); }
    const CSalGitGraphRow& Row(size_t i) const { return Rows[i]; }
    const CSalGitSeg* RowSegs(size_t i) const { return Segs.data() + Rows[i].SegStart; }
    int PaletteSize() const { return Palette; }
    int RowOf(const std::string& oid) const
    {
        auto it = Index.find(oid);
        return it == Index.end() ? -1 : (int)it->second;
    }
    size_t MemoryBytes() const { return Rows.capacity() * sizeof(CSalGitGraphRow) + Segs.capacity() * sizeof(CSalGitSeg); }

private:
    struct Lane
    {
        bool Active = false;
        std::string Oid;
        uint8_t Color = 0;
    };
    int Palette;
    int MaxLanes;
    std::vector<Lane> Lanes;
    std::vector<CSalGitGraphRow> Rows;
    std::vector<CSalGitSeg> Segs;
    std::unordered_map<std::string, uint32_t> Index;

    void Ensure(int lane)
    {
        if (lane >= (int)Lanes.size())
            Lanes.resize(lane + 1);
    }
    int FirstFree() const
    {
        for (int i = 0; i < (int)Lanes.size(); i++)
            if (!Lanes[i].Active)
                return i;
        return (int)Lanes.size();
    }
    int FindActive(const std::string& oid) const
    {
        for (int i = 0; i < (int)Lanes.size(); i++)
            if (Lanes[i].Active && Lanes[i].Oid == oid)
                return i;
        return -1;
    }
    // first palette colour not used by the active neighbour lanes (lane-1, lane+1); when both
    // neighbours and every colour collide, the colour least used among active lanes
    uint8_t PickColor(int lane) const
    {
        std::vector<int> used(Palette, 0);
        for (int i = 0; i < (int)Lanes.size(); i++)
            if (Lanes[i].Active && i != lane)
                used[Lanes[i].Color % Palette]++;
        auto neighbour = [&](int i)
        { return i >= 0 && i < (int)Lanes.size() && Lanes[i].Active; };
        int start = (int)(Rows.size() + lane) % Palette; // spread colours over time
        int best = -1;
        for (int k = 0; k < Palette; k++)
        {
            int c = (start + k) % Palette;
            if (neighbour(lane - 1) && Lanes[lane - 1].Color == c)
                continue;
            if (neighbour(lane + 1) && Lanes[lane + 1].Color == c)
                continue;
            if (used[c] == 0)
                return (uint8_t)c;
            if (best < 0 || used[c] < used[best])
                best = c;
        }
        return (uint8_t)(best < 0 ? start : best);
    }
    void Seg(CSalGitSegKind k, int from, int to, uint8_t color)
    {
        CSalGitSeg s;
        s.From = (uint16_t)from;
        s.To = (uint16_t)to;
        s.Color = color;
        s.Kind = (uint8_t)k;
        Segs.push_back(s);
    }
    void TrimLanes()
    {
        while (!Lanes.empty() && !Lanes.back().Active)
            Lanes.pop_back();
    }
};

// Checks the layout invariants (saltests, SC-007): every lane entering a row from the top left
// the previous row at its bottom on the same lane with the same colour, and vice versa.
// Returns the index of the first bad row, or -1.
inline int SalGitGraphCheck(const CSalGitGraph& g)
{
    std::vector<int> bottom; // colour+1 of lanes open at the bottom of the previous row
    for (size_t r = 0; r < g.RowCount(); r++)
    {
        const CSalGitGraphRow& row = g.Row(r);
        const CSalGitSeg* s = g.RowSegs(r);
        std::vector<int> top;
        std::vector<int> nextBottom;
        for (int k = 0; k < row.SegCount; k++)
        {
            int topLane = -1, botLane = -1;
            if (s[k].Kind == sgsPass)
                topLane = botLane = s[k].From;
            else if (s[k].Kind == sgsIn)
            {
                topLane = s[k].From;
                if (s[k].To != row.Lane)
                    return (int)r;
            }
            else
            {
                botLane = s[k].To;
                if (s[k].From != row.Lane)
                    return (int)r;
            }
            if (topLane >= 0)
            {
                if ((int)top.size() <= topLane)
                    top.resize(topLane + 1, 0);
                if (top[topLane] != 0)
                    return (int)r; // two segments enter the same lane
                top[topLane] = s[k].Color + 1;
            }
            if (botLane >= 0)
            {
                if ((int)nextBottom.size() <= botLane)
                    nextBottom.resize(botLane + 1, 0);
                if (nextBottom[botLane] != 0 && nextBottom[botLane] != s[k].Color + 1)
                    return (int)r; // two colours leave on one lane
                nextBottom[botLane] = s[k].Color + 1;
            }
        }
        size_t n = top.size() > bottom.size() ? top.size() : bottom.size();
        for (size_t i = 0; i < n; i++)
        {
            int t = i < top.size() ? top[i] : 0;
            int b = i < bottom.size() ? bottom[i] : 0;
            if (t != b)
                return (int)r; // a line ends or starts in the middle of nowhere
        }
        bottom.swap(nextBottom);
    }
    return -1;
}
