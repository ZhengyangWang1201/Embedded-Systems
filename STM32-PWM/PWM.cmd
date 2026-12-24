@echo off
cd /d "%~dp0"
py PWM.py
if errorlevel 1 pause
