@echo off
setlocal
cd /d "%~dp0"
set "PYTHONPATH="
set "PY=%LOCALAPPDATA%\PixelShopTools\venv\Scripts\python.exe"
if not exist "%PY%" set "PY=python"
"%PY%" tools\wifi_setup.py
if errorlevel 1 pause
