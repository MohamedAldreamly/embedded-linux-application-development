
@echo off
setlocal

cd /d "%~dp0"

set "KEY=%USERPROFILE%\.ssh\id_ed25519_nxp"
set "TARGET=debian@127.0.0.1"
set "PORT=2222"
set "REMOTE=~/EmbeddedLinux/labs/01_cpp_compilation"

echo [1/3] Transferring source code...
scp -i "%KEY%" -P %PORT% main.cpp "%TARGET%:%REMOTE%/"

if errorlevel 1 exit /b 1

echo [2/3] Building application...
echo [3/3] Running application...

ssh -i "%KEY%" -p %PORT% %TARGET% "cd %REMOTE% && g++ -std=c++17 -Wall -Wextra -g main.cpp -o app && ./app && file app"

exit /b %errorlevel%
