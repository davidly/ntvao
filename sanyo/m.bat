@echo off
setlocal
pushd "%~dp0"
where cl >nul 2>nul || call msvcenv.bat || exit /b 1
cl /nologo /O2 /std:c++17 /EHsc /MT /DNDEBUG /DNOMINMAX /DNTVAO_SANYO /I.. ..\ntvao.cxx ..\mos6502.cxx /Fe:sanyo.exe /link user32.lib gdi32.lib ntdll.lib
set result=%errorlevel%
popd
exit /b %result%
