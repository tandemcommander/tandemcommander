# Fix log - 475-uniso-dmg-adc-bounds

Backlog item `iso-plug-in-a-crafted-dmg-writes-past-the-adc-decoder-buffer` (severity 8, source
`analysis:2026_12_13`). No maintainer decisions.

## Measurement before (main 9639564f, Debug x64)

`.\build.cmd` (incremental, BUILD SUCCEEDED). Probe `probe/dmg475_probe.ps1` with images written from
scratch by `probe/img475.py` (an inner plain ISO 9660 image with TOP.TXT and BIG.TXT - 23,287 bytes of
repetitive text - stored in DMG chunks of 16 sectors; the property list and the `koly` footer where
`dmg.cpp` reads them). Each row unpacks the whole image (Alt+F9, "Delete archive after unpacking"):

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log ...\run_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File ...\dmg475_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label before -OutFile ...\result_before.txt -Lib specs\098-long-path-overruns\probe\fix_probe_lib.ps1"
```

Result `probe/result_before_debug.txt`: PASS 19 / FAIL 15 (17 rows, END + RUN each).

| Row | main |
|---|---|
| V-ADC, V-ZLIB, V-BZIP2, V-RAW | unpacked whole, correct content, no window (the generator's ADC encoder is right) |
| V-ADCPAD (valid ADC + one trailing input byte per chunk) | Debug CRT "HEAP CORRUPTION DETECTED ... after Normal block ... Memory allocated at dmg.cpp(317)" - the 2-byte token `00` writes 3 bytes past the block |
| A-OVER (the item's ten literal runs of 128 into 512) | HEAP CORRUPTION, dmg.cpp(317) |
| A-REF (back references past the block) | HEAP CORRUPTION, dmg.cpp(317) |
| A-BACK (offset 4096 before the block start) | silent; heap memory decoded into sector 0; image unpacked and deleted |
| A-TRUNC (literal of 128 with 10 input bytes) | silent (reads past the input buffer); image deleted |
| A-SHORT (256 of 512 bytes produced) | silent (rest of the block uninitialised heap); image deleted |
| A-TRUNC3 (input ends inside a 3-byte token) | silent; image deleted |
| P-UNDER (size field = offset - 1: size SIZE_MAX, `malloc(0)`, `ReadFile(0xFFFFFFFF)`) | the property-list box - the kernel refused the 4 GiB read; no heap write measured (the item's open question answered) |
| P-PAST (plist offset past the footer, size 0: footer - offset underflows) | the core's "Insufficient memory" Abort/Retry/Ignore box, then "Insufficient memory." |
| P-NODATA (no `<data>`) | no message at all; the image not opened |
| B-HUGE (zlib block of 2^31 sectors) | 49 windows: the memory box again and again, then "Unknown file format" |
| B-INPAST | not a test in this run: the generator put the past-the-file input on a ZERO chunk (fixed in img475.py after this run: now the first zlib chunk) |
| B-SHORTMISH (`mish` of 100 bytes) | the memory box (`realloc` with a negative count) |

Reachability: `uniso.cpp` registers `.dmg` as a panel archiver / viewer extension by default (the plug-in is
`on` in `plugins.cfg`); `CISOImage::Open` picks `CDMGFile` by the `koly` footer whatever the name;
`CBlockedFile::LoadBlock` creates `CADCBlock` on the first read of a position in the block, and the open
reads sector 0.

## Decisions (autonomous run)

See the spec's *Clarifications*: a new string `IDS_ERR_BF_ADC` (1081) for a refused ADC block; the
existing property-list message for a refused property list / block table; trailing ADC input after a
complete output ignored; limits 64 MiB out / 128 MiB in for a compressed block, 2^40 sectors, 128 MiB
property list; ISZ unchanged.
