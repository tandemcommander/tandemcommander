# Slovak - Git Client terminology review (462)

Rows in `slovak.pins.json`: **180** = 178 changed rows + the 2 new rows
(IDS_M_MOVETABLEFT, IDS_M_MOVETABRIGHT). Placeholders, `\t` + shortcut, `\n`, the single `&`
and `...` were checked by a script against the English of every row (sk_build.py).

## Glossary (Slovak)

| Git term | Slovak in this module | Notes |
|---|---|---|
| repository | repozitár | never "úložisko" (that is the password store, 457) |
| commit (noun) | commit (commitu, commity, commitov) | not "potvrdenie", "revízia", "záznam", "odoslanie", "komit" |
| commit (verb) | commitnúť / commitovať; "uncommitted" = necommitnuté | the Commit command and step titles stay "Commit" |
| push / pull / fetch | push, pull, fetch (vykonať push, spustiť fetch); pushnutý | command names stay English, as the existing pins; not "odoslať", "stiahnuť", "načítať" |
| background fetch | fetch na pozadí | was "Načítavanie na pozadí" (literal "loading") |
| merge | merge (noun, step and phase titles); zlúčiť (verb in questions); merge commit | the merge tool stays "nástroj na zlučovanie" (458) |
| rebase | rebase, rebasovať | not "preložiť", "prebasovať" |
| cherry-pick / revert / reset | cherry-pick, revert, reset (Soft / Mixed / Keep / Hard, hard reset) | "Keep" was translated as "Uložiť" |
| stash | stash (stashu, v stashi, stashe); verb "odložiť do stashu"; apply = použiť; pop = použiť a odstrániť; drop = odstrániť | not "úschovňa", "úkryt", "dočasné úložisko"; the sidebar heading stays STASHES (pin) |
| branch | vetva | kept (pinned) |
| tag | tag (tagu, tagy) | the pinned rows already used "tag"; "značka" removed everywhere |
| remote | vzdialený repozitár | not "vzdialený server" (451) |
| upstream | upstream | |
| HEAD / detached HEAD | HEAD, odpojený HEAD | not "oddelený" |
| hook | hook (hooky, hookov) | never "háčik" |
| staging area / index | príprava (pripravené zmeny), index | |
| stage / unstage | pripraviť / zrušiť prípravu | follows the human pins (Pripraviť všetko, Pripravené súbory); not "pridať do stagingu", "pracovná pamäť", "fronta", "v štádiu" |
| staged / unstaged files | pripravené / nepripravené súbory (zmeny) | |
| checkout / switch | checkout (vykonať checkout) | "Odhlásiť" / "Odhlásenie" (= log out) fixed |
| working tree / linked worktree | pracovný strom / worktree | `[worktree]` = a linked `git worktree` tab |
| conflict | konflikt | |
| diff / hunk | diff (rozdiely in menu wording) / blok | |
| discard | zahodiť | as the pinned toolbar button; not "zrušiť" (= cancel) |
| submodule | submodul | |
| LFS / pointer | Git LFS / ukazovateľ LFS | |
| credential helper / manager | pomocný program pre prihlasovacie údaje / správca prihlasovacích údajov | as 458 |
| fast-forward | fast-forward | |
| amend | upraviť posledný commit (amend) | |
| force push (with lease) | force push (--force-with-lease) | "with lease" was rendered "with a time limit" |
| clone / shallow clone | klonovať, klon / plytký klon (shallow clone) | |
| bare repository | bare repozitár | not "holý" |
| init | inicializovať | IDS_M_INIT said "úložisko" |
| reference | referencia | not "odkaz" |
| parent / mainline | rodič / rodič hlavnej línie (mainline) | |
| commit-graph | súbor commit-graph | |
| committer | Committer | |

## Pins changed (they used a weak Git term)

IDS_B_BGSIGNIN, IDS_SI_F_BG ("Načítavanie na pozadí" -> "Fetch na pozadí"; "na %s" kept per 458),
IDS_G_O_AUTOCLOSE_HINT and IDS_PW_OUT_PUSHMAYBE ("vzdialený server" -> "vzdialený repozitár"),
IDS_Q_FORCEPUSH ("Vynútiť push" -> "Vykonať force push", as the new button),
IDS_L_PICKCHECKOUT ("značka" -> "tag"), IDS_G_PROTECTED and IDS_G_PUSHAFTER ("vynútené odoslanie" /
"Odoslať" -> force push / push; access keys C and K kept).

## Other fixes on the way (not only terms)

- Edit menu was left English "&Edit": now "&Úpravy" (as codeview; the pins already say "Úpravy > Späť");
  texts saying "Upraviť > Vrátiť späť" / "Edit > Undo" now say "Úpravy > Späť".
- "Detect Again" left English in IDS_E_NOGIT / IDS_E_GITOFFPATH -> "Znovu detekovať" (the button).
- IDS_E_STASHKEPT: the stash name is written by the code in English ("Tandem Commander: before ...",
  gcops.cpp:396) - the old text translated it ("pred ...").
- IDS_M_EXPLORER was Czech ("Průzkumníku"); IDS_W_RECENT had a typo (REPOZITÁRIE);
  IDS_OP_RENAMEBRANCH said "name" not "rename"; IDS_G_IDENTITY_NAME said "Názov" for a person's name;
  IDS_M_FIND / IDS_H_JUMPTO "Preskočiť" (= skip) -> "Prejsť na"; IDS_B_COMMITGRAPH ungrammatical;
  IDS_Q_ABORT "changes" -> conflict resolutions; IDS_PW_SILENT (%s is a duration); IDS_ST_NOLFS English;
  IDS_DF_STAGEHUNK / STAGELINES were nonsense ("Časť v štádiu").
- Access keys re-planned where the changed items meet:
  - Actions menu: c m v n e a z d b o u r p k i g s t (all distinct);
  - Resolve submenu: m i n r e o;
  - file-list context menu: no duplicates;
  - stash menu: u o d;
  - tab menu (new rows): doľava = d, doprava = a (n p k r t are taken);
  - Repository menu: Reset = a, Explorer = k (O was twice);
  - commit menu: Copy SHA = A (o was twice);
  - Options > Remotes: force push = f (p was twice);
  - stash dialog: untracked = n (z was twice);
  - branch dialog: name = z (v was twice).

## Unsure

- stage = "pripraviť" follows the human pins; many Slovak developers say "stagnúť / pridať do stage"
  informally. If the maintainer prefers "stage", the whole family (pins included) would have to change together.
- "pushnutý" / "commitnúť" / "rebasovať" are developer usage, not standard Slovak; they read naturally
  but are slightly informal.
- IDS_PLUGIN_DESCRIPTION keeps "staging a commitovanie" (unchanged).
- Menu access keys at odd places (Prieskumní&kovi, vyri&ešené, súbo&rov, dopr&ava) were chosen only to avoid
  duplicate keys.
- Remaining duplicates left as they were (not in changed rows): Repository menu Push &P vs Zobraziť v &paneli.
