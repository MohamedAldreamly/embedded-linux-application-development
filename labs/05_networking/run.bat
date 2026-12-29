@echo off
setlocal

cd /d "%~dp0"

set "APP=%~1"
set "PROTOCOL=%~2"

if not "%APP%"=="server" if not "%APP%"=="client" (
    echo Usage: run.bat server^|client tcp^|udp
    exit /b 1
)

if not "%PROTOCOL%"=="tcp" if not "%PROTOCOL%"=="udp" (
    echo ERROR: Select tcp or udp.
    exit /b 1
)

set "SOURCE=%APP%.cpp"
set "KEY=%USERPROFILE%\.ssh\id_ed25519_nxp"
set "TARGET=debian@127.0.0.1"
set "PORT=2222"
set "REMOTE=~/EmbeddedLinux/labs/05_networking"

if not exist "%SOURCE%" (
    echo ERROR: Source file not found.
    exit /b 1
)

echo [1/3] Preparing remote directories...

ssh -i "%KEY%" -p %PORT% %TARGET% "mkdir -p %REMOTE%/build"

if errorlevel 1 exit /b 1

echo [2/3] Transferring %SOURCE%...

scp -i "%KEY%" -P %PORT% "%SOURCE%" "%TARGET%:%REMOTE%/"

if errorlevel 1 exit /b 1

echo [3/3] Building and running %APP% in %PROTOCOL% mode...

ssh -t -i "%KEY%" -p %PORT% %TARGET% "cd %REMOTE% && g++ -std=c++17 -Wall -Wextra -g %APP%.cpp -o build/%APP% && ./build/%APP% %PROTOCOL%"

exit /b %errorlevel%