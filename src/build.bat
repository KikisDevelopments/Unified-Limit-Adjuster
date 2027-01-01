@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "%~dp0"
ml64 /nologo /c detours.asm
if errorlevel 1 goto err
cl /nologo /O2 /MT /c ula.cpp
if errorlevel 1 goto err
rc /nologo /fo ula.res ula.rc
if errorlevel 1 goto err
link /nologo /DLL /OUT:UnifiedLimitAdjuster.asi ula.obj detours.obj ula.res kernel32.lib
if errorlevel 1 goto err
echo EXIT=0
goto eof
:err
echo EXIT=1
:eof
