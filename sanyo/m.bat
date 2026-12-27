@echo off
setlocal
pushd "%~dp0.."
where cl >nul 2>nul || call sanyo\msvcenv.bat || exit /b 1
if /I "%VSCMD_ARG_TGT_ARCH%"=="arm64" (
    call marm64r.bat
) else (
    call mr.bat
)
set result=%errorlevel%
popd
exit /b %result%
