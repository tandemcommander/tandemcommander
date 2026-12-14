"""Feature 481 fixture: ZIP archives whose member names try to leave the target folder.

Usage:
  python mkdotdot481.py make <output folder>   writes the archives below into the folder
  python mkdotdot481.py list <archive.zip>     prints one line per member: <stored name> TAB <data>
                                               (the stored name exactly as in the central directory)

Archives (every member stored, MS-DOS made, names written verbatim - ZipInfo.filename is set after
construction, so Python does not turn a backslash into '/'; data = a short ASCII text):
  dotdot481.zip  ../../escape1.txt, ..\\..\\escape2.txt, x/../../../escape3.txt, sub/./a.txt,
                 trail., CON, con.txt, ok.txt
  plain481.zip   ok.txt, dir/inner.txt, Readme                   (control: safe names only)
  del481.zip     CON, keep.txt                                   (delete the member shown as _CON)
  twin481.zip    a., a_                                          (two members, one clean name a_)
  add481.zip     CON (data "old"), keep.txt                      (a file _CON is added to it)
  winnames481.zip trail., CON, con.txt, ok.txt                   (review 1 of 481: the Windows-name rows
                                                                 alone, without a climbing member first)
"""
import sys
import os
import zipfile

ARCHIVES = {
    "dotdot481.zip": [
        ("../../escape1.txt", b"escape1"),
        ("..\\..\\escape2.txt", b"escape2"),
        ("x/../../../escape3.txt", b"escape3"),
        ("sub/./a.txt", b"sub-a"),
        ("trail.", b"trail"),
        ("CON", b"con"),
        ("con.txt", b"con-txt"),
        ("ok.txt", b"ok"),
    ],
    "plain481.zip": [
        ("ok.txt", b"ok"),
        ("dir/inner.txt", b"inner"),
        ("Readme", b"readme"),
    ],
    "del481.zip": [
        ("CON", b"con"),
        ("keep.txt", b"keep"),
    ],
    "twin481.zip": [
        ("a.", b"dot"),
        ("a_", b"underscore"),
    ],
    "add481.zip": [
        ("CON", b"old"),
        ("keep.txt", b"keep"),
    ],
    "winnames481.zip": [
        ("trail.", b"trail"),
        ("CON", b"con"),
        ("con.txt", b"con-txt"),
        ("ok.txt", b"ok"),
    ],
}


def write(path, members):
    with zipfile.ZipFile(path, "w", zipfile.ZIP_STORED) as z:
        for name, data in members:
            zi = zipfile.ZipInfo("placeholder", date_time=(2020, 1, 2, 3, 4, 6))
            zi.filename = name  # verbatim, no separator conversion
            zi.orig_filename = name
            zi.compress_type = zipfile.ZIP_STORED
            zi.create_system = 0  # MS-DOS
            zi.external_attr = 0x20  # archive
            z.writestr(zi, data)


def make(out):
    os.makedirs(out, exist_ok=True)
    for arc, members in ARCHIVES.items():
        path = os.path.join(out, arc)
        write(path, members)
        with zipfile.ZipFile(path) as z:
            names = [i.orig_filename for i in z.infolist()]  # .filename has '\' turned into '/'
        if names != [n for n, _ in members]:
            print("names not stored verbatim in %s: %r" % (arc, names))
            return 1
    return 0


def list_members(path):
    with zipfile.ZipFile(path) as z:
        for i in z.infolist():
            data = z.read(i).decode("ascii", "replace")
            print("%s\t%s" % (i.orig_filename, data))
    return 0


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "make":
        return make(sys.argv[2])
    if len(sys.argv) == 3 and sys.argv[1] == "list":
        return list_members(sys.argv[2])
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main())
