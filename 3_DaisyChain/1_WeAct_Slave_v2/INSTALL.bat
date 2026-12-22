@echo off
setlocal
title WeAct v2 firmware - copy files
set "P=%USERPROFILE%\mounriver-studio-projects\CH32V003F4U"
set "B=%USERPROFILE%\mounriver-studio-projects\CH32V003F4U_v1_User_backup"

if not exist "%~dp0User\enumeration.c" goto notextracted
if not exist "%P%\User\main.c" goto noproject

echo This copies the new v2 firmware into your MounRiver project:
echo   %P%
echo Your old v1 code is saved first in:
echo   %B%
echo.
choice /C AP /M "Buzzer type: A = active, P = passive"
if errorlevel 2 set "T=P"
if not defined T set "T=A"

if exist "%B%\main.c" goto copyfiles
xcopy "%P%\User" "%B%\" /E /I /Y >nul
if errorlevel 1 goto failed
if not exist "%B%\main.c" goto failed

:copyfiles
copy /Y "%~dp0User\*.*" "%P%\User\" >nul
if errorlevel 1 goto failed
if "%T%"=="A" copy /Y "%~dp0app_config_active.h" "%P%\User\app_config.h" >nul
if errorlevel 1 goto failed
if not exist "%P%\User\enumeration.c" goto failed
echo.
echo DONE. The v2 code is in your project.
echo Now in MounRiver: Refresh, Build, Download.
goto end

:notextracted
echo Please right-click the ZIP, choose Extract All, and run INSTALL.bat from the extracted folder.
goto end
:noproject
echo Project not found: %P%
echo Nothing was changed. Send a photo of this window to Claude.
goto end
:failed
echo FAILED while copying. Close MounRiver and try again, or send a photo of this window to Claude.
:end
echo.
pause
