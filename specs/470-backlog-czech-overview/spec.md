# Feature Specification: A plain-language overview of backlog items on demand

**Feature Branch**: `470-backlog-czech-overview`  
**Created**: 2026-12-13  
**Status**: Draft  
**Input**: User description: "Nyní potřebuji udělat zásadní změnu v backlogu - potřebuji, abys všechny záznamy a celý backlog přepsal do češtiny a to včetně diakritiky. Názvy výčtů, typů, atd. zůstanou anglické a zpětně kompatibilní, ale popisy a backlog bude v češtině. V BACKLOG.md souboru bude na začátku navíc navigace na jednotlivé sekce Next, Inbox, atd... pro rychlé klikání. Dále zásadní bod - do každého záznamu v backlogu do detailního popisu v desc.md přidáš na začátek novou kapitolu Overview - manažerské shrnutí problému, které bude popsané tak, aby jej mohl přečíst i "laik" - takový obecný úvodní přehled."

**Amendments by the maintainer (2026-12-13, same session), in order** - the last one decides:

1. The work concerns only the items still waiting to be implemented.
2. All clarifying questions are left to the mandatory `/speckit-clarify` phase.
3. Nothing is translated; everything stays English (one project vocabulary for code,
   specifications and runs; no risk of a translation shifting the meaning of binding
   decisions).
4. **No stored section either**: "šlo mi v podstatě o to, abych mohl lépe učíst ty položky
   v backlogu, protože jsou psané moc technicky a chybí jim tento manažerský přehled. ...
   manažerský přehled přidáme, ale ne jako kapitolu, ale jako novou funkci skillu
   tandem-backlog, třeba parametr overview + položka. To bude v podstatě nejjednodušší a
   přitom nejefektivnější řešení - a to, jestli bude tento přehled vygenerován v češtině
   nebo anglicky, je už pouze runtime operace."

## Context

The backlog (`backlog/BACKLOG.md` and one folder per item in `backlog/items/`) is the
maintainer's planning instrument (feature 242). Its 389 items (322 active: *Next* 129,
*Person steps* 101, *Inbox* 70, *Decisions for the maintainer* 22; plus *Parked* 51 and
*Rejected* 16) are written as technical work orders for agents: `file:line` evidence,
function names, probe rows, feature numbers. The maintainer finds them hard to read quickly
and misses a management-level summary: what the item is about, why it matters, what it
brings.

The answer is a new **read-only operation of the `/tandem-backlog` skill**: on request it
reads one or more items and explains them in plain language, in Czech unless another
language is asked for. Nothing is stored in the backlog, so the items, their format, the app
and the autonomous runs stay exactly as they are, and the summary is always generated from
the item's current content. Separately, `BACKLOG.md` gains a navigation line to its sections,
written by the backlog tool (Clarifications 2026-12-13).

## Clarifications

### Session 2026-12-13

- Q: Does this feature keep the navigation line at the top of `BACKLOG.md` (links to the sections with item counts), or drop it with the rest of the original request? → A: Keep it in feature 470: the backlog tool generates the navigation line with counts and the consistency check guards it.
- Q: How many items may one overview request cover before the skill stops and offers the rest? → A: No limit - the usual request is one specific item; a request for several items covers all of them; on request the overview can be written into a file.
- Q: In which language is the overview written when the request contains no prose to tell the language from (e.g. only `/tandem-backlog overview bzip2`)? → A: Czech by default; English only when explicitly asked for.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Understand one item in plain words (Priority: P1)

The maintainer asks the skill for an overview of one item, naming it by its slug or by part
of its title, and gets a short explanation that a person without technical knowledge can
follow: what is wrong or missing, whom it affects, why it matters, what changes when it is
done - plus a few facts in everyday words (how serious, how big, where it stands in the
backlog, what it waits for and what waits for it).

**Why this priority**: It is the core need: technical items become understandable without
reading their technical body.

**Independent Test**: Ask for an overview of items of every type (bug, feature,
improvement, tech-debt, decision, person-step); each answer is understandable to a
non-technical reader and matches the item's content; `git status` shows no change.

**Acceptance Scenarios**:

1. **Given** an item named by its slug, **When** the maintainer asks for its overview,
   **Then** the skill answers with a plain-language summary of 2 to 6 sentences and the
   item's key facts in everyday words.
2. **Given** an item named by part of its title that matches several items, **When** the
   maintainer asks, **Then** the skill asks which one is meant (as it does for its other
   operations) instead of guessing.
3. **Given** a `decision` item, **When** its overview is requested, **Then** it says what has
   to be decided, what the options mean in practice and what waits on the answer.
4. **Given** a `person-step` item, **When** its overview is requested, **Then** it says what a
   person has to check or do and why a machine cannot do it.
5. **Given** any overview, **When** it is read, **Then** it contains no file paths,
   `file:line` references, code identifiers, commit hashes or unexplained abbreviations,
   and says nothing the item does not support.

---

### User Story 2 - Skim a whole section or a filtered set (Priority: P1)

The maintainer asks for an overview of a section (for example the *Inbox*) or of a filtered
set (an area, a type, a minimum severity), and gets a table in backlog order with one or two
plain sentences per item, so that a whole group can be understood and triaged in one read.

**Why this priority**: Triage works on groups, not single items; reading 70 Inbox items one
by one is exactly what the maintainer wants to avoid.

**Independent Test**: Ask for the overview of the *Inbox*, of one area and of a severity
threshold; each answer lists exactly the items the same filter of the skill's `list`
operation lists, in the same order, each with a plain summary.

**Acceptance Scenarios**:

1. **Given** a section name, **When** the maintainer asks for its overview, **Then** every item
   of that section appears once, in backlog order, with a one- or two-sentence plain summary
   and its severity.
2. **Given** a filter that the skill's `list` operation understands (area, type, status,
   who, minimum severity, section), **When** it is used with the overview, **Then** the same
   items are covered.
3. **Given** a request that covers many items, **When** the overview is produced, **Then**
   every requested item is covered (no limit) and the answer ends with the number of items
   covered.
4. **Given** a request that asks for the overview to be written into a file, **When** it is
   produced, **Then** the same content is written into that one file outside `backlog/`, the
   answer gives the file's full path, and nothing in the backlog changes.

---

### User Story 3 - Get the overview in the language I ask in (Priority: P2)

The maintainer gets the overview in Czech by default - also for a bare command without any
prose - and in English only when they ask for English explicitly. The backlog itself stays
English.

**Why this priority**: The maintainer reads most comfortably in Czech, but the choice is a
run-time matter, not a property of the data.

**Independent Test**: Ask for the same item's overview as a bare command, as a Czech
sentence, as an English sentence and with an explicit request for English; the first three
answers are Czech, the last one English.

**Acceptance Scenarios**:

1. **Given** a bare command or a request without an explicit language, **When** the overview
   is produced, **Then** it is in Czech with correct diacritics.
2. **Given** an explicit request for English (or another language), **When** the overview is
   produced, **Then** it is in that language.
3. **Given** any overview, **When** it names product features, **Then** it uses the names users
   know (Git Client, FTP, ZIP, PictView) and keeps quoted program texts recognisable.

---

### User Story 4 - Jump to a section of BACKLOG.md with one click (Priority: P2)

At the top of `BACKLOG.md` the maintainer sees a navigation line with a link to each section
(In progress, Next, Decisions for the maintainer, Person steps, Inbox, Parked, Rejected,
Legend), each section followed by the number of items it holds; clicking a link jumps to that
section on GitHub and in an editor's Markdown preview.

**Why this priority**: A convenience that saves scrolling through a long file; it changes no
item.

**Independent Test**: Open `BACKLOG.md` on GitHub and in a Markdown preview and click each
link; each lands on its section and the counts match the tables. Add, move and remove an
item with the backlog tool; the counts follow.

**Acceptance Scenarios**:

1. **Given** `BACKLOG.md`, **When** it is opened, **Then** a navigation line precedes the first
   section and links every section in the file's order, with item counts (Legend without a
   count).
2. **Given** an item is added, moved or removed with the backlog tool, **When** the tool
   rewrites `BACKLOG.md`, **Then** the navigation line is kept and its counts are updated.
3. **Given** the navigation line was damaged or removed by hand, **When** the consistency
   check runs, **Then** it reports it, and the tool's resynchronisation restores it.

---

### Edge Cases

- The navigation must work although some section names contain spaces (*Decisions for the
  maintainer*, *Person steps*, *In progress*), and the backlog app, which reads
  `BACKLOG.md`, must keep working with the new line.
- An item whose body still contains the tool's placeholder `(to be written)`: the overview
  says that the item is not fully described yet and summarises only what is known.
- An item with the maintainer's binding *Decisions*: the overview may mention them in plain
  words but must not restate them in a way that changes their meaning; when in doubt it says
  "the maintainer has decided how this is to be done" and leaves the details to the item.
- An item that is blocked, parked or rejected: the overview says so and gives the recorded
  reason in plain words.
- An item that depends on other items or that other items depend on: the overview names them
  by their titles in plain words, not by slugs only.
- A name that matches no item: the skill says so and does not guess (as for its other
  operations).
- A request made while an autonomous run holds the backlog: the overview still works, because
  it only reads.
- The overview is called by an agent (agent mode): allowed, as for the other read-only
  operations.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The `/tandem-backlog` skill MUST offer a new operation, *overview*, recognised by
  the word `overview` and its Czech synonyms (for example "přehled", "shrnutí", "vysvětli",
  "manažerský přehled"), alongside its existing operations.
- **FR-002**: The operation MUST accept: one item (slug or part of its title), several items,
  a section name, and the filters of the skill's `list` operation (section, area, type,
  status, who, minimum severity).
- **FR-003**: The operation MUST only read the backlog: it MUST NOT change any file, item,
  log or the overview `BACKLOG.md`, and MUST therefore be allowed in agent mode and while a
  run or the loop holds the backlog. The only file it may write is the output file of
  FR-008a, and only when the request asks for one.
- **FR-004**: For one item the answer MUST give a plain-language summary of 2 to 6 sentences
  (what is wrong or missing, whom it affects, why it matters, what changes when it is done;
  for a decision what must be decided and what waits on it; for a person step what a person
  must do and why it needs a person) and the key facts in everyday words: how serious, how
  big, its section and position, whether it is blocked, parked or rejected and why, what it
  waits for and what waits for it.
- **FR-005**: For several items the answer MUST be a table in backlog order with, per item,
  its title, severity and a plain summary of one or two sentences, followed by the number of
  items covered.
- **FR-006**: Every overview MUST NOT contain file paths, `file:line` references, code
  identifiers, commit hashes or unexplained abbreviations, and MUST NOT state anything the
  item does not support (it summarises; it adds no facts, opinions or decisions).
- **FR-007**: The overview MUST be in Czech with correct diacritics by default, including
  when the request is a bare command without prose; it MUST be in English (or another
  language) only when the request explicitly asks for that language.
- **FR-008**: The usual request names one specific item. A request for several items, a
  section or a filter MUST cover every requested item, with no limit, and the answer MUST end
  with the number of items covered.
- **FR-008a**: When the request asks for the overview to be written into a file, the skill
  MUST write the same content (one file per request, Markdown) to the path the request names,
  or, when none is named, to a new file in the session's temporary folder; it MUST NOT write
  under `backlog/` or anywhere it would be committed by default, MUST NOT overwrite an
  existing file without the request saying so, and MUST report the file's full path.
- **FR-009**: The overview MUST be based on the whole current item (header and all body
  sections), read at the time of the request; it MUST NOT be stored in the backlog (only, on
  request, in the output file of FR-008a).
- **FR-010**: Ambiguous or unknown item names MUST be handled as the skill's other
  operations handle them (one question with the candidates in maintainer mode; a report
  without guessing in agent mode).
- **FR-011**: Nothing else changes: the item format, the items, the backlog app, the other
  operations of the skill and the `/tandem-backlog-implement` skill stay as they are; the
  backlog tool changes only for the navigation line (FR-012 to FR-014).

**Navigation in BACKLOG.md**

- **FR-012**: `BACKLOG.md` MUST carry, after the title and the rules paragraph and before the
  first section, one navigation line linking each section in file order (In progress, Next,
  Decisions for the maintainer, Person steps, Inbox, Parked, Rejected, Legend), each section
  followed by the number of items in it (Legend without a count). The links MUST work in
  GitHub's rendering and in a standard Markdown preview.
- **FR-013**: The backlog tool MUST write the navigation line and keep its counts current on
  every change it makes to `BACKLOG.md`; its resynchronisation MUST restore a missing or
  stale line.
- **FR-014**: The consistency check MUST report a missing, malformed or stale navigation
  line; the overview-file format contract MUST describe the line; the backlog app MUST keep
  reading `BACKLOG.md` correctly with it.

### Key Entities

- **Item**: one unit of planned work (`backlog/items/<slug>/desc.md`), unchanged; the source of
  every overview.
- **Overview (answer)**: a plain-language explanation of one item, or a table of short
  explanations of several items, generated on request in the requested language; never
  stored in the backlog, optionally written into an output file the request asks for.
- **Selection**: what the request covers - one item, several items, a section or a filtered
  set - resolved the same way as the skill's `list` and `show` operations resolve names and
  filters.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: A non-technical reader, given the overviews of 10 random items, can say for at
  least 9 of them what the problem or goal is and why it matters, without asking.
- **SC-002**: A review of at least 20 overviews across all item types finds none that
  contradicts its item, adds a fact the item does not contain, or contains a file path or
  code identifier.
- **SC-003**: After any number of overview requests, the backlog is unchanged; the only file
  written is an output file the request asked for, at the path the answer reports.
- **SC-004**: The overview of a section or filter covers exactly the items the skill's `list`
  operation returns for the same section or filter, in the same order, however many they are.
- **SC-005**: In a test of at least 6 requests (bare commands, Czech and English sentences,
  explicit language choices) 100 % of the answers are Czech unless English was explicitly
  asked for, and English exactly when it was.
- **SC-006**: The maintainer can understand and decide on a whole *Inbox* triage from the
  overview table alone, opening the full item only for the ones they want to look into.
- **SC-007**: Each navigation link reaches its section with one click on GitHub, and after
  any backlog-tool operation the counts equal the rows of each section; the existing tests
  of the backlog tool and the backlog app pass, extended for the navigation line.

## Assumptions

- The last amendment supersedes the earlier forms of the request: no translation, no stored
  *Overview* section, no change to the item format, the app or the runs; the only tool
  change is the navigation line the maintainer kept (Clarifications 2026-12-13).
- "Parametr overview + položka" is read as a new operation of the skill invoked like its other
  operations (`/tandem-backlog overview <item or selection>`), with Czech synonyms recognised.
- The overview is generated by the agent running the skill from the item's text; no new tool
  command is needed, because the existing read-only commands (`show`, `list`) already return
  the items' content and selection.
- Severity, effort and type are explained with the meanings the backlog's legend already
  gives them.
- The backlog app's planning chat can already explain items on request; extending the app is
  out of scope.
