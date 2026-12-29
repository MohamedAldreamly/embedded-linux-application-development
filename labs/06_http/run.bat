@echo off
setlocal

cd /d "%~dp0"

set "MODE=%~1"

if "%MODE%"=="server" (
    set "SOURCE=mock_api.py"
) else (
    if not "%MODE%"=="get" if not "%MODE%"=="post" (
        echo Usage: run.bat server^|get^|post
        exit /b 1
    )

    set "SOURCE=main.cpp"
)

set "KEY=%USERPROFILE%\.ssh\id_ed25519_nxp"
set "TARGET=debian@127.0.0.1"
set "PORT=2222"
set "REMOTE=~/EmbeddedLinux/labs/06_http"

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

echo [3/3] Running %MODE%...

if "%MODE%"=="server" (
    ssh -t -i "%KEY%" -p %PORT% %TARGET% "cd %REMOTE% && python3 mock_api.py"
) else (
    ssh -t -i "%KEY%" -p %PORT% %TARGET% "cd %REMOTE% && g++ -std=c++17 -Wall -Wextra -g main.cpp -o build/main $(pkg-config --cflags --libs libcurl) && ./build/main %MODE%"
)

exit /b %errorlevel%