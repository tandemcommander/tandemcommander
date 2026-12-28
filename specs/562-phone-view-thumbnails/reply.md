state: not-sent

Draft answer to GitHub issue #42 (feature 562), to be posted by the maintainer after the release that carries it (and after
the check on a real phone); then close the issue. The reporter wrote in Czech, so the answer is Czech:

---

Děkuji za podnět. Všechny tři věci jsou hotové a budou v příští verzi:

- **Složka s mnoha fotkami už program nezablokuje.** Program se ptal telefonu na každý soubor zvlášť a okno mezitím nereagovalo. Teď se ptá na celé skupiny souborů najednou, okno
  dál reaguje a po chvíli ukáže okénko s počtem načtených položek a tlačítkem *Storno*. Po zrušení (nebo když se telefon zamkne či odpojí) panel zůstane v předchozí složce.
- **F3, Enter a dvojklik fungují.** F3 otevře soubor v prohlížeči, který je pro jeho typ nastavený, Enter a dvojklik v programu, který pro něj mají Windows. Otevírá se dočasná kopie jen
  pro čtení; změny se do telefonu nezapisují.
- **Náhledy v zobrazení *Miniatury*.** Ukazují se náhledy, které má telefon připravené. Kde telefon žádný nemá, zůstane ikona typu souboru - celé fotky se kvůli náhledu nečtou, aby se
  telefon nezatěžoval. Zobrazení *Dlaždice* ukazuje ikony, stejně jako u složek na disku.

Vyzkoušeno na simulovaném zařízení s tisíci souborů. Kdyby u Vašeho telefonu něco z toho nefungovalo (hlavně náhledy), napište prosím jeho značku a model.
