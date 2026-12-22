// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"
#include <Ntddscsi.h>

#include "cfgdlg.h"
#include "plugins.h"
#include "fileswnd.h"
#include "mainwnd.h"
#include "salinflt.h"
#include "salenvdiff.h" // feature 445

// ************************************************************************************************************************
//
// RegenEnvironmentVariables
//

// Windows Explorer can regenerate environment variables in real time as soon as someone changes them through the control panel
// or in the registry and sends the WM_SETTINGCHANGE notification / lParam == "Environment".
// The regeneration is performed using the undocumented SHELL32.DLL function / RegenerateUserEnvironment, which builds
// the environment variables for a new process. We used this function for years, but when investigating an issue reported
// on the forum https://forum.altap.cz/viewtopic.php?f=2&t=6188, it turned out that the function is not ideal for Salamander.
// It has two problems: when it is called from an x86 process on x64 Windows, it drops several essential variables:
// "CommonProgramFiles(x86)", "CommonProgramW6432", "ProgramFiles(x86)", "ProgramW6432".
// The second problem is that it discards variables inherited by the process during its startup. For Windows Explorer, neither issue
// is a problem, because it is always x64 under x64 Windows and at the same time it does not inherit any special variables,
// because it is started by the system, not by the user.
//
// Implementing our own RegenerateUserEnvironment looks problematic because we would need
// to pull data from several places in the registry, expand them, merge paths, etc. We can also assume that
// the function will differ across Windows versions. FAR uses this procedure as a reaction to WM_SETTINGCHANGE.
//
// As an optimal solution, we see using the system RegenerateUserEnvironment in a smarter way.
// When the process starts, retrieve the environment variables using the GetEnvironmentStringsW() API. Then call
// RegenerateUserEnvironment() (it takes 4 ms, so it is not a problem) and retrieve the environment variables again.
// Determine the differences. We will obtain a list of variables that disappeared, were added, or were changed.

BOOL EnvVariablesDifferencesFound = FALSE; // protection against premature regeneration until the differences are known

typedef WINSHELLAPI BOOL(WINAPI* FT_RegenerateUserEnvironment)(
    void** prevEnv,
    BOOL setCurrentEnv);

BOOL RegenerateUserEnvironment()
{
    CALL_STACK_MESSAGE1("RegenerateUserEnvironment()");

    // undocumented API, discovered by stepping through NT4
    FT_RegenerateUserEnvironment proc = (FT_RegenerateUserEnvironment)GetProcAddress(Shell32DLL, "RegenerateUserEnvironment"); // undocumented
    if (proc == NULL)
    {
        TRACE_E("Cannot find RegenerateUserEnvironment export in the SHELL32.DLL!");
        return FALSE;
    }

    void* prevEnv;
    if (!proc(&prevEnv, TRUE))
    {
        TRACE_E("RegenerateUserEnvironment failed");
        return FALSE;
    }

    return TRUE;
}

// feature 445: the snapshots and the re-add are wide (salenvdiff.h). They were the code-page
// GetEnvironmentStrings / SetEnvironmentVariable: a variable the launcher passed with letters
// outside the ANSI code page (name or value) arrived as '?' or as a best-fit look-alike, in the
// program and in every program it starts. Names are compared by the system's rule
// (CompareStringOrdinal, case-insensitive) instead of the code-page StrICmp.

class CEnvVariables
{
protected:
    std::vector<SalEnvEntry> Variables; // sorted by SalEnvNameCompare

public:
    // fills the array from the process environment (GetEnvironmentStringsW)
    void LoadFromProcess();

    // fills the array with the variables of 'oldVars' that 'newVars' lacks
    void FindDifferences(CEnvVariables* oldVars, CEnvVariables* newVars);

    // applies the 'diffVars' differences to our process (re-adds the variables this snapshot lacks)
    // NOTE: does not modify the object's array, it only uses it as the current snapshot against which the differences are compared
    void ApplyDifferencesToCurrentProcess(CEnvVariables* diffVars);
};

void CEnvVariables::LoadFromProcess()
{
    CALL_STACK_MESSAGE1("CEnvVariables::LoadFromProcess()");

    WCHAR* vars = GetEnvironmentStringsW();
    if (vars == NULL)
    {
        TRACE_E("GetEnvironmentStringsW failed");
        Variables.clear();
        return;
    }
    // the '=X:' entries (current directories of the drives) are skipped; the result is sorted,
    // because variables set later are appended to the end of the block
    SalEnvParseBlock(vars, Variables);
    FreeEnvironmentStringsW(vars);
}

void CEnvVariables::FindDifferences(CEnvVariables* oldVars, CEnvVariables* newVars)
{
    CALL_STACK_MESSAGE1("CEnvVariables::FindDifferences()");

    // only the variables that disappeared are remembered; the variables that appeared are never
    // deleted ("we decided it is better not to delete anything... Petr+Honza") and the differences
    // of values (PATH, etc.) are left to the regenerated environment
    SalEnvLauncherOnly(oldVars->Variables, newVars->Variables, Variables);
}

void CEnvVariables::ApplyDifferencesToCurrentProcess(CEnvVariables* diffVars)
{
    for (size_t i = 0; i < diffVars->Variables.size(); i++)
    {
        const SalEnvEntry& var = diffVars->Variables[i];
        if (SalEnvFind(Variables, var.Name) == -1 &&
            !SetEnvironmentVariableW(var.Name.c_str(), var.Value.c_str()))
        {
            TRACE_E("SetEnvironmentVariableW failed, error " << GetLastError());
        }
    }
#ifndef _WIN64
    // HACK: we work around a bug that Microsoft introduced and has not yet fixed (according to a statement on the web)
    // it occurs for x86 processes running on x64 Windows where the reload incorrectly sets the value to AMD64
    SetEnvironmentVariableW(L"PROCESSOR_ARCHITECTURE", L"x86");
#endif // _WIN64
}

CEnvVariables EnvVariablesDiff;

void InitEnvironmentVariablesDifferences()
{
    CALL_STACK_MESSAGE1("InitEnvironmentVariablesDifferences()");

    // save the initial state of the environment variables
    CEnvVariables oldVars;
    oldVars.LoadFromProcess();

    // ask the system for a reload that discards some variables
    RegenerateUserEnvironment();

    // retrieve the current state of the variables
    CEnvVariables newVars;
    newVars.LoadFromProcess();

    // compare the old and new versions of the variables and store the resulting diff in EnvVariablesDiff
    EnvVariablesDiff.FindDifferences(&oldVars, &newVars);

    // adjust our process variables based on the new state and the differences
    newVars.ApplyDifferencesToCurrentProcess(&EnvVariablesDiff);

    EnvVariablesDifferencesFound = TRUE;
}

void RegenEnvironmentVariables()
{
    CALL_STACK_MESSAGE1("RegenEnvironmentVariables()");

    if (!EnvVariablesDifferencesFound)
    {
        TRACE_E("RegenEnvironmentVariables() regeneration not enabled, call init!");
        return;
    }

    // ask the system to reload the environment variables
    RegenerateUserEnvironment();

    // retrieve their current state
    CEnvVariables newVars;
    newVars.LoadFromProcess();

    // based on it, using the differences captured when Salamander started, we “patch” our process
    newVars.ApplyDifferencesToCurrentProcess(&EnvVariablesDiff);
}

//************************************************************************************************************************
//
// IsPathOnSSD
//
// Inspiration: http://stackoverflow.com/questions/23363115/detecting-ssd-in-windows/33359142#33359142
//              http://nyaruru.hatenablog.com/entry/2012/09/29/063829
//

// feature 520: a device name ("\\.\C:", "\\.\PhysicalDrive0") opened wide, never through the
// code page; INVALID_HANDLE_VALUE when the name cannot be converted (ERROR_INVALID_NAME)
static HANDLE OpenVolumeDeviceU8(const char* volume, DWORD access, DWORD share, DWORD flags, BOOL quiet)
{
    WCHAR* volumeW = SalU8ToWAlloc(volume, -1);
    if (volumeW == NULL)
    {
        SetLastError(ERROR_INVALID_NAME);
        return INVALID_HANDLE_VALUE;
    }
    HANDLE h = quiet ? HANDLES_Q(CreateFileW(volumeW, access, share, NULL, OPEN_EXISTING, flags, NULL))
                     : HANDLES(CreateFileW(volumeW, access, share, NULL, OPEN_EXISTING, flags, NULL));
    DWORD err = GetLastError();
    free(volumeW);
    SetLastError(err);
    return h;
}

// does not require administrator rights
BOOL QueryVolumeTRIM(const char* volume, BOOL* trim)
{
    BOOL ret = FALSE;
    HANDLE hVolume = OpenVolumeDeviceU8(volume, FILE_READ_ATTRIBUTES, FILE_SHARE_READ, FILE_ATTRIBUTE_NORMAL, FALSE);
    if (hVolume != INVALID_HANDLE_VALUE)
    {
        STORAGE_PROPERTY_QUERY spqTrim;
        spqTrim.PropertyId = (STORAGE_PROPERTY_ID)StorageDeviceTrimProperty;
        spqTrim.QueryType = PropertyStandardQuery;
        DWORD bytesReturned = 0;
        DEVICE_TRIM_DESCRIPTOR dtd = {0};
        if (DeviceIoControl(hVolume, IOCTL_STORAGE_QUERY_PROPERTY,
                            &spqTrim, sizeof(spqTrim), &dtd, sizeof(dtd), &bytesReturned, NULL) &&
            bytesReturned == sizeof(dtd))
        {
            *trim = (dtd.TrimEnabled != 0);
            ret = TRUE;
        }
        else
        {
            int err = ::GetLastError();
            TRACE_I("QueryVolumeTRIM(): DeviceIoControl failed. Err=" << err);
        }
        HANDLES(CloseHandle(hVolume));
    }
    return ret;
}

// does not require administrator rights
BOOL QueryVolumeSeekPenalty(const char* volume, BOOL* seekPenalty)
{
    BOOL ret = FALSE;
    HANDLE hVolume = OpenVolumeDeviceU8(volume, FILE_READ_ATTRIBUTES, FILE_SHARE_READ, FILE_ATTRIBUTE_NORMAL, FALSE);
    if (hVolume != INVALID_HANDLE_VALUE)
    {
        STORAGE_PROPERTY_QUERY spqSeekP;
        spqSeekP.PropertyId = (STORAGE_PROPERTY_ID)StorageDeviceSeekPenaltyProperty;
        spqSeekP.QueryType = PropertyStandardQuery;
        DWORD bytesReturned = 0;
        DEVICE_SEEK_PENALTY_DESCRIPTOR dspd = {0};
        if (DeviceIoControl(hVolume, IOCTL_STORAGE_QUERY_PROPERTY,
                            &spqSeekP, sizeof(spqSeekP), &dspd, sizeof(dspd), &bytesReturned, NULL) &&
            bytesReturned == sizeof(dspd))
        {
            *seekPenalty = (dspd.IncursSeekPenalty != 0);
            ret = TRUE;
        }
        else
        {
            int err = ::GetLastError();
            TRACE_I("QueryVolumeSeekPenalty(): DeviceIoControl failed. Err=" << err);
        }
        HANDLES(CloseHandle(hVolume));
    }
    return ret;
}

// requires administrator rights to run
// for SSDs, it should return the value *rpm == 1
BOOL QueryVolumeATARPM(const char* volume, WORD* rpm)
{
    BOOL ret = FALSE;
    HANDLE hVolume = OpenVolumeDeviceU8(volume, GENERIC_READ | GENERIC_WRITE,
                                        FILE_SHARE_READ | FILE_SHARE_WRITE, 0, TRUE);
    if (hVolume != INVALID_HANDLE_VALUE)
    {
        struct ATAIdentifyDeviceQuery
        {
            ATA_PASS_THROUGH_EX header;
            WORD data[256];
        };

        ATAIdentifyDeviceQuery id_query = {};
        memset(&id_query, 0, sizeof(id_query));

        id_query.header.Length = sizeof(id_query.header);
        id_query.header.AtaFlags = ATA_FLAGS_DATA_IN;
        id_query.header.DataTransferLength = sizeof(id_query.data);
        id_query.header.TimeOutValue = 3;                                                     // timeout in seconds
        id_query.header.DataBufferOffset = (DWORD)((BYTE*)&id_query.data - (BYTE*)&id_query); //offsetof(ATAIdentifyDeviceQuery, data[0]);
        id_query.header.CurrentTaskFile[6] = 0xec;                                            // ATA IDENTIFY DEVICE command
        DWORD bytesReturned = 0;
        if (DeviceIoControl(hVolume, IOCTL_ATA_PASS_THROUGH,
                            &id_query, sizeof(id_query), &id_query, sizeof(id_query), &bytesReturned, NULL) &&
            bytesReturned == sizeof(id_query))
        {
//Index of nominal media rotation rate
//SOURCE: http://www.t13.org/documents/UploadedDocuments/docs2009/d2015r1a-ATAATAPI_Command_Set_-_2_ACS-2.pdf
//          7.18.7.81 Word 217
//QUOTE: Word 217 indicates the nominal media rotation rate of the device and is defined in table:
//          Value           Description
//          --------------------------------
//          0000h           Rate not reported
//          0001h           Non-rotating media (e.g., solid state device)
//          0002h-0400h     Reserved
//          0401h-FFFEh     Nominal media rotation rate in rotations per minute (rpm)
//                                  (e.g., 7 200 rpm = 1C20h)
//          FFFFh           Reserved
#define NominalMediaRotRateWordIndex 217
            *rpm = id_query.data[NominalMediaRotRateWordIndex];
            ret = TRUE;
        }
        else
        {
            int err = ::GetLastError();
            TRACE_I("QueryVolumeATARPM(): DeviceIoControl failed. Err=" << err);
        }
        HANDLES(CloseHandle(hVolume));
    }
    return ret;
}

BOOL IsPathOnSSD(const char* path)
{
    BOOL isSSD = FALSE;

    char guidPath[MAX_PATH];
    guidPath[0] = 0;
    if (GetResolvedPathMountPointAndGUID(path, NULL, guidPath))
    {
        SalPathRemoveBackslash(guidPath); // the subsequent CreateFile disliked the trailing backslash after the volume
        BOOL trim = FALSE;
        if (QueryVolumeTRIM(guidPath, &trim))
            TRACE_I("QueryVolumeTRIM: " << trim);
        BOOL seekPenalty = TRUE;
        if (QueryVolumeSeekPenalty(guidPath, &seekPenalty))
            TRACE_I("QueryVolumeSeekPenalty: " << seekPenalty);
        WORD rpm = 0;
        if (RunningAsAdmin)
        {
            if (QueryVolumeATARPM(guidPath, &rpm))
                TRACE_I("QueryVolumeATARPM: " << rpm);
        }
        return trim || !seekPenalty || rpm == 1;
    }
    return FALSE;
}

BOOL GetResolvedPathMountPointAndGUID(const char* path, char* mountPoint, char* guidPath, int mountPointSize)
{
    // feature 525: a path of any length (519 refused MAX_PATH bytes and more); only a mount point that
    // does not fit the caller's buffer is refused, never cut
    CSalMaxPathBuffer resolvedPath;
    CSalMaxPathBuffer netPath;
    if (path == NULL || resolvedPath == NULL || netPath == NULL || (int)strlen(path) >= resolvedPath.Size() - 1)
        return FALSE;
    strcpy(resolvedPath, path);
    ResolveSubsts(resolvedPath, resolvedPath.Size());
    char rootPath[SAL_ROOT_PATH_SIZE];
    GetRootPath(rootPath, resolvedPath, _countof(rootPath));
    BOOL remotePath = TRUE;
    if (!IsUNCPath(rootPath) && SalGetDriveTypeU8(rootPath) == DRIVE_FIXED) // it only makes sense to look for reparse points on fixed disks
    {
        BOOL cutPathIsPossible = TRUE;
        ResolveLocalPathWithReparsePoints(resolvedPath, path, &cutPathIsPossible, NULL, NULL, NULL, NULL, netPath,
                                          resolvedPath.Size());
        remotePath = netPath[0] != 0;

        // GetVolumeNameForVolumeMountPoint requires the root
        if (cutPathIsPossible)
        {
            GetRootPath(rootPath, resolvedPath, _countof(rootPath));
            strcpy(resolvedPath, rootPath);
        }
    }
    else
        strcpy(resolvedPath, rootPath); // for non-DRIVE_FIXED disks we take the root path, GetVolumeNameForVolumeMountPoint needs a mount point and searching for it by gradually shortening the path still seems too time-consuming (at least for network paths + for cards, mount points in subdirectories should not occur, right?)
    // a GUID can also be obtained for non-DRIVE_FIXED disks, for example card readers
    // according to https://msdn.microsoft.com/en-us/library/windows/desktop/aa364996%28v=vs.85%29.aspx there is currently no support for DRIVE_REMOTE,
    // but that might potentially come as well
    char guidP[MAX_PATH];
    SalPathAddBackslash(resolvedPath, resolvedPath.Size()); // GetVolumeNameForVolumeMountPoint requires a trailing backslash
    // feature 519: wide (a UTF-8 path; the code-page call failed on a mount folder named outside the code page)
    if (SalGetVolumeNameForVolumeMountPointU8(resolvedPath, guidP, sizeof(guidP)))
    {
        if (mountPoint != NULL)
        {
            if ((int)strlen(resolvedPath) >= mountPointSize)
            {
                TRACE_E("GetResolvedPathMountPointAndGUID(): the mount point does not fit the buffer");
                return FALSE;
            }
            strcpy(mountPoint, resolvedPath);
        }
        if (guidPath != NULL)
        {
            SalPathAddBackslash(guidP, sizeof(guidP));
            strcpy(guidPath, guidP);
        }
        return TRUE;
    }
    else
    {
        DWORD err = GetLastError();
        // feature 301: a subst drive whose target does not fit the buffer (ResolveSubsts left the
        // path unresolved): the mount point and volume from the whole wide target
        // (not when the walk ended on a network path: that is not the target's volume - review 2)
        if (!remotePath && GetSubstPathVolume(path, mountPoint, mountPointSize, guidP, sizeof(guidP)))
        {
            if (guidPath != NULL)
            {
                SalPathAddBackslash(guidP, sizeof(guidP));
                strcpy(guidPath, guidP);
            }
            return TRUE;
        }
        if (!remotePath) // for network paths, it still commonly returns errors = we will not report it, no need to nag
            TRACE_E("GetResolvedPathMountPointAndGUID(): GetVolumeNameForVolumeMountPoint() failed: " << GetErrorText(err));
    }
    return FALSE;
}
