# Data model - 540
Per thread, not stored: `Depth` (frames of menu code on the stack), `EndRequested` (the loops must end), the list of
menu objects waiting for deletion. `Depth` 0 -> the list is emptied and `EndRequested` cleared.
