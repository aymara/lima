# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT

$ErrorActionPreference = 'Continue'
New-Item -ItemType Directory -Force C:\dev | Out-Null
Set-Location C:\dev
python -m pip install --quiet --upgrade aqtinstall
python -m aqt install-qt windows desktop 6.12.0 win64_msvc2022_64 --outputdir C:\dev\Qt --archives qtbase qtdeclarative 2>&1 | % { "$_" } | Select-Object -Last 5
Get-ChildItem C:\dev\Qt\6.12.0 -Name
$url = 'https://download.pytorch.org/libtorch/cpu/libtorch-win-shared-with-deps-2.1.0%2Bcpu.zip'
$ProgressPreference = 'SilentlyContinue'
Invoke-WebRequest -Uri $url -OutFile C:\dev\libtorch.zip
& 'C:\Program Files\7-Zip\7z.exe' x -y -oC:\dev C:\dev\libtorch.zip | Select-Object -Last 2
Remove-Item C:\dev\libtorch.zip
Get-ChildItem C:\dev\libtorch -Name
"{0:N0} GB free" -f ((Get-PSDrive C).Free/1GB)
