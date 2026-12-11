# Git Client - Czech terminology review (462)

## Glossary (term -> Czech rendering)

| Git term | Czech |
|---|---|
| repository | repozitář |
| commit (noun) | commit (pl. commity); adjectives *necommitnuté*, *commitovaný* |
| commit (verb) | provést commit / zahrnout do commitu; commit message = zpráva commitu |
| push / pull / fetch | push / pull / fetch (masculine: "push byl odmítnut", "fetch na pozadí"); verb form "provést push/pull", "spusťte Fetch" |
| background fetch | fetch na pozadí (was "načítání/stahování na pozadí") |
| force push (with lease) | force push (--force-with-lease) (was "vynucené odeslání (s časovým omezením)" - a lease is not a time limit) |
| merge | merge (step titles, phases, operation in progress); verb *sloučit* in questions; merge commit = merge commit; merge tool = nástroj pro slučování (kept, 458) |
| rebase | rebase ("provést rebase X na Y") |
| cherry-pick | cherry-pick (was "výběr změn") |
| revert | revert ("Revert commitu", "Probíhá revert") |
| reset (soft/mixed/keep/hard) | reset; mode names Soft / Mixed / Keep / Hard left English |
| stash | stash (gen. stashe, loc. stashi, pl. stashe); "uložit do stashe", "použít stash", pop = "použít a odebrat stash" |
| branch | větev; local branch = lokální větev (unified from místní/lokální) |
| tag | tag (pl. tagy, annotated tag = anotovaný tag) - was "značka/štítek" in machine rows, sidebar already "TAGY" |
| remote | vzdálený repozitář (was "vzdálený server" / "Vzdálená:"); a server's message stays "vzdálený server" |
| upstream | upstream |
| HEAD / detached HEAD | HEAD / odpojený HEAD (masculine; was "oddělený", "odpojen v") |
| hook | hook (hooky, hooků) - "háček/háčků" removed |
| staging area / index | index (where named as such); staged / unstaged = připravené / nepřipravené změny |
| stage / unstage | připravit / zrušit přípravu (as the existing hand pins and the Visual Studio Czech UI) - replaced "přidat do stage", "do fronty", "do stagingu", "přípravná fáze", "zařadit" |
| discard | zahodit (as the toolbar pin; was "zrušit") |
| hunk | blok |
| checkout / switch | checkout ("provést checkout", "větev pro checkout"); fixes "Odebrat %s?" and "Ode&brat větev" (= remove) |
| working tree / worktree | pracovní strom |
| conflict | konflikt |
| diff | diff (noun, "okno diffu"); "Zobrazit rozdíly" for the menu action |
| submodule | submodul |
| LFS | Git LFS; LFS menu items "Fetch / Pull / Checkout obsahu/souborů LFS" (Fetch and Pull were both "Načíst obsah LFS"; Checkout was "Odebrání souborů") |
| credential helper | pomocný program pro přihlašovací údaje (kept, 457/458) |
| credential manager | správce přihlašovacích údajů / Git Credential Manager |
| fast-forward | fast-forward |
| amend | amend / upravit poslední commit |
| committer | Committer |
| mainline parent | rodič z hlavní linie (mainline) |
| clone / shallow clone | klonovat, Clone (pinned menu/button) / mělký klon |
| init | inicializovat |
| tab (window tab) | karta (was "záložky" in one option) |
| Edit menu | Úpravy (the menu was "Upravit" while every Undo hint says "Úpravy > Zpět") |

## Count

176 entries in czech.pins.json = 174 changed existing rows + the 2 new rows
(IDS_M_MOVETABLEFT, IDS_M_MOVETABRIGHT). 10 of the changed rows were existing
hand pins: IDS_B_BGSIGNIN, IDS_SI_F_BG (background fetch), IDS_PW_OUT_PUSHMAYBE
(push, not "Odeslání"; remote repository), IDS_L_PICKCHECKOUT (tag),
IDS_M_CHECKOUTREMOTE, IDS_C_CHECKOUTREMOTE, IDS_G_PULL_STASH (lokální),
IDS_L_PULLMODE_MERGE (merge commit), IDS_G_PUSHAFTER (push; access key O kept),
IDS_G_PROTECTED (force push, remote repository).

All 176 were checked by a script: placeholders the same and in the same order, the
text after \t byte-identical, \n count the same, exactly one & where the English
has one, "..." kept.

## Access keys (checked against the menus and dialogs in the source)

- Tab context menu (new rows): Obnovit O, panelu P, Průz**k**umníku k, Te**r**minál r, do**l**eva l, dopr**a**va a, Zavří**t** kartu t.
- Actions menu re-keyed for the new stage words: Commit C, co**m**mit m, **v**ybrané v, vybra**n**ých n, **P**řipravit vše P, všec**h** h, **Z**ahodit Z, O**d**stranit d, Zo**b**razit b, Z**o**brazit o, **U**pravit U, V**y**řešit y, Po**k**račovat k, Př**e**skočit e, oper**a**ci a, **I**gnorovat I, **s**ledování s, Kopí**r**ovat r. In the file context menu Resolve-with-File-Comparator moved to **n** (it would have shared v with Stage).
- Also fixed collisions on the way: Repository menu Explorer (O with Refresh Remote Status), Options/General Reopen tabs (Z with the auto-close option), Options/Remotes Allow force push (P with Pull/push/fetch), Branch dialog button (V with Branch name), Edit menu bar key (Úprav**y**).

## Unsure / left for the maintainer

- IDS_DF_UNIFIED stays "Unified" (no settled Czech word; "Vedle sebe" next to it is Czech).
- IDS_D_REFS "Štítky:" kept: it labels the refs (branches and tags) of a commit, not tags alone.
- IDS_SB_STASHES "STASHES" (pin) kept English; texts point to "části Stashes v postranním panelu".
- "připravit / zrušit přípravu" for stage/unstage follows the existing hand pins; if the maintainer prefers the spoken "stage/unstage", it changes ~30 rows consistently.
- IDS_G_O_AUTOCLOSE_HINT (pin) keeps "zprávě ze vzdáleného serveru" - the remote's message comes from the server; IDS_PW_MESSAGE was aligned to it ("Vzdálený server nebo hook").
- Pre-existing access-key collisions not touched: Repository menu "Zobrazit v &panelu" vs "&Push"; file context "&Použít jejich" vs "Zobrazit v &panelu"; Options/General "&Naposledy použité" vs the button "Z&novu detekovat" (English has similar ones).
- IDS_E_STASHKEPT now quotes the stash name as Git stores it ("Tandem Commander: before ..." is written in English by gcops.cpp), the old text translated it.
- IDS_E_PUSHREFUSED had a stray closing quote ("%s.“") - removed.
