// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#pragma once

#include <string>

//*****************************************************************************
//
// Files > Email (feature 544): the message opens in the default mail app of Windows (the app of
// "mailto"), whichever it is. An app that is a registered Simple MAPI client gets the files through
// its own interface, every other one gets an unsent message file (src/common/salmaildraft.h).
// Never another program only because it is the selected Simple MAPI client.
//
//*****************************************************************************

typedef unsigned long FLAGS;
typedef ULONG_PTR LHANDLE;

// the wide structures of MAPISendMailW (the SDK's MapiUnicodeHelp.h); the code-page ones have the
// same members with char* in place of WCHAR*
template <class CH>
struct CMapiFileDescT
{
    ULONG ulReserved;  // must be 0
    ULONG flFlags;     // flags
    ULONG nPosition;   // character in text to be replaced by attachment
    CH* lpszPathName;  // full path name of attachment file
    CH* lpszFileName;  // original file name (optional)
    LPVOID lpFileType; // attachment file type (optional)
};

template <class CH>
struct CMapiRecipDescT
{
    ULONG ulReserved;
    ULONG ulRecipClass;
    CH* lpszName;
    CH* lpszAddress;
    ULONG ulEIDSize;
    LPVOID lpEntryID;
};

template <class CH>
struct CMapiMessageT
{
    ULONG ulReserved;                  // must be 0
    CH* lpszSubject;                   // message subject
    CH* lpszNoteText;                  // message text
    CH* lpszMessageType;               // message class
    CH* lpszDateReceived;              // in YYYY/MM/DD HH:MM format
    CH* lpszConversationID;            // conversation thread ID
    FLAGS flFlags;                     // unread, return receipt
    CMapiRecipDescT<CH>* lpOriginator; // originator descriptor
    ULONG nRecipCount;                 // number of recipients
    CMapiRecipDescT<CH>* lpRecips;     // recipient descriptors
    ULONG nFileCount;                  // number of file attachments
    CMapiFileDescT<CH>* lpFiles;       // attachment descriptors
};

#define MAPI_ORIG 0 // Recipient is message originator
#define MAPI_TO 1   // Recipient is a primary recipient
#define MAPI_CC 2   // Recipient is a copy recipient
#define MAPI_BCC 3  // Recipient is blind copy recipient

#define MAPI_UNREAD 0x00000001
#define MAPI_RECEIPT_REQUESTED 0x00000002
#define MAPI_SENT 0x00000004

#define MAPI_LOGON_UI 0x00000001       // Display logon UI
#define MAPI_NEW_SESSION 0x00000002    // Do not use default.
#define MAPI_DIALOG 0x00000008         // Display a send note UI
#define MAPI_UNREAD_ONLY 0x00000020    // Only unread messages
#define MAPI_ENVELOPE_ONLY 0x00000040  // Only header information
#define MAPI_PEEK 0x00000080           // Do not mark as read.
#define MAPI_GUARANTEE_FIFO 0x00000100 // use date order
#define MAPI_BODY_AS_FILE 0x00000200
#define MAPI_AB_NOMODIFY 0x00000400     // Don't allow mods of AB entries
#define MAPI_SUPPRESS_ATTACH 0x00000800 // header + body, no files
#define MAPI_FORCE_DOWNLOAD 0x00001000  // force download of new mail during MAPILogon

typedef ULONG(FAR PASCAL* PFNMAPISENDMAIL)(LHANDLE lhSession, ULONG_PTR ulUIParam, CMapiMessageT<char>* lpMessage,
                                           FLAGS flFlags, ULONG ulReserved);
typedef ULONG(FAR PASCAL* PFNMAPISENDMAILW)(LHANDLE lhSession, ULONG_PTR ulUIParam, CMapiMessageT<WCHAR>* lpMessage,
                                            FLAGS flFlags, ULONG ulReserved);

#define SUCCESS_SUCCESS 0
#define MAPI_USER_ABORT 1
#define MAPI_E_FAILURE 2
#define MAPI_E_LOGIN_FAILURE 3
#define MAPI_E_DISK_FULL 4
#define MAPI_E_INSUFFICIENT_MEMORY 5
#define MAPI_E_ACCESS_DENIED 6
#define MAPI_E_TOO_MANY_SESSIONS 8
#define MAPI_E_TOO_MANY_FILES 9
#define MAPI_E_TOO_MANY_RECIPIENTS 10
#define MAPI_E_ATTACHMENT_NOT_FOUND 11
#define MAPI_E_ATTACHMENT_OPEN_FAILURE 12
#define MAPI_E_ATTACHMENT_WRITE_FAILURE 13
#define MAPI_E_UNKNOWN_RECIPIENT 14
#define MAPI_E_BAD_RECIPTYPE 15
#define MAPI_E_NO_MESSAGES 16
#define MAPI_E_INVALID_MESSAGE 17
#define MAPI_E_TEXT_TOO_LARGE 18
#define MAPI_E_INVALID_SESSION 19
#define MAPI_E_TYPE_NOT_SUPPORTED 20
#define MAPI_E_AMBIGUOUS_RECIPIENT 21
#define MAPI_E_MESSAGE_IN_USE 22
#define MAPI_E_NETWORK_FAILURE 23
#define MAPI_E_INVALID_EDITFIELDS 24
#define MAPI_E_INVALID_RECIPS 25
#define MAPI_E_NOT_SUPPORTED 26

// the default mail app of the current user
struct CSalMailApp
{
    std::wstring Exe;   // its program file; empty for a Store app
    std::wstring AppId; // its application id; may be empty
    std::string Name;   // its name for messages (UTF-8)
};

class CSimpleMAPI
{
protected:
    CSalMailApp App;                // the default mail app (Init)
    HINSTANCE HLibrary;             // the client's DLL or the system's mapi32.dll
    PFNMAPISENDMAIL MAPISendMail;   // functions of the library; one of them is enough
    PFNMAPISENDMAILW MAPISendMailW; //
    HWND HNotify;                   // the main window: gets WM_USER_MAILFAILED

    TDirectArray<char*> FileNames; // array of pointers to the names of files being sent (UTF-8)
    CQuadWord TotalSize;           // total size of the files (from FileNames)

public:
    CSimpleMAPI();
    ~CSimpleMAPI();

    // finds the default mail app; returns TRUE when there is one, otherwise shows a message with
    // the parent window hParent and returns FALSE
    BOOL Init(HWND hParent);

    // frees the names and the loaded library
    void Release();

    // adds another file name (UTF-8) to the list of files to send
    // increases TotalSize by the file size and creates its own copy of the name
    // returns TRUE on success, otherwise returns FALSE
    // the array is cleared when Release method is called
    BOOL AddFile(const char* fileName, const CQuadWord* size);

    int GetFilesCount() { return FileNames.Count; }
    void GetTotalSize(CQuadWord* size) { *size = TotalSize; }

    // loads the Simple MAPI interface of the default mail app; FALSE when it has none, or when a
    // name of a file cannot be given to it exactly
    BOOL LoadClient();

    // calls the loaded interface and waits until the mail app returns
    BOOL SendMail();

    // writes the unsent message file and opens it in the default mail app; every failure is shown
    BOOL OpenDraft(HWND hParent);

protected:
    BOOL AllNamesFit(BOOL wide);
    // the message file 'file' (just created); FALSE: 'err' is the Windows error (ERROR_CANCELLED =
    // the user cancelled), 'failedFile' the file that could not be read or NULL
    BOOL WriteDraft(HANDLE file, const char* hex, DWORD* err, const char** failedFile);
};

// opens the message with the files of 'mapi' in the default mail app; the Simple MAPI call runs in its
// own thread (it lasts as long as the window of the mail app), so the message window is non-modal
// whether successful or not, it takes over the 'mapi' pointer
//
// CSimpleMAPI does not handle data access using critical sections, so use the function this way:
// 1) allocate a CSimpleMAPI instance in the main thread and call its Init
// 2) add files to the allocated instance using AddFile method
// 3) call SimpleMAPISendMail with the instance; it will handle destruction
BOOL SimpleMAPISendMail(HWND hParent, CSimpleMAPI* mapi);

// shows the failures reported by WM_USER_MAILFAILED; call when the main window is free
void ShowMailFailures(HWND hParent);

// deletes the message files of the program that are old enough (salmaildraft.h); returns TRUE when
// some are left for later
BOOL DeleteOldMailDrafts();
