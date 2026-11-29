@echo off
rem Serve the repository root over HTTP (browsers block loading FBX from file://)
rem and open the motion browser. Keep this window open while viewing.
cd /d "%~dp0..\.."
start "" http://localhost:8770/prototype/motion_browser/
python -m http.server 8770 --bind 127.0.0.1
