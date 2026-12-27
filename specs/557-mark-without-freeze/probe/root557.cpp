#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <psapi.h>
#include <stdio.h>
#include <thread>
#pragma comment(lib,"advapi32.lib")
#pragma comment(lib,"psapi.lib")
#include "../../../src/common/salzonerun.h"
static bool put(const std::wstring&p,const char*t="x",int n=1){HANDLE h=CreateFileW(p.c_str(),GENERIC_WRITE,7,0,CREATE_ALWAYS,0,0);DWORD w;bool ok=h!=INVALID_HANDLE_VALUE&&WriteFile(h,t,n,&w,0);CloseHandle(h);return ok;}
static bool marked(const std::wstring&p){return GetFileAttributesW((p+L":Zone.Identifier").c_str())!=INVALID_FILE_ATTRIBUTES;}
static ULONGLONG cpu(){FILETIME c,e,k,u;GetProcessTimes(GetCurrentProcess(),&c,&e,&k,&u);return (((ULONGLONG)k.dwHighDateTime<<32|k.dwLowDateTime)+((ULONGLONG)u.dwHighDateTime<<32|u.dwLowDateTime))/10000;}
static size_t mem(){PROCESS_MEMORY_COUNTERS m={sizeof(m)};GetProcessMemoryInfo(GetCurrentProcess(),&m,sizeof(m));return m.PeakWorkingSetSize/1024;}
int wmain(int argc,wchar_t**argv){ // dir seconds [writer]
  std::wstring d=std::wstring(L"\\\\?\\")+argv[1];int secs=_wtoi(argv[2]);
  if(argc>3){ // the noise: files made, written, renamed and deleted elsewhere
    volatile LONG64 n=0;std::vector<std::thread>t;ULONGLONG end=GetTickCount64()+secs*1000;
    for(int k=0;k<8;k++)t.emplace_back([&,k]{int i=0;while(GetTickCount64()<end){std::wstring p=d+L"\\noise\\"+std::to_wstring(k)+L"_"+std::to_wstring(i++%500);put(p);MoveFileW(p.c_str(),(p+L"r").c_str());DeleteFileW((p+L"r").c_str());InterlockedIncrement64(&n);}});
    for(auto&x:t)x.join();printf("noise: %lld files made, renamed, deleted\n",n);return 0;}
  CSalZoneRun run;run.Archive=d+L"\\arc\\a.zip";run.Mark.Read(run.Archive.c_str());run.Target=run.WorkDir=d+L"\\out";run.Command=L"x";
  ULONGLONG t0=GetTickCount64(),c0=cpu();run.Prepare();ULONGLONG t1=GetTickCount64();size_t m0=mem();
  int n=0;ULONGLONG end=GetTickCount64()+secs*1000;while(GetTickCount64()<end){for(int i=0;i<100;i++)put(d+L"\\out\\f"+std::to_wstring(n++));Sleep(secs*1000/80);}
  ULONGLONG c1=cpu();ULONGLONG t2=GetTickCount64();run.Finish(false);ULONGLONG t3=GetTickCount64();
  int ok=0;for(int i=0;i<n;i++)ok+=marked(d+L"\\out\\f"+std::to_wstring(i));
  printf("prepare %llu ms; written %d, marked %d, failed %d, lost %d; finish %llu ms; cpu while watching %llu ms; peak %zu -> %zu KB; watches %zu\n",t1-t0,n,ok,run.Progress.GetFailed(),run.HasLost(),t3-t2,c1-c0,m0,mem(),run.GetWatchCount());
}
