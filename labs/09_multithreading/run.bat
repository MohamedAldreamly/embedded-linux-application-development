@echo off
setlocal
cd /d "%~dp0"

set "MODE=%~1"

if not "%MODE%"=="create" if not "%MODE%"=="join" if not "%MODE%"=="detach" if not "%MODE%"=="shared" if not "%MODE%"=="race" if not "%MODE%"=="mutex" if not "%MODE%"=="atomic" if not "%MODE%"=="condition" if not "%MODE%"=="condition_all" if not "%MODE%"=="condition_timeout" if not "%MODE%"=="queue" if not "%MODE%"=="deadlock" if not "%MODE%"=="deadlock_free" if not "%MODE%"=="shutdown" if not "%MODE%"=="unique" (
    echo Usage: run.bat create|join|detach|shared|race|mutex|atomic|condition|condition_all|condition_timeout|queue|deadlock|deadlock_free|shutdown|unique
    exit /b 1
)

set "KEY=%USERPROFILE%\.ssh\id_ed25519_nxp"
set "TARGET=debian@127.0.0.1"
set "PORT=2222"
set "REMOTE=~/EmbeddedLinux/labs/09_multithreading"

echo [1/3] Preparing remote directories...
ssh -i "%KEY%" -p %PORT% %TARGET% "mkdir -p %REMOTE%/build"
if errorlevel 1 exit /b 1

echo [2/3] Transferring main.cpp...
scp -i "%KEY%" -P %PORT% main.cpp "%TARGET%:%REMOTE%/"
if errorlevel 1 exit /b 1

echo [3/3] Building and running...
ssh -t -i "%KEY%" -p %PORT% %TARGET% "cd %REMOTE% && g++ -std=c++17 -Wall -Wextra -Werror -g -pthread main.cpp -o build/app && %RUN%"
exit /b %errorlevel%