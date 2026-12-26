@echo off
setlocal
for %%B in ("%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe" "%ProgramFiles%\Microsoft\Edge\Application\msedge.exe" "%ProgramFiles%\Google\Chrome\Application\chrome.exe" "%LocalAppData%\Google\Chrome\Application\chrome.exe") do (
    if exist "%%~B" (
        start "" "%%~B" "%~dp0WiFi.html"
        exit /b
    )
)
start "" "%~dp0WiFi.html"
