@echo off
setlocal
cd /d "%~dp0"
set "PYTHONPATH="
set "PY=%LOCALAPPDATA%\PixelShopTools\venv\Scripts\python.exe"
if not exist "%PY%" set "PY=python"
"%PY%" tools\sync.py %*
if errorlevel 1 (
    echo Clock sync failed. Check the USB port and close any serial monitor.
    pause
    exit /b 1
)
echo Clock synchronized to UTC+08.
exit /b 0
