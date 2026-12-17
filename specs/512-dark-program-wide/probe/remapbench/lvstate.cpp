// Feature 512, checker round 1 (list-view checkbox cell): the size of the native state image list a
// list view creates for LVS_EX_CHECKBOXES, per theme name, at the system DPI. Build: cl lvstate.cpp
#include <windows.h>
#include <commctrl.h>
#include <uxtheme.h>
#include <stdio.h>
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "uxtheme.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

int main()
{
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_LISTVIEW_CLASSES};
    InitCommonControlsEx(&icc);
    const wchar_t* themes[] = {NULL, L"Explorer", L"DarkMode_Explorer"};
    for (const wchar_t* t : themes)
    {
        HWND lv = CreateWindowExW(0, WC_LISTVIEWW, L"", WS_POPUP | LVS_REPORT, 0, 0, 300, 200, NULL, NULL, NULL, NULL);
        if (t != NULL)
            SetWindowTheme(lv, t, NULL);
        ListView_SetExtendedListViewStyle(lv, LVS_EX_CHECKBOXES);
        HIMAGELIST il = ListView_GetImageList(lv, LVSIL_STATE);
        int cx = 0, cy = 0;
        if (il != NULL)
            ImageList_GetIconSize(il, &cx, &cy);
        printf("theme %-18ls state image list %dx%d (images %d), SM_CXSMICON %d, DPI %u\n", t ? t : L"(none)", cx, cy,
               il ? ImageList_GetImageCount(il) : 0, GetSystemMetrics(SM_CXSMICON), GetDpiForSystem());
        DestroyWindow(lv);
    }
    return 0;
}
