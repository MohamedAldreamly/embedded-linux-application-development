@echo off
setlocal

cd /d "%~dp0"

if "%~1"=="" (
    set "APP=main"
) else (
    set "APP=%~n1"
)

if /i "%APP%"=="main" (
    set "SOURCE=main.cpp"
) else (
    set "SOURCE=src\%APP%.cpp"
)

set "KEY=%USERPROFILE%\.ssh\id_ed25519_nxp"
set "TARGET=debian@127.0.0.1"
set "PORT=2222"
set "REMOTE=~/EmbeddedLinux/labs/04_uart"

if not exist "%SOURCE%" (
    echo ERROR: Source file not found: %SOURCE%
    exit /b 1
)

echo [1/3] Preparing remote directories...

ssh -i "%KEY%" -p %PORT% %TARGET% "mkdir -p %REMOTE%/build"

if errorlevel 1 exit /b 1

echo [2/3] Transferring %SOURCE%...

scp -i "%KEY%" -P %PORT% "%SOURCE%" "%TARGET%:%REMOTE%/"

if errorlevel 1 exit /b 1

echo [3/3] Building and running %APP%...

ssh -t -i "%KEY%" -p %PORT% %TARGET% "cd %REMOTE% && g++ -std=c++17 -Wall -Wextra -g %APP%.cpp -o build/%APP% && file build/%APP% && sudo ./build/%APP%"

exit /b %errorlevel%