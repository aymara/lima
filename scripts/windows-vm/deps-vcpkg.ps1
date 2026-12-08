# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT

$ErrorActionPreference = 'Continue'
New-Item -ItemType Directory -Force C:\dev | Out-Null
Set-Location C:\dev
if (-not (Test-Path C:\dev\vcpkg)) { git clone --quiet https://github.com/microsoft/vcpkg.git }
Set-Location C:\dev\vcpkg
if (-not (Test-Path vcpkg.exe)) { .\bootstrap-vcpkg.bat -disableMetrics }
# Release-only triplet to halve build time and disk
.\vcpkg.exe install --triplet x64-windows-release --clean-after-build `
  boost-regex boost-filesystem boost-program-options boost-system boost-thread `
  boost-test boost-iostreams eigen3 icu 2>&1 | Select-String -Pattern 'error|Installing|elapsed|Total' | Select-Object -Last 40
"vcpkg exit: $LASTEXITCODE"
