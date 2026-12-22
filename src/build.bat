@echo off
rem Builds persistent_makeup.asi. Needs Visual Studio 2022 (C++ desktop tools, x64).
where cl >nul 2>nul || call "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
cl /nologo /W3 /O2 /EHa /LD /MT /utf-8 /D_CRT_SECURE_NO_WARNINGS persistent_makeup.cpp /Fe:persistent_makeup.asi kernel32.lib || exit /b 1
del persistent_makeup.obj persistent_makeup.exp persistent_makeup.lib 2>nul
