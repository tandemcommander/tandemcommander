# Spanish (es) - Git Client terminology review (462)

187 rows pinned in spanish.pins.json (185 changed rows + the 2 new IDS_M_MOVETABLEFT / IDS_M_MOVETABRIGHT).
Of these, 6 change an existing hand pin (see "Changed pins"). Every row passed a mechanical check: same
placeholders in the same order, the same number of \n, the \t suffix unchanged, one & where English has one,
"..." kept.

## Glossary (formal "usted"; button and menu labels in the infinitive)

| Git term | Spanish in this module |
|---|---|
| repository | repositorio |
| commit (noun) | commit (m.), pl. commits - it replaces the machine "confirmación" everywhere (the hand pins already said "commit") |
| commit (verb) | hacer commit (de); "Creando el commit..." (pin) |
| uncommitted | sin confirmar / no confirmados (both kept, both are natural) |
| push / pull / fetch | push / pull / fetch; "hacer push/pull/fetch"; pulled = "traído" |
| background fetch | descarga en segundo plano (457 pin, kept) |
| merge | merge in commands, titles and steps ("Merge de %s en %s"); "fusionar" stays in plain prose (pin 2107); merge commit = commit de merge; merge tool = herramienta de fusión |
| rebase | rebase, "hacer rebase de X sobre Y" (no "rebasar") |
| cherry-pick / revert | cherry-pick / revert (noun), "revertir" (verb) |
| reset | reset, "hacer reset"; the modes Soft / Mixed / Keep / Hard stay English |
| stash | stash (m.), "guardar en el stash", "Pop del stash", the Stashes section |
| branch / remote branch | rama / rama remota |
| tag | tag (m.), "tag anotado" - as the hand pins (toolbar, menu, sidebar, context menu); "Etiquetas:" is left only for the commit-details "Labels:" |
| remote | remoto (m.) / repositorio remoto - never "servidor remoto" |
| upstream | upstream (m.) |
| HEAD / detached HEAD | HEAD / HEAD desacoplado |
| hook | hook (m.) - "gancho" removed |
| staging / index | preparación; índice |
| stage / unstage | preparar / quitar de preparados (as the hand pins on the File Status page) |
| staged / unstaged | preparados / no preparados |
| checkout / switch | checkout, "hacer checkout de"; "Cambiar a la nueva rama" left as is (switch) |
| working tree / worktree | árbol de trabajo; a linked worktree = "[worktree]" |
| conflict / mine / theirs | conflicto; "mi versión" / "la versión de la otra parte" (as the hand pins IDS_Q_USEMINE / USETHEIRS) |
| diff / hunk | diff (in prose) and "diferencias" (labels); fragmento |
| tracked / untracked / stop tracking | con seguimiento / sin seguimiento / dejar de seguir |
| submodule / LFS | submódulo / Git LFS |
| credential helper | asistente de credenciales (457/458); credential manager = gestor de credenciales |
| fast-forward | fast-forward (step title), "avance rápido" kept in the pinned pull-mode label |
| amend | modificar (amend) |
| force push (with lease) | push forzado (with lease) |
| clone / shallow clone / bare | clonar / clon superficial (shallow) / repositorio bare |
| init | inicializar |
| mainline parent | padre principal (mainline) |
| commit-graph | archivo commit-graph |

## What was fixed (main groups)

- Wrong meanings: "gancho" (hook), "selección selectiva" (cherry-pick), "repositorio vacío" (bare), "Utilizar los suyos"
  / "Usar el suyo" (under the "usted" form this says "use yours" - the meaning of theirs was reversed), "Guardar en el
  caché" (stash), "Publicar de todos modos" (stage), "Bloque en la lista de trabajo" / "Líneas preparadas" (the stage
  commands), "Desactivar" (unstage op), "con plazo de validez" (with lease), "Confirmar %s" (diff title, read as an
  order), "Cambios en la forma..." (a noun, but it is "changes how" Git connects), "No hay salida de Git para %s"
  (%s is a time), "de los que indica la comprobación" (reads), "&Inicializando el repositorio..." (gerund in a menu),
  a "¿" left without its "?" in the checkbox IDS_Q_DELETEREMOTETAG, the English stash name "Tandem Commander: before ..."
  had been translated (the user could not find the stash).
- Staging: "incluir en la pila", "desmarcar", "incorporar" replaced by preparar / quitar de preparados.
- Step titles in the form of the module's other steps: Fetch desde / Merge de / Fast-forward de / Push de.
- Ancillary consistency: plugin name capitalised ("Cliente de Git": it is the window title), "Git Client" left in
  English in two places, the remote never called a server.

## Access keys (checked against the menus and dialogs in the source)

- Tab context menu: Mover pestaña a la &izquierda / &derecha - i, d free (Actualiza&r, &Mostrar, E&xplorador,
  Te&rminal, Cerrar pes&taña).
- Actions menu: &Commit, Preparar todo y hacer co&mmit, &Preparar selección, &Quitar selección de preparados,
  Prep&arar todo, Quitar &todo de preparados, Omitir commi&t, Dejar de se&guir, Copiar r&uta (was C&opiar, clashing
  with M&ostrar diferencias). Clashes that existed before and are untouched: &Eliminar / &Editar, C&ontinuar...
- Resolve submenu: Usa&r mi versión, Usar la versión de la o&tra parte; buttons Usa&r mi versión / ... la &otra parte.
- Repository menu: Reset de la rama &actual (a free). LFS submenu: &Fetch del contenido LFS, Pull de&l contenido LFS,
  &Checkout de archivos LFS, Dejar de seg&uir patrón (the u clash with "Instalar ... para este &usuario" is in English too).
- Options > Remotes: &sin (quick sync), push &forzado, a&biertos, &cada; Commit page: antes &de; Advanced: &al menos.
- Push dialog: Ra&ma local, &Remoto, &Nombre, &los tags, remo&ta, &forzado, &Push. Fetch: &todos los tags.
  Tag dialog: Nombre del &tag, (&opcional), Hacer &push, &Crear tag. Clone: Hacer checkout de la &rama, Clon superficia&l.
  Pull / Repository Settings (457 keys kept): &Merge, R&ebase, Pregunt&ar, rec&hazar, &Guardar, commi&t... -> "cada &commit".

## Changed pins (they used a weak Git term)

- IDS_L_PULLMODE_MERGE ("Fusionar – merge ... confirmación de fusión") -> "&Merge (crear un commit de merge cuando sea necesario)".
- IDS_L_PULLMODE_REBASE ("Rebasar mis confirmaciones") -> "R&ebase de mis commits sobre los remotos" (key e kept).
- IDS_G_PUSHAFTER ("Enviar después de cada confirmación") -> "Hacer push después de cada &commit" (key c kept).
- IDS_E_PULLBRANCHMOVED / IDS_E_PULLCHANGED: "no se ha descargado nada" -> "no se ha traído nada" (a pull is not
  only a download; 451 rejected "download" for pull).
- IDS_PW_OUT_PUSHMAYBE: "servidor remoto" -> "repositorio remoto", the quotes around push removed.

## Unsure rows - for the maintainer

- Stage = "preparar" was kept because the hand pins use it. Spanish developers also say "añadir al stage" / "pasar a
  staging"; VS Code and Visual Studio say "almacenar provisionalmente". Switching would touch ~30 rows.
- Tag = "tag" (hand pins) instead of "etiqueta" (the machine rows). Both are used; "tag" was chosen for consistency
  with the toolbar, the menus and the sidebar.
- Clone stays "&Clone..." / "Clone" in the pinned menu items and op names; "Clonar" would be more natural in a menu.
- "Fusionando..." became "Haciendo merge..."; "Abort" stays "Cancelar" in the bar and menu (IDS_OP_ABORT still
  says "Abortar"; IDS_Q_ABORT now says "cancelar" to match the bar button).
- IDS_PW_SW_DONE "hecho", IDS_H_ANCESTORORDER "Orden de antepasados", IDS_W_INITSUB* "controlar los archivos"
  were left as they are (acceptable; "versionar" would be an alternative).
- IDS_SI_E_NOANSWER now names the Git Client as what stopped Git ("y el cliente de Git lo ha detenido"), to avoid
  the reflexive "se detuvo" (which reads as "it stopped by itself").
