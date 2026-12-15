"""NRG (Nero) images with damaged ETNF / ETN2 chunks for the probe of the ETNF bounds feature.

  python -I img_etnf.py <kind> <out.nrg>

The NRG layout read by src/plugins/uniso/nrg.cpp ("NER5"): the track data (audio tracks of raw sectors,
silence), then the chunks - ETNF (20 bytes a track: start and length in bytes as 32 bits, the mode byte
at 0x0B - 0x07 audio, the first disc sector at 0x0C; the reader makes one track per whole entry), SINF
(the session's track count), END! - and the footer "NER5" + the chunks' offset (as img350.py).

Kinds:
  ok       two audio tracks of 10 sectors in one ETNF chunk (the control: "Copy 2 files")
  odd      ok, the ETNF chunk 4 bytes longer than its two entries (the next chunk header follows the
           chunk: opens with 2 tracks)
  t99      99 audio tracks of 2 sectors in one ETNF chunk - the most a disc has (opens, "Copy 99 files")
  past     an ETNF chunk claiming 0x40000000 bytes (past the end of the image) before ok's chunks - the
           review's 'etnfpast' (feature 350, review 3, NOTE 1): 1 GiB allocated and zeroed
  huge     as past, the chunk claiming 0xFFFFFFF0 bytes (a 4 GiB allocation)
  inside   an ETNF chunk of 96 MiB of zeros lying within the image, then ok's chunks (5 million entries:
           one track each before; now skipped as more than a disc has, ok's chunks give the 2 tracks)
  many     ETNF chunks of 99 zero entries (1,980 bytes) back to back for 96 MiB, then ok's chunks - each
           chunk within the per-chunk bound, together 5 million tracks
  etn2many as many with ETN2 chunks of 99 zero entries of 32 bytes (3,168 bytes), then ok's chunks with an
           ETN2 table (3 million tracks before)
"""
import struct
import sys

RAW = 2352
PAD = 96 * 1024 * 1024


def chunk(cid, body, size=None):
    return cid + struct.pack(">I", len(body) if size is None else size) + body


def etnf_entry(start, length, lba, mode):
    return struct.pack(">II", start, length) + bytes([0, 0, 0, mode]) + struct.pack(">I", lba) + bytes(4)


def etn2_entry(start, length, lba, mode):
    return struct.pack(">QQ", start, length) + bytes([0, 0, 0, mode]) + struct.pack(">I", lba) + bytes(8)


def table(ntracks, sect, v2):
    entry = etn2_entry if v2 else etnf_entry
    return b"".join(entry(t * sect * RAW, sect * RAW, t * sect, 0x07) for t in range(ntracks))


def main(argv):
    kinds = ("ok", "odd", "t99", "past", "huge", "inside", "many", "etn2many")
    if len(argv) != 2 or argv[0] not in kinds:
        print(__doc__)
        return 2
    kind, dst = argv
    ntracks, sect = (99, 2) if kind == "t99" else (2, 10)
    data = bytes(ntracks * sect * RAW)
    v2 = kind == "etn2many"
    etn = table(ntracks, sect, v2)
    if kind == "odd":
        etn += b"\x01\x02\x03\x04"
    good = chunk(b"ETN2" if v2 else b"ETNF", etn) + chunk(b"SINF", struct.pack(">I", ntracks)) + chunk(b"END!", b"")
    if kind == "past":
        chunks = chunk(b"ETNF", b"", 0x40000000) + good
    elif kind == "huge":
        chunks = chunk(b"ETNF", b"", 0xFFFFFFF0) + good
    elif kind == "inside":
        chunks = chunk(b"ETNF", bytes(PAD)) + good
    elif kind == "many":
        one = chunk(b"ETNF", bytes(20 * 99))
        chunks = one * (PAD // len(one)) + good
    elif kind == "etn2many":
        one = chunk(b"ETN2", bytes(32 * 99))
        chunks = one * (PAD // len(one)) + good
    else:
        chunks = good
    img = data + chunks + b"NER5" + struct.pack(">Q", len(data))
    with open(dst, "wb") as f:
        f.write(img)
    print("%s: %d bytes, chunks at %d" % (kind, len(img), len(data)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
