// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// saldelscript.h
//
// Feature 542: the items the user agreed to delete permanently ("Do you want to delete them
// permanently?" after a delete to the Recycle Bin, Shift+Delete in the Find window) are deleted by
// the program's own worker, not by the shell. The shell cannot delete what its Recycle Bin refused
// because of a name (a file 'dot.' in a folder) and gives up on long paths; the worker opens every
// path in its exact form.
//
// The panel's script builder (CFilesWindow::BuildScriptMain) works from the panel's selection in one
// folder; this one takes the full paths of a CShellDelete, from any folders.
//
//*****************************************************************************

class CShellDelete;
class COperations;

// Turns the items of 'del' in state SALSHDEL_PENDING into a script of the worker that deletes them
// permanently (never through the Recycle Bin):
// - a folder with all it holds, from the deepest folder up; a link (a symbolic link, a junction, a
//   volume mount point) is deleted as the link and never followed (DeleteAsDirLink); an item with a
//   folder replaced by a link before the walk and its questions are over is refused (FAILED);
// - a hidden or system folder is asked about when the configuration says so (CnfrmSHDirDel), as in the
//   panel's own delete; No keeps it and the folders it is in, Cancel stops everything (the worker asks
//   about hidden and system files itself);
// - an item inside another selected folder is deleted with that folder, one listed twice only once.
// The states after it: DONE = given to the script (the worker reports its own errors) or gone already,
// DECLINED = the user kept it, FAILED = refused (the drive returns another name for it, a link took a folder's place) or low memory,
// CANCELLED = the user cancelled - then there is no script.
// 'parent' owns the questions; 'isCancelled' (may be NULL) is asked during the walk.
// Returns the script (the caller starts or frees it), or NULL when there is nothing to delete.
COperations* SalBuildDeleteScript(HWND parent, CShellDelete& del, BOOL (*isCancelled)());
