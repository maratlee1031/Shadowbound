@echo off
rem Serve the repository root over HTTP (browsers block loading FBX from file://)
rem and open the move tester. Keep this window open while testing.
set URL=http://localhost:8770/prototype/move_tester/
cd /d "%~dp0..\.."
netstat -ano | findstr /r /c:":8770 .*LISTENING" >nul
if %errorlevel%==0 (
  start "" %URL%
  exit /b
)
start "" %URL%
python -m http.server 8770 --bind 127.0.0.1
