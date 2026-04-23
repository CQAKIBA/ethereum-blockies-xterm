@echo off
setlocal

set "OUT=%~1"
if "%OUT%"=="" set "OUT=blockies.exe"

set "SRC=xterm_ethereum_blockies.h"

if not exist "%SRC%" (
  echo error: %SRC% not found in current directory 1>&2
  exit /b 1
)

where gcc >nul 2>nul
if errorlevel 1 (
  echo error: gcc not found in PATH 1>&2
  echo.
  echo Use MinGW-w64, MSYS2, or another GCC environment that provides gcc.exe. 1>&2
  exit /b 1
)

gcc -x c -std=c99 -Wall -Wextra -pedantic ^
  -DXTERM_ETHEREUM_BLOCKIES_IMPLEMENTATION ^
  -DXTERM_ETHEREUM_BLOCKIES_TEST_MAIN ^
  "%SRC%" -o "%OUT%"

if errorlevel 1 (
  echo build failed 1>&2
  exit /b 1
)

echo built: .\%OUT%
echo.
echo examples:
echo   .\%OUT% example-seed
echo   .\%OUT% --safe example-seed
echo   .\%OUT% --256 0x1234567890abcdef1234567890abcdef12345678
echo   .\%OUT% --evm-normalize 5Aaeb6053F3E94C9b9A09f33669435E7Ef1BeAed

endlocal
