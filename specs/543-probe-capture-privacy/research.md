# Research - 543

## R1 What a capture on the hidden desktop returns (measured at 86b166f4f)
`probe/result_before_methods.txt`; a form of our own, numbers only, no picture saved.

| Window | Method | Title bar | Client area |
|---|---|---|---|
| paints itself | window DC | 6,189 colours (real screen) | own colour |
| paints itself | `PrintWindow` 0 / 2 | drawn frame | own colour |
| paints nothing | window DC, client DC | 6,189 | **59,823 colours (real screen)** |
| paints nothing | `PrintWindow` 0 / 2 | drawn frame | **59,823 colours (real screen)** |
| any | `CopyFromScreen` | fails, black | fails, black |

Decision: "PrintWindow only" (the item's wording) is not a guarantee. The surface of a window starts as a copy of the
screen; what nobody paints stays.
Cure: fill the whole surface grey through the window DC, then ask for a repaint. Measured: 1 colour in the client area.
Growing the window makes a new surface with screen content again (53,485 colours) - so the state is checked at each capture.

## R2 How the helper knows the surface is still its own
Decision: the frame of a captioned window is never painted by the program (DWM draws it elsewhere), so the grey put
there stays. Before and after each capture all frame pixels must be grey; otherwise the surface is prepared again.
A window without a DWM frame has no such mark: it is prepared before every capture.
Alternatives: remember the size (a grow and shrink back is missed); always prepare (a painting check could not be made).

## R3 Where the check of scripts runs
Decision: `tools/check_probe_captures.py` in `build.cmd` next to the other guards, standard library only, with a list
`tools/probe_captures.tsv` of the old scripts and the number of their calls (pattern of `check_path_buffers.py`).
The picture check (`--images`) needs Pillow and is run by hand on given files.

## R4 Which pictures
All 3,007 image blobs of all refs: frame statistics, a colour-count comparison with pictures of the same name and size,
and every distinct picture (2,171 groups) looked at on contact sheets. Results in `fix-log.md`.

## R5 Masking
Decision: areas filled with grey 128 by `probe/mask543.py` from an explicit list (file, rectangles). Panels, not single
names: simplest rule that cannot leak. Alternative: removing the files - loses the evidence of the old features.

## R6 History
Decision: not touched; a `decision` item for the maintainer.
