@echo off
rem SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
rem
rem SPDX-License-Identifier: MIT
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
set PATH=C:\dev\build\execEnv\lib;C:\dev\Qt\6.12.0\msvc2022_64\bin;C:\dev\vcpkg\installed\x64-windows-release\bin;C:\dev\libtorch\lib;%PATH%
set LIMA_CONF=C:\dev\build\execEnv\config
set LIMA_RESOURCES=C:\dev\build\execEnv\resources
cd /d C:\dev\build
ctest --timeout 120 -j 4 %* > C:\dev\ctest.log 2>&1
echo ctest exit %ERRORLEVEL%
