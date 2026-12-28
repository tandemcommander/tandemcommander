// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <string>
#include <vector>

#include "salnameorder.h"

// feature 563: next / previous in a viewer opened from a plug-in's file system (the phone panel) - the pure rules.

// The viewer knows the temporary copy, the panel knows its file: which file of which panel (number of the source, see
// EnumFileNamesChangeSourceUID) a copy is. The copy need not have the file's name.
class CSalViewNextCopies
{
public:
    explicit CSalViewNextCopies(size_t limit = 2000) : Limit(limit) {}

    void Add(int srcUID, const char* copy, const char* item)
    {
        for (size_t i = 0; i < Items.size(); i++)
        {
            if (Items[i].Is(srcUID, copy))
            {
                Items.erase(Items.begin() + i);
                break;
            }
        }
        if (Items.size() >= Limit) // the oldest one
            Items.erase(Items.begin());
        Items.push_back(CItem{srcUID, copy, item});
    }

    // NULL = not known; valid until the next Add
    const char* Find(int srcUID, const char* copy) const
    {
        for (size_t i = Items.size(); i-- > 0;)
            if (Items[i].Is(srcUID, copy))
                return Items[i].Item.c_str();
        return NULL;
    }

    size_t Count() const { return Items.size(); }

private:
    struct CItem
    {
        int SrcUID;
        std::string Copy;
        std::string Item;

        BOOL Is(int srcUID, const char* copy) const
        {
            return SrcUID == srcUID && SalNameOrderEqualCI(Copy.c_str(), (int)Copy.length(), copy, (int)strlen(copy));
        }
    };
    std::vector<CItem> Items;
    size_t Limit;
};

// Every answer to "which is the next file?" is a file copied from the device, so only viewers that ask for a file they are
// going to show get the panel's number. 'id' = SalIconSetPluginId (NULL = a plug-in of somebody else).
inline BOOL SalViewNextViewer(const char* id)
{
    return id != NULL && (strcmp(id, "pictview") == 0 || strcmp(id, "codeview") == 0 || strcmp(id, "dbviewer") == 0);
}

// The file systems whose ViewFile can be called for a panel that is not the active one and when the user is in a viewer.
inline BOOL SalViewNextFS(const char* id)
{
    return id != NULL && strcmp(id, "portables") == 0;
}

// A request of a viewer's thread: the main thread takes it, or the viewer takes it back when nobody came for it.
class CSalViewNextTicket
{
public:
    BOOL Take() { return InterlockedCompareExchange(&State, 1, 0) == 0; }
    BOOL Withdraw() { return InterlockedCompareExchange(&State, 2, 0) == 0; }

private:
    volatile LONG State = 0;
};
