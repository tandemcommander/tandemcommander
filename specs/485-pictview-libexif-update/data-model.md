# Data model - 485

No stored data changes. The only data the feature must keep meaning is the plug-in's list of
highlighted Exif entries (configuration value of the Exif window): numbers `tag` for ordinary
tags and `mnote tag + 0x5678` (+ a running counter for repeated Canon entries) for MakerNote
entries. The old/new listing comparison (`probe/compare_listings.py`) checks that each entry the
old library listed has the same number with the new one.

Vendored library record (`src/plugins/pictview/exif/libexif/VENDORED.md`): upstream URL, tag,
commit, date, the files omitted, and the list of local patches (file, what, why).
