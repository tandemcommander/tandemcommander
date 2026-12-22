// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#pragma once

class CPasswordManager;

//****************************************************************************
//
// CChangeMasterPassword
//

class CChangeMasterPassword : public CCommonDialog
{
private:
    CPasswordManager* PwdManager;

public:
    CChangeMasterPassword(HWND hParent, CPasswordManager* pwdManager);

protected:
    virtual void Validate(CTransferInfo& ti);
    virtual void Transfer(CTransferInfo& ti);

    void EnableControls();

    INT_PTR DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam);
};

//****************************************************************************
//
// CEnterMasterPassword
//

class CEnterMasterPassword : public CCommonDialog
{
private:
    CPasswordManager* PwdManager;

public:
    CEnterMasterPassword(HWND hParent, CPasswordManager* pwdManager);

protected:
    virtual void Validate(CTransferInfo& ti);
    virtual void Transfer(CTransferInfo& ti);

    INT_PTR DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam);
};

//****************************************************************************
//
// CRemoveMasterPassword
//

class CRemoveMasterPassword : public CCommonDialog
{
private:
    CPasswordManager* PwdManager;

public:
    CRemoveMasterPassword(HWND hParent, CPasswordManager* pwdManager);

protected:
    virtual void Validate(CTransferInfo& ti);
    virtual void Transfer(CTransferInfo& ti);

    INT_PTR DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam);
};

//****************************************************************************
//
// CPasswordManager
//
// Password storage. When the user enables the "Use Master Password" option,
// configuration passwords are stored and encrypted with AES-256-GCM under a key derived from it;
// otherwise they are bound to the Windows account (DPAPI), in the portable edition only scrambled
// (they travel with its folder). The values of 0.6.1 and older stay readable and are converted when
// their owner saves them again (feature 531, src/common/salpwdblob.h).
//
// Password manager methods may be called only from Salamander's main thread.
// Planned access points are: FTP connect, the
// Salamander configuration and saving/loading Salamander’s configuration. Because all of them currently run in the
// main thread, so we don’t need to handle concurrency or locking of the manager.

#pragma pack(push)
#pragma pack(1)
struct CMasterPasswordVerifier // of 0.6.1 and older; read only
{
    BYTE Salt[16];  // random salt, mode == 3
    BYTE Dummy[16]; // random encrypted data
    BYTE MAC[10];   // verification record used to check the correctness of the master password
};
#pragma pack(pop)

struct CVaultKey // feature 531: a derived key kept in memory
{
    char* Password; // allocated, NULL = the slot is free
    BYTE Salt[16];
    DWORD Rounds;
    BYTE Key[32];
};

class CPasswordManager
{
private:
    BOOL UseMasterPassword;                          // the user has (at some point) provided the master password used for data encryption; the plaintext value may later be NULL and must be requested again
    char* PlainMasterPassword;                       // allocated password (in plaintext) terminated by a null character; NULL if the user has not entered it during this session; not stored into the registry
    char* OldPlainMasterPassword;                    // temporarily holds the previous PlainMasterPassword during the call to Plugins.PasswordManagerEvent(), allowing the plug-in to request decryption of its passwords
    CMasterPasswordVerifier* MasterPasswordVerifier; // used to verify the correctness of the master password; stored in the registry; may be NULL
    BYTE* MasterPasswordCheck;                       // feature 531: its successor (allocated); NULL until the master password of an older version is entered
    int MasterPasswordCheckSize;
    BOOL ChangeFailed; // the last SetMasterPassword() changed nothing and told the user

    CVaultKey Keys[2];
    int NextKey;
    SRWLOCK KeysLock;

    CSalamanderCryptAbstract* SalamanderCrypt; // interface for the work with cryptographic library

public:
    CPasswordManager();
    ~CPasswordManager();

    BOOL IsPasswordSecure(const char* password); // returns TRUE when the password meets strength requirements, otherwise FALSE

    // sets the master password; if 'password' is NULL or an empty string, master password is turned off
    void SetMasterPassword(HWND hParent, const char* password);

    // used to provide the master password when it is not currently known in plaintext form
    BOOL EnterMasterPassword(const char* password);

    BOOL ChangeMasterPassword(HWND hParent);
    BOOL IsUsingMasterPassword() { return UseMasterPassword; }         // are the passwords protected using AES/Master Password?
    BOOL IsMasterPasswordSet() { return PlainMasterPassword != NULL; } // has the user entered the Master Password in this session?

    // when master password usage is enabled and the password has not been entered
    // in this session, it displays a dialog for entering it
    // returns FALSE if the correct master password cannot be entered in that situation; returns TRUE otherwise
    // this method needs to be called before calling the EncryptPassword/DecryptPassword methods, when it is encrypt/encrypted == TRUE
    // callers may invoke it even when master password usage is turned off (quietly returns TRUE)
    BOOL AskForMasterPassword(HWND hParent);

    void NotifyAboutMasterPasswordChange(HWND hParent);

    BOOL Save(HKEY hKey); // saves stored passwords to the Registry
    BOOL Load(HKEY hKey); // loads data from the registry

    // converts the plaintext password into the binary form that is stored
    // if the caller requires AES password encryption ('encrypt' == TRUE), before calling the method he must call AskForMasterPassword() that must return TRUE
    // 'plainPassword' is the pointer to the zero-terminated password in text form
    // 'encryptedPassword' returns a pointer to a binary buffer allocated by Salamander with the encrypted password; this buffer must be deallocated using CSalamanderGeneralAbstract::Free
    // 'encryptedPasswordSize' returns the size of the 'encryptedPassword' buffer in bytes
    // if 'encrypt' is TRUE, the password is protected by the master password; if FALSE, by the Windows account (only scrambled in the portable edition)
    // returns FALSE when the password cannot be protected: it must not be stored then
    BOOL EncryptPassword(const char* plainPassword, BYTE** encryptedPassword, int* encryptedPasswordSize, BOOL encrypt);
    // 'plainPassword' must be deallocated using CSalamanderGeneralAbstract::Free
    // if 'plainPassword' is NULL, only checks whether the password can be decrypted
    BOOL DecryptPassword(const BYTE* encryptedPassword, int encryptedPasswordSize, char** plainPassword);
    // returns TRUE for a password protected by the master password, otherwise returns FALSE; the signature in the first byte of the password determines it
    BOOL IsPasswordEncrypted(const BYTE* encyptedPassword, int encyptedPasswordSize);

    // adds a new password to the Passwords array; returns TRUE if successful (also fills 'passwordID' with a value greater than zero and less than 0xffffffff), otherwise FALSE
    // 'pluginDLLName' must be NULL if the password belongs to the Salamander's core, otherwise it is filled by CPluginData
    // 'password' is the password in plain form
    //BOOL StorePassword(const char *pluginDLLName, const char *password, DWORD *passwordID); // the call must be preceded by a successful AskForMasterPassword()
    //BOOL SetPassword(const char *pluginDLLName, DWORD passwordID, const char *password); // the call must be preceded by a successful AskForMasterPassword()
    //BOOL GetPassword(const char *pluginDLLName, DWORD passwordID, char *password, int bufferLen); // the call must be preceded by a successful AskForMasterPassword()
    //BOOL DeletePassword(const char *pluginDLLName, DWORD passwordID);

    // verifies that 'password' matches the password stored in MasterPasswordVerifier; returns TRUE on success, otherwise FALSE
    BOOL VerifyMasterPassword(const char* password);

    // feature 245 (settings import): the same algorithms applied to an OLD program's data, without
    // changing any state of this manager: checks 'password' against a stored verifier record
    // ('verifierSize' must be sizeof(CMasterPasswordVerifier)), and decrypts a password blob
    // stored by the old program - scrambled ones need no master password, AES ones need its
    // master password 'masterPassword'; '*plainPassword' is freed with free() after wiping
    BOOL VerifyForeignMasterPassword(const BYTE* verifier, int verifierSize, const char* password);
    BOOL DecryptWithMasterPassword(const BYTE* encryptedPassword, int encryptedPasswordSize,
                                   const char* masterPassword, char** plainPassword);

#ifdef _DEBUG
    // feature 245, Debug builds only (probe fixtures): a blob protected by 'masterPassword' and the
    // verifier record of 'masterPassword', as an old program would have stored them
    BOOL DebugEncryptWithMasterPassword(const char* plain, const char* masterPassword, BYTE** blob, int* size);
    void DebugCreateVerifier(const char* masterPassword, BYTE* verifier /* sizeof(CMasterPasswordVerifier) */);
    BOOL DebugScramble(const char* plain, BYTE** blob, int* size);
    BOOL DebugOpen(const BYTE* blob, int size, const char* masterPassword, char** plain); // any stored form
#endif

protected:
    // makes MasterPasswordCheck, which is stored into the registry for subsequent verification;
    // on a failure the present one stays
    BOOL CreateMasterPasswordCheck(const char* password);
    BOOL VerifyOldMasterPassword(const CMasterPasswordVerifier* verifier, const char* password, int len);

    BOOL VerifyWithCheck(const char* password); // against MasterPasswordCheck only; FALSE without one

    BOOL SealWithoutMaster(const char* plain, BYTE** blob, int* size); // bound to the Windows account, portable: scrambled
    BOOL ScrambleBlob(const char* plain, BYTE** blob, int* size);
    BOOL OpenBlob(const BYTE* blob, int size, const char* masterPassword, char** plainPassword);

    BOOL GetKey(const char* masterPassword, const BYTE* salt, DWORD rounds, BYTE* key, BOOL remember);
    void RememberKey(const char* masterPassword, const BYTE* salt, DWORD rounds, const BYTE* key);
    void ForgetKeys();
};

extern CPasswordManager PasswordManager;
