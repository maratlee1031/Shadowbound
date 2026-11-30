@echo off
rem Starts the prototype server (game + phone controller) and opens the game.
rem The phone must be on the same Wi-Fi; scan the QR code the game shows.
rem If Windows Firewall asks, allow Python on private networks. Keep this window open while playing.
chcp 65001 >nul
cd /d "%~dp0.."
start "" http://localhost:8770/prototype/move_tester/?play
python prototype\server.py
pause
