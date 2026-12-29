# Quickstart

1. `python tools/check_ui_fonts.py`, `python tools/test_check_ui_fonts.py` - no finding; planted places are found.
2. `saltests` - 0 failed (rule: limit, points, template).
3. `python tools/test_translate_fit.py` - no text that does not fit, 12 languages, 7 to 13 points.
4. `probe/dialogs570.py` (hidden desktop): every template of the built program in every language is created at 9, 11 and 13 points; face, size and room of
   every control are read.
5. `probe/run570.ps1` (hidden desktop, `TC_PROBE_TEXT_SIZE` 100 / 150 / 225): main window, menu, Configuration, message, Find, plug-in dialogs; both themes.
6. `probe/sbx570.ps1` (Windows Sandbox): the text size is changed in Settings while the program runs.
7. By a person: the look on a real screen, two monitors of different scaling (release checklist).
