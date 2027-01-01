@echo off
setlocal
cd /d "%~dp0"

set "MODE=%~1"

if not "%MODE%"=="info" if not "%MODE%"=="fork" if not "%MODE%"=="memory" if not "%MODE%"=="fd" if not "%MODE%"=="exec" if not "%MODE%"=="execfail" if not "%MODE%"=="waitblock" if not "%MODE%"=="waitnonblock" if not "%MODE%"=="zombie" if not "%MODE%"=="orphan" if not "%MODE%"=="control" if not "%MODE%"=="signal" if not "%MODE%"=="sigchld" if not "%MODE%"=="unique" (
    echo Usage: run.bat info^|fork^|memory^|fd^|exec^|execfail^|waitblock^|waitnonblock^|zombie^|orphan^|control^|signal^|sigchld^|unique
    exit /b 1
)

set "KEY=%USERPROFILE%\.ssh\id_ed25519_nxp"
set "TARGET=debian@127.0.0.1"
set "PORT=2222"
set "REMOTE=~/EmbeddedLinux/labs/08_processes"

echo [1/3] Preparing remote directories...
ssh -i "%KEY%" -p %PORT% %TARGET% "mkdir -p %REMOTE%/build"
if errorlevel 1 exit /b 1

echo [2/3] Transferring main.cpp...
scp -i "%KEY%" -P %PORT% main.cpp "%TARGET%:%REMOTE%/"
if errorlevel 1 exit /b 1

echo [3/3] Building and running...
ssh -t -i "%KEY%" -p %PORT% %TARGET% "cd %REMOTE% && g++ -std=c++17 -Wall -Wextra -Werror -g main.cpp -o build/app && ./build/app %MODE%"

exit /b %errorlevel%