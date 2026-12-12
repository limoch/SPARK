@echo off
cd /d "%~dp0"
py -3 starboy_studio.py
if errorlevel 1 pause
