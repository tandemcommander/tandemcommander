# Data model - 543

- **Prepared surface**: a top-level window whose whole surface was filled grey (128,128,128) and which then repainted.
  Mark: every pixel of the DWM frame is grey. States: unknown -> prepared -> (grown / re-created) unknown.
- **Old script entry** (`tools/probe_captures.tsv`): path TAB number of capture calls TAB reason. The number may only fall;
  an entry without calls is an error (remove it).
- **Mask entry** (`probe/masks543.tsv`): file TAB rule (`frame:l,t,r,b,c`, `below:<y>`, `rect:x,y,w,h`; several joined by `;`) TAB what was hidden.
