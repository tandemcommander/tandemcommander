# Contract - SalNrgCuexDecode (src/common/salnrgcdtext.h)

Internal rule of the ISO plug-in and `saltests`; not part of the plug-in interface.

```cpp
#define SAL_NRG_CUEX_MAX_TRACKS 99

struct SalNrgCuexTrack
{
    unsigned char Number;  // the record's track byte, as stored (BCD)
    unsigned long Sector;  // the index 1 record's sector, big-endian decoded (signed LBA bits)
};

enum SalNrgCuexLayout
{
    salNrgCuexNotRecords,   // no track's index 1 record: the caller keeps the 16-byte reading
    salNrgCuexRecords,      // 'count' tracks (1..99) in 'tracks'
    salNrgCuexTooManyTracks // more than 99 tracks: damaged
};

// 'data' = the chunk's 'size' bytes; 'tracks' has room for SAL_NRG_CUEX_MAX_TRACKS
SalNrgCuexLayout SalNrgCuexDecode(const unsigned char* data, size_t size, SalNrgCuexTrack* tracks, size_t& count);
```

Rules:

1. Only whole 8-byte records within `size` are read; nothing outside `data[0, size)`.
2. A record makes a track when its index byte is `0x01`, its track byte is neither `0x00` nor `0xAA`, and
   no track was made yet or the last track made has another number.
3. A 100th track -> `salNrgCuexTooManyTracks` (count = 99 at most written).
4. No track made -> `salNrgCuexNotRecords`, count = 0.
5. `data` may be NULL only when `size` is 0.
