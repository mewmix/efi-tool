@echo off
setlocal

rem Configure Visual Studio environment for x64 builds.
call "%ProgramFiles%\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat" -arch=amd64
if errorlevel 1 (
  echo Failed to initialize VS Dev Cmd.
  exit /b 1
)

rem Ensure vswhere.exe is discoverable for BaseTools.
set "PATH=%PATH%;%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"

rem Try to locate NASM (required for StackCheckLib on X64).
if "%NASM_PREFIX%"=="" (
  if exist "%ProgramFiles%\NASM\nasm.exe" (
    set "NASM_PREFIX=%ProgramFiles%\NASM\"
  ) else (
    for /f "delims=" %%I in ('where nasm 2^>NUL') do (
      set "NASM_PREFIX=%%~dpI"
      goto :nasm_done
    )
  )
)
:nasm_done

rem Run from repo root; assume edk2 is a sibling folder.
set "ROOT=%~dp0"
cd /d "%ROOT%edk2"

call edksetup.bat Rebuild
if errorlevel 1 exit /b 1

build -p ProbePkg/ProbePkg.dsc -a X64 -b RELEASE -t VS2022
exit /b %errorlevel%
