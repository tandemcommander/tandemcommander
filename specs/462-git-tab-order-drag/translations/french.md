# Git Client - French review (462)

194 pins in french.pins.json: 192 changed rows plus the 2 new rows IDS_M_MOVETABLEFT / IDS_M_MOVETABRIGHT.
8 of them replace earlier hand pins (see "Hand pins changed"). Every pin was checked by script against
the English text: placeholders, `\n`, the shortcut after `\t`, one `&`, and the ellipsis. Builder:
fr_build.py (same folder).

## Glossary (formal "vous" register)

| Git term | French used | Notes |
|---|---|---|
| repository | dépôt | "référentiel" / "répositoire" removed everywhere |
| commit (noun) | commit (m.) | "validation" as a noun removed (Skip Commit, Commit %s, Select a commit...) |
| commit (verb) | valider; command name Commit | as Git's fr.po and VS Code; "non validées" = uncommitted |
| committer | Committer | was "Exécuteur" |
| push / pull / fetch | push / pull / Fetch (m.); "pousser" in plain sentences | "Push forcé" (not "poussée forcée"); "with lease" = force-with-lease (was "avec délai") |
| background fetch | récupération en arrière-plan | the term the module already used (457 S6) |
| merge | Merge (command, step title); fusion / fusionner in prose; commit de fusion; outil de fusion | |
| rebase | rebase (m.), rebaser | |
| cherry-pick / revert | cherry-pick, revert (m.) | Reverse Commit = "Revert du commit" (was "Annuler la validation", which reads as undo) |
| reset | Reset; modes Soft / Mixed / Keep / Hard kept in English | "réinitialisation complète" removed |
| stash | stash (m.), "mettre dans le stash", Pop du stash | "mettre en attente" / "réserve" / "mettre en cache" were wrong (they read as staging) |
| stage / unstage | indexer / désindexer; staged = indexé; staging area = index | as the existing hand pins (Fichiers indexés, Tout indexer) and VS Code |
| discard | abandonner | was "ignorer" / "supprimer" / "rejeter" (Ignore is a separate command) |
| abort / continue / skip | abandonner / poursuivre / passer | Abort was "annuler" (= Undo) |
| branch / tag | branche / tag (m.) | "balise" replaced by "tag" as in the hand pins (TAGS, Push du tag) |
| remote | dépôt distant | "serveur distant", "à distance", "distant" alone replaced |
| upstream | upstream (m.) | "en amont" / "amont" replaced |
| HEAD, detached | HEAD détachée sur %s | as Git's fr.po |
| checkout | Checkout (command, step title), "faire un checkout" | "extraire / Extracter / Tirer" removed |
| working tree / worktree | arbre de travail / worktree (linked worktree, config scope) | "arborescence de travail" replaced (hand pins already said "arbre de travail") |
| hook, diff, hunk | hook, diff, bloc | |
| submodule, clone, shallow clone, init | sous-module, cloner, clone superficiel, initialiser un dépôt | |
| fast-forward | Fast-forward (step title), "Avance rapide - fast-forward" (pinned mode label) | |
| amend | Modifier le dernier commit | kept |
| credential helper | assistant d'authentification | kept (457/458) |
| mainline parent | parent principal (mainline) | |
| LFS pattern | motif | the dialog said "Modèle", the menu "motif" |

## Access-key clashes fixed on the way (French menus and dialogs)

- Repository menu: s (remote status / Stash / Sign In) and p (Push / Settings). Now remote status is i, Sign In is o, Settings is d, Show in Panel is n.
- View menu: c (Actualiser / Journal des commandes). Command Log is now j.
- Actions menu and file context menu: l (Resolve / Copy Path), a (View / Show in Panel). New letters per item.
- Git LFS submenu: u (Track / Install for user), and Fetch and Pull had the same text.
- Options > Dépôts distants: e (quick sync / minutes). Pull dialog: d (Dépôt distant / Branche distante).
- History menu: m (Merge / Copy Message). Message is now a.
- **Clashes in the English source as well** (for the maintainer): Repository menu "Refresh Remote &Status" and "&Stash"; history menu "&Merge %s..." and "Copy &Message"; New Branch dialog "&Check out the new branch" and the "&Create Branch" button.

## Hand pins changed (only to make the terms consistent)

- IDS_DF_REFUSE_RENAME, IDS_DF_REFUSE_COMBINED (455: "mettre en attente"): now "indexer", as the Status page pins.
- IDS_PW_ST_LFSCHECKOUT (451), IDS_Q_REMOVE, IDS_Q_STOPTRACKING: "arborescence de travail" is now "arbre de travail".
- IDS_PW_OUT_PUSHMAYBE, IDS_G_PROTECTED: "serveur distant" is now "dépôt distant", and the quoted « push » / « force push » are now plain push / push forcé.
- IDS_E_PULLCHANGED: "L'amont" is now "L'upstream".

## Other meaning fixes (not Git terms)

- IDS_M_STAGEALLCOMMIT said "Tout valider et valider". IDS_M_STAGE / IDS_M_UNSTAGE said "add to / remove from the selection". IDS_BTN_STAGEANYWAY said "go to the next step anyway".
- IDS_DF_STAGEHUNK described a state instead of a command.
- IDS_G_CLONE_BRANCH said "Tirer" (= pull). IDS_Q_DETACH had the typo "Extracter".
- IDS_W_RECENT said "RÉPOSITOIRES". IDS_K_BOTHCHANGED started with a stray "ou".
- IDS_TR_INCOMPLETE was inverted. IDS_SI_E_NOASKPASS said "missing from the plugin" instead of next to it.
- IDS_G_O_HISTORYCAPHINT named a button "Charger plus" that does not exist; the button is "Charger la suite".
- IDS_E_STASHKEPT: the stash name is created in English ("Tandem Commander: before ..."), so it now appears verbatim.
- IDS_Q_MERGE, IDS_Q_DROPSTASH, IDS_DF_RENAMED, IDS_L_MIXED, IDS_L_HARD had stray quotes.

## Unsure rows

- IDS_M_STASHPOP "&Pop du stash": developers know the term. A longer alternative is "Appliquer et supprimer le stash".
- IDS_D_COMMITTER "Committer :": TortoiseGit uses "Validateur". Developers say committer.
- IDS_OP_DISCARD "Abandonner les modifications": it is an operation name, used in "Annuler %s", and is kept distinct from IDS_OP_ABORT "Abandonner".
- IDS_B_MERGE and the prose keep "fusion" (also natural). Command names and step titles say Merge.
- IDS_G_O_QUICKSYNC: reworded and given the access key d (the old key e clashed with the minutes field).
- Not changed (acceptable): "Téléverser / Téléchargement" in the LFS and upload steps, "Libellés" (IDS_D_REFS), "Ordre des ancêtres".
