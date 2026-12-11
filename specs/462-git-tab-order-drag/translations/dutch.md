# Dutch (nl) - Git Client terminology review (462)

Output: `dutch.pins.json` - 209 rows (207 changed + the 2 new IDS_M_MOVETABLEFT / IDS_M_MOVETABRIGHT).
21 of them replace existing hand pins (listed below). Validated by `nl_build.py`: placeholders, `\t` + shortcut,
`\n` count, one `&`, `...` - 0 errors; access keys checked per menu / dialog (no clash left in the groups checked).

## Glossary (formal "u" register)

| English | Dutch used |
|---|---|
| repository | repository (pl. repositories) |
| commit (noun / verb) | commit / committen; gecommit, niet-gecommitte wijzigingen (not "vastleggen" = Microsoft's word, also read as "record") |
| push / pull / fetch | push, pull, fetch (commands, step titles); pushen / pullen / fetchen, gepusht; "Voer Fetch uit" where the command is named; "ophalen" kept where it already read naturally |
| merge | merge / mergen; mergecommit; mergetool (not samenvoegen / samenvoegtool / samenvoegcommit) |
| rebase | rebase / rebasen **op** (onto = op, not naar); gerebased |
| cherry-pick / revert | cherry-pick; revert (operation), "terugdraaien" for the verb (as the pinned IDS_Q_REVERT) |
| reset | reset / resetten; modes Soft / Mixed / Keep / Hard stay English (Git option names) |
| stash | stash / stashen, gestasht, gestashte wijzigingen (not "opslaan" = save); pop = "toepassen en verwijderen" |
| branch | branch (pl. branches) - never "tak / takken" |
| remote | remote (pl. remotes) - "externe repository / externe server / Exte&rne" replaced everywhere |
| remote branch | remote branch |
| tag / upstream / HEAD / hook / submodule / Git LFS | unchanged English |
| detached HEAD | detached ("HEAD (detached)", "detached op %s") - not "losgekoppeld" |
| parent / mainline parent | parent / mainline-parent (not "ouder", "bovenliggende tak") |
| staging area / index | stage; index stays "index" |
| stage / unstage / staged / unstaged | stagen / unstagen; gestagede / niet-gestagede (as the existing pins) - not "in de stage plaatsen", "staging-lijst", "wachtrij", "vastleggen" |
| hunk | hunk (not fragment / blok) |
| discard | verwerpen (pinned word; "negeren" = ignore was wrong in hunk/line/button texts) |
| track / untracked | volgen / niet-gevolgd (as the pinned IDS_Q_DISCARDUNTRACKED, IDS_Q_STOPTRACKING) |
| checkout / switch | Checkout (command); uitchecken (verb) |
| working tree | werkmap (as the pinned IDS_S_BARE, IDS_Q_REMOVE, IDS_Q_STOPTRACKING) - not "werkboom"; `git worktree` stays "worktree" |
| conflict | conflict |
| diff | diff (not "verschillen", "diff-bestand") |
| clone / shallow clone | Clone (command, step title "Clone naar %s"), klonen (verb); shallow clone (not "oppervlakkige kloon") |
| init | initialiseren |
| amend | aanpassen (IDS_S_AMEND already) |
| fast-forward | fast-forward |
| credential helper | helper voor inloggegevens (457 pin kept) |
| sign in | aanmelden (457/458) - IDS_M_SIGNIN "Inloggen", "inlogkanaal", "Om in te loggen" aligned |
| LFS pointer | pointer |

## Hand pins changed (21) and why
- remote as "externe repository" (449-458 pins): IDS_SI_HELPERS, IDS_SI_NOHELPER, IDS_SI_SSH, IDS_SI_NOREMOTE,
  IDS_SI_BADURL, IDS_SI_D_NOTREMOTE, IDS_PW_ALLREMOTES, IDS_G_REMOTES_TITLE, IDS_L_TAB_REMOTES, IDS_G_REMOTES_BTN,
  IDS_PW_CONTACT_ANY, IDS_PW_OUT_PUSHMAYBE ("externe server"), IDS_Q_FORCEPUSH ("externe branch"),
  IDS_G_PROTECTED ("externe server", also "takken"). The latest pins (IDS_G_REMOTES_LIST "Remotes van deze
  repository", sidebar REMOTES, IDS_C_DELETEREMOTE) already said "remote"; the module was mixed.
- "takken" / "samenvoegen": IDS_L_PULLMODE_ASK, IDS_L_PULLMODE_MERGE ("Sa&menvoegen – merge" -> "&Mergen", same key M),
  IDS_L_PULLMODE_REBASE (externe commits; key B kept), IDS_PW_ST_MERGE ("%s samenvoegen in %s" -> "Merge van %s in %s",
  the form of the pinned IDS_PW_ST_PULL1 / IDS_Q_MERGE).
- "werkboom": IDS_W_OPENSUB_HERE, IDS_PW_ST_LFSCHECKOUT.
- IDS_DF_REFUSE_CONTEXT: "blokken / in de stage plaatsen / uit de staging halen / verwijderen" -> hunks, gestaged,
  geünstaged, verworpen (the 455 point - menu path "Opties > Regels context" - kept).
- Access keys kept on every changed pin (Repository Settings / Pull dialog / sign-in page set by 457);
  &Remotes on the sign-in page takes R, so IDS_SI_BTN_REPLACE moved to "Wachtwoord &vervangen...".

## Other notable fixes (wrong meaning, not only terms)
- IDS_M_STAGEALLCOMMIT "Alles vastleggen en vastleggen" (commit all and commit); IDS_M_STAGEALL "Alles vastleggen" (= commit all).
- IDS_M_STASHPOP "Stash verwijderen" (= drop) - pop applies and drops.
- IDS_M_LFS_FETCH and IDS_M_LFS_PULL were both "LFS-inhoud ophalen" -> fetchen / pullen.
- IDS_DF_CTX_WORKTREE "Niet-vastgelegde" for *Unstaged* changes; IDS_DF_NOPARTIAL "opgeslagen" for staged;
  IDS_DF_DISCARDHUNK / DISCARDLINES / IDS_BTN_DISCARD / IDS_Q_DISCARDHUNK "negeren" (= ignore) for discard.
- Stash texts as "opslaan" (save; 457 had noted this for the stash label): PH_STASHING, PH_UNSTASHING, ST_STASH,
  ST_UNSTASH, G_STASH_TITLE, Q_STASHFIRST.
- IDS_H_FIRSTPARENT "eerste bovenliggende tak" (a parent is a commit); IDS_Q_REVERTMERGE "hoofdtak".
- IDS_G_O_BGFETCHHINT "kloneert" -> "kloont"; IDS_OP_INIT was left English ("Initialize").
- IDS_TR_TRANSPORT read "changes (noun) in how..." -> "Wijzigt hoe..."; IDS_TR_INCOMPLETE "than the check
  indicates" -> "leest"; IDS_DF_TOOLARGE "than the client indicates" -> "weergeeft"; IDS_PW_TABWAITS
  "is in afwachting" -> "staat klaar"; IDS_S_COMMITHINTOP ("Continue ... commits with: %s" = the band's
  Continue button commits with that message).
- Backticks removed (IDS_E_OWNERSHIP, IDS_G_O_GITHINT, IDS_Q_PULLMODE); stray quotes in IDS_BTN_USEMINE.
- Access-key clashes fixed in Dutch (several also exist in English): View menu V twice (Volgorde voorouders /
  Voortgang), Actions menu C (Commit / Commit overslaan), E (Verwijderen / Bewerken), N (Conflicten / Negeren),
  V (Verwerpen / Volgen stoppen); file context menu W (Weergave / Weergeven in paneel), V (Verwerpen / Volgen stoppen), E (Verwijderen /
  Bewerken); tab context menu R (Vernieuwen / Terminal); history context menu B (Branch / Bericht kopiëren) and R
  (Branch / Reset); Repository menu S (Status / Stash); clone dialog B (Bestemming / Bladeren). New tab items:
  "Tabblad naar &links / r&echts verplaatsen".

## Unsure - worth a native reader's look
1. **remote** everywhere instead of the "externe repository" of the 449-458 pins: the largest change; done because
   the task lists "remote" among the terms Dutch developers use and the module was mixed. The clone subtitles
   (IDS_W_CLONESUB, IDS_W_CLONESUB_HERE) keep "externe repository" - they describe a repository elsewhere, not a
   configured remote.
2. **werkmap** for working tree (vs the pinned "werkboom"); "working tree" in English would also be what many say.
3. IDS_S_PENDING "In afwachting" -> "Openstaand" (the filter of files with pending changes) - a guess at the best short label.
4. IDS_M_STASHPOP "Stash toepassen en &verwijderen" - developers say "stash poppen", but "poppen" is also Dutch slang; left out.
5. "geünstaged" (IDS_DF_REFUSE_CONTEXT / RENAME) - correct by the Taalunie rule for English loan verbs, but looks heavy.
6. IDS_H_NOTFOUND / IDS_H_JUMPHINT keep "verwijzing" for reference (developers might write "ref").
7. Access-key choices that are not the English letter: IDS_M_SIGNIN "Aanmel&den", IDS_M_TERMINAL "Termi&nal",
   IDS_M_REMOVE "Verw&ijderen", IDS_M_STOPTRACKING "Niet meer vol&gen", IDS_M_SHOWINPANEL "Weergeven in p&aneel".
8. Left as they were: "momentopname" vs Options' "snapshots" (IDS_G_O_SNAPDAYS / SNAPKEEP), IDS_W_INITSUB(_HERE)
   "bijhouden" (a description, not the track command), DF_UNIFIED / DF_SIDEBYSIDE left English.
