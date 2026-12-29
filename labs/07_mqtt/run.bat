@echo off
setlocal
cd /d "%~dp0"

set "MODE=%~1"
if not "%MODE%"=="pub" if not "%MODE%"=="sub" if not "%MODE%"=="both" (
    echo Usage: run.bat pub^|sub^|both
    exit /b 1
)

set "KEY=%USERPROFILE%\.ssh\id_ed25519_nxp"
set "TARGET=debian@127.0.0.1"
set "PORT=2222"
set "REMOTE=~/EmbeddedLinux/labs/07_mqtt"

if not exist main.cpp (
    echo ERROR: main.cpp not found.
    exit /b 1
)

echo [1/3] Preparing remote directories...
ssh -i "%KEY%" -p %PORT% %TARGET% "mkdir -p %REMOTE%/build"
if errorlevel 1 exit /b 1

echo [2/3] Transferring main.cpp...
scp -i "%KEY%" -P %PORT% main.cpp "%TARGET%:%REMOTE%/"
if errorlevel 1 exit /b 1

echo [3/3] Building and running %MODE%...
ssh -t -i "%KEY%" -p %PORT% %TARGET% "cd %REMOTE% && g++ -std=c++17 -Wall -Wextra -Werror -g -pthread main.cpp -o build/app-%MODE% $(pkg-config --cflags --libs libmosquitto) && ./build/app-%MODE% %MODE%"

exit /b %errorlevel%