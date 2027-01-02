# Feature Specification: SFTP - "yes to all" for existing files, and no automatic sleep during a transfer

**Feature Branch**: `578-sftp-yes-to-all-no-sleep`
**Created**: 2027-01-02
**Status**: Draft
**Input**: From backlog item `sftp-yes-to-all-and-no-automatic-sleep-during-a-transfer`. "SFTP: 'yes to all' for existing files, and no automatic sleep during a transfer". The numbers in brackets are the two parts of that item.

## Clarifications

### Maintainer decisions

- The question about existing files gets a "yes to all" button. - Answering hundreds of questions one by one makes no sense. (2027-01-02) - binding
- The program prevents the automatic sleep of the computer during an SFTP transfer. - A long transfer left alone has to finish. (2027-01-02) - binding

### Session 2027-01-02

- Q: Which window asks? → A: one of the plug-in with the look and the words of the program's own "Confirm File Overwrite": both names, size and date of both files, *Yes / All / Skip / Skip All / Cancel* (autonomous run: item, "with the look and the words the rest of the program uses"). The program's own window cannot be used as it is: its default button is *Yes*, which the item forbids, and giving it another one would change the plug-in interface
- Q: Which button is the default? → A: *Skip* (autonomous run: item, "the default button and Esc change no file")
- Q: What does *Cancel* do? → A: it stops the whole operation, as in the program's own window (autonomous run: item)
- Q: *All* and a file on the server that its owner made read-only: today a single *Yes* replaces it. → A: *All* does not cover it. Such a file is asked about once more, the window says "read-only", and *All* there covers the read-only ones of the same operation, and the ordinary ones too (autonomous run: item, "it never covers a read-only file"; conservative. So at most one question more, also where there are hundreds, e.g. the objects of a Git repository). A read-only file of this computer is refused as today
- Q: *Skip All*: does it skip the read-only ones too, and does it end an *All* given before? → A: yes to both, it is the last word (autonomous run: conservative: a skipped file can be copied again, a replaced one cannot be brought back)
- Q: A link on the server? → A: it is written through, so the file behind it decides whether *All* covers it. One the server tells nothing about, e.g. a link that leads nowhere, is asked about once more as well, and *All* there says nothing about the read-only ones (autonomous run: item, "it never covers a read-only file")
- Q: The question about continuing a partly downloaded file: does it get *All* as well? → A: no, it stays; it only does not come after *All* or *Skip All* (autonomous run: item names nothing more)
- Q: From when to when is the sleep prevented? → A: as long as the transfer works, the reading of the folders before the first file included; not while it waits for an answer of the user (autonomous run: item)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - One answer for all existing files (Priority: P1)

Somebody copies a folder over an older copy of it and answers one question, not one for each file.

**Why this priority**: the item's first point, met daily.

**Independent Test**: a folder with existing files in several sub-folders, copied and moved both ways; the questions are counted and the files compared.

**Acceptance Scenarios**:

1. **Given** existing files in several folders, **When** the first question is answered *All*, **Then** no other question about an existing file comes and every file has the new content - download and upload, copy and move. [1]
2. **Given** a partly downloaded file behind it, **When** *All* was chosen, **Then** it is overwritten whole without a question. [1]
3. **Given** the next operation, **When** it meets an existing file, **Then** it asks again. [1]
4. **Given** the question, **When** *Skip*, *Skip All*, *Cancel* or *Esc* is chosen, **Then** this file, all existing ones, or everything from here on stays as it was. [1]
5. **Given** *All* was chosen, **When** a read-only file, two sources for one target or a stream that would be lost is met, **Then** it is refused or asked about as without *All*. [1]

---

### User Story 2 - The computer stays awake until the transfer is done (Priority: P1)

Somebody starts a long transfer, leaves, and finds it finished.

**Why this priority**: the item's second point; without it a long transfer left alone does not finish.

**Independent Test**: what the program asks of Windows is recorded from the start of a transfer to its end, over each way it can end.

**Acceptance Scenarios**:

1. **Given** a transfer that moves files, **When** nobody touches the computer, **Then** Windows is asked not to sleep; the screen may go off. [2]
2. **Given** a question on the screen, **When** nobody answers, **Then** nothing is asked of Windows until the answer. [2]
3. **Given** the end of the transfer - done, error, *Cancel*, lost connection, closed by force - **Then** nothing is asked of Windows any more. [2]

### Edge Cases

- A file appears under the local name while the server is asked: with *All* it is replaced without a question.
- The file system is closed by force while the question is open: the program does not fall.
- Windows refuses the request: the transfer goes on.
- A name or path longer than the window: shown shortened in the middle, whole when the mouse is over it.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001** [1]: The question about an existing file MUST offer this file, all files, skip this one, skip all and stop everything, in a download and an upload, a copy and a move, with the look and the words of the program's own window.
- **FR-002** [1]: After *All* no existing file of the same operation is asked about again, in any folder, and no question about continuing comes; the next operation MUST ask again.
- **FR-003** [1]: *All* MUST NOT answer anything else: a read-only file, two sources for one target, lost streams, errors.
- **FR-004** [1]: The default button and *Esc* MUST NOT change a file.
- **FR-005** [1]: What the question says about hard links, ACL and extended attributes of a file on the server MUST still be said.
- **FR-006** [2]: While a transfer works the computer MUST NOT fall asleep by itself; the screen, and a sleep, a restart or a shutdown the user asks for, MUST stay as they are.
- **FR-007** [2]: The request MUST end with the transfer, however that ends, and while a question waits for an answer.
- **FR-008** [2]: A failure of the request MUST NOT be an error of the transfer.
- **FR-009**: The texts MUST fit in all eleven languages.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: A folder with any number of existing files needs one answer (one more when read-only ones are among them on the server, one more when it tells nothing about some); before the change it needs one for each.
- **SC-002**: No row in which a file must stay loses one.
- **SC-003**: In every row the request to stay awake is there while data move, and is gone during each question and after each end.
- **SC-004**: The probes of 575 to 577 and the full build pass.

## Assumptions

- Assumption (autonomous run): a real sleep is not tried; the computer of the maintainer is never put to sleep. What Windows answers to the request is recorded.
- Limit: a notebook on battery with "modern standby" ends such requests some minutes after its screen went off; no program can change that.
- Limit: two names on a server that are hard links to one file cannot be told apart over this protocol, as before.
- Out of scope: copying on disks, FTP, archives.
