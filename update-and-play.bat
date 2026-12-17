@echo off
setlocal
cd /d "%~dp0"

where git >nul 2>nul
if errorlevel 1 (
    set "GIT=C:\Program Files\Git\cmd\git.exe"
) else (
    set "GIT=git"
)

"%GIT%" pull
if errorlevel 1 (
    echo.
    echo git pull failed. Check your internet connection and try again.
    pause
    exit /b 1
)

start "" "%~dp0launcher.exe"
