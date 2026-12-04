# Data model - 450

No stored data changes. The entities the fix reasons about:

| Entity | Fields that matter | Rule |
|---|---|---|
| Engine data folder | path (`%LOCALAPPDATA%\Tandem Commander\WebView2`, or the portable edition's session folder); browser arguments; environment options | shared by every web view of every running instance; arguments and options must be identical across concurrent instances (research R2, feature 085) |
| Web view (controller) | creator (viewers' host / keeper); per-controller settings | reputation checking is per controller in the API but folder-wide in effect: it is off only when every controller of the folder has it off (research R1) |
| Keeper | state (unarmed / arming / armed); its controller | arms at a viewer's first use, never navigates; since 450 applies the folder settings first |

State transition of the folder-wide reputation checking (one running instance of this build):
no controller → viewer controller (off) → keeper controller created (default on) → keeper
applies the folder settings (off). The window between "created" and "applied" is a few
statements on the keeper's thread; the burst row of the probe measures whether a navigation can
fall into it.
