// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// salplugreq111.h - feature 449 (plug-in interface 111): the pure rules of the requests a plug-in
// hands to the core from any thread - ViewFileW, EditFileW, OpenCommandShellW, CompareFilesW
// (specs/449-git-client-plugin/contracts/plugin-api-111.md). The core copies a request, queues it
// and runs it on the main thread when the program is idle (rule 421), in the order of arrival.
// Header-only; saltests check the rules.

#pragma once

#include <string>
#include <deque>

enum CSalPlugReq111Kind
{
    sprkView = 0,
    sprkEdit = 1,
    sprkShell = 2,
    sprkCompare = 3,
};

struct CSalPlugReq111
{
    CSalPlugReq111Kind Kind = sprkView;
    std::wstring First;  // the file / the folder
    std::wstring Second; // the second file of a comparison
};

// the most requests waiting at once: a plug-in that floods the core is refused, not queued forever
#define SALPLUGREQ111_MAX_QUEUED 64

// an absolute Windows path: "X:\...", "\\server\share..." or "\\?\..." - never relative, never
// "X:" without the backslash (relative to that drive's current folder), never empty
inline bool SalPlugReq111IsAbsolute(const wchar_t* p)
{
    if (p == nullptr || p[0] == 0)
        return false;
    if (((p[0] >= L'A' && p[0] <= L'Z') || (p[0] >= L'a' && p[0] <= L'z')) && p[1] == L':' && p[2] == L'\\')
        return true;
    if (p[0] == L'\\' && p[1] == L'\\' && p[2] != 0 && p[2] != L'\\')
        return true;
    return false;
}

// TRUE when the request's paths have the right form (existence is checked by the core, it may
// change before the request runs); the caller then copies the strings into the queue
inline bool SalPlugReq111Valid(CSalPlugReq111Kind kind, const wchar_t* first, const wchar_t* second)
{
    if (!SalPlugReq111IsAbsolute(first))
        return false;
    if (kind == sprkCompare)
        return SalPlugReq111IsAbsolute(second);
    return second == nullptr || second[0] == 0;
}

// adds a valid request to 'queue' (FIFO); false (nothing queued) when the request is not valid or
// the queue is full
inline bool SalPlugReq111Push(std::deque<CSalPlugReq111>& queue, CSalPlugReq111Kind kind, const wchar_t* first,
                              const wchar_t* second)
{
    if (!SalPlugReq111Valid(kind, first, second) || queue.size() >= SALPLUGREQ111_MAX_QUEUED)
        return false;
    CSalPlugReq111 r;
    r.Kind = kind;
    r.First = first;
    if (kind == sprkCompare)
        r.Second = second;
    queue.push_back(r);
    return true;
}

// takes the oldest request; false when the queue is empty
inline bool SalPlugReq111Pop(std::deque<CSalPlugReq111>& queue, CSalPlugReq111* out)
{
    if (queue.empty())
        return false;
    *out = queue.front();
    queue.pop_front();
    return true;
}
