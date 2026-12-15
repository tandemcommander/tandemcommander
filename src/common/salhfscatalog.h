// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salhfscatalog.h
//
// The leaf records of an HFS+ catalog B-tree, checked against the bytes they
// were loaded into (feature 322). Header-only, no globals; for the ISO plug-in
// (uniso, hfs.cpp) and saltests.
//
// The ISO plug-in loads the catalog file of an HFS+ volume whole into memory
// and walks its leaf nodes (Apple TN1150): the header node (node 0) gives the
// node size and the first leaf node, each leaf node links to the next one and
// ends with a table of its record offsets. All of these come from the image.
// The walk used them as they were: a node number or a link past the loaded
// catalog, a node size of 0, a record count or a record offset outside the
// node read outside the buffer, and a link back to an earlier node made the
// walk endless.
//
// Here a node is used only when it lies wholly inside the catalog, a node met
// twice (a cycle) ends the walk, the record table must fit its node and every
// record offset must point into the node's record area (after the 14-byte
// descriptor, before the record table) with room for the key length. A tree
// that breaks any of this is DAMAGED - refused as a whole.
//
// Not checked (a stricter rule than any bound needs; such images open today):
// the kind of each leaf node, the header's leafRecords count (MagicISO 5.2 is
// known to write a wrong one), the key-length attributes.
//
// SalHfsCatalogKeyView then checks one catalog leaf record: its key, the name
// inside the key and the record type after it lie inside the record's bytes.
// SalHfsCatalogRecordClass (feature 332) says what the record is for the
// listing: an entry, not an entry, damaged or of a type not handled.
//
//*****************************************************************************

#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <vector>

#define SAL_HFSCAT_OK 0
#define SAL_HFSCAT_NOT_HEADER 1 // the first node is not a header node
#define SAL_HFSCAT_DAMAGED 2    // a node, link, size or record offset outside the catalog; a cycle
#define SAL_HFSCAT_NOMEM 3

#define SAL_HFSCAT_NODE_DESC 14   // sizeof(BTNodeDescriptor)
#define SAL_HFSCAT_HEADER_REC 106 // sizeof(BTHeaderRec)
// the smallest node that holds the header node's descriptor and header record
#define SAL_HFSCAT_MIN_NODE (SAL_HFSCAT_NODE_DESC + SAL_HFSCAT_HEADER_REC)

struct SalHfsCatalogRecordRef
{
    size_t Offset; // the record's first byte, from the start of the catalog
    size_t Avail;  // bytes from there to the end of its node's record area (>= 2)
};

struct SalHfsCatalogKey
{
    unsigned KeyLength;  // the key's length field (the key is KeyLength + 2 bytes)
    unsigned NameLength; // UTF-16 units of the node name (0 for thread records)
    size_t BodyOffset;   // the record data after the key, from the record's start
    size_t BodyAvail;    // bytes of record data (>= 2: the record type)
};

namespace SalHfsCatalogDetail
{
    inline size_t Be16(const unsigned char* p) { return ((size_t)p[0] << 8) | p[1]; }
    inline unsigned Be32(const unsigned char* p)
    {
        return ((unsigned)p[0] << 24) | ((unsigned)p[1] << 16) | ((unsigned)p[2] << 8) | p[3];
    }
    // the key of a catalog record rec[0..) whose name lies inside it (SalHfsCatalogKeyView): is it the
    // hard-link metadata folder's name "\0\0\0\0HFS+ Private Data" (21 units) under the root (ID 2)?
    // Feature 332's test, shared with feature 500's SalHfsIsPrivateDataFolder
    inline bool IsPrivateDataKey(const unsigned char* rec, unsigned nameLength)
    {
        static const char privateData[] = "\0\0\0\0HFS+ Private Data"; // 21 units, kHFSRootFolderID 2
        if (Be32(rec + 2) != 2 || nameLength != sizeof(privateData) - 1)
            return false;
        for (size_t i = 0; i < sizeof(privateData) - 1; i++)
        {
            if (Be16(rec + 8 + 2 * i) != (unsigned char)privateData[i])
                return false;
        }
        return true;
    }
} // namespace SalHfsCatalogDetail

// Walks the leaf chain of an HFS+ B-tree loaded whole into data[0..size). On OK *records is a
// malloc'd array of *count references (NULL when 0) - free() it; on any other result *records is
// NULL and *count 0. Never reads outside data[0..size); always returns (each node is used once).
inline int SalHfsCatalogWalk(const unsigned char* data, size_t size,
                             SalHfsCatalogRecordRef** records, int* count)
{
    using namespace SalHfsCatalogDetail;
    *records = NULL;
    *count = 0;
    if (data == NULL || size < SAL_HFSCAT_MIN_NODE)
        return SAL_HFSCAT_DAMAGED;
    if ((signed char)data[8] != 1) // BTNodeDescriptor::kind of node 0: kBTHeaderNode
        return SAL_HFSCAT_NOT_HEADER;

    const unsigned char* header = data + SAL_HFSCAT_NODE_DESC; // BTHeaderRec
    size_t nodeSize = Be16(header + 18);
    unsigned node = Be32(header + 10); // firstLeafNode
    if (nodeSize < SAL_HFSCAT_MIN_NODE || nodeSize > size)
        return SAL_HFSCAT_DAMAGED;
    if (node == 0)
        return SAL_HFSCAT_OK; // an empty tree (TN1150: firstLeafNode 0)

    size_t nodes = size / nodeSize; // whole nodes inside the catalog
    unsigned char* seen = (unsigned char*)calloc(nodes / 8 + 1, 1);
    if (seen == NULL)
        return SAL_HFSCAT_NOMEM;

    SalHfsCatalogRecordRef* recs = NULL;
    size_t n = 0, cap = 0;
    int ret = SAL_HFSCAT_OK;
    for (;;)
    {
        if (node >= nodes || (seen[node / 8] & (1 << (node % 8))) != 0)
        {
            ret = SAL_HFSCAT_DAMAGED; // past the catalog, or a cycle
            break;
        }
        seen[node / 8] |= (unsigned char)(1 << (node % 8));

        size_t base = (size_t)node * nodeSize; // node < nodes: base + nodeSize <= size
        const unsigned char* p = data + base;
        size_t numRecords = Be16(p + 10);
        if (SAL_HFSCAT_NODE_DESC + 2 * numRecords > nodeSize)
        {
            ret = SAL_HFSCAT_DAMAGED; // the record table does not fit the node
            break;
        }
        size_t areaEnd = nodeSize - 2 * numRecords; // the record table starts here

        if (n + numRecords > (size_t)INT_MAX)
        {
            ret = SAL_HFSCAT_NOMEM;
            break;
        }
        if (n + numRecords > cap)
        {
            size_t newCap = cap ? cap * 2 : 64;
            if (newCap < n + numRecords)
                newCap = n + numRecords;
            SalHfsCatalogRecordRef* tmp = (SalHfsCatalogRecordRef*)realloc(recs, newCap * sizeof(*recs));
            if (tmp == NULL)
            {
                ret = SAL_HFSCAT_NOMEM;
                break;
            }
            recs = tmp;
            cap = newCap;
        }
        for (size_t i = 0; i < numRecords && ret == SAL_HFSCAT_OK; i++)
        {
            size_t ofs = Be16(p + nodeSize - 2 * (i + 1));
            if (ofs < SAL_HFSCAT_NODE_DESC || ofs + 2 > areaEnd)
                ret = SAL_HFSCAT_DAMAGED; // into the descriptor, the record table or past the node
            else
            {
                recs[n].Offset = base + ofs;
                recs[n].Avail = areaEnd - ofs;
                n++;
            }
        }
        if (ret != SAL_HFSCAT_OK)
            break;

        node = Be32(p); // fLink
        if (node == 0)
            break;
    }
    free(seen);
    if (ret != SAL_HFSCAT_OK)
    {
        free(recs);
        return ret;
    }
    if (n == 0)
    {
        free(recs);
        recs = NULL;
    }
    *records = recs;
    *count = (int)n;
    return SAL_HFSCAT_OK;
}

// The key of a catalog leaf record of 'avail' bytes: false when the key, its node name or the
// record type does not fit. HFSPlusCatalogKey: keyLength (2), parentID (4), nodeName.length (2),
// nodeName.unicode (2 a unit); a key length of 6 is a thread record's key (an empty name).
inline bool SalHfsCatalogKeyView(const unsigned char* rec, size_t avail, SalHfsCatalogKey* key)
{
    using namespace SalHfsCatalogDetail;
    if (rec == NULL || avail < 2)
        return false;
    size_t keyLength = Be16(rec);
    if (keyLength < 6 || 2 + keyLength + 2 > avail) // the record type follows the key
        return false;
    size_t nameLength = Be16(rec + 6);
    if (8 + 2 * nameLength > 2 + keyLength)
        return false;
    key->KeyLength = (unsigned)keyLength;
    key->NameLength = (unsigned)nameLength;
    key->BodyOffset = 2 + keyLength;
    key->BodyAvail = avail - 2 - keyLength;
    return true;
}

// Feature 332: what a catalog leaf record is for the listing. The listing skipped a damaged record
// without a word and ended at a record type it does not handle - a whole unpack with "Delete archive
// after unpacking" then deleted the image although an entry was never listed. DAMAGED and UNKNOWN
// make the listing incomplete (the caller marks it); NOT_ENTRY records hold no entry of the volume.
#define SAL_HFSREC_FOLDER 0    // a folder record to list
#define SAL_HFSREC_FILE 1      // a file record to list
#define SAL_HFSREC_NOT_ENTRY 2 // a thread record, the root folder (the volume label), HFS+ metadata
#define SAL_HFSREC_DAMAGED 3   // may hold an entry but cannot be listed: skipped, listing incomplete
#define SAL_HFSREC_UNKNOWN 4   // a named record of a type not handled: the listing ends, incomplete

#define SAL_HFSCAT_FOLDER_REC_SIZE 88 // sizeof(HFSPlusCatalogFolder), the record type included
#define SAL_HFSCAT_FILE_REC_SIZE 248  // sizeof(HFSPlusCatalogFile)

// The class of the catalog leaf record rec[0..avail); *key is its key (valid unless DAMAGED by the key
// view). 'rootIsLabel': the root folder's record (parent ID 1) is shown as the volume label, not listed.
// Thread records have an empty name (TN1150). HFS+ metadata is the one folder TN1150 names: the
// hard-link folder "\0\0\0\0HFS+ Private Data" in the root (macOS creates it); any other name starting
// with U+0000 was skipped as an empty name and is DAMAGED (review 1: a file named so was lost).
inline int SalHfsCatalogRecordClass(const unsigned char* rec, size_t avail, bool rootIsLabel,
                                    SalHfsCatalogKey* key)
{
    using namespace SalHfsCatalogDetail;
    if (!SalHfsCatalogKeyView(rec, avail, key))
        return SAL_HFSREC_DAMAGED;
    unsigned parent = Be32(rec + 2);
    size_t type = Be16(rec + key->BodyOffset);
    if (rootIsLabel && parent == 1)
        return SAL_HFSREC_NOT_ENTRY;
    if (key->NameLength == 0)
        return (type == 3 || type == 4 || parent == 1) ? SAL_HFSREC_NOT_ENTRY : SAL_HFSREC_DAMAGED;
    if (key->NameLength > 255) // HFSUniStr255
        return SAL_HFSREC_DAMAGED;
    bool nul = Be16(rec + 8) == 0;
    if (type == 1)
    {
        if (key->BodyAvail < SAL_HFSCAT_FOLDER_REC_SIZE)
            return SAL_HFSREC_DAMAGED;
        if (!nul)
            return SAL_HFSREC_FOLDER;
        return IsPrivateDataKey(rec, key->NameLength) ? SAL_HFSREC_NOT_ENTRY : SAL_HFSREC_DAMAGED;
    }
    if (type == 2)
    {
        if (key->BodyAvail < SAL_HFSCAT_FILE_REC_SIZE)
            return SAL_HFSREC_DAMAGED;
        return nul ? SAL_HFSREC_DAMAGED : SAL_HFSREC_FILE;
    }
    // a thread type with a name, or a type HFS+ does not define; a U+0000 name was skipped as empty
    return nul ? SAL_HFSREC_DAMAGED : SAL_HFSREC_UNKNOWN;
}

// Feature 333: does the volume header read 1024 bytes into an HFS part (hdr[0..size)) declare an HFS+
// volume? The HFS part of a hybrid that did not open was dropped without a mark - a whole unpack with
// "Delete archive after unpacking" then deleted the image and the files only in the HFS+ part. The
// part is marked when it declares an HFS+ volume and does not open. Neither the Apple partition map
// ("ER") nor an "Apple_HFS" partition declares one: Ubuntu / Debian install images (xorriso
// -isohybrid-apm-hfsplus) carry both and hold the EFI image there. Declared: the signature "H+"
// (TN1150), or an HFS wrapper "BD" whose master directory block names an embedded "H+" volume
// (drEmbedSigWord, byte 124). Not declared: original HFS ("BD" alone), HFSX ("HX"), APFS, anything
// else - the reader never lists them, marking would make every such image's whole unpack fail.
inline bool SalHfsVolumeHeaderDeclaresHfsPlus(const unsigned char* hdr, size_t size)
{
    if (hdr == NULL || size < 2)
        return false;
    if (hdr[0] == 'H' && hdr[1] == '+')
        return true;
    return hdr[0] == 'B' && hdr[1] == 'D' && size >= 126 && hdr[124] == 'H' && hdr[125] == '+';
}

// Feature 333 (review 1): is the Apple partition map entry e[0..size) an intact "Apple_HFS" entry
// (signature "PM", the reserved pad 0, the type exactly "Apple_HFS")? *start = its first block. The
// reader walks every entry of the map before it reads the volume header: a damaged entry it does not
// need, or an entry count that ends the walk early, dropped an intact HFS+ volume without a mark. When
// the walk fails, the caller looks for such an entry whose volume header declares HFS+
// (SalHfsVolumeHeaderDeclaresHfsPlus).
inline bool SalHfsApmEntryIsHfs(const unsigned char* e, size_t size, unsigned* start)
{
    using namespace SalHfsCatalogDetail;
    static const char hfsType[] = "Apple_HFS"; // pmParType at byte 48, the terminating zero included
    if (e == NULL || size < 48 + sizeof(hfsType))
        return false;
    if (e[0] != 'P' || e[1] != 'M' || e[2] != 0 || e[3] != 0)
        return false;
    if (memcmp(e + 48, hfsType, sizeof(hfsType)) != 0)
        return false;
    if (start != NULL)
        *start = Be32(e + 8); // pmPyPartStart
    return true;
}
// Feature 339: where the content of an HFS+ file record rec[0..avail) (HFSPlusCatalogFile, its record
// type first) is. The reader extracts the data fork; macOS keeps some files' content elsewhere and the
// reader wrote an empty file that counted as extracted whole - a whole unpack with "Delete archive
// after unpacking" then deleted the image with the file's only content.
//   COMPRESSED     UF_COMPRESSED (0x20) in the BSD owner flags (byte 41): HFS+ compression (decmpfs), the
//                  data in the resource fork or in the com.apple.decmpfs attribute; macOS never reads such
//                  a file's data fork. Read only when the BSD information is initialised: TN1150 - a file
//                  mode (bytes 42-43) whose type bits (0xF000) are 0 means the whole structure is not
//                  initialised (Mac OS 9) and its flags are not used.
//   RESOURCE_ONLY  otherwise an empty data fork (logicalSize, byte 88) and a non-empty resource fork (byte
//                  168): the content only in the resource fork (a custom icon "Icon\r", classic Mac files).
//   DATA           otherwise: the data fork is the content (also a file that has a resource fork beside a
//                  non-empty data fork - only its data fork is extracted, as before).
//   SHORT          no record or fewer than 248 bytes (the caller refuses such a record first).
// The caller does not extract COMPRESSED / RESOURCE_ONLY files and counts them as not extracted.
#define SAL_HFSFILE_DATA 0
#define SAL_HFSFILE_COMPRESSED 1
#define SAL_HFSFILE_RESOURCE_ONLY 2
#define SAL_HFSFILE_SHORT 3

inline int SalHfsFileContentKind(const unsigned char* rec, size_t avail)
{
    using namespace SalHfsCatalogDetail;
    if (rec == NULL || avail < SAL_HFSCAT_FILE_REC_SIZE)
        return SAL_HFSFILE_SHORT;
    const unsigned char ufCompressed = 0x20;
    size_t fileMode = Be16(rec + 42);
    if ((fileMode & 0xF000) != 0 && (rec[41] & ufCompressed) != 0)
        return SAL_HFSFILE_COMPRESSED;
    bool dataEmpty = Be32(rec + 88) == 0 && Be32(rec + 92) == 0;
    bool rsrcEmpty = Be32(rec + 168) == 0 && Be32(rec + 172) == 0;
    if (dataEmpty && !rsrcEmpty)
        return SAL_HFSFILE_RESOURCE_ONLY;
    return SAL_HFSFILE_DATA;
}

// Feature 500: HFS+ hard links (TN1150, "Hard Links"). macOS stores a hard-linked file as a link file record
// under each of its names - type 'hlnk', creator 'hfs+', both forks empty, the link number in the
// permissions' special field (iNodeNum, bytes 44-47) - and the data in the file "iNode<n>" of the metadata
// folder "\0\0\0\0HFS+ Private Data" in the root. The reader listed the link records as empty files and the
// iNode files at the HFS+ root. A hard-linked folder (Mac OS X 10.5+, Time Machine) is a file record of type
// 'fdrp', creator 'MACS' with kHFSHasLinkChainMask (0x20 in the record's flags, bytes 2-3) and an empty data
// fork; macOS writes an alias record into its resource fork (464 bytes, xnu cat_makealias) so that older
// systems see an alias - a Finder alias to a folder has the same type and creator but not the flag (xnu
// cat_lookupbykey tells them apart by it, review 1). Its folder is "dir_<n>" of ".HFS+ Private Directory
// Data\r".
//   FILE  a file hard link ('hlnk' / 'hfs+', both forks empty): listed with its iNode file's record
//   DIR   a directory hard link: not resolved - not listed, the listing marked incomplete
//   NONE  anything else: other types, a file link with a non-empty fork, 'fdrp' / 'MACS' without the flag
//         (a Finder alias) or with a non-empty data fork, a record shorter than 248 bytes
// rec[0..avail) is the file record (HFSPlusCatalogFile, its record type first); *linkNum = n for FILE / DIR.
#define SAL_HFSLINK_NONE 0
#define SAL_HFSLINK_FILE 1
#define SAL_HFSLINK_DIR 2

inline int SalHfsFileLinkKind(const unsigned char* rec, size_t avail, unsigned* linkNum)
{
    using namespace SalHfsCatalogDetail;
    if (rec == NULL || avail < SAL_HFSCAT_FILE_REC_SIZE)
        return SAL_HFSLINK_NONE;
    bool dataEmpty = Be32(rec + 88) == 0 && Be32(rec + 92) == 0;
    bool rsrcEmpty = Be32(rec + 168) == 0 && Be32(rec + 172) == 0;
    if (!dataEmpty)
        return SAL_HFSLINK_NONE;
    const size_t hasLinkChain = 0x0020; // kHFSHasLinkChainMask
    unsigned type = Be32(rec + 48), creator = Be32(rec + 52);
    int kind = SAL_HFSLINK_NONE;
    if (type == 0x686C6E6B && creator == 0x6866732B && rsrcEmpty) // 'hlnk' / 'hfs+'
        kind = SAL_HFSLINK_FILE;
    else if (type == 0x66647270 && creator == 0x4D414353 && (Be16(rec + 2) & hasLinkChain) != 0) // 'fdrp' / 'MACS'
        kind = SAL_HFSLINK_DIR;
    if (kind != SAL_HFSLINK_NONE && linkNum != NULL)
        *linkNum = Be32(rec + 44);
    return kind;
}

// Feature 500: is the catalog name nameBE[0..units) (UTF-16 big endian, as in the key) "iNode<n>" with n in
// decimal as macOS writes it ("%d": 1..10 digits, no leading zero but "iNode0", at most 0xFFFFFFFF)? *num = n.
// A name that only looks alike ("iNode01", "inode1", "iNode1a") is no iNode file.
inline bool SalHfsINodeName(const unsigned char* nameBE, size_t units, unsigned* num)
{
    using namespace SalHfsCatalogDetail;
    static const char prefix[] = "iNode";
    const size_t pre = sizeof(prefix) - 1;
    if (nameBE == NULL || units <= pre || units > pre + 10)
        return false;
    for (size_t i = 0; i < pre; i++)
    {
        if (Be16(nameBE + 2 * i) != (unsigned char)prefix[i])
            return false;
    }
    if (units > pre + 1 && Be16(nameBE + 2 * pre) == '0')
        return false; // a leading zero
    unsigned long long n = 0;
    for (size_t i = pre; i < units; i++)
    {
        size_t c = Be16(nameBE + 2 * i);
        if (c < '0' || c > '9')
            return false;
        n = n * 10 + (c - '0');
    }
    if (n > 0xFFFFFFFFULL)
        return false;
    if (num != NULL)
        *num = (unsigned)n;
    return true;
}

// Feature 500: is the catalog leaf record rec[0..avail) the hard-link metadata folder - a folder record
// "\0\0\0\0HFS+ Private Data" in the root (the record feature 332's class calls NOT_ENTRY for its name)?
inline bool SalHfsIsPrivateDataFolder(const unsigned char* rec, size_t avail)
{
    using namespace SalHfsCatalogDetail;
    SalHfsCatalogKey key;
    if (!SalHfsCatalogKeyView(rec, avail, &key))
        return false;
    if (Be16(rec + key.BodyOffset) != 1 || key.BodyAvail < SAL_HFSCAT_FOLDER_REC_SIZE)
        return false;
    return IsPrivateDataKey(rec, key.NameLength);
}

// Feature 500: the iNode files of the metadata folder by their link number. Add each, Seal once, then Find:
// the catalog record index of the first iNode record added for n (a damaged catalog may name two), or -1.
// false from Add / Seal = out of memory (the caller ends the HFS+ listing, as for its folders).
class CSalHfsINodeIndex
{
public:
    void Clear() { Items.clear(); }
    bool Add(unsigned num, int recordIndex)
    {
        try
        {
            Items.push_back(Item{num, recordIndex});
            return true;
        }
        catch (...)
        {
            return false;
        }
    }
    bool Seal()
    {
        std::stable_sort(Items.begin(), Items.end(), [](const Item& a, const Item& b)
                         { return a.Num < b.Num; });
        return true;
    }
    int Find(unsigned num) const
    {
        std::vector<Item>::const_iterator it =
            std::lower_bound(Items.begin(), Items.end(), num, [](const Item& a, unsigned n)
                             { return a.Num < n; });
        if (it == Items.end() || it->Num != num)
            return -1;
        return it->Index;
    }
    size_t Size() const { return Items.size(); }

private:
    struct Item
    {
        unsigned Num;
        int Index;
    };
    std::vector<Item> Items; // sorted by Num after Seal; equal numbers in the order added
};
