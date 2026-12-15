"""Feature 500: copies of mkimg500.sh's ISO 9660 + HFS+ hybrid whose HFS+ catalog holds hard links as
macOS stores them (TN1150, "Hard Links"): a file hard link is a file record of type 'hlnk', creator 'hfs+',
empty forks, its link number in the permissions' special field (iNodeNum); the data is the file
"iNode<n>" in the folder "<4 x U+0000>HFS+ Private Data" of the root. A directory hard link (Mac OS X
10.5+) is a file record of type 'fdrp', creator 'MACS', kHFSHasLinkChainMask (0x20) in its flags, an empty
data fork and a 464-byte alias record in its resource fork; its folder is "dir_<n>" in the
folder ".HFS+ Private Directory Data<CR>" of the root.

  python -I img500.py dump <src>                 the leaf records in catalog order
  python -I img500.py make <src> <dst> <op>...   a copy with the operations applied in order:
      private:<folder>        a root folder renamed "<4 x U+0000>HFS+ Private Data"
      dirprivate:<folder>     a root folder renamed ".HFS+ Private Directory Data<CR>"
      hlink:<path>:<n>        the file <path> made a file hard link to iNode<n>
      dlink:<path>:<n>        the file <path> made a directory hard link to dir_<n>
      rename:<path>:<name>    the file <path> renamed (its key; the catalog re-sorted)
  <path> is '/'-separated from the HFS+ root, exact names.

A rename changes the record's key and its thread record's name, then sorts the leaf records again by
(parent ID, name) as HFS+ keeps them and lays them into the same leaf nodes anew (a tree of depth 2: the
index node's keys too), as img349.py. The catalog must be one extent. Prints what it wrote.
"""

import struct
import sys

PRIVATE = "\x00\x00\x00\x00HFS+ Private Data"
DIRPRIVATE = ".HFS+ Private Directory Data\r"


def be16(b, o):
    return struct.unpack_from(">H", b, o)[0]


def be32(b, o):
    return struct.unpack_from(">I", b, o)[0]


def find_vh(img):
    for o in range(1024, len(img) - 512, 512):
        if img[o : o + 4] == b"H+\x00\x04":
            return o
    raise SystemExit("no HFS+ volume header")


def catalog(img):
    vh = find_vh(img)
    vol = vh - 1024
    block = be32(img, vh + 40)
    fork = vh + 272
    size = struct.unpack_from(">Q", img, fork)[0]
    start, count = be32(img, fork + 16), be32(img, fork + 20)
    if count * block < size:
        raise SystemExit("the catalog has more than one extent")
    base = vol + start * block
    return base, be16(img, base + 14 + 18), be32(img, base + 14 + 10)


def node_records(img, p, ns):
    n = be16(img, p + 10)
    offs = [be16(img, p + ns - 2 * (i + 1)) for i in range(n + 1)]
    return [bytes(img[p + offs[i] : p + offs[i + 1]]) for i in range(n)]


def leaf(img):
    base, ns, node = catalog(img)
    nodes, recs = [], []
    while node:
        p = base + node * ns
        nodes.append(node)
        recs += node_records(img, p, ns)
        node = be32(img, p)
    return base, ns, nodes, recs


def parse(r):
    klen = be16(r, 0)
    nlen = be16(r, 6)
    body = 2 + klen
    t = be16(r, body)
    d = dict(parent=be32(r, 2), name=r[8 : 8 + 2 * nlen].decode("utf-16-be", "replace"), type=t, body=body)
    if t == 1:
        d["id"] = be32(r, body + 8)
    elif t == 2:
        d["id"] = be32(r, body + 8)
        d["ftype"] = r[body + 48 : body + 52]
        d["creator"] = r[body + 52 : body + 56]
        d["special"] = be32(r, body + 44)
        d["size"] = struct.unpack_from(">Q", r, body + 88)[0]
        d["rsrc"] = struct.unpack_from(">Q", r, body + 168)[0]
        d["flags"] = be16(r, body + 2)
    elif t in (3, 4):
        d["tparent"] = be32(r, body + 4)
        tl = be16(r, body + 8)
        d["tname"] = r[body + 10 : body + 10 + 2 * tl].decode("utf-16-be", "replace")
    return d


def show(recs):
    for r in recs:
        d = parse(r)
        kind = {1: "folder", 2: "file", 3: "folder-thread", 4: "file-thread"}.get(d["type"], "type %d" % d["type"])
        extra = ""
        if d["type"] == 1:
            extra = " id %d" % d["id"]
        elif d["type"] == 2:
            extra = " id %d %s/%s special %d size %d rsrc %d flags 0x%x" % (d["id"], d["ftype"], d["creator"], d["special"], d["size"], d["rsrc"], d["flags"])
        elif d["type"] in (3, 4):
            extra = " -> parent %d %s" % (d["tparent"], ascii(d["tname"]))
        print("key parent %3d %-36s %s%s" % (d["parent"], ascii(d["name"]), kind, extra))


def find(recs, path, want_type):
    parent, hit = 2, None
    parts = path.split("/")
    for i, name in enumerate(parts):
        t = want_type if i == len(parts) - 1 else 1
        hits = [r for r in recs if parse(r)["type"] == t and parse(r)["parent"] == parent and parse(r)["name"] == name]
        if len(hits) != 1:
            raise SystemExit("%r of %r not found once: %d" % (name, path, len(hits)))
        hit = hits[0]
        parent = parse(hit)["id"]
    return hit


def key_with_name(parent, name):
    u = name.encode("utf-16-be")
    klen = 6 + len(u)
    return struct.pack(">HIH", klen, parent, len(name)) + u


def rename(recs, rec, name):
    d = parse(rec)
    new = key_with_name(d["parent"], name) + rec[d["body"] :]
    out = []
    for r in recs:
        e = parse(r)
        if r == rec:
            r = new
        elif e["type"] in (3, 4) and e["parent"] == d["id"]:
            b = e["body"]
            u = name.encode("utf-16-be")
            r = r[: b + 8] + struct.pack(">H", len(name)) + u
        out.append(r)
    return out


def patch_file(recs, rec, ftype, creator, special, flags=0, rsrc=0):
    """an empty file record made a link: type, creator, iNodeNum; 'flags' OR-ed into the record's flags
    (kHFSHasLinkChainMask 0x20), 'rsrc' = the resource fork's logical size (no blocks: never read)"""
    d = parse(rec)
    if d["size"] != 0:
        raise SystemExit("the file %r is not empty" % d["name"])
    b = d["body"]
    r = bytearray(rec)
    struct.pack_into(">H", r, b + 2, be16(r, b + 2) | flags)
    struct.pack_into(">Q", r, b + 168, rsrc)
    struct.pack_into(">I", r, b + 44, special)
    r[b + 48 : b + 52] = ftype
    r[b + 52 : b + 56] = creator
    r = bytes(r)
    return [r if x == rec else x for x in recs]


def pack_node(img, p, ns, recs):
    node = bytearray(img[p : p + 14]) + bytearray(ns - 14)
    struct.pack_into(">H", node, 10, len(recs))
    off = 14
    for i, r in enumerate(recs):
        node[off : off + len(r)] = r
        struct.pack_into(">H", node, ns - 2 * (i + 1), off)
        off += len(r)
    if off > ns - 2 * (len(recs) + 1):
        raise SystemExit("the records do not fit the node")
    struct.pack_into(">H", node, ns - 2 * (len(recs) + 1), off)
    img[p : p + ns] = node


def write_leaves(img, base, ns, nodes, recs):
    recs.sort(key=lambda r: (parse(r)["parent"], parse(r)["name"].lower()))
    parts, cur, used = [], [], 14
    for r in recs:
        if used + len(r) + 2 * (len(cur) + 2) > ns:
            parts.append(cur)
            cur, used = [], 14
        cur.append(r)
        used += len(r)
    parts.append(cur)
    if len(parts) > len(nodes):
        raise SystemExit("the records need more leaf nodes than the catalog has")
    parts += [[] for _ in range(len(nodes) - len(parts))]
    if any(not part for part in parts):
        raise SystemExit("a leaf node would be empty")
    for node, part in zip(nodes, parts):
        pack_node(img, base + node * ns, ns, part)
    depth, root = be16(img, base + 14), be32(img, base + 16)
    if len(nodes) > 1:
        if depth != 2:
            raise SystemExit("a tree of depth %d" % depth)
        index = []
        for node, part in zip(nodes, parts):
            k = part[0][: 2 + be16(part[0], 0)]
            index.append(k + struct.pack(">I", node))
        pack_node(img, base + root * ns, ns, index)


def main(argv):
    if len(argv) == 3 and argv[1] == "dump":
        show(leaf(open(argv[2], "rb").read())[3])
        return 0
    if len(argv) < 5 or argv[1] != "make":
        print(__doc__)
        return 2
    src, dst = argv[2:4]
    img = bytearray(open(src, "rb").read())
    base, ns, nodes, recs = leaf(img)
    for op in argv[4:]:
        how, rest = op.split(":", 1)
        if how in ("private", "dirprivate"):
            rec = find(recs, rest, 1)
            recs = rename(recs, rec, PRIVATE if how == "private" else DIRPRIVATE)
            print("%s: %s (id %d) renamed %s" % (how, rest, parse(rec)["id"], ascii(PRIVATE if how == "private" else DIRPRIVATE)))
        elif how in ("hlink", "dlink"):
            path, n = rest.rsplit(":", 1)
            rec = find(recs, path, 2)
            if how == "hlink":
                recs = patch_file(recs, rec, b"hlnk", b"hfs+", int(n))
            else:
                # as macOS writes it (xnu cat_createlink / cat_makealias): kHFSHasLinkChainMask and a
                # 464-byte alias record in the resource fork (review 1 of feature 500)
                recs = patch_file(recs, rec, b"fdrp", b"MACS", int(n), 0x20, 464)
            print("%s: %s -> %s" % (how, path, n))
        elif how == "rename":
            path, name = rest.rsplit(":", 1)
            rec = find(recs, path, 2)
            recs = rename(recs, rec, name)
            print("rename: %s -> %s" % (path, name))
        else:
            raise SystemExit("unknown operation %r" % op)
    write_leaves(img, base, ns, nodes, recs)
    open(dst, "wb").write(bytes(img))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
