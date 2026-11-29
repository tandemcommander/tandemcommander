Backlog item t429-viewer-size-grouping (backlog/items/t429-viewer-size-grouping/desc.md) - implement exactly what it describes.
GIT_BRANCH_NAME: 430-viewer-size-grouping
SPECIFY_FEATURE_DIRECTORY: specs/430-viewer-size-grouping
Hook rule: the before_specify hook must run create-new-feature.sh with the environment
variable GIT_BRANCH_NAME=430-viewer-size-grouping and with the description 'Backlog item t429-viewer-size-grouping' in
single quotes - never with the text below.
Title: Viewer: the status bar shows the file size in bytes only
Problem: The internal viewer's status bar shows `12345678 bytes` with no grouping.
Evidence: `src/viewer.cpp` status bar text.
Expected: The size is grouped by the locale's thousands separator.
Approach: none given
Notes: none
Related items: none
Maintainer decisions (binding): none
Attachments: backlog/items/t429-viewer-size-grouping/attachments/big-sample.txt (10000000 as stored; 11000000 in a CRLF checkout - which one is <size>?)
Issue: none
Measured at 186d4bbe: (dry run, not measured)
