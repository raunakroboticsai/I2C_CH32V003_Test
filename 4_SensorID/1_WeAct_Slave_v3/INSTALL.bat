@echo off
setlocal
title WeAct v3 firmware (sensor ID) - copy files
set "P=%USERPROFILE%\mounriver-studio-projects\CH32V003F4U"
set "B=%USERPROFILE%\mounriver-studio-projects\CH32V003F4U_before_v3_User_backup"

if not exist "%~dp0User\sensor_id.c" goto notextracted
if not exist "%P%\User\main.c" goto noproject

echo This copies the v3 firmware (sensor found by ID resistor) into:
echo   %P%
echo The current User folder is saved first in:
echo   %B%
echo.
pause

if exist "%B%\main.c" goto copyfiles
xcopy "%P%\User" "%B%\" /E /I /Y >nul
if errorlevel 1 goto failed
if not exist "%B%\main.c" goto failed

:copyfiles
copy /Y "%~dp0User\*.*" "%P%\User\" >nul
if errorlevel 1 goto failed
if not exist "%P%\User\sensor_id.c" goto failed
echo.
echo DONE. Now in MounRiver: Refresh, Clean, Build, Download - on EVERY board.
goto end

:notextracted
echo Please right-click the ZIP, choose Extract All, and run INSTALL.bat from the extracted folder.
goto end
:noproject
echo Project not found: %P%
echo Nothing was changed.
goto end
:failed
echo FAILED while copying. Close MounRiver and try again.
:end
echo.
pause
