Backlog item t429-overwrite-modal (backlog/items/t429-overwrite-modal/desc.md) - implement exactly what it describes.
GIT_BRANCH_NAME: 430-overwrite-modal
SPECIFY_FEATURE_DIRECTORY: specs/430-overwrite-modal
Hook rule: the before_specify hook must run create-new-feature.sh with the environment
variable GIT_BRANCH_NAME=430-overwrite-modal and with the description 'Backlog item t429-overwrite-modal' in
single quotes - never with the text below.
Title: Copy dialog: the overwrite question has no modality rule
Problem: When a copy meets an existing file, the overwrite question is shown, but the panel behind it still accepts keys; it is not settled whether the question must be modal.
Evidence: `src/fileswnd.cpp` overwrite question; screenshot `overwrite.png` in attachments.
Expected: The overwrite question behaves consistently; the user cannot change the panel while it waits.
Approach: Either make the question modal to the main window, or keep it modeless and disable the panel. Not decided which.
Notes: not verified
Related items: none
Maintainer decisions (binding): - The overwrite question is modal to the main window - the user must answer before the panel reacts (2026-11-29)
- No new dependency; reuse the existing `SalMessageBox` path - keep the code small (2026-11-29)
Attachments: backlog/items/t429-overwrite-modal/attachments/copy.log (25), backlog/items/t429-overwrite-modal/attachments/dump.dat (1024), backlog/items/t429-overwrite-modal/attachments/mixed.log (19), backlog/items/t429-overwrite-modal/attachments/overwrite.png (76), backlog/items/t429-overwrite-modal/attachments/sample-lf.txt (17), backlog/items/t429-overwrite-modal/attachments/trace.bin (9)
Issue: none
Measured at 186d4bbe: (dry run, not measured - the item is a test fixture; the Evidence file src/fileswnd.cpp does not exist at HEAD, which a real run would report under "not present, no fix can be named")
