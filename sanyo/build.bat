@echo off
setlocal
pushd "%~dp0.."
set "mode=OFF"
if /i "%~1"=="debug" set "mode=ON"
set "target="
set "output=ntvao.exe"
if /i "%~1"=="sanyo_smoke" (
    set "target=sanyo_smoke"
)
if /i "%~2"=="mingw" goto mingw
if not defined VCToolsInstallDir call sanyo\msvcenv.bat
if errorlevel 1 goto failed
set "build=sanyo\build-msvc-%VSCMD_ARG_TGT_ARCH%"
goto configure

:mingw
set "CC=gcc"
set "CXX=g++"
set "build=sanyo\build-mingw"
set "output=ntvaog.exe"

:configure
cmake -S sanyo -B "%build%" -G Ninja -DCMAKE_BUILD_TYPE=Release -DNTVAO_DEBUG=%mode% -DFETCHCONTENT_SOURCE_DIR_SDL2="%SDL2_SOURCE_DIR%"
if errorlevel 1 goto failed
cmake --build "%build%" --target ntvao %target%
if errorlevel 1 goto failed
copy /y "%build%\ntvao.exe" "%output%" >nul
if errorlevel 1 goto failed
if "%target%"=="sanyo_smoke" copy /y "%build%\sanyo_smoke.exe" sanyo\ >nul
if errorlevel 1 goto failed
popd
exit /b 0
:failed
popd
exit /b 1
