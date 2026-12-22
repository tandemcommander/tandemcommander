// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

extern char Command[REGEDT_PATH_U8]; // UTF-8
extern char Arguments[REGEDT_PATH_U8];
extern char InitDir[REGEDT_PATH_U8];

extern CSalamanderVarStrEntry ExpCommandVariables[];
extern CSalamanderVarStrEntry ExpArgumentsVariables[];
extern CSalamanderVarStrEntry ExpInitDirVariables[];

BOOL ExecuteEditor(const char* tempFile);
