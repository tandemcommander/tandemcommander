// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"
#include "../../common/salreparse.h" // feature 388: "Include subdirectories" never walks a directory link

int DialogWidth;
int DialogHeight;
BOOL Maximized;

CRenamerOptions LastOptions;
char LastMask[MAX_GROUPMASK];
BOOL LastSubdirs;
BOOL LastRemoveSourcePath;

LOGFONT ManualModeLogFont;
BOOL UseCustomFont;
BOOL ConfirmESCClose;

HACCEL HAccels;

DWORD Silent;

char* MaskHistory[MAX_HISTORY_ENTRIES];
char* NewNameHistory[MAX_HISTORY_ENTRIES];
char* SearchHistory[MAX_HISTORY_ENTRIES];
char* ReplaceHistory[MAX_HISTORY_ENTRIES];
char* CommandHistory[MAX_HISTORY_ENTRIES];

// ****************************************************************************
//
// CRenamerDialog
//

MENU_TEMPLATE_ITEM MenuTemplate[] =
    {
        {MNTT_PB, -1, MNTS_ALL, 0, -1, 0, NULL},

        // TRANSLATOR_INSERT: Dialog: IDD_RENAME

        // File
        {MNTT_PB, IDS_MENU_FILE, MNTS_ALL, CMD_FILEPOPUP, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_RENAME, MNTS_ALL, IDOK, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_VALIDATE, MNTS_ALL, CMD_VALIDATE, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_UNDO, MNTS_ALL, CMD_UNDO, -1, 0, NULL},
        {MNTT_SP, -1, MNTS_ALL, 0, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_EXIT, MNTS_ALL, IDCANCEL, -1, 0, NULL},
        {MNTT_PE},

        // Edit
        {MNTT_PB, IDS_MENU_EDIT, MNTS_ALL, CMD_EDITPOPUP, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_STORELIST, MNTS_ALL, CMD_STORELIST, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_LOADLIST, MNTS_ALL, CMD_LOADLIST, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_EDITLIST, MNTS_ALL, CMD_EDIT, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_FILTER, MNTS_ALL, CMD_FILTER, -1, 0, NULL},
        {MNTT_PE},

        // View
        {MNTT_PB, IDS_MENU_VIEW, MNTS_ALL, CMD_VIEWPOPUP, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_SORTOLD, MNTS_ALL, CMD_SORTOLD, -1, 0, NULL},
        //{MNTT_IT, IDS_MENU_SORTNEW,   MNTS_ALL, CMD_SORTNEW,  -1, 0,  NULL},
        {MNTT_IT, IDS_MENU_SORTSIZE, MNTS_ALL, CMD_SORTSIZE, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_SORTTIME, MNTS_ALL, CMD_SORTTIME, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_SORTPATH, MNTS_ALL, CMD_SORTPATH, -1, 0, NULL},
        {MNTT_SP, -1, MNTS_ALL, 0, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_ALLFILES, MNTS_ALL, CMD_ALLFILES, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_RENAMED, MNTS_ALL, CMD_RENAMED, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_NOTRENAMED, MNTS_ALL, CMD_NOTRENAMED, -1, 0, NULL},
        {MNTT_PE},

        // Options
        {MNTT_PB, IDS_MENU_OPTIONS, MNTS_ALL, CMD_OPTIONSPOPUP, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_FILENAMES, MNTS_ALL, CMD_FILENAMES, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_RELATIVEPATH, MNTS_ALL, CMD_RELATIVEPATH, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_FULLPATH, MNTS_ALL, CMD_FULLPATH, -1, 0, NULL},
        {MNTT_SP, -1, MNTS_ALL, 0, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_REMOVESOURCEPATH, MNTS_ALL, CMD_RMSOURCEPATH, -1, 0, NULL},
        // {MNTT_SP, -1,      MNTS_ALL, 0,    -1, 0,  NULL},
        //   // Manual Mode Font
        //   {MNTT_PB, IDS_MENU_FONT,   MNTS_ALL, CMD_FONTPOPUP,  -1, 0,  NULL},
        //   {MNTT_IT, IDS_MENU_CUSTOMFONT, MNTS_ALL, CMD_FONT, -1, 0,  NULL},
        //   {MNTT_IT, IDS_MENU_AUTOFONT, MNTS_ALL, CMD_AUTOFONT, -1, 0,  NULL},
        //   {MNTT_PE},
        {MNTT_SP, -1, MNTS_ALL, 0, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_LAST, MNTS_ALL, CMD_LAST, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_RESET, MNTS_ALL, CMD_RESET, -1, 0, NULL},
        {MNTT_SP, -1, MNTS_ALL, 0, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_ADVANCED, MNTS_ALL, CMD_ADVANCED, -1, 0, NULL},
        {MNTT_PE},

        // Help
        {MNTT_PB, IDS_MENU_HELP, MNTS_ALL, 0, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_BATCHRENDLG, MNTS_ALL, IDHELP, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_REGEXP, MNTS_ALL, CMD_HELPREGEXP, -1, 0, NULL},
        {MNTT_PE},

        {MNTT_PE}};

MENU_TEMPLATE_ITEM RenameButtonMenuTemplate[] =
    {
        {MNTT_PB, -1, MNTS_ALL, 0, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_RENAME, MNTS_ALL, IDOK, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_VALIDATE, MNTS_ALL, CMD_VALIDATE, -1, 0, NULL},
        {MNTT_IT, IDS_MENU_UNDO, MNTS_ALL, CMD_UNDO, -1, 0, NULL},
        {MNTT_PE}};

BOOL GetCounterParamFormat(HWND parent, char* buffer);
BOOL GetTimeParamFormat(HWND parent, char* buffer);
BOOL GetDateParamFormat(HWND parent, char* buffer);
BOOL GetLowerCaseParam(HWND parent, char* buffer);
BOOL GetUpperCaseParam(HWND parent, char* buffer);
BOOL GetMixedCaseParam(HWND parent, char* buffer);
BOOL GetStripDiaParam(HWND parent, char* buffer);
BOOL GetLowerCaseCutParam(HWND parent, char* buffer);
BOOL GetUpperCaseCutParam(HWND parent, char* buffer);
BOOL GetMixedCaseCutParam(HWND parent, char* buffer);
BOOL GetStripDiaCutParam(HWND parent, char* buffer);
BOOL GetCutParam(HWND parent, char* buffer);

/* used by the export_mnu.py script, which generates salmenu.mnu for the Translator
   keep synchronized with the array below...
MENU_TEMPLATE_ITEM NewNameLowerHelpMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_VAR_ORIGINALNAME
  {MNTT_IT, IDS_VAR_DRIVE
  {MNTT_IT, IDS_VAR_PATH
  {MNTT_IT, IDS_VAR_RELATIVEPATH
  {MNTT_IT, IDS_VAR_NAME
  {MNTT_IT, IDS_VAR_NAMEPART
  {MNTT_IT, IDS_VAR_EXTPART
  {MNTT_IT, IDS_VAR_CUT
  {MNTT_PE, 0
};
*/
CVarStrHelpMenuItem NewNameLowerHelpMenu[] =
    {
        {IDS_VAR_ORIGINALNAME, VarOriginalName, GetLowerCaseParam, NULL},
        {IDS_VAR_DRIVE, VarDrive, GetLowerCaseParam, NULL},
        {IDS_VAR_PATH, VarPath, GetLowerCaseParam, NULL},
        {IDS_VAR_RELATIVEPATH, VarRelativePath, GetLowerCaseParam, NULL},
        {IDS_VAR_NAME, VarName, GetLowerCaseParam, NULL},
        {IDS_VAR_NAMEPART, VarNamePart, GetLowerCaseParam, NULL},
        {IDS_VAR_EXTPART, VarExtPart, GetLowerCaseParam, NULL},
        {IDS_VAR_CUT, NULL, GetLowerCaseCutParam, NULL},
        {0, NULL, NULL, NULL}};

/* used by the export_mnu.py script, which generates salmenu.mnu for the Translator
   keep synchronized with the array below...
MENU_TEMPLATE_ITEM NewNameUpperHelpMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_VAR_ORIGINALNAME
  {MNTT_IT, IDS_VAR_DRIVE
  {MNTT_IT, IDS_VAR_PATH
  {MNTT_IT, IDS_VAR_RELATIVEPATH
  {MNTT_IT, IDS_VAR_NAME
  {MNTT_IT, IDS_VAR_NAMEPART
  {MNTT_IT, IDS_VAR_EXTPART
  {MNTT_IT, IDS_VAR_CUT
  {MNTT_PE, 0
};
*/
CVarStrHelpMenuItem NewNameUpperHelpMenu[] =
    {
        {IDS_VAR_ORIGINALNAME, VarOriginalName, GetUpperCaseParam, NULL},
        {IDS_VAR_DRIVE, VarDrive, GetUpperCaseParam, NULL},
        {IDS_VAR_PATH, VarPath, GetUpperCaseParam, NULL},
        {IDS_VAR_RELATIVEPATH, VarRelativePath, GetUpperCaseParam, NULL},
        {IDS_VAR_NAME, VarName, GetUpperCaseParam, NULL},
        {IDS_VAR_NAMEPART, VarNamePart, GetUpperCaseParam, NULL},
        {IDS_VAR_EXTPART, VarExtPart, GetUpperCaseParam, NULL},
        {IDS_VAR_CUT, NULL, GetUpperCaseCutParam, NULL},
        {0, NULL, NULL, NULL}};

/* used by the export_mnu.py script, which generates salmenu.mnu for the Translator
   keep synchronized with the array below...
MENU_TEMPLATE_ITEM NewNameMixedHelpMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_VAR_ORIGINALNAME
  {MNTT_IT, IDS_VAR_DRIVE
  {MNTT_IT, IDS_VAR_PATH
  {MNTT_IT, IDS_VAR_RELATIVEPATH
  {MNTT_IT, IDS_VAR_NAME
  {MNTT_IT, IDS_VAR_NAMEPART
  {MNTT_IT, IDS_VAR_EXTPART
  {MNTT_IT, IDS_VAR_CUT
  {MNTT_PE, 0
};
*/
CVarStrHelpMenuItem NewNameMixedHelpMenu[] =
    {
        {IDS_VAR_ORIGINALNAME, VarOriginalName, GetMixedCaseParam, NULL},
        {IDS_VAR_DRIVE, VarDrive, GetMixedCaseParam, NULL},
        {IDS_VAR_PATH, VarPath, GetMixedCaseParam, NULL},
        {IDS_VAR_RELATIVEPATH, VarRelativePath, GetMixedCaseParam, NULL},
        {IDS_VAR_NAME, VarName, GetMixedCaseParam, NULL},
        {IDS_VAR_NAMEPART, VarNamePart, GetMixedCaseParam, NULL},
        {IDS_VAR_EXTPART, VarExtPart, GetMixedCaseParam, NULL},
        {IDS_VAR_CUT, NULL, GetMixedCaseCutParam, NULL},
        {0, NULL, NULL, NULL}};

/* used by the export_mnu.py script, which generates salmenu.mnu for the Translator
   keep synchronized with the array below...
MENU_TEMPLATE_ITEM NewNameStripDiaHelpMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_VAR_ORIGINALNAME
  {MNTT_IT, IDS_VAR_DRIVE
  {MNTT_IT, IDS_VAR_PATH
  {MNTT_IT, IDS_VAR_RELATIVEPATH
  {MNTT_IT, IDS_VAR_NAME
  {MNTT_IT, IDS_VAR_NAMEPART
  {MNTT_IT, IDS_VAR_EXTPART
  {MNTT_IT, IDS_VAR_CUT
  {MNTT_PE, 0
};
*/
CVarStrHelpMenuItem NewNameStripDiaHelpMenu[] =
    {
        {IDS_VAR_ORIGINALNAME, VarOriginalName, GetStripDiaParam, NULL},
        {IDS_VAR_DRIVE, VarDrive, GetStripDiaParam, NULL},
        {IDS_VAR_PATH, VarPath, GetStripDiaParam, NULL},
        {IDS_VAR_RELATIVEPATH, VarRelativePath, GetStripDiaParam, NULL},
        {IDS_VAR_NAME, VarName, GetStripDiaParam, NULL},
        {IDS_VAR_NAMEPART, VarNamePart, GetStripDiaParam, NULL},
        {IDS_VAR_EXTPART, VarExtPart, GetStripDiaParam, NULL},
        {IDS_VAR_CUT, NULL, GetStripDiaCutParam, NULL},
        {0, NULL, NULL, NULL}};

/* used by the export_mnu.py script, which generates salmenu.mnu for the Translator
   keep synchronized with the array below...
MENU_TEMPLATE_ITEM NewNameHelpMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_VAR_ORIGINALNAME
  {MNTT_IT, IDS_VAR_DRIVE
  {MNTT_IT, IDS_VAR_PATH
  {MNTT_IT, IDS_VAR_RELATIVEPATH
  {MNTT_IT, IDS_VAR_NAME
  {MNTT_IT, IDS_VAR_NAMEPART
  {MNTT_IT, IDS_VAR_EXTPART
  {MNTT_IT, IDS_VAR_CUT
  {MNTT_IT, IDS_VAR_LOWER
  {MNTT_IT, IDS_VAR_UPPER
  {MNTT_IT, IDS_VAR_MIXED
  {MNTT_IT, IDS_VAR_STRIPDIA
  {MNTT_IT, IDS_VAR_SIZE
  {MNTT_IT, IDS_VAR_TIME
  {MNTT_IT, IDS_VAR_DATE
  {MNTT_IT, IDS_VAR_COUNTER
  {MNTT_PE, 0
};
*/
CVarStrHelpMenuItem NewNameHelpMenu[] =
    {
        {IDS_VAR_ORIGINALNAME, VarOriginalName, NULL, NULL},
        {IDS_VAR_DRIVE, VarDrive, NULL, NULL},
        {IDS_VAR_PATH, VarPath, NULL, NULL},
        {IDS_VAR_RELATIVEPATH, VarRelativePath, NULL, NULL},
        {IDS_VAR_NAME, VarName, NULL, NULL},
        {IDS_VAR_NAMEPART, VarNamePart, NULL, NULL},
        {IDS_VAR_EXTPART, VarExtPart, NULL, NULL},
        {IDS_VAR_CUT, NULL, GetCutParam, NULL},
        {-1, NULL, NULL, NULL},
        {IDS_VAR_LOWER, NULL, NULL, NewNameLowerHelpMenu},
        {IDS_VAR_UPPER, NULL, NULL, NewNameUpperHelpMenu},
        {IDS_VAR_MIXED, NULL, NULL, NewNameMixedHelpMenu},
        {IDS_VAR_STRIPDIA, NULL, NULL, NewNameStripDiaHelpMenu},
        {-1, NULL, NULL, NULL},
        {IDS_VAR_SIZE, VarSize, NULL, NULL},
        {IDS_VAR_TIME, VarTime, GetTimeParamFormat, NULL},
        {IDS_VAR_DATE, VarDate, GetDateParamFormat, NULL},
        {IDS_VAR_COUNTER, VarCounter, GetCounterParamFormat, NULL},
        {0, NULL, NULL, NULL}};

BOOL GetREPositiveSet(HWND parent, char* buffer);
BOOL GetRENegativeSet(HWND parent, char* buffer);

/* used by the export_mnu.py script, which generates salmenu.mnu for the Translator
   keep synchronized with the array below...
MENU_TEMPLATE_ITEM LiteralsHelpMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_RE_LEFTPAREN
  {MNTT_IT, IDS_RE_RIGHTPAREN
  {MNTT_IT, IDS_RE_LEFTBRACKET
  {MNTT_IT, IDS_RE_CIRCUMFLEX
  {MNTT_IT, IDS_RE_DOLLAR
  {MNTT_IT, IDS_RE_DOT
  {MNTT_IT, IDS_RE_PIPE
  {MNTT_IT, IDS_RE_ASTERISK
  {MNTT_IT, IDS_RE_PLUS
  {MNTT_IT, IDS_RE_QUESTIONMARK
  {MNTT_IT, IDS_RE_BACKSLASH
  {MNTT_PE, 0
};
*/
CVarStrHelpMenuItem LiteralsHelpMenu[] =
    {
        {IDS_RE_LEFTPAREN, "\\(", NULL, NULL},
        {IDS_RE_RIGHTPAREN, "\\)", NULL, NULL},
        {IDS_RE_LEFTBRACKET, "\\[", NULL, NULL},
        {IDS_RE_CIRCUMFLEX, "\\^", NULL, NULL},
        {IDS_RE_DOLLAR, "\\$", NULL, NULL},
        {IDS_RE_DOT, "\\.", NULL, NULL},
        {IDS_RE_PIPE, "\\|", NULL, NULL},
        {IDS_RE_ASTERISK, "\\*", NULL, NULL},
        {IDS_RE_PLUS, "\\+", NULL, NULL},
        {IDS_RE_QUESTIONMARK, "\\?", NULL, NULL},
        {IDS_RE_BACKSLASH, "\\\\", NULL, NULL},
        {0, NULL, NULL, NULL}};

/* used by the export_mnu.py script, which generates salmenu.mnu for the Translator
   keep synchronized with the array below...
MENU_TEMPLATE_ITEM AnyFromHelpMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_RE_POSIX_ALPHA
  {MNTT_IT, IDS_RE_POSIX_ALNUM
  {MNTT_IT, IDS_RE_POSIX_ASCII
  {MNTT_IT, IDS_RE_POSIX_CNTRL
  {MNTT_IT, IDS_RE_POSIX_DIGIT
  {MNTT_IT, IDS_RE_POSIX_GRAPH
  {MNTT_IT, IDS_RE_POSIX_LOWER
  {MNTT_IT, IDS_RE_POSIX_PRINT
  {MNTT_IT, IDS_RE_POSIX_PUNCT
  {MNTT_IT, IDS_RE_POSIX_SPACE
  {MNTT_IT, IDS_RE_POSIX_UPPER
  {MNTT_IT, IDS_RE_POSIX_WORD
  {MNTT_IT, IDS_RE_POSIX_XDIGIT
  {MNTT_IT, IDS_RE_DEFINESET
  {MNTT_PE, 0
};
*/
CVarStrHelpMenuItem AnyFromHelpMenu[] =
    {
        {IDS_RE_POSIX_ALPHA, "[[:alpha:]]", NULL, NULL},
        {IDS_RE_POSIX_ALNUM, "[[:alnum:]]", NULL, NULL},
        {IDS_RE_POSIX_ASCII, "[[:ascii:]]", NULL, NULL},
        {IDS_RE_POSIX_CNTRL, "[[:cntrl:]]", NULL, NULL},
        {IDS_RE_POSIX_DIGIT, "[[:digit:]]", NULL, NULL},
        {IDS_RE_POSIX_GRAPH, "[[:graph:]]", NULL, NULL},
        {IDS_RE_POSIX_LOWER, "[[:lower:]]", NULL, NULL},
        {IDS_RE_POSIX_PRINT, "[[:print:]]", NULL, NULL},
        {IDS_RE_POSIX_PUNCT, "[[:punct:]]", NULL, NULL},
        {IDS_RE_POSIX_SPACE, "[[:space:]]", NULL, NULL},
        {IDS_RE_POSIX_UPPER, "[[:upper:]]", NULL, NULL},
        {IDS_RE_POSIX_WORD, "[[:word:]]", NULL, NULL},
        {IDS_RE_POSIX_XDIGIT, "[[:xdigit:]]", NULL, NULL},
        {IDS_RE_DEFINESET, NULL, GetREPositiveSet, NULL},
        {0, NULL, NULL, NULL}};

/* used by the export_mnu.py script, which generates salmenu.mnu for the Translator
   keep synchronized with the array below...
MENU_TEMPLATE_ITEM AnyButHelpMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_RE_POSIX_ALPHA
  {MNTT_IT, IDS_RE_POSIX_ALNUM
  {MNTT_IT, IDS_RE_POSIX_ASCII
  {MNTT_IT, IDS_RE_POSIX_CNTRL
  {MNTT_IT, IDS_RE_POSIX_DIGIT
  {MNTT_IT, IDS_RE_POSIX_GRAPH
  {MNTT_IT, IDS_RE_POSIX_LOWER
  {MNTT_IT, IDS_RE_POSIX_PRINT
  {MNTT_IT, IDS_RE_POSIX_PUNCT
  {MNTT_IT, IDS_RE_POSIX_SPACE
  {MNTT_IT, IDS_RE_POSIX_UPPER
  {MNTT_IT, IDS_RE_POSIX_WORD
  {MNTT_IT, IDS_RE_POSIX_XDIGIT
  {MNTT_IT, IDS_RE_DEFINESET
  {MNTT_PE, 0
};
*/
CVarStrHelpMenuItem AnyButHelpMenu[] =
    {
        {IDS_RE_POSIX_ALPHA, "[[:^alpha:]]", NULL, NULL},
        {IDS_RE_POSIX_ALNUM, "[[:^alnum:]]", NULL, NULL},
        {IDS_RE_POSIX_ASCII, "[[:^ascii:]]", NULL, NULL},
        {IDS_RE_POSIX_CNTRL, "[[:^cntrl:]]", NULL, NULL},
        {IDS_RE_POSIX_DIGIT, "[[:^digit:]]", NULL, NULL},
        {IDS_RE_POSIX_GRAPH, "[[:^graph:]]", NULL, NULL},
        {IDS_RE_POSIX_LOWER, "[[:^lower:]]", NULL, NULL},
        {IDS_RE_POSIX_PRINT, "[[:^print:]]", NULL, NULL},
        {IDS_RE_POSIX_PUNCT, "[[:^punct:]]", NULL, NULL},
        {IDS_RE_POSIX_SPACE, "[[:^space:]]", NULL, NULL},
        {IDS_RE_POSIX_UPPER, "[[:^upper:]]", NULL, NULL},
        {IDS_RE_POSIX_WORD, "[[:^word:]]", NULL, NULL},
        {IDS_RE_POSIX_XDIGIT, "[[:^xdigit:]]", NULL, NULL},
        {IDS_RE_DEFINESET, NULL, GetRENegativeSet, NULL},
        {0, NULL, NULL, NULL}};

/* used by the export_mnu.py script, which generates salmenu.mnu for the Translator
   keep synchronized with the array below...
MENU_TEMPLATE_ITEM ZeroWidthAssertions[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_RE_BOL
  {MNTT_IT, IDS_RE_EOL
  {MNTT_IT, IDS_RE_WORDB
  {MNTT_IT, IDS_RE_NONWORDB
  {MNTT_IT, IDS_RE_PLOOKA
  {MNTT_IT, IDS_RE_NLOOKA
  {MNTT_IT, IDS_RE_PLOOKB
  {MNTT_IT, IDS_RE_NLOOKB
  {MNTT_PE, 0
};
*/
CVarStrHelpMenuItem ZeroWidthAssertions[] =
    {
        {IDS_RE_BOL, "^", NULL, NULL},
        {IDS_RE_EOL, "$", NULL, NULL},
        {IDS_RE_WORDB, "\\b", NULL, NULL},
        {IDS_RE_NONWORDB, "\\B", NULL, NULL},
        {IDS_RE_PLOOKA, "(?=)", NULL, NULL},
        {IDS_RE_NLOOKA, "(?!)", NULL, NULL},
        {IDS_RE_PLOOKB, "(?<=)", NULL, NULL},
        {IDS_RE_NLOOKB, "(?<!)", NULL, NULL},
        {0, NULL, NULL, NULL}};

/* used by the export_mnu.py script, which generates salmenu.mnu for the Translator
   keep synchronized with the array below...
MENU_TEMPLATE_ITEM IterationHelpMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_RE_ITERATION_GREEDY
  {MNTT_IT, IDS_RE_ITERATION_UNGREEDY
  {MNTT_PE, 0
};
*/
CVarStrHelpMenuItem IterationHelpMenu[] =
    {
        {IDS_RE_ITERATION_GREEDY, "*", NULL, NULL},
        {IDS_RE_ITERATION_UNGREEDY, "*?", NULL, NULL},
        {0, NULL, NULL, NULL}};

/* used by the export_mnu.py script, which generates salmenu.mnu for the Translator
   keep synchronized with the array below...
MENU_TEMPLATE_ITEM PositiveIterationHelpMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_RE_ITERATION_GREEDY
  {MNTT_IT, IDS_RE_ITERATION_UNGREEDY
  {MNTT_PE, 0
};
*/
CVarStrHelpMenuItem PositiveIterationHelpMenu[] =
    {
        {IDS_RE_ITERATION_GREEDY, "+", NULL, NULL},
        {IDS_RE_ITERATION_UNGREEDY, "+?", NULL, NULL},
        {0, NULL, NULL, NULL}};

/* used by the export_mnu.py script, which generates salmenu.mnu for the Translator
   keep synchronized with the array below...
MENU_TEMPLATE_ITEM RegExpHelpMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_RE_ANYCHAR
  {MNTT_IT, IDS_RE_ANYFROM
  {MNTT_IT, IDS_RE_ANYBUT
  {MNTT_IT, IDS_RE_ZEROWIDTHASSERT
  {MNTT_IT, IDS_RE_OR
  {MNTT_IT, IDS_RE_ITERATION
  {MNTT_IT, IDS_RE_POSITIVEITERATION
  {MNTT_IT, IDS_RE_ONEORZERO
  {MNTT_IT, IDS_RE_ZEROORONE
  {MNTT_IT, IDS_RE_SUBEXPRESSION
  {MNTT_IT, IDS_RE_NOTCAPTURESUBEXP
  {MNTT_IT, IDS_RE_LITERALS
  {MNTT_IT, IDS_RE_WORDCHAR
  {MNTT_IT, IDS_RE_NONWORDCHAR
  {MNTT_IT, IDS_RE_SPACE
  {MNTT_IT, IDS_RE_NONSPACE
  {MNTT_IT, IDS_RE_DIGIT
  {MNTT_IT, IDS_RE_NONDIGIT
  {MNTT_IT, IDS_RE_NUMBER
  {MNTT_IT, IDS_RE_HEXNUMBER
  {MNTT_IT, IDS_RE_WORD
  {MNTT_IT, IDS_RE_PATHCOMPONENT
  {MNTT_IT, IDS_RE_FILENAME
  {MNTT_PE, 0
};
*/
CVarStrHelpMenuItem RegExpHelpMenu[] =
    {
        {IDS_RE_ANYCHAR, ".", NULL, NULL},
        {IDS_RE_ANYFROM, NULL, NULL, AnyFromHelpMenu},
        {IDS_RE_ANYBUT, NULL, NULL, AnyButHelpMenu},
        {IDS_RE_ZEROWIDTHASSERT, NULL, NULL, ZeroWidthAssertions},
        {IDS_RE_OR, "|", NULL, NULL},
        {IDS_RE_ITERATION, NULL, NULL, IterationHelpMenu},
        {IDS_RE_POSITIVEITERATION, NULL, NULL, PositiveIterationHelpMenu},
        {IDS_RE_ONEORZERO, "?", NULL, NULL},
        {IDS_RE_ZEROORONE, "??", NULL, NULL},
        {IDS_RE_SUBEXPRESSION, "()", NULL, NULL},
        {IDS_RE_NOTCAPTURESUBEXP, "(?:)", NULL, NULL},
        {-1, NULL, NULL, NULL},
        {IDS_RE_LITERALS, NULL, NULL, LiteralsHelpMenu},
        {IDS_RE_WORDCHAR, "\\w", NULL, NULL},
        {IDS_RE_NONWORDCHAR, "\\W", NULL, NULL},
        {IDS_RE_SPACE, "\\s", NULL, NULL},
        {IDS_RE_NONSPACE, "\\S", NULL, NULL},
        {IDS_RE_DIGIT, "\\d", NULL, NULL},
        {IDS_RE_NONDIGIT, "\\D", NULL, NULL},
        {-1, NULL, NULL, NULL},
        {IDS_RE_NUMBER, "\\d+", NULL, NULL},
        {IDS_RE_HEXNUMBER, "[:xdigit:]+", NULL, NULL},
        {IDS_RE_WORD, "\\w+", NULL, NULL},
        {IDS_RE_PATHCOMPONENT, "[^\\\\]+", NULL, NULL},
        {IDS_RE_FILENAME, "([^\\\\]+?)(?:\\.([^\\\\.]+))?$", NULL, NULL},
        {0, NULL, NULL, NULL}};

BOOL GetRESubExp(HWND parent, char* buffer);

/* used by the export_mnu.py script, which generates salmenu.mnu for the Translator
   keep synchronized with the array below...
MENU_TEMPLATE_ITEM ReplaceHelpMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_RE_DOLLAR
  {MNTT_IT, IDS_RE_MATCHEDSUBEXP
  {MNTT_PE, 0
};
*/
CVarStrHelpMenuItem ReplaceHelpMenu[] =
    {
        {IDS_RE_DOLLAR, "$$", NULL, NULL},
        {IDS_RE_MATCHEDSUBEXP, NULL, GetRESubExp, NULL},
        {0, NULL, NULL, NULL}};

BOOL GetCounterParamFormat(HWND parent, char* buffer)
{
    CALL_STACK_MESSAGE_NONE
    return CAddCounterDialog(parent, buffer).Execute() == IDOK;
}

BOOL GetTimeParamFormat(HWND parent, char* buffer)
{
    CALL_STACK_MESSAGE_NONE
    return SalGetLocaleInfoU8(LOCALE_USER_DEFAULT, LOCALE_STIMEFORMAT, buffer, 1024);
}

BOOL GetDateParamFormat(HWND parent, char* buffer)
{
    CALL_STACK_MESSAGE_NONE
    return SalGetLocaleInfoU8(LOCALE_USER_DEFAULT, LOCALE_SSHORTDATE, buffer, 1024);
}

BOOL GetLowerCaseParam(HWND parent, char* buffer)
{
    CALL_STACK_MESSAGE_NONE
    strcpy(buffer, "lower");
    return TRUE;
}

BOOL GetUpperCaseParam(HWND parent, char* buffer)
{
    CALL_STACK_MESSAGE_NONE
    strcpy(buffer, "upper");
    return TRUE;
}

BOOL GetMixedCaseParam(HWND parent, char* buffer)
{
    CALL_STACK_MESSAGE_NONE
    strcpy(buffer, "mixed");
    return TRUE;
}

BOOL GetStripDiaParam(HWND parent, char* buffer)
{
    CALL_STACK_MESSAGE_NONE
    strcpy(buffer, "stripdia");
    return TRUE;
}

BOOL GetCutParamAux(HWND parent, char* buffer, const char* casePar)
{
    CALL_STACK_MESSAGE_NONE
    const char* from = VarOriginalName;
    int left = 0, leftSign = 1, right = 0, rightSign = -1;
    if (CAddCutDialog(parent, &from,
                      &left, &leftSign,
                      &right, &rightSign)
            .Execute() == IDOK)
    {
        SalPrintf(buffer, 1024, "%s:%s%s%d,%s%d",
                  from, casePar,
                  leftSign < 0 ? "-" : "", left,
                  rightSign < 0 ? "-" : "", right);
        return TRUE;
    }
    return FALSE;
}

BOOL GetLowerCaseCutParam(HWND parent, char* buffer)
{
    CALL_STACK_MESSAGE_NONE
    return GetCutParamAux(parent, buffer, "lower,");
}

BOOL GetUpperCaseCutParam(HWND parent, char* buffer)
{
    CALL_STACK_MESSAGE_NONE
    return GetCutParamAux(parent, buffer, "upper,");
}

BOOL GetMixedCaseCutParam(HWND parent, char* buffer)
{
    CALL_STACK_MESSAGE_NONE
    return GetCutParamAux(parent, buffer, "mixed,");
}

BOOL GetStripDiaCutParam(HWND parent, char* buffer)
{
    CALL_STACK_MESSAGE_NONE
    return GetCutParamAux(parent, buffer, "stripdia,");
}

BOOL GetCutParam(HWND parent, char* buffer)
{
    CALL_STACK_MESSAGE_NONE
    return GetCutParamAux(parent, buffer, "");
}

BOOL GetREPositiveSet(HWND parent, char* buffer)
{
    CALL_STACK_MESSAGE_NONE
    strcpy(buffer, "[");
    if (CDefineClassDialog(parent, buffer + 1).Execute() == IDOK)
    {
        strcat(buffer, "]");
        return TRUE;
    }
    return FALSE;
}

BOOL GetRENegativeSet(HWND parent, char* buffer)
{
    CALL_STACK_MESSAGE_NONE
    strcpy(buffer, "[^");
    if (CDefineClassDialog(parent, buffer + 2).Execute() == IDOK)
    {
        strcat(buffer, "]");
        return TRUE;
    }
    return FALSE;
}

BOOL GetRESubExp(HWND parent, char* buffer)
{
    CALL_STACK_MESSAGE_NONE
    int i = 0;
    CChangeCase changeCase = ccDontChange;
    if (CSubexpressionDialog(parent, &i, &changeCase).Execute() == IDOK)
    {
        const char* caseStr = "";
        switch (changeCase)
        {
        case ccLower:
            caseStr = ":lower";
            break;
        case ccUpper:
            caseStr = ":upper";
            break;
        case ccMixed:
            caseStr = ":mixed";
            break;
        case ccStripDia:
            caseStr = ":stripdia";
            break;
        }
        sprintf(buffer, "$(%d%s)", i, caseStr);
        return TRUE;
    }
    return FALSE;
}

CRenamerDialog::CRenamerDialog(HWND parent)
    : CDialog(HLanguage, IDD_RENAME, IDD_RENAME, parent),
      RenamedFiles(32, 64),
      NotRenamedFiles(32, 64),
      SourceFiles(32, 64),
      UndoStack(1, 64)
{
    CALL_STACK_MESSAGE1("CRenamerDialog::CRenamerDialog()");
    ZeroOnDestroy = NULL;
    Preview = NULL;
    MainMenu = NULL;
    MenuBar = NULL;

    ManualModeHFont = NULL;
    FocusHWnd = NULL;
    SortBy = -1;
    TransferDontSaveHistory = FALSE;

    SalMaskGroup = SG->AllocSalamanderMaskGroup();

    if (!SG->GetFilterFromPanel(PANEL_SOURCE, DefMask, MAX_GROUPMASK))
        strcpy(DefMask, "*.*");
    strcpy(Mask, DefMask);
    Subdirs = FALSE;
    ProcessRenamed = FALSE;
    ProcessNotRenamed = TRUE;
    RemoveSourcePath = FALSE;
    ManualMode = FALSE;

    SourceFilesValid = FALSE;
    SourceFilesNeedUpdate = TRUE;
    LastUpdateTime = 0;
    WaitCursor = NULL;
    CloseOnEnable = FALSE;

    Undoing = FALSE;

    // load the selection from the panel
    LoadSelection();
}

CRenamerDialog::~CRenamerDialog()
{
    CALL_STACK_MESSAGE1("CRenamerDialog::~CRenamerDialog()");
    SG->FreeSalamanderMaskGroup(SalMaskGroup);
}

BOOL CRenamerDialog::Init()
{
    CALL_STACK_MESSAGE1("CRenamerDialog::Init()");
    // assign the icon to the window
    SendMessage(HWindow, WM_SETICON, ICON_BIG,
                (LPARAM)LoadIcon(DLLInstance, MAKEINTRESOURCE(IDI_RENAMER)));

    // attach our class to the combo boxes
    MaskEdit = new CComboboxEdit();
    NewName = new CComboboxEdit(TRUE);
    SearchFor = new CComboboxEdit(TRUE);
    ReplaceWith = new CComboboxEdit(TRUE);
    ManualEdit = new CNotifyEdit();
    if (!NewName || !SearchFor || !ReplaceWith || !ManualEdit)
        return FALSE;
    // feature 104: attached so that the edits stay Unicode windows - the code-page attach
    // (AttachToWindow) made every text set into them or read from them pass through the code
    // page: a new name, mask or search text outside it became '?' or a best-fit look-alike
    // ("voila" for "voil<U+00E0>"), and the files were renamed to that look-alike
    MaskEdit->AttachToWindowKeepKind(GetWindow(GetDlgItem(HWindow, IDC_MASK), GW_CHILD));
    NewName->AttachToWindowKeepKind(GetWindow(GetDlgItem(HWindow, IDC_NEWNAME), GW_CHILD));
    SearchFor->AttachToWindowKeepKind(GetWindow(GetDlgItem(HWindow, IDC_SEARCH), GW_CHILD));
    ReplaceWith->AttachToWindowKeepKind(GetWindow(GetDlgItem(HWindow, IDC_REPLACE), GW_CHILD));
    ManualEdit->AttachToWindowKeepKind(GetDlgItem(HWindow, IDE_MANUAL));

    // list view construction
    Preview = new CPreviewWindow(this);
    if (Preview == NULL)
    {
        TRACE_E("Low memory");
        return FALSE;
    }

    Preview->AttachToControl(HWindow, IDL_PREVIEW);
    ListView_SetExtendedListViewStyle(Preview->HWindow, LVS_EX_FULLROWSELECT);

    // create the menu
    MainMenu = SalGUI->CreateMenuPopup();
    if (MainMenu == NULL)
        return FALSE;
    MainMenu->LoadFromTemplate(HLanguage, MenuTemplate, NULL, NULL, NULL);

    MenuBar = SalGUI->CreateMenuBar(MainMenu, HWindow);
    if (MenuBar == NULL)
        return FALSE;
    MenuBar->CreateWnd(HWindow);
    SetWindowPos(MenuBar->GetHWND(), NULL, 0, 0, 0, 0, SWP_NOZORDER | SWP_NOSIZE | SWP_SHOWWINDOW);

    // read the parameters for laying out the window
    GetLayoutParams();

    if (DialogWidth != -1 && DialogHeight != -1)
    {
        SetWindowPos(HWindow, NULL, 0, 0, DialogWidth, DialogHeight, SWP_NOMOVE | SWP_NOZORDER);
        if (Maximized)
            ShowWindow(HWindow, SW_MAXIMIZE);
    }

    LayoutControls();
    ShowControls();
    Preview->InitColumns();
    Preview->SetItemCount(0, 0, 0);

    // attach the SalGUI controls to the buttons
    SalGUI->AttachButton(HWindow, IDOK, BTF_DROPDOWN);
    SalGUI->ChangeToArrowButton(HWindow, IDB_NEWNAME);
    SalGUI->ChangeToArrowButton(HWindow, IDB_SEARCH);
    SalGUI->ChangeToArrowButton(HWindow, IDB_REPLACE);

    UpdateManualModeFont();
    SendMessage(ManualEdit->HWindow, EM_LIMITTEXT, 0, 0);
    SendMessage(ManualEdit->HWindow, EM_FMTLINES, FALSE, 0);

    SG->MultiMonCenterWindow(HWindow, SG->GetMainWindowHWND(), FALSE);

    TransferData(ttDataToWindow);

    ReloadSourceFiles();
    return TRUE;
}

void CRenamerDialog::Destroy()
{
    CALL_STACK_MESSAGE1("CRenamerDialog::Destroy()");
    // store the window dimensions
    WINDOWPLACEMENT wndpl;
    wndpl.length = sizeof(WINDOWPLACEMENT);
    if (GetWindowPlacement(HWindow, &wndpl))
    {
        DialogWidth = wndpl.rcNormalPosition.right - wndpl.rcNormalPosition.left;
        DialogHeight = wndpl.rcNormalPosition.bottom - wndpl.rcNormalPosition.top;
        Maximized = wndpl.showCmd == SW_SHOWMAXIMIZED;
    }
    if (MenuBar)
    {
        SalGUI->DestroyMenuBar(MenuBar);
        MenuBar = NULL;
    }
    if (MainMenu)
    {
        SalGUI->DestroyMenuPopup(MainMenu);
        MainMenu = NULL;
    }

    // release the handle; otherwise the ListView would drag it to hell with it
    if (Preview)
        ListView_SetImageList(Preview->HWindow, NULL, LVSIL_SMALL);

    // release the data before the window closes; otherwise the Salamander thread
    // could take us down before it finishes
    RenamedFiles.DestroyMembers();
    NotRenamedFiles.DestroyMembers();
    SourceFiles.DestroyMembers();
    if (Preview)
        Preview->SetItemCount(0, 0, 0);

    if (ZeroOnDestroy != NULL)
        *ZeroOnDestroy = NULL;
}

void CRenamerDialog::GetDlgItemWindowRect(HWND wnd, LPRECT rect)
{
    CALL_STACK_MESSAGE_NONE
    GetWindowRect(wnd, rect);
    POINT p;
    p.x = rect->left;
    p.y = rect->top;
    ScreenToClient(HWindow, &p);
    rect->left = p.x;
    rect->top = p.y;
    p.x = rect->right;
    p.y = rect->bottom;
    ScreenToClient(HWindow, &p);
    rect->right = p.x;
    rect->bottom = p.y;
}

void CRenamerDialog::GetDlgItemWindowRect(int id, LPRECT rect)
{
    CALL_STACK_MESSAGE_NONE
    GetDlgItemWindowRect(GetDlgItem(HWindow, id), rect);
}

BOOL CALLBACK
CRenamerDialog::MoveControls(HWND hwnd, LPARAM lParam)
{
    CALL_STACK_MESSAGE2("CRenamerDialog::MoveControls(, 0x%IX)", lParam);
    CRenamerDialog* rd = (CRenamerDialog*)lParam;
    if (hwnd != rd->MenuBar->GetHWND() && GetParent(hwnd) == rd->HWindow)
    {
        RECT r;
        rd->GetDlgItemWindowRect(hwnd, &r);
        SetWindowPos(hwnd, NULL, r.left, r.top + rd->MenuDY, 0, 0, SWP_NOZORDER | SWP_NOSIZE);
    }
    return TRUE;
}

void CRenamerDialog::GetLayoutParams()
{
    CALL_STACK_MESSAGE1("CFindDialog::GetLayoutParams()");
    RECT wr;
    GetWindowRect(HWindow, &wr);
    MinDlgW = wr.right - wr.left;
    MinDlgH = wr.bottom - wr.top;

    MenuDY = MenuBar->GetNeededHeight();
    RECT cr;
    GetClientRect(HWindow, &cr);

    // move all controls in the window by the menu height
    EnumChildWindows(HWindow, MoveControls, (LPARAM)this);

    RECT r;
    GetDlgItemWindowRect(IDOK, &r);
    RenameRX = cr.right - r.left;
    RenameY = r.top;

    GetDlgItemWindowRect(IDC_NEWNAME, &r);
    CombosLX = r.left;
    CombosRX = cr.right - r.right - 1;
    CombosDY = 0; // calculated later; the dropdown size is included here

    GetDlgItemWindowRect(IDB_NEWNAME, &r);
    ArrowRX = cr.right - r.left;
    NameArrowY = r.top;

    GetDlgItemWindowRect(IDB_SEARCH, &r);
    SearchArrowY = r.top;

    GetDlgItemWindowRect(IDB_REPLACE, &r);
    ReplaceArrowY = r.top;

    GetDlgItemWindowRect(IDS_MANSEP, &r);
    NameRuleLX = r.left;
    RuleRX = cr.right - r.right - 1;
    RuleDY = r.bottom - r.top;

    GetDlgItemWindowRect(IDS_REPLACESEP, &r);
    ReplaceRuleLX = r.left;

    GetDlgItemWindowRect(IDS_CHANGECASESEP, &r);
    CaseRuleLX = r.left;

    GetDlgItemWindowRect(IDE_MANUAL, &r);
    ManualLX = r.left;
    ManualDY = r.bottom - r.top;

    GetDlgItemWindowRect(IDS_COUNT, &r);
    CountRX = cr.right - r.left;
    CountY = r.top;

    GetDlgItemWindowRect(IDL_PREVIEW, &r);
    PreviewY = r.top;
}

void CRenamerDialog::LayoutControls()
{
    CALL_STACK_MESSAGE1("CRenamerDialog::LayoutControls()");
    if (CombosDY == 0)
    {
        RECT r;
        GetWindowRect(GetDlgItem(HWindow, IDC_NEWNAME), &r);
        CombosDY = r.bottom - r.top;
    }

    RECT cr;
    GetClientRect(HWindow, &cr);

    HDWP hdwp = BeginDeferWindowPos(15);
    if (hdwp != NULL)
    {
        // size the menu
        hdwp = DeferWindowPos(hdwp, MenuBar->GetHWND(), NULL, 0, 0, cr.right, MenuDY,
                              SWP_NOZORDER | SWP_NOMOVE);

        // size the menu
        hdwp = DeferWindowPos(hdwp, GetDlgItem(HWindow, IDS_MENUSEP), NULL, 0, 0, cr.right, RuleDY,
                              SWP_NOZORDER | SWP_NOMOVE);

        // position the Rename button
        hdwp = DeferWindowPos(hdwp, GetDlgItem(HWindow, IDOK), NULL,
                              cr.right - RenameRX, RenameY, 0, 0,
                              SWP_NOZORDER | SWP_NOSIZE);

        // size the Manual Mode rule
        hdwp = DeferWindowPos(hdwp, GetDlgItem(HWindow, IDS_MANSEP), NULL,
                              0, 0, cr.right - NameRuleLX - RuleRX, RuleDY,
                              SWP_NOZORDER | SWP_NOMOVE);

        // size the New Name combo box
        hdwp = DeferWindowPos(hdwp, GetDlgItem(HWindow, IDC_NEWNAME), NULL,
                              0, 0, cr.right - CombosLX - CombosRX, CombosDY,
                              SWP_NOZORDER | SWP_NOMOVE);

        // position the New Name arrow button
        hdwp = DeferWindowPos(hdwp, GetDlgItem(HWindow, IDB_NEWNAME), NULL,
                              cr.right - ArrowRX, NameArrowY, 0, 0,
                              SWP_NOZORDER | SWP_NOSIZE);

        // size the Replace rule
        hdwp = DeferWindowPos(hdwp, GetDlgItem(HWindow, IDS_REPLACESEP), NULL,
                              0, 0, cr.right - ReplaceRuleLX - RuleRX, RuleDY,
                              SWP_NOZORDER | SWP_NOMOVE);

        // size the Search For combo box
        hdwp = DeferWindowPos(hdwp, GetDlgItem(HWindow, IDC_SEARCH), NULL,
                              0, 0, cr.right - CombosLX - CombosRX, CombosDY,
                              SWP_NOZORDER | SWP_NOMOVE);

        // position the Search For arrow button
        hdwp = DeferWindowPos(hdwp, GetDlgItem(HWindow, IDB_SEARCH), NULL,
                              cr.right - ArrowRX, SearchArrowY, 0, 0,
                              SWP_NOZORDER | SWP_NOSIZE);

        // size the Replace combo box
        hdwp = DeferWindowPos(hdwp, GetDlgItem(HWindow, IDC_REPLACE), NULL,
                              0, 0, cr.right - CombosLX - CombosRX, CombosDY,
                              SWP_NOZORDER | SWP_NOMOVE);

        // position the Replace arrow button
        hdwp = DeferWindowPos(hdwp, GetDlgItem(HWindow, IDB_REPLACE), NULL,
                              cr.right - ArrowRX, ReplaceArrowY, 0, 0,
                              SWP_NOZORDER | SWP_NOSIZE);

        // size the Case rule
        hdwp = DeferWindowPos(hdwp, GetDlgItem(HWindow, IDS_CHANGECASESEP), NULL,
                              0, 0, cr.right - CaseRuleLX - RuleRX, RuleDY,
                              SWP_NOZORDER | SWP_NOMOVE);

        // position the Count text
        hdwp = DeferWindowPos(hdwp, GetDlgItem(HWindow, IDS_COUNT), NULL,
                              cr.right - CountRX, CountY, 0, 0,
                              SWP_NOZORDER | SWP_NOSIZE);

        // size the manual edit control
        hdwp = DeferWindowPos(hdwp, ManualEdit->HWindow, NULL,
                              0, 0, cr.right - ManualLX - RuleRX, ManualDY,
                              SWP_NOZORDER | SWP_NOMOVE);

        // size the list view
        hdwp = DeferWindowPos(hdwp, GetDlgItem(HWindow, IDL_PREVIEW), NULL,
                              0, 0, cr.right, cr.bottom - PreviewY,
                              SWP_NOZORDER | SWP_NOMOVE);

        EndDeferWindowPos(hdwp);
    }
}

void CRenamerDialog::UpdateMenuItems()
{
    CALL_STACK_MESSAGE1("CRenamerDialog::UpdateMenuItems()");
    CGUIMenuPopupAbstract* subMenu = MainMenu->GetSubMenu(CMD_FILEPOPUP, FALSE);
    if (subMenu)
    {
        subMenu->EnableItem(CMD_UNDO, FALSE, UndoStack.Count);
    }

    subMenu = MainMenu->GetSubMenu(CMD_EDITPOPUP, FALSE);
    if (subMenu)
    {
        subMenu->EnableItem(CMD_STORELIST, FALSE, ManualMode);
        subMenu->EnableItem(CMD_LOADLIST, FALSE, ManualMode);
        subMenu->EnableItem(CMD_EDIT, FALSE, ManualMode);
        subMenu->EnableItem(CMD_FILTER, FALSE, ManualMode);
    }

    subMenu = MainMenu->GetSubMenu(CMD_VIEWPOPUP, FALSE);
    if (subMenu)
    {
        subMenu->CheckRadioItem(CMD_SORTOLD, CMD_SORTPATH, Preview->GetSortCommand(SortBy), FALSE);
        int cmd = CMD_ALLFILES;
        if (ProcessRenamed && !ProcessNotRenamed)
            cmd = CMD_RENAMED;
        if (!ProcessRenamed && ProcessNotRenamed)
            cmd = CMD_NOTRENAMED;
        subMenu->CheckRadioItem(CMD_ALLFILES, CMD_NOTRENAMED, cmd, FALSE);
    }

    subMenu = MainMenu->GetSubMenu(CMD_OPTIONSPOPUP, FALSE);
    if (subMenu)
    {
        if (RootLen == 0)
            subMenu->EnableItem(CMD_RELATIVEPATH, FALSE, FALSE);
        subMenu->CheckRadioItem(CMD_FILENAMES, CMD_FULLPATH,
                                CMD_FILENAMES + RenamerOptions.Spec, FALSE);
        subMenu->CheckItem(CMD_RMSOURCEPATH, FALSE, RemoveSourcePath);
    }

    // subMenu = subMenu->GetSubMenu(CMD_FONTPOPUP, FALSE);
    // if (subMenu)
    //   subMenu->CheckItem(CMD_AUTOFONT, FALSE, !UseCustomFont);
}

void CRenamerDialog::UpdateManualModeFont()
{
    CALL_STACK_MESSAGE1("CRenamerDialog::UpdateManualModeFont()");
    SendMessage(ManualEdit->HWindow, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), !UseCustomFont);
    if (UseCustomFont)
    {
        if (ManualModeHFont)
            DeleteObject(ManualModeHFont);
        ManualModeHFont = CreateFontIndirect(&ManualModeLogFont);
        SendMessage(ManualEdit->HWindow, WM_SETFONT, (WPARAM)ManualModeHFont, UseCustomFont);
    }
}

void CRenamerDialog::ShowControls()
{
    CALL_STACK_MESSAGE1("CRenamerDialog::ShowControls()");
    DWORD show = ManualMode ? SW_HIDE : SW_SHOW;
    DWORD hide = ManualMode ? SW_SHOW : SW_HIDE;

    ShowWindow(GetDlgItem(HWindow, IDS_LABELNEWNAME), show);
    ShowWindow(GetDlgItem(HWindow, IDC_NEWNAME), show);
    ShowWindow(GetDlgItem(HWindow, IDB_NEWNAME), show);

    ShowWindow(GetDlgItem(HWindow, IDS_LABELREPLACE), show);
    ShowWindow(GetDlgItem(HWindow, IDS_REPLACESEP), show);

    ShowWindow(GetDlgItem(HWindow, IDS_LABELSEARCHFOR), show);
    ShowWindow(GetDlgItem(HWindow, IDC_SEARCH), show);
    ShowWindow(GetDlgItem(HWindow, IDB_SEARCH), show);

    ShowWindow(GetDlgItem(HWindow, IDS_LABELREPLACEWITH), show);
    ShowWindow(GetDlgItem(HWindow, IDC_REPLACE), show);
    ShowWindow(GetDlgItem(HWindow, IDB_REPLACE), show);

    ShowWindow(GetDlgItem(HWindow, IDC_CASESENSITIVE), show);
    ShowWindow(GetDlgItem(HWindow, IDC_WHOLEWORDS), show);
    ShowWindow(GetDlgItem(HWindow, IDC_GLOBAL), show);
    ShowWindow(GetDlgItem(HWindow, IDC_REGEXP), show);
    ShowWindow(GetDlgItem(HWindow, IDC_EXCLUDEEXT), show);

    ShowWindow(GetDlgItem(HWindow, IDS_LABELCASE), show);
    ShowWindow(GetDlgItem(HWindow, IDS_CHANGECASESEP), show);
    ShowWindow(GetDlgItem(HWindow, IDS_LABELNAME), show);
    ShowWindow(GetDlgItem(HWindow, IDC_NAMECASE), show);
    ShowWindow(GetDlgItem(HWindow, IDS_LABELEXT), show);
    ShowWindow(GetDlgItem(HWindow, IDC_EXTCASE), show);
    ShowWindow(GetDlgItem(HWindow, IDC_PATHPART), show);

    ShowWindow(GetDlgItem(HWindow, IDE_MANUAL), hide);
}

void CRenamerDialog::SetWait(BOOL wait)
{
    CALL_STACK_MESSAGE_NONE
    if (wait)
        SetCursor(LoadCursor(NULL, IDC_WAIT));
    else
        SetCursor(LoadCursor(NULL, IDC_ARROW));
    WaitCursor = wait;
}

void CRenamerDialog::LoadSelection()
{
    CALL_STACK_MESSAGE1("CRenamerDialog::LoadSelection()");
    int files = 0, dirs = 0;
    SG->GetPanelSelection(PANEL_SOURCE, &files, &dirs);

    // feature 207 / 529: a panel folder that does not fit Root (REN_MAX_NAME bytes) or the longest path
    // Windows takes is refused before the dialog opens (menu.cpp, on this same thread just before);
    // defensive - nothing is loaded, never "\name"
    if (!SG->GetPanelPath(PANEL_SOURCE, Root, REN_MAX_NAME, NULL, NULL) || !SalPathFitsU8(Root, SAL_PATHFIT_EXTENDED))
    {
        Root[0] = 0;
        RootLen = 0;
        return;
    }
    RootLen = (int)strlen(Root);

    // load the selection from the panel
    const CFileData* fd;
    BOOL isDir = FALSE;
    if (files + dirs == 0)
    {
        fd = SG->GetPanelFocusedItem(PANEL_SOURCE, &isDir);
        NotRenamedFiles.Add(new CSourceFile(fd, Root, RootLen, isDir));
    }
    else
    {
        int i = 0;
        while ((fd = SG->GetPanelSelectedItem(PANEL_SOURCE, &i, &isDir)) != NULL)
            NotRenamedFiles.Add(new CSourceFile(fd, Root, RootLen, isDir));
    }
}

// feature 388: is a selected (or focused) folder item a junction / directory link? The panel's data
// has its attributes but not its reparse tag: a folder listed with the reparse bit is looked up once
// (FindFirstFileW on its own name lists its own entry, tag in dwReserved0); a failed look-up is a
// link (fail closed, SalListedDirIsLink). A folder without the bit is plain - no system call.
static BOOL SelectedDirIsLink(const CSourceFile* item)
{
    if ((item->Attr & FILE_ATTRIBUTE_REPARSE_POINT) == 0)
        return FALSE;
    WIN32_FIND_DATAW fd;
    WCHAR* wName = SplU8ToWExtAlloc(item->FullName);
    HANDLE h = wName != NULL ? FindFirstFileW(wName, &fd) : INVALID_HANDLE_VALUE;
    free(wName);
    if (h == INVALID_HANDLE_VALUE)
        return SalListedDirIsLink(item->Attr, FALSE, 0);
    FindClose(h);
    return SalListedDirIsLink(fd.dwFileAttributes, TRUE, fd.dwReserved0);
}

void CRenamerDialog::ReloadSourceFiles()
{
    CALL_STACK_MESSAGE1("CRenamerDialog::ReloadSourceFiles()");
    SourceFilesNeedUpdate = FALSE;
    SourceFilesValid = FALSE;
    SourceFiles.DestroyMembers();

    // tell the list view the new item count
    // Preview->SetItemCount(0, 0, 3);

    char mask[MAX_GROUPMASK];
    BOOL subdirs =
        SendDlgItemMessage(HWindow, IDC_SUBDIRS, BM_GETCHECK, 0, 0) == BST_CHECKED;

    // feature 104: the mask is read as UTF-16 and used as UTF-8 like the names it is matched
    // against - GetDlgItemText A turned a character outside the code page into '?', which is a
    // WILDCARD in a mask ("<U+0444>*.jpg" became "?*.jpg": other files were selected for renaming),
    // and a best-fit look-alike selected the look-alike's files. A mask that does not fit
    // selects nothing, as an empty one does.
    mask[0] = 0;
    char* maskU8 = GetWindowTextU8Alloc(GetDlgItem(HWindow, IDC_MASK));
    if (maskU8 != NULL && strlen(maskU8) < MAX_GROUPMASK)
        strcpy(mask, maskU8);
    free(maskU8);
    if (mask[0] == 0)
    {
        Preview->SetItemCount(0, 0, 2);
        SalSetDlgItemTextU8(HWindow, IDS_COUNT, "");
        return;
    }

    SalMaskGroup->SetMasksString(mask, FALSE);
    int err;
    if (!SalMaskGroup->PrepareMasks(err))
    {
        Preview->SetItemCount(0, 0, 2);
        SalSetDlgItemTextU8(HWindow, IDS_COUNT, "");
        return;
    }

    // feature 282: the folders are read in REN_MAX_NAME bytes (the longest path in UTF-8) - with
    // char[MAX_PATH] an item found below a folder was refused at 260 bytes, a selected one accepted
    char* pathBuf = (char*)malloc(REN_MAX_NAME);
    if (pathBuf == NULL)
    {
        Error(IDS_LOWMEM);
        Preview->SetItemCount(0, 0, 2);
        SalSetDlgItemTextU8(HWindow, IDS_COUNT, "");
        return;
    }

    if (!FocusHWnd)
        FocusHWnd = GetFocus();

    SetWait(TRUE);

    EnableWindow(HWindow, FALSE);

    BOOL success = TRUE;
    strcpy(pathBuf, Root); // both REN_MAX_NAME bytes (feature 529)
    SkipAllLongNames = FALSE;
    SkipAllBadDirs = FALSE;
    TRACE_I("start reading files");
    GetAsyncKeyState(VK_ESCAPE); // init GetAsyncKeyState
    int dirs = 0;
    LastUpdateTime = GetTickCount();
    int i, j;
    for (i = j = 0;
         ProcessRenamed && i < RenamedFiles.Count ||
         ProcessNotRenamed && j < NotRenamedFiles.Count;)
    {

        CSourceFile* item =
            ProcessRenamed && i < RenamedFiles.Count ? RenamedFiles[i++] : NotRenamedFiles[j++];
        // feature 388: a selected folder that is a junction / directory link is listed as an item
        // (the else branch), never walked - its target lies outside the selection (as the core's
        // Change Case with subdirectories, 213)
        if (subdirs && item->IsDir && !SelectedDirIsLink(item))
        {
            // feature 209: the folder where the item IS (its FullName), not Root + its name - a renamed
            // folder may lie elsewhere (a full-path run empties Root: "name\*.*" was read relative to
            // the current folder; a relative-path rename "a" -> "sub\a" listed another folder "Root\a")
            int dirLen = (int)(item->Name - item->FullName);
            if (dirLen > 0 && item->FullName[dirLen - 1] == '\\')
                dirLen--;
            if (dirLen > 0 && dirLen + 2 <= REN_MAX_NAME)
            {
                memcpy(pathBuf, item->FullName, dirLen);
                pathBuf[dirLen] = 0;
                if (dirLen == 2 && pathBuf[1] == ':') // "C:" -> "C:\" (the root)
                {
                    pathBuf[2] = '\\';
                    pathBuf[3] = 0;
                }
                success = LoadSubdir(pathBuf, item->Name);
            }
            else // its folder does not fit the buffer: refused as LoadSubdir refuses a long path
            {
                BOOL skip;
                FileError(HWindow, item->FullName, IDS_TOOLONGPATH, FALSE, &skip, &SkipAllLongNames, IDS_ERROR);
                success = skip;
            }
            if (!success)
                break;
        }
        else
        {
            if (SalMaskGroup->AgreeMasks(item->Name, item->IsDir ? NULL : item->Ext))
            {
                SourceFiles.Add(new CSourceFile(item));
                if (item->IsDir)
                    dirs++;
            }
        }
        MSG msg;
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) // feature 104: a wide loop, see CRenamerDialogThread::Body
        {
            if (!IsMenuBarMessage(&msg) && !IsDialogMessageW(HWindow, &msg))
            {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        if (SourceFilesNeedUpdate)
        {
            success = FALSE;
            break;
        }
    }
    free(pathBuf);
    LastUpdateTime = GetTickCount() - LastUpdateTime;
    TRACE_I("finished reading files");

    if (success)
    {
        SourceFilesValid = TRUE;

        // feature 388: LoadSubdir lists directory links as folder items too - count them all
        dirs = 0;
        for (int k = 0; k < SourceFiles.Count; k++)
        {
            if (SourceFiles[k]->IsDir)
                dirs++;
        }

        // tell the list view the new item count
        Preview->SetItemCount(SourceFiles.Count, LVSICF_NOSCROLL, 1);

        if (SourceFiles.Count > 0)
        {
            char buf[SAL_SHORTTEXT_U8];
            WCHAR bufW[SAL_SHORTTEXT_U8];
            SG->ExpandPluralFilesDirsU8(buf, _countof(buf), SourceFiles.Count - dirs, dirs,
                                        epfdmNormal, FALSE);
            if (SplU8ToW(buf, bufW, _countof(bufW)) == 0)
                bufW[0] = 0;
            SetDlgItemTextW(HWindow, IDS_COUNT, bufW);
        }
        else
            SalSetDlgItemTextU8(HWindow, IDS_COUNT, "");

        if (ManualMode)
        {
            ManualMode = ReloadManualModeEdit();
            if (!ManualMode)
            {
                SendDlgItemMessage(HWindow, IDC_MANUAL, BM_SETCHECK, BST_UNCHECKED, 0);
                ShowControls();
            }
        }
    }
    else
    {
        SourceFiles.DestroyMembers();
        if (subdirs)
        {
            if (!SourceFilesNeedUpdate)
            {
                // drop the subdirs flag and load SourceFiles without recursion
                SendDlgItemMessage(HWindow, IDC_SUBDIRS, BM_SETCHECK, BST_UNCHECKED, 0);
                ReloadSourceFiles();
            }
        }
        else
        {
            Preview->SetItemCount(0, 0, 4);
            SalSetDlgItemTextU8(HWindow, IDS_COUNT, "");
        }
    }

    SortBy = -1;

    EnableWindow(HWindow, TRUE);
    if (FocusHWnd)
    {
        SetFocus(FocusHWnd);
        FocusHWnd = NULL;
    }

    SetWait(FALSE);
}

// feature 529: "Include subdirectories" walks the tree in a loop over a heap stack of open folders
// (standing rule 528: 4,000 nested folders overflowed the stack of 282's recursion), with no depth
// limit: a folder is refused as a too long path (Skip / Skip all / Cancel) only when its path does
// not fit what Windows accepts (32,767 UTF-16 units in the long form, SalPathJoinFitsU8).
struct CRenWalkLevel
{
    HANDLE Find; // the folder's listing, open while the walk is inside it
    int PathLen; // bytes of the folder's path in the walk's path buffer
};

struct CRenWalkState
{
    WIN32_FIND_DATAW Fd;         // the entry being processed (of the innermost open folder)
    char FileName[3 * MAX_PATH]; // Fd.cFileName in UTF-8 (a component: 255 units)
    CRenWalkLevel* Levels;       // the open folders, outermost first
    int Count;
    int Capacity;

    CRenWalkState() : Levels(NULL), Count(0), Capacity(0) {}
    ~CRenWalkState()
    {
        for (int i = 0; i < Count; i++)
            FindClose(Levels[i].Find);
        free(Levels);
    }
    BOOL Push(HANDLE find, int pathLen)
    {
        if (Count == Capacity)
        {
            int capacity = Capacity == 0 ? 64 : 2 * Capacity;
            CRenWalkLevel* levels = (CRenWalkLevel*)realloc(Levels, capacity * sizeof(CRenWalkLevel));
            if (levels == NULL)
                return FALSE;
            Levels = levels;
            Capacity = capacity;
        }
        Levels[Count].Find = find;
        Levels[Count].PathLen = pathLen;
        Count++;
        return TRUE;
    }
};

BOOL CRenamerDialog::LoadSubdir(char* path, const char* subdir)
{
    CALL_STACK_MESSAGE2("CRenamerDialog::LoadSubdir(, %s)", subdir);
    // 'path' holds REN_MAX_NAME bytes (enough for any path Windows accepts); it is the folder that
    // holds 'subdir' and is restored before returning
    int basePathLen = (int)strlen(path);
    CRenWalkState* walk = new CRenWalkState;
    if (walk == NULL)
    {
        Error(IDS_LOWMEM);
        return FALSE;
    }
    struct CFreeWalk
    {
        CRenWalkState* P;
        ~CFreeWalk() { delete P; }
    } freeWalk = {walk};
    WIN32_FIND_DATAW& fd = walk->Fd;
    char* fileName = walk->FileName;

    // opens the folder 'name' inside 'path' and pushes it (its first entry is in 'fd'):
    // 1 = opened, 0 = skipped (refused or unreadable, the user chose Skip), -1 = cancel the walk
    auto openLevel = [&](const char* name) -> int
    {
        int parentLen = (int)strlen(path);
        BOOL appended = SG->SalPathAppend(path, name, REN_MAX_NAME);
        if (!appended || !SalPathJoinFitsU8(path, "*.*") || !SG->SalPathAppend(path, "*.*", REN_MAX_NAME))
        {
            // the folder's whole path when the buffer holds it (it only does not fit the system's limit)
            BOOL skip;
            FileError(HWindow, appended ? path : name, IDS_TOOLONGPATH, FALSE, &skip, &SkipAllLongNames, IDS_ERROR);
            path[parentLen] = 0;
            return skip ? 0 : -1;
        }
        HANDLE hFind;
        for (;;)
        {
            WCHAR* wPath = SplU8ToWExtAlloc(path);
            hFind = wPath != NULL ? FindFirstFileW(wPath, &fd) : INVALID_HANDLE_VALUE;
            free(wPath);
            if (hFind != INVALID_HANDLE_VALUE)
                break;
            BOOL skip;
            if (!FileError(HWindow, path, IDS_ERRREADDIR, TRUE, &skip, &SkipAllBadDirs, IDS_ERROR))
            {
                path[parentLen] = 0;
                return skip ? 0 : -1;
            }
        }
        SG->CutDirectory(path); // trim the *.* wildcard
        if (!walk->Push(hFind, (int)strlen(path)))
        {
            FindClose(hFind);
            path[parentLen] = 0;
            Error(IDS_LOWMEM);
            return -1;
        }
        return 1;
    };

    int opened = openLevel(subdir);
    if (opened <= 0)
    {
        path[basePathLen] = 0;
        return opened == 0;
    }

    BOOL ret = TRUE;
    while (walk->Count > 0)
    {
        // 'fd' is the current entry of the innermost open folder, 'path' that folder
        int pathLen = walk->Levels[walk->Count - 1].PathLen;
        path[pathLen] = 0;

        // check for ESC
        if ((GetAsyncKeyState(VK_ESCAPE) & 0x8001) &&
            GetForegroundWindow() == HWindow)
        {
            MSG msg; // discard the buffered ESC key
            while (PeekMessage(&msg, NULL, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE))
                ;
            if (SG->SalMessageBox(HWindow, LoadStrU8(IDS_CANCELCNFRM),
                                  LoadStrU8(IDS_QUESTION), MB_YESNOCANCEL | MB_ICONQUESTION) == IDYES)
            {
                ret = FALSE;
                break;
            }
            while (GetAsyncKeyState(VK_ESCAPE) & 0x8001)
                Sleep(1);
        }

        MSG msg;
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) // feature 104: a wide loop, see CRenamerDialogThread::Body
        {
            if (!IsMenuBarMessage(&msg) && !IsDialogMessageW(HWindow, &msg))
            {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }

        if (SourceFilesNeedUpdate)
        {
            ret = FALSE;
            break;
        }

        if (GetTickCount() - LastUpdateTime > 2000)
        {
            Preview->SetItemCount(0, 0, 3);
        }

        if (SplWToU8(fd.cFileName, fileName, (int)sizeof(walk->FileName)) == 0)
            fileName[0] = 0; // name we cannot represent in UTF-8 (should not happen)

        if (fileName[0] != 0 && strcmp(fileName, ".") && strcmp(fileName, ".."))
        {
            CSourceFile* item = NULL;
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                SalListedDirIsLink(fd.dwFileAttributes, TRUE, fd.dwReserved0))
            {
                // feature 388: a junction / directory symbolic link / mount point (the listed tag,
                // fail closed) is never walked - its target's files lie outside the selection and a
                // link back up listed the same files once per level; the link itself is an item,
                // its name matched against the mask as a selected folder's (AgreeMasks with no
                // extension given takes it from the name: "j.txt" matches "*.txt")
                if (SalMaskGroup->AgreeMasks(fileName, NULL))
                    item = new CSourceFile(fd, fileName, path, pathLen, TRUE);
            }
            else if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            {
                int r = openLevel(fileName);
                if (r < 0)
                {
                    ret = FALSE;
                    break;
                }
                if (r > 0)
                    continue; // 'fd' holds the first entry of the folder just opened
            }
            else
            {
                char* ext = strrchr(fileName, '.');
                if (!ext)
                    ext = fileName + strlen(fileName); // ".cvspass" is an extension in Windows
                else
                    ext++;

                if (SalMaskGroup->AgreeMasks(fileName, ext))
                    item = new CSourceFile(fd, fileName, path, pathLen);
            }
            if (item != NULL && item->FullName == NULL) // no memory for its name
            {
                delete item;
                Error(IDS_LOWMEM);
                ret = FALSE;
                break;
            }
            if (item != NULL)
            {
                // feature 529: the limit Windows sets (the item was listed, so it nearly always fits)
                if (SalPathFitsU8(item->FullName, SAL_PATHFIT_EXTENDED))
                    SourceFiles.Add(item);
                else
                {
                    BOOL skip;
                    FileError(HWindow, item->FullName, IDS_TOOLONGPATH, FALSE,
                              &skip, &SkipAllLongNames, IDS_ERROR);
                    delete item;
                    if (!skip)
                    {
                        ret = FALSE;
                        break;
                    }
                }
            }
        }

        // the next entry: of this folder, or of the folders around it once it is listed whole
        BOOL cancel = FALSE;
        while (walk->Count > 0)
        {
            CRenWalkLevel& level = walk->Levels[walk->Count - 1];
            path[level.PathLen] = 0;
            BOOL more = TRUE;
            while (!FindNextFileW(level.Find, &fd))
            {
                BOOL skip = TRUE;
                if (GetLastError() == ERROR_NO_MORE_FILES ||
                    !FileError(HWindow, path, IDS_ERRREADDIR, TRUE,
                               &skip, &SkipAllBadDirs, IDS_ERROR))
                {
                    if (!skip)
                        cancel = TRUE;
                    more = FALSE;
                    break;
                }
            }
            if (more)
                break;
            FindClose(level.Find);
            walk->Count--;
            if (cancel)
                break;
        }
        if (cancel)
        {
            ret = FALSE;
            break;
        }
    }

    path[basePathLen] = 0; // the folder that holds 'subdir' again
    return ret;
}

BOOL CRenamerDialog::ReloadManualModeEdit()
{
    CALL_STACK_MESSAGE1("CRenamerDialog::ReloadManualModeEdit()");
    if (!SourceFilesValid)
        return FALSE;

    TBuffer<char> buf(TRUE);
    int size = 0;
    char* name;
    int l;
    int i;
    for (i = 0; i < SourceFiles.Count; i++)
    {
        switch (RenamerOptions.Spec)
        {
        case rsFileName:
            name = SourceFiles[i]->Name;
            break;
        case rsRelativePath:
            name = StripRoot(SourceFiles[i]->FullName, RootLen);
            break;
        case rsFullPath:
            name = SourceFiles[i]->FullName;
            break;
        }
        l = (int)strlen(name);
        if (!buf.Reserve(size + l + 2))
            return Error(IDS_LOWMEM);
        memcpy(buf.Get() + size, name, l);
        buf.Get()[size + l] = '\r';
        buf.Get()[size + l + 1] = '\n';
        size += l + 2;
    }
    if (!buf.Reserve(size + 1))
        return Error(IDS_LOWMEM);
    buf.Get()[size] = 0;

    SetWindowTextU8(ManualEdit->HWindow, buf.Get()); // feature 104: the UTF-8 names as UTF-16 (WM_SETTEXT A showed them as mojibake)
    ManualLines.Invalidate();                        // feature 529: WM_SETTEXT of a multi-line edit sends no EN_CHANGE

    return TRUE;
}

void CRenamerDialog::OnEnterIdle()
{
    CALL_STACK_MESSAGE_NONE
    HWND focus = GetFocus();
    HWND mask = GetDlgItem(HWindow, IDC_MASK);
    if ((!SourceFilesValid || SourceFilesNeedUpdate) &&
        IsWindowEnabled(HWindow)
        /*(LastUpdateTime < 5000 || focus != mask && GetParent(focus) != mask)*/)
        ReloadSourceFiles();
    Preview->Update();
}

BOOL CRenamerDialog::IsMenuBarMessage(CONST MSG* lpMsg)
{
    CALL_STACK_MESSAGE1("CRenamerDialog::IsMenuBarMessage()");
    if (MenuBar == NULL)
        return FALSE;
    // feature 104: the dialog's message loops are wide (PeekMessageW), so WM_CHAR and
    // WM_SYSCHAR carry a UTF-16 unit; the menu bar (a core object behind the plug-in
    // interface) expects the code-page byte a code-page loop delivers - convert, exactly (no
    // best fit). A unit the code page lacks matches no mnemonic: not a menu bar message.
    if ((lpMsg->message == WM_CHAR || lpMsg->message == WM_SYSCHAR) && lpMsg->wParam >= 0x80)
    {
        WCHAR unit = (WCHAR)lpMsg->wParam;
        char byte[4];
        BOOL usedDefault = FALSE;
        if (WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, &unit, 1, byte, sizeof(byte), NULL, &usedDefault) != 1 ||
            usedDefault)
        {
            return FALSE;
        }
        MSG msg = *lpMsg;
        msg.wParam = (WPARAM)(unsigned char)byte[0];
        return MenuBar->IsMenuBarMessage(&msg);
    }
    return MenuBar->IsMenuBarMessage(lpMsg);
}

void CRenamerDialog::SetOptions(CRenamerOptions& options, char* mask,
                                BOOL subdirs, BOOL removeSourcePath)
{
    CALL_STACK_MESSAGE3("CRenamerDialog::SetOptions(, , %d, %d)", subdirs,
                        removeSourcePath);
    RenamerOptions = options;
    strcpy(Mask, mask);
    Subdirs = subdirs;
    RemoveSourcePath = removeSourcePath;

    if (RootLen <= 0 && RenamerOptions.Spec == rsRelativePath)
        RenamerOptions.Spec = rsFileName;

    TransferData(ttDataToWindow);
    Preview->Update(TRUE);
}

void CRenamerDialog::ResetOptions(BOOL soft)
{
    CALL_STACK_MESSAGE2("CRenamerDialog::ResetOptions(%d)", soft);
    RenamerOptions.Reset(soft);
    if (!soft)
    {
        Subdirs = FALSE;
        RemoveSourcePath = TRUE;
    }
    strcpy(Mask, DefMask);

    TransferData(ttDataToWindow);
    Preview->Update(TRUE);
}

BOOL CRenamerDialog::TransferForPreview()
{
    CALL_STACK_MESSAGE1("CRenamerDialog::TransferForPreview()");
    CTransferInfo ti(HWindow, ttDataFromWindow);
    ti.Quiet = TRUE; // feature 104: a text too long for its buffer shows as the preview's transfer error, no message box on every change

    TransferDontSaveHistory = TRUE;
    Transfer(ti);
    TransferDontSaveHistory = FALSE;

    return ti.IsGood();
}

void CRenamerDialog::Validate(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CRenamerDialog::Validate()");
    char mask[MAX_GROUPMASK];
    int err = 0;
    ti.EditLine(IDC_MASK, mask, MAX_GROUPMASK);
    SalMaskGroup->SetMasksString(mask, FALSE);
    if (strlen(mask) <= 0 || !SalMaskGroup->PrepareMasks(err))
    {
        SG->SalMessageBox(HWindow, LoadStrU8(IDS_INVALIDMASK), LoadStrU8(IDS_ERROR),
                          MB_OK | MB_ICONEXCLAMATION);
        ti.ErrorOn(IDE_START);
        MaskEdit->SetSel(err, err);
        return;
    }

    if (ManualMode)
    {
        // feature 529: the real lines (a line longer than 1,024 units wraps into display lines);
        // read again here - the rename takes its names from this reading
        ManualLines.Invalidate();
        if (!ManualLines.Load(ManualEdit->HWindow))
        {
            Error(IDS_LOWMEM);
            ti.ErrorOn(IDE_MANUAL);
            return;
        }
        // ignore empty lines at the end
        int lines = ManualLines.GetCountWithoutTrailingEmpty();
        if (lines != SourceFiles.Count)
        {
            SG->SalMessageBox(HWindow, LoadStrU8(IDS_BADLINECOUNT), LoadStrU8(IDS_ERROR),
                              MB_OK | MB_ICONEXCLAMATION);
            ti.ErrorOn(IDE_MANUAL);
            return;
        }
    }
}

void CRenamerDialog::Transfer(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CRenamerDialog::Transfer()");
    if (TransferDontSaveHistory)
    {
        ti.EditLine(IDC_MASK, Mask, MAX_GROUPMASK);
        // feature 529: the patterns up to 32,767 UTF-16 units (REN_MAX_PATTERN bytes)
        ti.EditLine(IDC_NEWNAME, RenamerOptions.NewName, REN_MAX_PATTERN);
        ti.EditLine(IDC_SEARCH, RenamerOptions.SearchFor, REN_MAX_PATTERN);
        ti.EditLine(IDC_REPLACE, RenamerOptions.ReplaceWith, REN_MAX_PATTERN);
    }
    else
    {
        HistoryComboBox(ti, IDC_MASK, Mask, MAX_GROUPMASK, MAX_HISTORY_ENTRIES, MaskHistory);
        // feature 529: the patterns up to 32,767 UTF-16 units (REN_MAX_PATTERN bytes)
        HistoryComboBox(ti, IDC_NEWNAME, RenamerOptions.NewName,
                        REN_MAX_PATTERN, MAX_HISTORY_ENTRIES, NewNameHistory);
        HistoryComboBox(ti, IDC_SEARCH, RenamerOptions.SearchFor,
                        REN_MAX_PATTERN, MAX_HISTORY_ENTRIES, SearchHistory);
        HistoryComboBox(ti, IDC_REPLACE, RenamerOptions.ReplaceWith,
                        REN_MAX_PATTERN, MAX_HISTORY_ENTRIES, ReplaceHistory);
    }
    ti.CheckBox(IDC_SUBDIRS, Subdirs);
    ti.CheckBox(IDC_CASESENSITIVE, RenamerOptions.CaseSensitive);
    ti.CheckBox(IDC_WHOLEWORDS, RenamerOptions.WholeWords);
    RenamerOptions.Global = !RenamerOptions.Global; // invert the value for the checkbox ti.CheckBox(IDC_GLOBAL, RenamerOptions.Global);
    ti.CheckBox(IDC_GLOBAL, RenamerOptions.Global);
    RenamerOptions.Global = !RenamerOptions.Global; // invert the value from the check box
    ti.CheckBox(IDC_REGEXP, RenamerOptions.RegExp);
    ti.CheckBox(IDC_EXCLUDEEXT, RenamerOptions.ExcludeExt);
    int caseCombos[] =
        {
            ccDontChange, IDS_CASE_DONTCHANGE,
            ccLower, IDS_CASE_LOWER,
            ccUpper, IDS_CASE_UPPER,
            ccMixed, IDS_CASE_MIXED,
            -1, -1};
    int fileCase = (int)RenamerOptions.FileCase;
    TransferCombo(ti, IDC_NAMECASE, caseCombos, fileCase);
    RenamerOptions.FileCase = (CChangeCase)fileCase;
    int extCase = (int)RenamerOptions.ExtCase;
    TransferCombo(ti, IDC_EXTCASE, caseCombos, extCase);
    RenamerOptions.ExtCase = (CChangeCase)extCase;
    ti.CheckBox(IDC_PATHPART, RenamerOptions.IncludePath);
}

INT_PTR
CRenamerDialog::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    SLOW_CALL_STACK_MESSAGE4("CRenamerDialog::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg,
                             wParam, lParam);
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        if (AlwaysOnTop)
            SetWindowPos(HWindow, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        DialogStackPush(HWindow);
        if (!Init())
            PostMessage(HWindow, WM_CLOSE, 0, 0);
        // the names are UTF-8 -> let the preview list re-ask for the notification format
        // (we want W, see WM_NOTIFYFORMAT)
        SendDlgItemMessage(HWindow, IDL_PREVIEW, WM_NOTIFYFORMAT, (WPARAM)HWindow, NF_REQUERY);
        return TRUE;
    }

    case WM_NOTIFYFORMAT:
    {
        if (lParam == NF_QUERY)
        { // we want the W notifications so that the UTF-8 names can be shown as Unicode
            SetWindowLongPtr(HWindow, DWLP_MSGRESULT, NFR_UNICODE);
            return TRUE;
        }
        break;
    }

    case WM_SIZE:
    {
        LayoutControls();
        break;
    }

    case WM_GETMINMAXINFO:
    {
        LPMINMAXINFO lpmmi = (LPMINMAXINFO)lParam;
        lpmmi->ptMinTrackSize.x = MinDlgW;
        lpmmi->ptMinTrackSize.y = MinDlgH;
        break;
    }

    case WM_COMMAND:
    {
        switch (LOWORD(wParam))
        {
        case CMD_VALIDATE:
        {
            TransferDontSaveHistory = TRUE;
            BOOL ret = ValidateData() && TransferData(ttDataFromWindow);
            TransferDontSaveHistory = FALSE;
            if (!ret)
                return TRUE;
            Rename(TRUE);
            return TRUE;
        }

        case IDOK:
        {
            if (!ValidateData() || !TransferData(ttDataFromWindow))
                return TRUE;
            // store the options
            LastOptions = RenamerOptions;
            strcpy(LastMask, Mask);
            LastSubdirs = Subdirs;
            LastRemoveSourcePath = RemoveSourcePath;

            Rename(FALSE);
            return TRUE;
        }

        case IDCANCEL:
        {
            MSGBOXEX_PARAMS mbp;
            memset(&mbp, 0, sizeof(mbp));
            mbp.HParent = HWindow;
            mbp.Text = (char*)LoadStrU8(IDS_CNFRM_CLOSE);
            mbp.Caption = LoadStrU8(IDS_PLUGINNAME);
            mbp.Flags = MB_YESNO | MB_ICONQUESTION | MSGBOXEX_ESCAPEENABLED;
            mbp.CheckBoxText = LoadStrU8(IDS_CNFRM_ESC_CLOSE2);
            BOOL dontShow = !ConfirmESCClose;
            mbp.CheckBoxValue = &dontShow;

            if (!IsWindowEnabled(HWindow) || ConfirmESCClose && SG->SalMessageBoxEx(&mbp) != IDYES)
            {
                ConfirmESCClose = !dontShow;
                return 0;
            }
            ConfirmESCClose = !dontShow;
            break;
        }

        case CMD_UNDO:
        {
            if (UndoStack.Count &&
                SG->SalMessageBox(HWindow, LoadStrU8(IDS_UNDOQUEST),
                                  LoadStrU8(IDS_QUESTION), MB_YESNO | MB_ICONQUESTION | MSGBOXEX_ESCAPEENABLED) == IDYES)
            {
                Undo();
            }
            return TRUE;
        }

        case IDC_MASK:
        {
            switch (HIWORD(wParam))
            {
            case CBN_EDITCHANGE:
            case CBN_SELENDOK:
                SourceFilesNeedUpdate = TRUE;
                break;
            }
            break;
        }

        case IDC_SUBDIRS:
        {
            ReloadSourceFiles();
            break;
        }

        case IDC_MANUAL:
        {
            ManualMode =
                SendMessage((HWND)lParam, BM_GETCHECK, 0, 0) == BST_CHECKED;
            if (ManualMode)
            {
                ManualMode = ReloadManualModeEdit();
                if (!ManualMode)
                    SendMessage((HWND)lParam, BM_SETCHECK, BST_UNCHECKED, 0);
            }
            ShowControls();
            Preview->SetDirty();
            break;
        }

        case IDC_NEWNAME:
        case IDC_SEARCH:
        case IDC_REPLACE:
        {
            if (HIWORD(wParam) == CBN_EDITCHANGE ||
                HIWORD(wParam) == CBN_SELENDOK)
                Preview->SetDirty();
            break;
        }

        case IDC_NAMECASE:
        case IDC_EXTCASE:
        {
            if (HIWORD(wParam) == CBN_SELENDOK)
                Preview->SetDirty();
            break;
        }

        case IDC_CASESENSITIVE:
        case IDC_WHOLEWORDS:
        case IDC_GLOBAL:
        case IDC_EXCLUDEEXT:
        case IDC_PATHPART:
        {
            Preview->SetDirty();
            break;
        }
        case IDC_REGEXP:
        {
            HWND wholeWords = GetDlgItem(HWindow, IDC_WHOLEWORDS);
            if (SendMessage((HWND)lParam, BM_GETCHECK, 0, 0) == BST_CHECKED)
            {
                SendMessage(wholeWords, BM_SETCHECK, BST_UNCHECKED, 0);
                EnableWindow(wholeWords, FALSE);
            }
            else
                EnableWindow(wholeWords, TRUE);

            Preview->SetDirty();
            break;
        }

        case IDE_MANUAL:
        {
            if (HIWORD(wParam) == EN_CHANGE)
            {
                ManualLines.Invalidate(); // feature 529
                Preview->SetDirty();
            }
            break;
        }

        case IDB_NEWNAME:
        {
            RECT r;
            char buffer[1024];
            GetWindowRect((HWND)lParam, &r);
            if (SelectVarStrVariable(HWindow, r.right, r.top, NewNameHelpMenu, buffer, TRUE))
                NewName->ReplaceText(buffer);
            break;
        }

        case IDB_SEARCH:
        {
            RECT r;
            char buffer[1024];
            GetWindowRect((HWND)lParam, &r);
            if (SelectVarStrVariable(HWindow, r.right, r.top, RegExpHelpMenu, buffer, FALSE))
            {
                SendDlgItemMessage(HWindow, IDC_REGEXP, BM_SETCHECK, BST_CHECKED, 0);
                HWND wholeWords = GetDlgItem(HWindow, IDC_WHOLEWORDS);
                SendMessage(wholeWords, BM_SETCHECK, BST_UNCHECKED, 0);
                EnableWindow(wholeWords, FALSE);
                SearchFor->ReplaceText(buffer);
            }
            break;
        }

        case IDB_REPLACE:
        {
            RECT r;
            char buffer[1024];
            GetWindowRect((HWND)lParam, &r);
            if (SelectVarStrVariable(HWindow, r.right, r.top, ReplaceHelpMenu, buffer, FALSE))
            {
                SendDlgItemMessage(HWindow, IDC_REGEXP, BM_SETCHECK, BST_CHECKED, 0);
                HWND wholeWords = GetDlgItem(HWindow, IDC_WHOLEWORDS);
                SendMessage(wholeWords, BM_SETCHECK, BST_UNCHECKED, 0);
                EnableWindow(wholeWords, FALSE);
                ReplaceWith->ReplaceText(buffer);
            }
            break;
        }

        case CMD_STORELIST:
        {
            if (ManualMode)
            {
                DWORD start = 0, end = -1;
                SendMessage(ManualEdit->HWindow, EM_GETSEL, WPARAM(&start), LPARAM(&end));
                SendMessage(ManualEdit->HWindow, EM_SETSEL, 0, -1);
                SendMessage(ManualEdit->HWindow, WM_COPY, 0, 0);
                SendMessage(ManualEdit->HWindow, EM_SETSEL, start, end);
                Preview->Update(TRUE);
                return TRUE;
            }
            break;
        }

        case CMD_LOADLIST:
        {
            if (ManualMode)
            {
                SendMessage(ManualEdit->HWindow, EM_SETSEL, 0, -1);
                SendMessage(ManualEdit->HWindow, WM_PASTE, 0, 0);
                Preview->Update(TRUE);
                SendMessage(HWindow, WM_USER_CARETMOVE, 0, 0);
                return TRUE;
            }
            break;
        }

        case CMD_EDIT:
        {
            if (ManualMode)
            {
                if (ExportToTempFile())
                {
                    if (ExecuteEditor(TempFile) &&
                        SG->SalMessageBox(HWindow, LoadStrU8(IDS_EXTEDIT),
                                          LoadStrU8(IDS_PLUGINNAME), MB_OKCANCEL | MB_ICONINFORMATION) == IDOK)
                    {
                        ImportFromTempFile();
                        Preview->Update(TRUE);
                        SendMessage(HWindow, WM_USER_CARETMOVE, 0, 0);
                    }
                    SG->CutDirectory(TempFile);
                    SG->RemoveTemporaryDir(TempFile);
                }
                return TRUE;
            }
            break;
        }

        case CMD_FILTER:
        {
            if (ManualMode)
            {
                char command[4096];
                command[0] = 0;
                if (CCommandDialog(HWindow, command).Execute() == IDOK)
                {
                    if (ExecuteCommand(command))
                    {
                        Preview->Update(TRUE);
                        SendMessage(HWindow, WM_USER_CARETMOVE, 0, 0);
                    }
                }
                return TRUE;
            }
            break;
        }

        case CMD_SORTOLD:
        {
            Preview->SortItems(CI_OLDNAME);
            SortBy = CI_OLDNAME;
            break;
        }

        case CMD_SORTSIZE:
        {
            Preview->SortItems(CI_SIZE);
            SortBy = CI_SIZE;
            break;
        }

        case CMD_SORTTIME:
        {
            Preview->SortItems(CI_TIME);
            SortBy = CI_TIME;
            break;
        }

        case CMD_SORTPATH:
        {
            Preview->SortItems(CI_PATH);
            SortBy = CI_PATH;
            break;
        }

        case CMD_ALLFILES:
        {
            ProcessRenamed = ProcessNotRenamed = TRUE;
            ReloadSourceFiles();
            break;
        }

        case CMD_RENAMED:
        {
            ProcessRenamed = TRUE;
            ProcessNotRenamed = FALSE;
            ReloadSourceFiles();
            break;
        }

        case CMD_NOTRENAMED:
        {
            ProcessRenamed = FALSE;
            ProcessNotRenamed = TRUE;
            ReloadSourceFiles();
            break;
        }

        case CMD_FILENAMES:
        {
            RenamerOptions.Spec = rsFileName;
            SortBy = -1;
            Preview->Update(TRUE);
            break;
        }

        case CMD_RELATIVEPATH:
        {
            if (RootLen > 0)
            {
                RenamerOptions.Spec = rsRelativePath;
                SortBy = -1;
                Preview->Update(TRUE);
            }
            break;
        }

        case CMD_FULLPATH:
        {
            RenamerOptions.Spec = rsFullPath;
            SortBy = -1;
            Preview->Update(TRUE);
            break;
        }

        case CMD_RMSOURCEPATH:
        {
            RemoveSourcePath = !RemoveSourcePath;
            break;
        }

            // case CMD_FONT:
            // {
            //   CHOOSEFONT cf;
            //   LOGFONT logFont = ManualModeLogFont;
            //   memset(&cf, 0, sizeof(CHOOSEFONT));
            //   cf.lStructSize = sizeof(CHOOSEFONT);
            //   cf.hwndOwner = HWindow;
            //   cf.hDC = NULL;
            //   cf.lpLogFont = &logFont;
            //   cf.iPointSize = 10;
            //   cf.Flags = CF_SCREENFONTS | CF_ENABLEHOOK | CF_FORCEFONTEXIST;
            //   if (UseCustomFont)
            //     cf.Flags |= CF_INITTOLOGFONTSTRUCT;
            //   cf.lpfnHook = ComDlgHookProc;
            //   if (ChooseFont(&cf) != 0)
            //   {
            //     ManualModeLogFont = logFont;
            //     UseCustomFont = TRUE;
            //     UpdateManualModeFont();
            //   }
            //   break;
            // }

            // case CMD_AUTOFONT:
            // {
            //   UseCustomFont = FALSE;
            //   UpdateManualModeFont();
            //   break;
            // }

        case CMD_LAST:
        {
            SetOptions(LastOptions, LastMask, LastSubdirs, LastRemoveSourcePath);
            break;
        }

        case CMD_RESET:
        {
            ResetOptions(FALSE);
            break;
        }

        case CMD_ADVANCED:
        {
            OnConfiguration(HWindow);
            break;
        }

        case CMD_HELPREGEXP:
        {
            SG->OpenHtmlHelp(HWindow, HHCDisplayContext, IDH_REGEXP, FALSE);
            break;
        }

        case CMD_FOCUS:
        {
            break;
        }
        }

        break;
    }

    case WM_NOTIFY:
    {
        if (wParam == IDL_PREVIEW)
        {
            switch (((LPNMHDR)lParam)->code)
            {
            case NM_DBLCLK:
            {
                PostMessage(HWindow, WM_COMMAND, CMD_FOCUS, 0);
                break;
            }

            case LVN_COLUMNCLICK:
            {
                int cmd = Preview->GetSortCommand(((NM_LISTVIEW*)lParam)->iSubItem);
                if (cmd)
                    PostMessage(HWindow, WM_COMMAND, cmd, 0);
                break;
            }

            case LVN_GETDISPINFOW: // the names are UTF-8 -> we ask for the W notifications, see WM_NOTIFYFORMAT
            {
                Preview->GetDispInfo((LV_DISPINFOW*)lParam);
                break;
            }

            case NM_CUSTOMDRAW:
            {
                LRESULT result;
                if (Preview->CustomDraw((LPNMLVCUSTOMDRAW)lParam, result))
                {
                    SetWindowLongPtr(HWindow, DWLP_MSGRESULT, result);
                    return TRUE;
                }
                break;
            }

            case LVN_KEYDOWN:
            {
                NMLVKEYDOWN* kd = (NMLVKEYDOWN*)lParam;
                BOOL controlPressed = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                BOOL altPressed = (GetKeyState(VK_MENU) & 0x8000) != 0;
                BOOL shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                DWORD cmd = 0;
                switch (kd->wVKey)
                {
                case VK_RETURN:
                {
                    // if (!controlPressed && !altPressed && !shiftPressed) cmd = CMD_FOCUS;
                    break;
                }

                case VK_SPACE:
                {
                    if (!controlPressed && !altPressed && !shiftPressed)
                        cmd = CMD_FOCUS;
                    break;
                }

                case VK_INSERT:
                {
                    // if (!controlPressed && altPressed && !shiftPressed) cmd = CM_COPYFULLNAME;
                    // if (!controlPressed && altPressed && shiftPressed) cmd = CM_COPYFILENAME;
                    // if (controlPressed && altPressed && !shiftPressed) cmd = CM_COPYFULLPATH;
                    break;
                }

                case VK_F10:
                    if (!shiftPressed)
                        break;
                case VK_APPS:
                {
                    // POINT pt;
                    // Preview->GetContextMenuPos(&pt);
                    // OnCtxMenu(pt.x, pt.y);
                    break;
                }
                }
                if (cmd != 0)
                    PostMessage(HWindow, WM_COMMAND, cmd, 0);
            }
            }
        }
        break;
    }

    case WM_SETCURSOR:
    {
        if (WaitCursor)
        {
            SetCursor(LoadCursor(NULL, IDC_WAIT));
            return TRUE;
        }
        break;
    }

    case WM_USER_ENTERMENULOOP:
    {
        TRACE_I("enter menu");
        UpdateMenuItems();
        break;
    }

    case WM_USER_BUTTONDROPDOWN:
    {
        TRACE_I("WM_USER_BUTTONDROPDOWN");
        CGUIMenuPopupAbstract* popup = SalGUI->CreateMenuPopup();
        if (popup != NULL)
        {
            RECT r;
            GetWindowRect(GetDlgItem(HWindow, (int)wParam), &r);

            popup->LoadFromTemplate(HLanguage, RenameButtonMenuTemplate, NULL, NULL, NULL);
            popup->EnableItem(CMD_UNDO, FALSE, UndoStack.Count);

            DWORD flags = MENU_TRACK_RIGHTBUTTON;
            if (LOWORD(lParam))
            {
                popup->SetSelectedItemIndex(0);
                flags |= MENU_TRACK_SELECT;
            }

            popup->Track(flags, r.left, r.bottom, HWindow, &r);

            SalGUI->DestroyMenuPopup(popup);
        }
        return 0;
    }

    case WM_USER_CARETMOVE:
    {
        // feature 529: the real line of the caret (a long line wraps into several display lines)
        int i = (int)SendMessage(ManualEdit->HWindow, EM_LINEINDEX, -1, 0);
        i = ManualLines.Load(ManualEdit->HWindow) ? ManualLines.GetLineFromChar(i) : 0;
        TRACE_I("I = " << i);
        int count = ListView_GetItemCount(Preview->HWindow);
        if (i >= count)
        {
            i = count - 1;
            // beyond the number of items in the list view, clear the selection
            ListView_SetItemState(Preview->HWindow, -1, 0,
                                  LVIS_FOCUSED | LVIS_SELECTED);
        }
        else
            ListView_SetItemState(Preview->HWindow, i,
                                  LVIS_FOCUSED | LVIS_SELECTED,
                                  LVIS_FOCUSED | LVIS_SELECTED);
        ListView_EnsureVisible(Preview->HWindow, i, FALSE);
        return 0;
    }

    case WM_USER_CFGCHNG:
    {
        UpdateManualModeFont();
        return 0;
    }

    case WM_USER_SETTINGCHANGE:
    {
        if (MenuBar != NULL)
            MenuBar->SetFont();
        return 0;
    }

    case WM_USER_THEMECHANGED:
    {
        // feature 512 (F-31): a live theme switch - the dialog's controls (the core's theming,
        // undone in Default) and the preview list (its custom draw reads the theme's colours)
        SG->ThemeApplyToDialog(HWindow);
        RedrawWindow(HWindow, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN | RDW_UPDATENOW);
        return 0;
    }

    case WM_TIMER:
    {
        if (wParam == 666) // we should post WM_CLOSE; the blocking dialog is hopefully shot down already
        {
            KillTimer(HWindow, 666);
            PostMessage(HWindow, WM_CLOSE, 0, 0);
            return TRUE;
        }
        break;
    }

    case WM_CLOSE:
    {
        if (SG->IsCriticalShutdown() && !IsWindowEnabled(HWindow))
        { // close all dialogs above this dialog in order (send them WM_CLOSE and then send it here again)
            SG->CloseAllOwnedEnabledDialogs(HWindow);
            SetTimer(HWindow, 666, 100, NULL);
            return TRUE;
        }

        if (!IsWindowEnabled(HWindow))
            //SetForegroundWindow(HWindow);
            FlashWindow(HWindow, TRUE);
        else
            DestroyWindow(HWindow);
        return TRUE;
    }

    case WM_DESTROY:
    {
        Destroy();
        DialogStackPop();
        break;
    }
    }
    return CDialog::DialogProc(uMsg, wParam, lParam);
}

void CRenamerDialog::NotifDlgJustCreated()
{
    SalGUI->ArrangeHorizontalLines(HWindow);
}

//*********************************************************************************
//
// CRenamerDialogThread
//

CRenamerDialogThread::CRenamerDialogThread()
    : CThread("CRenamerDialogThread")
{
    CALL_STACK_MESSAGE1("CRenamerDialogThread::CRenamerDialogThread()");
    Dialog = new CRenamerDialog(NULL);
    if (!Dialog)
        Error(IDS_LOWMEM);
}

HANDLE
CRenamerDialogThread::Create(CThreadQueue& queue)
{
    CALL_STACK_MESSAGE1("CRenamerDialogThread::Create()");
    if (!Dialog)
        return NULL;

    return CThread::Create(queue);
}

unsigned
CRenamerDialogThread::Body()
{
    CALL_STACK_MESSAGE1("CRenamerDialogThread::Body()");
    // SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

    // we no longer want the Dialog to be deallocated in the destructor
    CRenamerDialog* dlg = Dialog;
    Dialog = NULL;

    HWND wnd = dlg->Create();
    if (!wnd)
    {
        TRACE_E("Failed to create CRenamerDialog");
        delete dlg;
        return 0;
    }
    dlg->SetZeroOnDestroy(&dlg); // the pointer will be cleared during WM_DESTROY
                                 // protection against accessing an invalid pointer
                                 // from the message loop after the window is destroyed

    SetForegroundWindow(wnd);

    if (!WindowQueue.Add(new CWindowQueueItem(wnd)))
    {
        TRACE_E("Low memory");
        DestroyWindow(wnd);
    }

    // feature 104: a wide message loop (the 093 rule) - with PeekMessageA/DispatchMessageA a
    // character typed into a field (new name, mask, search, the manual list) outside the code
    // page arrived as '?' or as a best-fit look-alike before the field saw it. The dialog is a
    // code-page window and gets its messages converted by DispatchMessageW as before; the
    // accelerator table is VIRTKEY-only; the menu bar gets code-page characters (IsMenuBarMessage)
    MSG msg;
    while (IsWindow(wnd))
    {
        if (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
        {
            if (msg.message == WM_QUIT)
                break; // equivalent to the situation where GetMessage() returns FALSE

            if (!dlg->IsMenuBarMessage(&msg) &&
                !TranslateAcceleratorW(wnd, HAccels, &msg) &&
                !IsDialogMessageW(wnd, &msg))
            {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        else
        {
            if (MsgWaitForMultipleObjects(0, NULL, FALSE, 50,
                                          QS_ALLINPUT | QS_ALLPOSTMESSAGE) == WAIT_TIMEOUT)
            {
                if (dlg != NULL)
                    dlg->OnEnterIdle();
            }
        }
    }

    WindowQueue.Remove(wnd);

    return 0;
}
