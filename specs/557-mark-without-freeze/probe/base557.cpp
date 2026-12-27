#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>
#pragma comment(lib,"advapi32.lib")
#include "../../../src/common/salzonerun.h"
static bool put(const std::wstring&p){HANDLE h=CreateFileW(p.c_str(),GENERIC_WRITE,7,0,CREATE_ALWAYS,0,0);DWORD w;bool ok=h!=INVALID_HANDLE_VALUE&&WriteFile(h,"x",1,&w,0);CloseHandle(h);return ok;}
static bool marked(const std::wstring&p){return GetFileAttributesW((p+L":Zone.Identifier").c_str())!=INVALID_FILE_ATTRIBUTES;}
int wmain(int argc,wchar_t**argv){ // folder through a letter, command to run meanwhile, the real folder
  std::wstring d=std::wstring(L"\\\\?\\")+argv[1],r=std::wstring(L"\\\\?\\")+argv[3];
  wprintf(L"base %ls\n",CSalZoneWatch::GetBase(SalZoneRealFolder(d+L"\\out\\")).c_str());
  CSalZoneRun run;run.Archive=d+L"\\arc\\a.zip";run.Mark.Read(run.Archive.c_str());run.Target=run.WorkDir=d+L"\\out";run.Command=L"x";
  run.Prepare();bool ok=put(d+L"\\out\\1.txt")&&put(d+L"\\arc\\2.txt");fflush(stdout);
  int rc=_wsystem(argv[2]);
  ULONGLONG t=GetTickCount64();run.Finish(false);std::wstring f;DWORD e=run.Progress.GetFirst(&f);
  wprintf(L"put %d, command %d, marked %d %d, failed %d (%u %ls), lost %d, elsewhere %d, finish %llu ms, shown %ls\n",ok,rc,marked(r+L"\\out\\1.txt"),marked(r+L"\\arc\\2.txt"),run.Progress.GetFailed(),e,f.c_str(),run.HasLost(),(int)run.Elsewhere,GetTickCount64()-t,run.GetShown(SalZoneRealFolder(d+L"\\out\\")+L"q").c_str());
}
