// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcform.h - the Git window's dialogs (feature 449): modal dialogs built at run time from a list of
// fields with one layout rule (labels above or beside their field, 8 DIP grid, buttons at the
// bottom right, the default first), native controls themed by the core (ThemeApplyToDialog), every
// text from the string table. A dialog never cuts a path: fields are read whole.

#pragma once

enum CGcFieldKind
{
    gfkSection,   // a bold group header
    gfkText,      // wrapped text (Label); Color for a warning
    gfkEdit,      // a label and a one-line edit (Value)
    gfkMultiEdit, // a label and a multi-line edit (Lines)
    gfkCombo,     // a label and a drop-down list (Items, Sel)
    gfkComboEdit, // a label and an editable combo box (Items, Value)
    gfkCheck,     // a check box (Label, Checked)
    gfkRadio,     // a radio button (Label, Checked); a run of radios is one group
    gfkFolder,    // a label, an edit and a Browse... button (folder)
    gfkFile,      // a label, an edit and a Browse... button (file)
    gfkList,      // a label and a read-only list (Items), Lines high
    gfkNumber,    // a label and a number edit (Value), narrow
};

struct CGcField
{
    CGcFieldKind Kind = gfkText;
    std::wstring Label;
    std::wstring Value;
    std::wstring Cue;
    std::vector<std::wstring> Items;
    int Sel = 0;
    bool Checked = false;
    bool Enabled = true;
    bool Mono = false; // the edit uses the monospaced font
    int Lines = 4;     // gfkMultiEdit, gfkList
    int Indent = 0;    // DIP
    int Page = 0;      // the tab of a dialog with Pages
    COLORREF Color = CLR_INVALID;
    bool Inline = false; // label beside the field (forms with several short fields)
    // 457: a password field (gfkEdit): masked, its text never kept in Value - read into SecretU8
    // (UTF-8) and wiped with the form
    bool Secret = false;
    std::string SecretU8;
    // runtime
    HWND Ctl = NULL, LabelCtl = NULL, Button = NULL;
    int CtlId = 0;
};

class CGcForm
{
public:
    std::wstring Title;
    int WidthDip = 440;
    int IconKind = 0; // 0 none, 1 information, 2 warning, 3 question, 4 error (the system icon at the left)
    std::vector<CGcField> Fields;
    std::vector<std::wstring> Pages; // tabs (empty = none); a field added after AddPage belongs to it
    int CurPage = 0;
    std::vector<std::pair<int, std::wstring>> Buttons; // id, text; the first is the default
    int DefaultIndex = 0;                              // ...unless this names another (a risky action: Cancel)
    std::vector<int> LeftButtons;                      // ids laid out from the left margin (Detect, Remotes...)
    std::map<int, int> ButtonPage;                     // 457: a button shown on one page only (id -> page)
    // 457 (UX review M1): id -> field index - the button is laid out in a row under that field, on
    // its page, not in the bottom row (a page's own buttons: they never collide with OK / Cancel)
    std::map<int, int> ButtonRow;
    std::vector<int> Required; // fields that must not be empty: the default button waits for them
    // called for a button other than Cancel; FALSE keeps the dialog open (show the reason first)
    std::function<bool(CGcForm& f, int button)> Validate;
    // called when a field changes (check box, radio, combo selection, edit text)
    std::function<void(CGcForm& f, int field)> OnChange;
    // called once the controls exist, before the dialog shows (control styles a field kind lacks)
    std::function<void(CGcForm& f)> OnInit;
    // 458 (R7-2): called once while the dialog still exists, right before it ends (EndDialog) or is
    // destroyed otherwise - what OnInit changed outside the dialog is undone before the owner is active
    std::function<void(CGcForm& f)> OnEnd;
    void CallEnd()
    {
        if (!EndCalled && Hwnd != NULL)
        {
            EndCalled = true;
            if (OnEnd)
                OnEnd(*this);
        }
    }
    bool EndCalled = false;
    HWND Hwnd = NULL; // while the dialog runs

    int Add(const CGcField& f)
    {
        Fields.push_back(f);
        Fields.back().Page = Pages.empty() ? 0 : (int)Pages.size() - 1;
        return (int)Fields.size() - 1;
    }
    void AddPage(const std::wstring& title) { Pages.push_back(title); }
    int AddSection(const std::wstring& t);
    int AddText(const std::wstring& t, COLORREF color = CLR_INVALID);
    int AddEdit(const std::wstring& label, const std::wstring& value, const std::wstring& cue = std::wstring());
    int AddMultiEdit(const std::wstring& label, const std::wstring& value, int lines);
    int AddCombo(const std::wstring& label, const std::vector<std::wstring>& items, int sel);
    int AddComboEdit(const std::wstring& label, const std::vector<std::wstring>& items, const std::wstring& value);
    int AddCheck(const std::wstring& label, bool checked, int indent = 0);
    int AddRadio(const std::wstring& label, bool checked, int indent = 0);
    int AddFolder(const std::wstring& label, const std::wstring& value);
    int AddFile(const std::wstring& label, const std::wstring& value);
    int AddList(const std::wstring& label, const std::vector<std::wstring>& items, int lines);
    int AddNumber(const std::wstring& label, int value);
    int AddSecret(const std::wstring& label); // 457: a masked password field
    // 457: a secret field's text (UTF-8); wiped when the form ends
    const std::string& Secret(int field);
    ~CGcForm();
    void AddButton(int id, const std::wstring& text) { Buttons.push_back({id, text}); }
    void OkCancel(const std::wstring& ok = std::wstring());

    // runs the dialog; returns the button id or IDCANCEL
    int Show(HWND parent);

    // values (during Validate / OnChange read the controls; after Show the stored values)
    std::wstring Get(int field);
    void UpdateRequired(); // the default button enabled only when every Required field has text
    std::string GetU8(int field) { return GcU8(Get(field)); }
    int GetInt(int field, int def);
    bool Checked(int field);
    int Sel(int field);
    void Enable(int field, bool e);
    void SetValue(int field, const std::wstring& v);
    void SetChecked(int field, bool c);
    void SetSel(int field, int sel); // 455 G4: a combo's chosen item
    void Focus(int field);
    // a message box above the dialog
    void Error(const std::wstring& text);

    // internal
    static INT_PTR CALLBACK DlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    void Create();
    void Layout(UINT dpi); // feature 570: with the largest text, at most that of Windows, that fits the screen
    SIZE LayoutAt(UINT dpi, int points);
    // the controls' values into the fields; secrets: the password fields too (the closing button -
    // the dialog's answer; 458 R6-1: Get / Checked / Sel never read a password)
    void Store(bool secrets = true);
    void StoreSecret(CGcField& f);
    int Result = IDCANCEL;
    HFONT BoldFont = NULL;
    HICON Icon = NULL;
    HWND IconCtl = NULL;
    HWND TabCtl = NULL;
    void ShowPage(int page);
    std::vector<HWND> ButtonCtls;
    bool Creating = false;
};

// a confirmation whose button names the action ("Discard", "Undo") next to Cancel - every
// question of the window that changes something asks this way; icon as CGcForm::IconKind
// safeDefault: Cancel is the default button (an action that cannot be undone in the window, V2-04)
bool GcAskAction(HWND owner, const std::wstring& text, const std::wstring& button, int icon = 3, bool safeDefault = false);

// IFileOpenDialog for a folder (FOS_PICKFOLDERS) / a file; empty when cancelled
std::wstring GcPickFolder(HWND parent, const std::wstring& title, const std::wstring& start);
std::wstring GcPickFile(HWND parent, const std::wstring& title, const std::wstring& start, bool save, const std::wstring& defName);
