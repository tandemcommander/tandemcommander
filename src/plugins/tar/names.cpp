// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include "dlldefs.h"
#include "names.h"

void CNameTree::MoveBranchesTo(CNameTree*& list)
{
    for (int i = 0; i < Branches.Count; i++)
    {
        CNameTree* child = Branches.At(i).next;
        child->NextToFree = list;
        list = child;
    }
    Branches.DestroyMembers();
}

CNameTree::~CNameTree()
{
    CALL_STACK_MESSAGE_NONE // called for every node
    // delete sub-tree (feature 528: node by node, a node is deleted without its children)
    CNameTree* list = NULL;
    MoveBranchesTo(list);
    while (list != NULL)
    {
        CNameTree* node = list;
        list = node->NextToFree;
        node->MoveBranchesTo(list);
        delete node;
    }
    // delete local data
    if (EndingNames != NULL)
    {
        for (int i = 0; i < EndingNames->Count; i++)
        {
            SEndingFile* tmp;
            tmp = &EndingNames->At(i);
            if (tmp->path != NULL)
                free(tmp->path);
            if (tmp->mask != NULL)
                free(tmp->mask);
        }
        delete EndingNames;
    }
}

void CNameTree::Add(const char* name, const BOOL isDir, const char* path, const CFileData* fileData)
{
    CALL_STACK_MESSAGE4("CNameTree::Add(%s, %d, %s, )", name, isDir, path);
    CNameTree* node = this;
    // just walk the tree - find (by binary search) in branches the object matching *name
    for (; *name != '\0' && *name != '*' && *name != '?'; name++)
    {
        TDirectArray<SBranch>& branches = node->Branches;
        int left = 0;
        int right = branches.Count - 1;
        while (left < right)
        {
            int index = (left + right) / 2;
            if (branches.At(index).ch == (unsigned char)*name)
                left = right = index;
            else if (branches.At(index).ch > (unsigned char)*name)
                right = index - 1;
            else
                left = index + 1;
        }
        // did we find my ancestor? (now left == right == index)
        if (branches.Count == 0 || branches.At(left).ch != (unsigned char)*name)
        {
            // not present yet - we must create it and add it
            SBranch tmpBranch;
            tmpBranch.ch = *name;
            tmpBranch.next = new CNameTree;
            if (branches.Count == 0)
                left = branches.Add(tmpBranch);
            else if (branches.At(left).ch > (unsigned char)*name)
                branches.Insert(left, tmpBranch);
            else if (branches.Count - 1 > left)
                branches.Insert(++left, tmpBranch);
            else
                left = branches.Add(tmpBranch);
        }
        node = branches.At(left).next;
    }

    // the name ends here (at least the exact, mask-free part)
    if (node->EndingNames == NULL)
        node->EndingNames = new TDirectArray<SEndingFile>(1, 1);

    SEndingFile tmpEndingFile;
    if (path != NULL && *path != '\0')
    {
        tmpEndingFile.path = (char*)malloc(strlen(path) + 1);
        strcpy(tmpEndingFile.path, path);
    }
    else
        tmpEndingFile.path = NULL;
    tmpEndingFile.isDir = isDir;
    tmpEndingFile.fileData = fileData;
    if (*name != '\0')
    {
        tmpEndingFile.mask = (char*)malloc(strlen(name) + 1);
        SalamanderGeneral->PrepareMask(tmpEndingFile.mask, name);
    }
    else
        tmpEndingFile.mask = NULL;
    node->EndingNames->Add(tmpEndingFile);
}

BOOL CNameTree::IsNamePresent(const char* name, const BOOL hasExtension)
{
    SLOW_CALL_STACK_MESSAGE3("CNameTree::IsNamePresent(%s, %d)", name, hasExtension);
    for (CNameTree* node = this;; name++)
    {
        TDirectArray<SEndingFile>* ending = node->EndingNames;
        if (ending != NULL)
        {
            int i;
            for (i = 0; i < ending->Count; i++)
                if ((ending->At(i).mask == NULL &&
                     ((ending->At(i).isDir && (*name == '\\')) || *name == '\0')) ||
                    (ending->At(i).mask != NULL &&
                     SalamanderGeneral->AgreeMask(name, ending->At(i).mask, hasExtension)))
                    return TRUE;
        }
        if (*name == '\0')
            return FALSE; // no node stands for the terminator
        // now find where to go next - again using binary search
        TDirectArray<SBranch>& branches = node->Branches;
        int left = 0;
        int right = branches.Count - 1;
        while (left < right)
        {
            int index = (left + right) / 2;
            if (branches.At(index).ch == (unsigned char)*name)
                left = right = index;
            else if (branches.At(index).ch > (unsigned char)*name)
                right = index - 1;
            else
                left = index + 1;
        }
        // did we find my ancestor? (now left == right == index)
        // if so, search further
        if (branches.Count == 0 || branches.At(left).ch != (unsigned char)*name)
            return FALSE;
        node = branches.At(left).next;
    }
}
