@echo off
rem Build Attendance.exe on Windows with MSVC (x86, static CRT, no runtime).
rem Run from the repository root:  native-app\build.bat
setlocal
where cl >nul 2>nul
if errorlevel 1 (
  echo [!] cl.exe not found. Open a "x86 Native Tools Command Prompt for VS" and run this again.
  exit /b 1
)
if not exist build\native mkdir build\native
if not exist dist\native mkdir dist\native
cl /nologo /W3 /O2 /MT /GS- /EHsc /std:c++17 /utf-8 /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0601 /DWINVER=0x0601 /D_CRT_SECURE_NO_WARNINGS /wd4996 /Fobuild\native\\ /TC /DSQLITE_THREADSAFE=0 /DSQLITE_OMIT_LOAD_EXTENSION /DSQLITE_DEFAULT_MEMSTATUS=0 /c native-app\sqlite\sqlite3.c
if errorlevel 1 exit /b 1
cl /nologo /W3 /O2 /MT /GS- /EHsc /std:c++17 /utf-8 /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0601 /DWINVER=0x0601 /D_CRT_SECURE_NO_WARNINGS /wd4996 /Fobuild\native\\ /Inative-app /Inative-app\src /Inative-app\sqlite /c native-app\src\app.cpp native-app\src\models.cpp native-app\src\db.cpp native-app\src\biz_rules.cpp native-app\src\biz_reports.cpp native-app\src\biz_backup.cpp native-app\src\ui.cpp native-app\src\screens.cpp native-app\src\dialogs.cpp native-app\src\commands.cpp native-app\src\main.cpp
if errorlevel 1 exit /b 1
rc /nologo /fo build\native\app.res native-app\app.rc
if errorlevel 1 exit /b 1
cl /nologo /MT /EHsc build\native\*.obj build\native\app.res /link /SUBSYSTEM:WINDOWS,6.01 /MACHINE:X86 /MANIFEST:EMBED /MANIFESTINPUT:native-app\app.manifest /OUT:dist\native\Attendance.exe user32.lib gdi32.lib gdiplus.lib shell32.lib comdlg32.lib ole32.lib advapi32.lib
if errorlevel 1 exit /b 1
echo.
echo Built: dist\native\Attendance.exe
