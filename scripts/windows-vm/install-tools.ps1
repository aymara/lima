# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT

$ErrorActionPreference = 'Continue'
$common = @('--accept-source-agreements','--accept-package-agreements','--disable-interactivity','--silent','-e','--scope','machine')
foreach ($id in 'Git.Git','Kitware.CMake','Ninja-build.Ninja','Python.Python.3.12','7zip.7zip') {
  Write-Host "=== $id"
  winget install --id $id @common 2>&1 | Select-Object -Last 3
}
Write-Host "=== VS Build Tools"
winget install --id Microsoft.VisualStudio.2022.BuildTools -e --accept-source-agreements --accept-package-agreements --disable-interactivity --override "--quiet --wait --norestart --nocache --add Microsoft.VisualStudio.Workload.VCTools --add Microsoft.VisualStudio.Component.VC.Tools.x86.x64 --add Microsoft.VisualStudio.Component.Windows11SDK.26100" 2>&1 | Select-Object -Last 5
Write-Host "=== done"
