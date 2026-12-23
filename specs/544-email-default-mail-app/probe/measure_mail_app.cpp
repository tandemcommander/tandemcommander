// Feature 544, measurement only: what Windows says about the default mail app and about the apps that open .eml.
// Reads only; starts nothing. Build: cl /EHsc /W4 measure_mail_app.cpp shlwapi.lib ole32.lib shell32.lib uuid.lib propsys.lib
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shobjidl.h>
#include <propkey.h>
#include <stdio.h>

static void Q(const wchar_t* what, ASSOCSTR s, const wchar_t* name)
{
    wchar_t b[2048] = L"";
    DWORD n = 2048;
    HRESULT hr = AssocQueryStringW(ASSOCF_IS_PROTOCOL | ASSOCF_NOTRUNCATE, s, L"mailto", NULL, b, &n);
    wprintf(L"%ls: hr=%08X '%ls'\n", what, (unsigned)hr, SUCCEEDED(hr) ? b : L"");
    (void)name;
}

int wmain()
{
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    Q(L"mailto COMMAND", ASSOCSTR_COMMAND, NULL);
    Q(L"mailto EXECUTABLE", ASSOCSTR_EXECUTABLE, NULL);
    Q(L"mailto FRIENDLYAPPNAME", ASSOCSTR_FRIENDLYAPPNAME, NULL);
    Q(L"mailto APPID", ASSOCSTR_APPID, NULL);
    Q(L"mailto PROGID", ASSOCSTR_PROGID, NULL);
    IApplicationAssociationRegistration* reg = NULL;
    if (SUCCEEDED(CoCreateInstance(CLSID_ApplicationAssociationRegistration, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&reg))))
    {
        PWSTR p = NULL;
        HRESULT hr = reg->QueryCurrentDefault(L"mailto", AT_URLPROTOCOL, AL_EFFECTIVE, &p);
        wprintf(L"QueryCurrentDefault: hr=%08X '%ls'\n", (unsigned)hr, p ? p : L"");
        CoTaskMemFree(p);
        reg->Release();
    }
    IEnumAssocHandlers* en = NULL;
    HRESULT hr = SHAssocEnumHandlers(L".eml", ASSOC_FILTER_NONE, &en);
    wprintf(L".eml handlers: hr=%08X\n", (unsigned)hr);
    if (SUCCEEDED(hr))
    {
        IAssocHandler* h;
        while (en->Next(1, &h, NULL) == S_OK)
        {
            PWSTR name = NULL, ui = NULL, id = NULL;
            h->GetName(&name);
            h->GetUIName(&ui);
            IObjectWithAppUserModelID* o = NULL;
            if (SUCCEEDED(h->QueryInterface(IID_PPV_ARGS(&o))))
            {
                o->GetAppID(&id);
                o->Release();
            }
            wprintf(L"  name='%ls' ui='%ls' aumid='%ls' recommended=%d\n", name ? name : L"", ui ? ui : L"", id ? id : L"-", h->IsRecommended() == S_OK);
            CoTaskMemFree(name);
            CoTaskMemFree(ui);
            CoTaskMemFree(id);
            h->Release();
        }
        en->Release();
    }
    CoUninitialize();
    return 0;
}
