@echo off
rem build.bat - builds "Start demo.exe" and "Start program.exe" (launcher.cpp) into tools\launcher\out.
rem Needs Visual Studio's C++ tools. Static C runtime, so nothing has to be installed on the other PC.
setlocal
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
if not exist out mkdir out
rc /nologo /fo out\launcher.res launcher.rc || exit /b 1
cl /nologo /O1 /MT /EHsc /DUNICODE /D_UNICODE /DDEMO launcher.cpp out\launcher.res /Fo:out\demo.obj /Fe:"out\Start demo.exe" /link /SUBSYSTEM:WINDOWS shell32.lib user32.lib || exit /b 1
cl /nologo /O1 /MT /EHsc /DUNICODE /D_UNICODE launcher.cpp out\launcher.res /Fo:out\program.obj /Fe:"out\Start program.exe" /link /SUBSYSTEM:WINDOWS shell32.lib user32.lib || exit /b 1
