# Hungarian - Git Client terminology review (462)

Output: `hungarian.pins.json` - 291 changed rows (289 revised + the 2 new IDS_M_MOVETABLEFT / IDS_M_MOVETABRIGHT).
27 of them replace existing hand pins (listed below). Validated by script against the English column:
placeholders (count/order), `\t` + shortcut byte-identical, `\n` count, one `&` where English has one,
`...`, `{!}` plural markers, no case suffix glued to `%s`.

## Glossary (formal register, Ön-forms)

| Git term | Hungarian | Notes |
|---|---|---|
| repository | **tároló** (Git-tároló) | was a mix of lerakat / tároló / tárház / repozitórium / Repository / Git-tár; "távoli tároló" (remote) was already pinned, 457 said tároló is the repo word |
| remote | távoli tároló (remote-ok in the list heading) | "távoli szerver", "Távoli:", "Minden távoli" fixed |
| password store (457) | jelszótár | IDS_SI_G_OFFSTORE / IDS_SI_O_DELALL_ASK used "tároló" for the store |
| commit (noun) | commit, commitot, commitok | "elküldés", "rögzítés", "Elkötelező" (committer!) removed |
| commit (verb) / uncommitted | commitol, commitolni, commitolva / nem commitolt | was "elküld", "el nem mentett", "kössd be" |
| commit message | commitüzenet | |
| committer | Committer | was "Elkötelező" |
| push / pull / fetch / clone | Push, Pull, Fetch, Clone as operation names (pinned); push-t, pusholás, pusholva; fetch-beállítások | "feltöltés" for push and "kényszerített feltöltés" fixed |
| force push (with lease) | kényszerített push (--force-with-lease) | "lejárati idővel", "bérlettel" (lease = rental!) fixed |
| merge | merge, mergel, merge commit, merge-eszköz | "összevonás", "egyesítés", "beolvasztás", "egyesítő eszköz" replaced |
| rebase | rebase, rebase-elni | "átalapozás" replaced (also in pins) |
| fast-forward | fast-forward | "gyors előreléptetés" / "előreléptetés" replaced (pins) |
| cherry-pick / revert / reset | cherry-pick / revert (Commit visszavonása (revert)) / reset; Reset menu keeps "visszaállítás" | B_REVERT "Visszavonás folyamatban" -> "Revert folyamatban" |
| stash | stash, stash-t, stashben; "félretétel (stash)" for the action | "elrejtés", "tárolt módosítások", "kiolvasás" (pop) fixed |
| branch | ág (ágat) | menu "Elágazás..." -> "Új ág..."; "ágot" -> "ágat" |
| tag | tag, taget, tagek, annotált tag | pins already used tag / TAGEK; "címke" replaced; "Címkék:" kept only for IDS_D_REFS (= Labels) |
| upstream | upstream, upstreamje | |
| HEAD / detached HEAD | HEAD, leválasztott HEAD | no suffix on %s ("%s-nél" fixed) |
| hook | hook, hookok | (no "horog" was present) |
| stage / unstage | előkészít / előkészítés visszavonása | pinned word; "staging-be", "készlet", "felvétel", "Unstage", "kivezetés" replaced |
| staged / unstaged | előkészített / nem előkészített | |
| index | index | |
| hunk | hunk | "blokk", "darab" replaced |
| checkout | Checkout (pinned) | "lekérés", "kivétel", "kivonja" replaced |
| working tree | munkakönyvtár | "munkatár" (= colleague) fixed |
| conflict / resolve | ütközés / megoldás, ütközésfeloldás | |
| mine / theirs | saját verzió / a másik fél verziója | as pinned IDS_Q_USEMINE/USETHEIRS; informal "Használd az övéket" fixed |
| diff | diff | menu "Diff megjelenítése" |
| submodule | almodul | "szubmodul", "submodule" fixed |
| shallow / bare | sekély (shallow) klón / csupasz (bare) tároló | "Felületes klónozás", "üres tároló" (bare != empty) fixed |
| mainline parent | fővonalbeli (mainline) szülő | |
| credential helper | hitelesítési segédprogram | as 458 |
| amend | utolsó commit módosítása | unchanged |
| init | inicializálás | OP_INIT was "Initialize művelethez" |
| WIP | Félkész munka (WIP): %s | default stash message |

Other consistency fixes: informal te-forms -> Ön-forms (Frissítsd, Bízz, nyisd meg, Ellenőrizd, nézd, Töltsd le,
általad, felveszed, sajátjaiddal...); "Git kliens" -> "Git-kliens"; "Git-et" -> "Gitet"; "%d. lépés a %d-ből" ->
"%d. lépés (összesen %d)"; names of UI items cited in texts now match the items (Észlelés újra, Továbbiak betöltése,
Beállítások > Kontextussorok, Beállítások > Távoli tárolók, Stashek, Összes előkészítése és commit, Elvetés);
File Comparator = "Fájl összehasonlító" (its own .slt name).

## Access keys re-planned (clashes removed)

- Tároló menu: Távoli állapot fr&issítése, &Fetch, P&ull, &Push, &Checkout, Ú&j ág, &Merge, R&ebase, &Tag, &Stash,
  Aktuális ág &visszaállítása, Git &LFS, &optimalizálása, Bejelentke&zés, Tároló &beállításai, Me&gjelenítés a panelen,
  E&xplorer, Termi&nál (old: &Stash / fri&ssítése, &Push / &panelen, Elágazás &E / R&ebase e, B&ejelentkezés / R&ebase).
- Tab menu: F&rissítés, Me&gjelenítés, E&xplorer, Termi&nál, Lap mozgatása &balra / &jobbra, &Lap bezárása (old Frissítés/Terminál both r).
- View: Ta&gek, Eszköztár-felira&tok, Parancs&napló, Művelet előre&haladása (old: s/s, C/c, M/m clashes).
- Actions + file-list menu: Összes előkészítése és commi&t, Kijelöltek előkészítésének &visszavonása, &Összes előkészítése,
  Összes előkészítés visszavo&nása, &Elvetés, Eltávolítá&s, &Diff, &Megtekintés, Szerkes&ztés, Művelet megsz&akítása,
  Commit ki&hagyása, &Figyelmen kívül hagyás, Nyomon követés &leállítása, Kö&vetés a Git LFS-ben; Resolve: Saját verzió
  &használata, &A másik fél..., Megnyi&tás merge-eszközben, Fájl összehasonlító&ban.
- Edit: Az utolsó művelet &visszavonása (as the pinned &Visszavonás: %s; old &utolsó clashed with &Ugrás).
- History menu: Új &ág, Commit v&isszavonása (revert), Ü&zenet másolása (old üzenet &másolása / &Merge).
- Branch menu: Távoli ág &követése (old &nyomon clashed with pinned át&nevezése).
- Push dialog: Távoli tár&oló, K&ényszerített push (old "&Kényszerített" would clash with A távoli ág &követése).

## Pins replaced (27)

IDS_PW_ST_MERGE / _REBASE / _FF / _PUSH (now "Merge: %s ide: %s" etc., the 451 step-title form like the pinned Pull/Fetch/Checkout),
IDS_PW_PH_REBASING, IDS_PW_PH_REBASECOMMITS (átalapozás), IDS_L_PULLMODE_MERGE / _FF (összevonás, gyors előreléptetés),
IDS_Q_DELETEUNMERGED (beolvasztva), IDS_PW_OUT_TOOLSTOPPED (egyesítési eszköz), IDS_L_PICKMERGE (címke, egyesíteni),
IDS_Q_RESETFILES (nem véglegesített -> nem commitolt), IDS_PW_OUT_PUSHMAYBE (távoli szerver -> távoli tároló),
IDS_SI_D_USERNAME ("fül" -> "lap" as the other sign-in texts), and the lerakat -> tároló / store -> jelszótár pins:
IDS_SI_SCOPE_LOCAL, IDS_SI_NOREMOTE, IDS_SI_UNTRUSTEDNOTE, IDS_SI_F_UNTRUSTED, IDS_SI_F_UNTRUSTED2, IDS_SI_G_ALL,
IDS_SI_G_THIS, IDS_SI_D_NOTREMOTE, IDS_SI_G_OFFSTORE, IDS_SI_O_DELALL_ASK, IDS_G_REMOTES_LIST, IDS_G_REMOTES_QREMOVE,
IDS_W_CLONESUB_HERE (452 had pinned "lerakat" there).

## Unsure rows (a native reviewer may prefer otherwise)

- Verb forms with English stems: commitol / mergel / rebase-elni / pusholva / push-t / stash-t / taget - usual developer
  writing, but spelling (hyphen or not) varies; nominal forms were used where possible.
- IDS_M_RESET / IDS_G_RESET_TITLE keep "Aktuális ág visszaállítása" (reset not named); IDS_L_PICKRESET says "vissza szeretné állítani".
- IDS_G_CLONE_SHALLOW "&Sekély klón – shallow (...)", IDS_B_SHALLOW "sekély (shallow) klón" - devs often just say "shallow clone".
- IDS_M_LFS_FETCH / _PULL / _CHECKOUT use the "&Fetch: LFS-tartalom" colon form of the pinned "&Push: %s tag".
- IDS_M_STASHPOP "Stash visszavétele (&pop)"; IDS_L_STASHMSG "Félkész munka (WIP): %s".
- IDS_BTN_TRUST "Mappa megbízhatónak &jelölése" (adds safe.directory); IDS_BTN_STAGEANYWAY "Előkészítés &mindenképp".
- IDS_DF_UNIFIED / IDS_DF_SIDEBYSIDE "Egységes" / "Egymás mellett" (were left in English).
- IDS_D_REFS stays "Címkék:" (Labels = branch and tag names), now that a Git tag is "tag".
- IDS_M_VIEW "Megtekintés" and IDS_G_IDENTITY_SCOPE "Használata" left as they were (not Git terms).
