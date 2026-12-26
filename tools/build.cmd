@echo off
rem Builds SnugZip with Visual Studio 2022 or later.
rem usage: tools\build.cmd x64^|arm64      The files go to dist\x64 or dist\arm64
setlocal
set ARCH=%1
if "%ARCH%"=="x64" (set VCARCH=x64) else if "%ARCH%"=="arm64" (set VCARCH=x64_arm64) else (
  echo usage: %~nx0 x64^|arm64
  exit /b 1
)
set ROOT=%~dp0..
set OUT=%ROOT%\dist\%ARCH%
if not exist "%OUT%" mkdir "%OUT%"
set VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -property installationPath`) do set VSDIR=%%i
if not defined VSDIR (
  echo Visual Studio was not found
  exit /b 1
)

call :env %VCARCH% || exit /b 1
call :make %ARCH% UI\FileManager SnugZip.exe SnugZip.exe || exit /b 1
call :make %ARCH% UI\GUI SnugZipG.exe SnugZipG.exe || exit /b 1
call :make %ARCH% UI\Console 7z.exe 7z.exe || exit /b 1
call :make %ARCH% UI\Explorer SnugZipShell.dll SnugZipShell.dll || exit /b 1
call :make %ARCH% Bundles\Format7zF 7z.dll 7z.dll || exit /b 1
endlocal & set ARCH=%ARCH%& set ROOT=%ROOT%& set OUT=%OUT%& set VSDIR=%VSDIR%

rem 32-bit: the context menu for 32-bit programs, and SFX modules that work on any Windows
setlocal
call :env x64_x86 || exit /b 1
call :make x86 UI\Explorer SnugZipShell.dll SnugZipShell32.dll || exit /b 1
call :make x86 Bundles\SFXWin 7z.sfx 7z.sfx || exit /b 1
call :make x86 Bundles\SFXCon 7zCon.sfx 7zCon.sfx || exit /b 1
echo Done: %OUT%
exit /b 0

:env
call "%VSDIR%\VC\Auxiliary\Build\vcvarsall.bat" %1 >nul
exit /b %errorlevel%

:make
echo ==== %2 (%1)
pushd "%ROOT%\CPP\7zip\%2" || exit /b 1
nmake -nologo PLATFORM=%1 || (popd & exit /b 1)
copy /y %1\%3 "%OUT%\%4" >nul || (popd & exit /b 1)
popd
exit /b 0
