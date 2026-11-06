@echo off
py -3 "%~dp0scripts\open_keil.py" 3
if errorlevel 1 pause
