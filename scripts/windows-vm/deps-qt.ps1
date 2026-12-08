# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT

$ErrorActionPreference = 'Continue'
$ProgressPreference = 'SilentlyContinue'
$base = 'https://download.qt.io/online/qtsdkrepository/windows_x86/desktop/qt6_6120/qt6_6120_msvc2022_64/qt.qt6.6120.win64_msvc2022_64/6.12.0-0-202609280346'
$dest = 'C:\dev\Qt\6.12.0\msvc2022_64'
New-Item -ItemType Directory -Force $dest | Out-Null
foreach ($m in 'qtbase','qtdeclarative') {
  $f = "C:\dev\$m.7z"
  Invoke-WebRequest -Uri "$base$m-Windows-Windows_11_24H2-MSVC2022-Windows-Windows_11_24H2-X86_64.7z" -OutFile $f
  & 'C:\Program Files\7-Zip\7z.exe' x -y "-o$dest" $f | Select-Object -Last 1
  Remove-Item $f
}
Get-ChildItem $dest -Name
Test-Path "$dest\lib\cmake\Qt6\Qt6Config.cmake"
