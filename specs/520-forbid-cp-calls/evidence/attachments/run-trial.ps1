$v=Get-ChildItem 'C:\Program Files\Microsoft Visual Studio\2022\*\VC\Auxiliary\Build\vcvars64.bat' | Select-Object -First 1
$s=$args[0]  # the src folder; files.rsp lists the source files to check
$a="/nologo /Zs /MP /J /EHsc /W3 /std:c++latest /MT /FI`"$PWD\forbidden-calls-trial.h`" /I$s /I$s\common /I$s\common\dep /I$s\plugins\shared /DSAFE_ALLOC /D_MT /DWIN32 /D_WINDOWS /DINSIDE_SALAMANDER /DWINVER=0x0601 /D_WIN32_WINNT=0x0601 /D_WIN32_IE=0x0800 /D_CRT_SECURE_NO_WARNINGS /D_SCL_SECURE_NO_WARNINGS /D_CRT_SECURE_CPP_OVERLOAD_STANDARD_NAMES /D_CRT_SECURE_CPP_OVERLOAD_STANDARD_NAMES_COUNT /DBZ_NO_STDIO /DNDEBUG /DMESSAGES_DISABLE @files.rsp"
cmd /c "call `"$($v.FullName)`" >nul && cl $a > out.txt 2>&1"
"exit $LASTEXITCODE"
