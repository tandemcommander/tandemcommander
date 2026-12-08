// R7 harness: does DestroyWindow remove messages already posted to the window from the thread's
// queue? (GcFreeDeadWindowMessage in gcframe.cpp assumes they stay and frees their heap data;
// if Windows purges them, a WM_GC_SIGNIN posted just before the destroy leaks its reference.)
#include <windows.h>
#include <stdio.h>

static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    return DefWindowProcW(h, m, w, l);
}

int main()
{
    WNDCLASSW wc = {};
    wc.lpfnWndProc = Proc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = L"R7Purge";
    RegisterClassW(&wc);
    int found = 0, posted = 0;
    // case 1: posted, then destroyed (outside WM_DESTROY)
    {
        HWND h = CreateWindowExW(0, L"R7Purge", L"", WS_OVERLAPPED, 0, 0, 10, 10, NULL, NULL, wc.hInstance, NULL);
        posted += PostMessageW(h, WM_APP + 4497, 0, 0x1234) ? 1 : 0;
        DestroyWindow(h);
        MSG m;
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE))
            if (m.message == WM_APP + 4497)
            {
                found++;
                printf("case1: retrieved after DestroyWindow: hwnd=%p IsWindow=%d lParam=%llx\n", m.hwnd, IsWindow(m.hwnd),
                       (unsigned long long)m.lParam);
            }
    }
    printf("posted=%d found=%d -> %s\n", posted, found,
           found == posted ? "messages to a destroyed window STAY in the queue" : "DestroyWindow PURGED them");
    // case 2: posted from another thread while the window is alive, destroyed before retrieval
    {
        HWND h = CreateWindowExW(0, L"R7Purge", L"", WS_OVERLAPPED, 0, 0, 10, 10, NULL, NULL, wc.hInstance, NULL);
        HANDLE t = CreateThread(
            NULL, 0, [](void* p) -> DWORD
            {
                PostMessageW((HWND)p, WM_APP + 4497, 0, 0x5678);
                return 0; },
            h, 0, NULL);
        WaitForSingleObject(t, INFINITE);
        CloseHandle(t);
        DestroyWindow(h);
        MSG m;
        int f2 = 0;
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE))
            if (m.message == WM_APP + 4497)
                f2++;
        printf("case2 (cross-thread post): found=%d -> %s\n", f2, f2 ? "STAY" : "PURGED");
    }
    return 0;
}
