@echo off
cd /d "%~dp0desktop_app"
python app.py
if errorlevel 1 pause
