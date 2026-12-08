@echo off
rem SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
rem
rem SPDX-License-Identifier: MIT
rem Usage: limaenv.cmd <command...>  — runs a command with the LIMA runtime environment
set PATH=C:\dev\build\execEnv\lib;C:\dev\Qt\6.12.0\msvc2022_64\bin;C:\dev\vcpkg\installed\x64-windows-release\bin;C:\dev\libtorch\lib;%PATH%
if "%LIMA_CONF%"=="" set LIMA_CONF=C:\dev\build\execEnv\config
if "%LIMA_RESOURCES%"=="" set LIMA_RESOURCES=C:\dev\build\execEnv\resources
%*
