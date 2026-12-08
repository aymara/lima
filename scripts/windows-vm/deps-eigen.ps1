# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT

$ErrorActionPreference = 'Continue'
$ProgressPreference = 'SilentlyContinue'
Set-Location C:\dev
C:\dev\vcpkg\vcpkg.exe remove --triplet x64-windows-release eigen3 2>&1 | Select-Object -Last 1 | % { "$_" }
Invoke-WebRequest -Uri https://gitlab.com/libeigen/eigen/-/archive/3.4.0/eigen-3.4.0.tar.gz -OutFile eigen.tar.gz
tar -xzf eigen.tar.gz; Remove-Item eigen.tar.gz
cmake -S C:\dev\eigen-3.4.0 -B C:\dev\eigen-build -DCMAKE_INSTALL_PREFIX=C:/dev/eigen3 -DBUILD_TESTING=OFF -DEIGEN_BUILD_DOC=OFF 2>&1 | Select-Object -Last 1 | % { "$_" }
cmake --install C:\dev\eigen-build 2>&1 | Select-Object -Last 1 | % { "$_" }
Remove-Item -Recurse -Force C:\dev\eigen-3.4.0, C:\dev\eigen-build
Get-ChildItem -Recurse C:\dev\eigen3 -Filter Eigen3Config.cmake | % FullName
