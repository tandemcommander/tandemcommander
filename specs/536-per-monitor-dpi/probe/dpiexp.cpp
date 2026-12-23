#include <windows.h>
#include <stdio.h>
#include <initializer_list>
#include <commctrl.h>
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"gdi32.lib")
#pragma comment(lib,"comctl32.lib")
#pragma comment(linker,"\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
static const char* Ctx(DPI_AWARENESS_CONTEXT c){
  if (AreDpiAwarenessContextsEqual(c,DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) return "PMv2";
  if (AreDpiAwarenessContextsEqual(c,DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE)) return "PMv1";
  if (AreDpiAwarenessContextsEqual(c,DPI_AWARENESS_CONTEXT_SYSTEM_AWARE)) return "SYSTEM"; return "other"; }
static DWORD WINAPI Thr(void*){ printf("new thread context: %s\n", Ctx(GetThreadDpiAwarenessContext())); return 0; }
static HWND child; static HWND crossParent;
static LRESULT CALLBACK WP(HWND h,UINT m,WPARAM w,LPARAM l){ if(m==WM_USER+1) printf("wndproc context (hwnd %s): %s\n",Ctx(GetWindowDpiAwarenessContext(h)),Ctx(GetThreadDpiAwarenessContext())); 
 if(m==WM_DPICHANGED) printf("  wnd got WM_DPICHANGED %d\n",LOWORD(w)); return DefWindowProcW(h,m,w,l);}
static int custom=0;
static INT_PTR CALLBACK DP(HWND h,UINT m,WPARAM w,LPARAM l){
 if(m==WM_DPICHANGED) printf("  dlgproc WM_DPICHANGED %d\n",LOWORD(w));
 if(m==WM_SIZE) printf("  dlgproc WM_SIZE %d x %d\n",LOWORD(l),HIWORD(l));
 if(m==WM_SETFONT) printf("  dlgproc WM_SETFONT\n");
 if(m==WM_GETDPISCALEDSIZE) printf("  dlgproc WM_GETDPISCALEDSIZE\n");
 return m==WM_INITDIALOG;}
static void Dump(HWND d){ RECT r; GetWindowRect(d,&r); printf("  dialog %ldx%ld;",r.right-r.left,r.bottom-r.top);
 for(int id=100;id<103;id++){HWND c=GetDlgItem(d,id); GetWindowRect(c,&r); MapWindowPoints(NULL,d,(POINT*)&r,2); LOGFONTW lf={0}; GetObjectW((HFONT)SendMessage(c,WM_GETFONT,0,0),sizeof lf,&lf); printf(" [%d] (%ld,%ld) %ldx%ld font %ld;",id,r.left,r.top,r.right-r.left,r.bottom-r.top,lf.lfHeight);} printf("\n");}
int main(){
 setvbuf(stdout,NULL,_IONBF,0);
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE);
 printf("main: %s sysdpi %u\n",Ctx(GetThreadDpiAwarenessContext()),GetDpiForSystem());
 SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 HANDLE t=CreateThread(0,0,Thr,0,0,0); WaitForSingleObject(t,INFINITE);
 HDC dc=GetDC(NULL); printf("PMv2 screen LOGPIXELS %d sysdpi %u\n",GetDeviceCaps(dc,LOGPIXELSY),GetDpiForSystem()); ReleaseDC(NULL,dc);
 WNDCLASSW wc={0}; wc.lpfnWndProc=WP; wc.lpszClassName=L"X"; wc.hInstance=GetModuleHandle(0); RegisterClassW(&wc);
 HWND p=CreateWindowW(L"X",L"p",WS_OVERLAPPEDWINDOW|WS_VISIBLE,10,10,500,400,0,0,wc.hInstance,0);
 SendMessage(p,WM_USER+1,0,0);
 DPI_AWARENESS_CONTEXT o=SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE);
 SendMessage(p,WM_USER+1,0,0);
 HWND c=CreateWindowW(L"X",L"c",WS_CHILD|WS_VISIBLE,0,0,50,50,p,0,wc.hInstance,0); printf("system child of PMv2 parent: %p err %lu ctx %s\n",c,c?0:GetLastError(),c?Ctx(GetWindowDpiAwarenessContext(c)):"-");
 HWND ow=CreateWindowW(L"X",L"o",WS_POPUP|WS_VISIBLE,0,0,50,50,p,0,wc.hInstance,0); printf("system popup owned by PMv2: %p ctx %s\n",ow,ow?Ctx(GetWindowDpiAwarenessContext(ow)):"-");
 SetThreadDpiAwarenessContext(o);
 #pragma pack(push,4)
 static WORD b[600]; WORD*q=b; auto W=[&](const wchar_t*s){do*q++=*s;while(*s++);}; auto D=[&](DWORD v){*q++=LOWORD(v);*q++=HIWORD(v);};
 *q++=1;*q++=0xFFFF; D(0);D(0); D(DS_SHELLFONT|WS_POPUP|WS_CAPTION|WS_THICKFRAME|WS_VISIBLE); *q++=3; *q++=10;*q++=10;*q++=200;*q++=100; *q++=0;*q++=0;W(L"dlg"); *q++=8;*q++=400;*q++=1;W(L"MS Shell Dlg");
 auto Item=[&](int x,int y,int cx,int cy,DWORD id,WORD cls){ if((q-b)&1)q++; D(0);D(0);D(WS_CHILD|WS_VISIBLE); *q++=x;*q++=y;*q++=cx;*q++=cy; D(id); *q++=0xFFFF;*q++=cls; W(L"text"); *q++=0; };
 Item(5,5,60,14,100,0x80);Item(5,30,60,14,101,0x81);Item(100,60,60,14,102,0x82);
 HWND d=CreateDialogIndirectW(wc.hInstance,(DLGTEMPLATE*)b,p,DP); printf("dialog %p ctx %s\n",d,d?Ctx(GetWindowDpiAwarenessContext(d)):"-");
 Dump(d); RECT r; 
 for (int dpi : {144,192,96}) { GetWindowRect(d,&r); r.right=r.left+300*dpi/96; r.bottom=r.top+200*dpi/96; printf("send WM_DPICHANGED %d\n",dpi); SendMessage(d,WM_DPICHANGED,MAKELONG(dpi,dpi),(LPARAM)&r); Dump(d);} 
 // move button by hand at 96 then change
 SetWindowPos(GetDlgItem(d,102),0,200,20,60,20,SWP_NOZORDER); Dump(d); GetWindowRect(d,&r); printf("after own layout, 144\n"); SendMessage(d,WM_DPICHANGED,MAKELONG(144,144),(LPARAM)&r); Dump(d);
 NONCLIENTMETRICSW n={sizeof n}; LOGFONTW lf; for (int dpi: {96,144,192}) { SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS,sizeof n,&n,0,dpi); BOOL ok=SystemParametersInfoForDpi(SPI_GETICONTITLELOGFONT,sizeof lf,&lf,0,dpi); printf("dpi %d menu %ld status %ld icon %d %ld scroll %d\n",dpi,n.lfMenuFont.lfHeight,n.lfStatusFont.lfHeight,ok,lf.lfHeight,GetSystemMetricsForDpi(SM_CXVSCROLL,dpi)); }
}
