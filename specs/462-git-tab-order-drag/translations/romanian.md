# Romanian - Git Client terminology review (462)

241 pins in romanian.pins.json: 239 changed rows plus the 2 new rows (IDS_M_MOVETABLEFT / IDS_M_MOVETABRIGHT).
Of the 239, about 20 replace existing hand pins (marked "pin" below). Every pin was checked against the English source: placeholders are in the same order, the "\t" shortcut text is unchanged, the "\n" count matches, there is one "&" where the English has one, and "..." is kept.

## Glossary (formal register; ș/ț with comma below)

| Git term | Romanian used |
|---|---|
| repository | depozit (kept: the module and its pins use it everywhere; menu "&Repository" -> "De&pozit"; "repozitoriu" removed) |
| commit (noun) | commit, commitul, commituri (no hyphen, as the plural pins IDS_ST_COMMITS) |
| commit (verb) | a face commit; "Nothing to commit" = "nimic pentru commit"; uncommitted = "fără commit" (instead of "neconfirmate" / "necomise") |
| push / pull / fetch | push / pull / fetch (push-ul, fetch-ul; "rulați fetch, pull sau push" as the 457 pins); no "trimitere / împingere / preluare / extragere" |
| merge | merge (merge-ul; "commit de merge"; "instrument de merge"; "integrată prin merge"), not "îmbinare" |
| rebase | rebase (rebase-ul), not "rebazare" |
| cherry-pick / revert / reset | cherry-pick / revert (revert-ul) / reset (Reset hard, Soft/Mixed/Keep/Hard kept as mode names) |
| stash | stash, stash-ul, stash-uri; "a pune în stash"; pop = "Aplică și șterge stash-ul (pop)" |
| branch | ramură (kept, toolbar pin "Ramură"); remote branch = ramură la distanță |
| tag | tag, tagul, taguri (pin "TAGURI"); annotated tag = tag adnotat; "etichetă" removed for tags ("Labels:" stays "Etichete:") |
| remote | depozit la distanță (pins 451/457); "server/dispozitiv la distanță" removed |
| upstream / HEAD / detached HEAD | upstream / HEAD / HEAD detașat |
| hook | hook, hook-uri |
| staging area / index | zona de staging / index |
| stage / unstage | a adăuga în staging / a scoate din staging |
| staged / unstaged files | fișiere în staging / fișiere neadăugate în staging |
| checkout / switch | checkout ("a face checkout la"), not "extragere" |
| working tree | arbore de lucru (kept, used by many pins) |
| conflict / diff / hunk | conflict / diff / bloc |
| blame | (does not occur) |
| submodule | submodul |
| LFS | Git LFS; track = urmărire, prune = curățare (pinned step) |
| credential helper | ajutor pentru acreditări (458) |
| fast-forward | fast-forward |
| amend | "modificarea ultimului commit" (pin IDS_S_AMEND) |
| squash | (does not occur) |
| clone / init | clonare, clonă shallow / inițializare |
| bare repository | depozit bare ("depozit gol" meant empty: wrong) |
| force push (with lease) | force push (--force-with-lease); "cu perioadă de valabilitate" was wrong |
| discard | renunțare (toolbar pin), not "ignorare / anulare" |
| store (of passwords) | spațiu de stocare (457), not "depozit" |

## Main fixes
- Staging: the hand pins IDS_S_STAGED/UNSTAGED/STAGEALL/STAGESEL/UNSTAGEALL/UNSTAGESEL and IDS_PW_ST_STAGE ("pregătit / pregătește") changed to "staging". The machine rows were wrong ("lista de adăugare", "Segment de pregătire", "Dezactivează rânduri", "stadiu").
- Step titles use the Git names, as 451 asks: Fetch/Merge/Rebase/Push/Fast-forward %s ... (the IDS_PW_ST_FF pin used "Avansare rapidă").
- Wrong meanings fixed: bare = "gol"; IDS_E_PUSHREFUSED (it blamed the remote branch and had a stray quotation mark); IDS_Q_LARGEFILE (broken sentence); IDS_TR_INCOMPLETE; IDS_DF_TOOLARGE; IDS_G_O_BGFETCH ("open repositories" had been translated as a command); IDS_Q_ABORT ("resolutions"); IDS_E_PULLBRANCHMOVED ("checked out" had become "selected"); IDS_D_COMMITTER "Executor" -> "Committer"; "o instantanee" -> "un instantaneu"; IDS_P_CANCELLED gender -> "%s: operațiune anulată."
- Informal "tu" (tale, Aplică-l, te așteaptă, Să rebazezi, Vrei, de tine) changed to the formal register.
- Pins that used poor terms were changed: IDS_PW_OUT_PUSHMAYBE ("trimiterea", "serverul la distanță"), IDS_G_PROTECTED ("serverul"), IDS_G_PUSHAFTER ("Trimitere"), IDS_SI_O_DELALL_ASK and IDS_SI_G_OFFSTORE ("depozit" for the password store), IDS_L_PULLMODE_* ("Îmbinare", "Rebazare", "avans rapid"), IDS_Q_DELETEUNMERGED ("îmbinată"), IDS_Q_RESETFILES ("necomise"), IDS_Q_UNDO ("pregătite"), IDS_SB_STASHES (English "STASHES" -> "STASH-URI", like TAGURI).
- Access keys rebuilt so that items of the same menu or dialog no longer share a key: Actions menu (Commit C, Stage-all+commit m, Stage s, Unstage d, Stage all t, Unstage all g, Discard R, Remove l, Diff f, View V, Edit E, Resolve z, Continue n, Skip O, Abort A, Ignore I, Stop tracking u, Copy path p), the file context menu (LFS track G, Mine m, Theirs o), the LFS submenu (F/P/C), Edit (Jump l), View (Progress P), Options General (Recent c vs Refresh R), Options Remotes (background fetch u vs prune r), New Branch (checkout h vs Create C). Tab menu: Move Left s, Move Right d (Refresh/Show in Panel/Explorer/Terminal/Close tab keep their letters).
- Window titles name the product "Git Client", like IDS_PLUGINNAME (IDS_DF_TITLE, IDS_L_LOGTITLE).

## Unsure rows
- IDS_M_UNSTAGEALL "Scoate tot din stagin&g": the access key on "g" is the only free letter in the Actions menu. "&Golește staging-ul" is another option.
- IDS_M_STASHPOP "Aplică și șterge stash-ul (&pop)": descriptive. "Stash &pop" is shorter if you want the bare Git word.
- IDS_M_REVERT "Re&vert pentru commit...": the English says "Reverse Commit", but the buttons and the operation name already say "Revert".
- Hunk = "bloc" (kept from the machine rows). Some developers would write "hunk".
- "merge" as a Romanian noun can be confused with the verb "merge" ("it goes"). Developers write it this way, but a native reviewer could prefer "îmbinare" in long sentences.
- IDS_G_O_ALLOWFORCE / IDS_G_PUSH_FORCE show the raw flag "--force-with-lease". "(cu lease)" is the alternative.
- IDS_SB_STASHES changed a hand pin from the English plural to "STASH-URI". If the old pin was deliberate, revert it and also "secțiunea Stash-uri" in IDS_PW_STASHKEPT / IDS_E_STASHKEPT.
- IDS_L_STASHMSG "În curs de lucru pe %s" was left as it is. Git's own default is "WIP on"; it becomes the stash message in the repository.
- IDS_L_WORKTREE "[arbore de lucru]" was left. "worktree" would be the Git word for a linked worktree.
