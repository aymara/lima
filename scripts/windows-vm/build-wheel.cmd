@echo off
rem SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
rem
rem SPDX-License-Identifier: MIT
rem Build the aymara wheel with lima-python's scripts\build-wheel-windows.ps1
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set PATH=C:\dev\pyenv\Scripts;%PATH%
cd /d C:\dev\lima-python
if exist C:\dev\wheelhouse rmdir /s /q C:\dev\wheelhouse
powershell -ExecutionPolicy Bypass -File scripts\build-wheel-windows.ps1 -LimaDist C:\dev\dist -QtDir C:\dev\Qt\6.12.0\msvc2022_64 -ExtraInclude C:\dev\vcpkg\installed\x64-windows-release\include -OutDir C:\dev\wheelhouse > C:\dev\wheel.log 2>&1
echo build-wheel exit %ERRORLEVEL%
