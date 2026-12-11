# German (de) – Git Client terminology review (462)

Changed rows: **159** in `german.pins.json` (including the 2 new rows IDS_M_MOVETABLEFT / IDS_M_MOVETABRIGHT).
Checked by `make_de.py`: placeholders, `\t` + shortcut byte-identical, one `&` where English has one, `...` kept (no `…`), valid JSON.

## Glossary (formal "Sie")

| Git term | German in the module |
|---|---|
| repository | Repository, pl. Repositorys (as the existing pins) |
| commit (noun / verb) | der Commit, pl. Commits / committen, committet (not "festschreiben") |
| commit message | Commit-Nachricht; filter/field "Nachricht" (not "Meldung"; "Meldung" stays for hook/remote messages) |
| push | der Push / pushen, gepusht; Force-Push (not "übertragen") |
| pull | der Pull / "einen Pull ausführen", pullen (LFS menu) |
| fetch | der Fetch / "einen Fetch ausführen", fetchen; Hintergrund-Fetch (457 pin) |
| merge | der Merge / mergen, gemergt; Merge-Commit, Merge-Tool (not "zusammenführen") |
| rebase | der Rebase / "Rebase ausführen", rebasen (not "umbasieren") |
| cherry-pick | Cherry-Pick |
| revert | der Revert (not "Rollback" / "Rückgängigmachung") |
| reset | Reset (Soft / Mixed / Keep / Hard keep Git's names); menu "Aktuellen Branch zurücksetzen" |
| stash | der Stash, pl. Stashes; verb "zwischenspeichern" (as the pinned IDS_G_PULL_STASH) |
| branch | der Branch, pl. Branches (as the pinned toolbar, sidebar, 451 rows; "Zweig" removed everywhere) |
| tag | das Tag; annotiertes Tag |
| remote | Remote-Repository (sign-in / options, as pinned); "das/der Remote" in push/fetch sentences as pin IDS_PW_OUT_PUSHMAYBE; Remote-Branch |
| upstream | der Upstream; "Upstream setzen" |
| HEAD / detached HEAD | HEAD / "losgelöst" (as pinned IDS_ST_DETACHED, Git's own de.po), with "(detached HEAD)" in the two explanatory texts |
| hook | Hook (461) |
| staging area / index | Staging-Bereich (455) / Index |
| stage / unstage | vormerken / Vormerkung aufheben (the pinned IDS_S_STAGE* family, Git's own de.po) |
| staged / unstaged | vorgemerkt / nicht vorgemerkt |
| checkout | Checkout / auschecken |
| working tree | Arbeitsverzeichnis (not "Arbeitsbaum", not "Arbeitsbereich") |
| conflict / resolve | Konflikt / Konflikte lösen; "mine / theirs" = "Meine Version" / "Version der Gegenseite" (as pinned IDS_Q_USE*) |
| diff / hunk | Diff / Hunk |
| submodule | Submodul |
| LFS | Git LFS; LFS-Inhalte |
| credential helper | Anmeldehelfer (457/458) |
| fast-forward | Fast-Forward |
| amend | "letzten Commit ändern" (Amend) |
| clone / init | Clone, klonen / Initialisieren; Shallow Clone |
| parent / mainline | Eltern-Commit / Mainline |
| commit graph | Commit-Graph |
| tab | Registerkarte (459) |

(blame, squash do not occur in the module.)

## Main groups of changes

- "Zweig" -> "Branch" in ~50 rows (menus, dialogs, questions, errors).
- Staging made consistent with the pins: "in den Arbeitsbereich aufnehmen" (= the working tree - wrong), "Alle einchecken" (= commit - wrong), "Vorbereiten", "Unstage", "Staging-Liste", "bereitstellen" -> vormerken.
- "festschreiben" / "übertragen" / "abrufen" / "ziehen ... ab" for commit / push / fetch / pull replaced.
- Wrong meanings fixed: "Stash auschecken" (Pop), "Die in den Stash gespeicherten Änderungen" (= staged changes), "Rollback" (revert), "Use Theirs" left in English with quotes, "„Die von ihnen verwenden“", "Sollen Sie ... löschen?" (wrong register, 3 rows), "Remote-Zweig hat den Push abgelehnt" (+ stray quote), "Rufen Sie ... ab (öffnen Sie die Repositorys)", "Hauptzweiglinie", "Erstellungsdatum" (author date), "Neuer Reiter".
- Stray „ “ quotes removed (IDS_L_MIXED, IDS_L_HARD, IDS_TR_FSMONITOR, IDS_TR_HOOKSPATH); Unicode "…" -> "..." where English has "..." (IDS_M_RESET, IDS_M_LFS_UNTRACK, IDS_M_LFS_PRUNE, IDS_M_LFS_INSTALLUSER, IDS_M_REPOSETTINGS, IDS_M_DISCARD, IDS_M_STASHDROP, IDS_M_CHECKOUTREMOTE, IDS_PW_PH_MERGING).
- Imperative checkbox labels made nominal (IDS_G_O_RULER, IDS_G_O_SNAPKEEP, IDS_G_FETCH_PRUNE, IDS_G_O_BGFETCH).

## Access keys

- New tab items: tab menu Refresh k, Show in Panel I, Explorer x, Terminal r, Close Tab t -> Move Left **l**, Move Right **e**.
- Repository menu: Reset "A" collided with Sign In "&Anmelden" -> Reset **z**; Branch **B**.
- Actions menu: StageAllCommit **m**, Stage **s**, Unstage **u**, Stage All **l**, Unstage All **h** (was "d" twice), Stop Tracking **b** (was "V" = Discard).
- History context menu: Revert "r" collided with Reset "R" -> **v** (as English).
- LFS submenu: Fetch and Pull read the same ("LFS-Inhalte abrufen") -> fetchen **e** / pullen **p** (f is Install for Repository).
- Stash context menu: Apply h, Pop **s**, Delete l.
- Pull dialog: Remote-Bra**n**ch (B is the pinned rebase key "re&basen"); Push dialog: Tags **A**; Stash dialog: Message **N**, keep staged **b** (was "v" = untracked); Options Diff page: Kontextzeilen **K** (was "l" vs "&Leerzeichen"); Options Remotes page: prune **v** (was "r"; Fetch dialog has "&Remote"), background fetch **H**.
- Pinned Repository Settings keys kept (a, C, G).
- Pre-existing clashes not touched: Repository menu "Remote-&Status" / "&Stash" (also in English); file context menu "Im Merge-&Tool" / "Un&terschiede anzeigen" (English: Use &Theirs / Merge &Tool); Actions "&Entfernen" / "B&earbeiten" and "&Konflikte lösen" / "Pfad &kopieren".

## Pins overridden (hand pins with a poor Git term)

- IDS_G_PUSHAFTER "Nach jedem Commit übertragen" -> "Nach jedem &Commit pushen" (the pin dropped "push"; IDS_S_PUSHAFTER pin says "pushen").
- IDS_G_PROTECTED "Geschützte Zweige (kein „force push“ ...)" -> "&Geschützte Branches (kein Force-Push, kein Löschen auf dem Remote):".
- IDS_L_PULLMODE_ASK and IDS_G_REMOTES_QREMOVE: "Zweige" -> "Branches" only (keys kept).

## Unsure rows (maintainer's call)

- Stage = "vormerken" kept (pins, Git's own de.po). Visual Studio / VS Code German use "bereitstellen"; developers say "stagen". The pinned IDS_Q_UNDO ("bereitgestellten Änderungen") and IDS_DF_REFUSE_* ("in den Staging-Bereich verschieben") were left as pinned - slightly different wording from "vorgemerkt".
- IDS_M_REVERT "Re&vert des Commits..." (pattern of the pinned "&Reset von %s ..."); alternative "Commit re&verten...".
- IDS_M_STASHPOP "Stash anwenden und lö&schen" (developers say "Stash poppen").
- IDS_L_MAINLINE "Eltern-Commit der &Mainline:" and IDS_Q_REVERTMERGE wording.
- IDS_G_PULL_BRANCH "Remote-Bra&nch:" - the access key in the middle of the word is a little odd, but B and R are taken.
- IDS_DF_UNIFIED left "Unified" (unified diff); IDS_DF_SIDEBYSIDE -> "Nebeneinander".
- IDS_L_STASHMSG "In Arbeit an %s" left (Git's de.po writes "WIP auf %s").
- IDS_W_RECENT "ZULETZT VERWENDETE REPOSITORYS" is longer than before - check the start panel's width.
