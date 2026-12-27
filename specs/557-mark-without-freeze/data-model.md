# Data model: 557-mark-without-freeze

- **Progress**: Cancel flag, counts of marked and failed items, first failure (name, reason), a counter that moves with every
  step, the threads whose open calls Cancel stops.
- **Place**: a folder whose changes count: the target, the archive's folder, one the command names. `Deep` = all below it, else only what is made right in it.
- **Watch**: one for a disk or share, at its root (or the highest folder the user may list); keeps only what happens in its places; clock of its server.
- **Late path**: a named path looked at after the end: new folder, named file, target of a link.
- **Run**: mark of the archive, places, watches, late paths, or one temporary folder; owned by the window's thread and the worker, the last
  one frees it. States: `idle -> preparing -> ready -> marking -> done`; Cancel in any of them; `abandoned` when the worker does not
  answer (the program no longer reads the state, the worker removes the temporary folder and ends).

Rules: one file is marked once in a run; a stricter mark stays; the archive itself never gets one; a disk without streams is no failure;
a folder that cannot be listed counts as a failure only when something changed in it.
