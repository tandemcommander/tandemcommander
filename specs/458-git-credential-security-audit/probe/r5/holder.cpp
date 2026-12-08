// 458 review round 5 (V4-3): keeps one process of a merge tool's job from ending for a while after it was
// terminated - a debugger attached to it holds the process's exit until it continues the exit event, so the
// job counts the process as active (as a tool whose processes end slowly). Test harness only.
// usage: holder.exe <file with the Windows process id> <hold ms>
// Build: cl /nologo /EHsc /std:c++latest holder.cpp
#include <windows.h>
#include <cstdio>
#include <cstdlib>

int wmain(int argc, wchar_t** argv)
{
    if (argc != 3)
        return 2;
    DWORD hold = (DWORD)_wtoi(argv[2]);
    DWORD pid = 0;
    for (int i = 0; i < 300 && pid == 0; i++) // (up to 30 s for the tool to write its id)
    {
        FILE* f = _wfopen(argv[1], L"r");
        if (f != nullptr)
        {
            unsigned long v = 0;
            if (fscanf(f, "%lu", &v) == 1)
                pid = v;
            fclose(f);
        }
        if (pid == 0)
            Sleep(100);
    }
    if (pid == 0 || !DebugActiveProcess(pid))
    {
        printf("holder: no process (%lu, error %lu)\n", pid, GetLastError());
        return 1;
    }
    DebugSetProcessKillOnExit(FALSE);
    printf("holder: attached to %lu\n", pid);
    fflush(stdout);
    for (;;)
    {
        DEBUG_EVENT e;
        if (!WaitForDebugEvent(&e, 60000))
            break;
        DWORD how = DBG_CONTINUE;
        if (e.dwDebugEventCode == EXCEPTION_DEBUG_EVENT && e.u.Exception.ExceptionRecord.ExceptionCode != EXCEPTION_BREAKPOINT)
            how = DBG_EXCEPTION_NOT_HANDLED;
        if (e.dwDebugEventCode == CREATE_PROCESS_DEBUG_EVENT && e.u.CreateProcessInfo.hFile != nullptr)
            CloseHandle(e.u.CreateProcessInfo.hFile);
        if (e.dwDebugEventCode == LOAD_DLL_DEBUG_EVENT && e.u.LoadDll.hFile != nullptr)
            CloseHandle(e.u.LoadDll.hFile);
        if (e.dwDebugEventCode == EXIT_PROCESS_DEBUG_EVENT)
        {
            printf("holder: exit seen, held %lu ms\n", hold);
            fflush(stdout);
            Sleep(hold);
            ContinueDebugEvent(e.dwProcessId, e.dwThreadId, DBG_CONTINUE);
            break;
        }
        ContinueDebugEvent(e.dwProcessId, e.dwThreadId, how);
    }
    DebugActiveProcessStop(pid);
    return 0;
}
