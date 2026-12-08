#!/bin/bash
# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT

# Rebuild the wheel only (LIMA install unchanged), reinstall it in the test venv, run pytest
S=$(dirname "$0")
# LIMA_PYTHON_SRC: the lima-python checkout (default: lima-python next to LIMA)
LIMA_PYTHON_SRC=${LIMA_PYTHON_SRC:-$(git -C "$S" rev-parse --show-toplevel)/../lima-python}
WINVM=${WINVM:-quickemu@localhost}; WINVM_PORT=${WINVM_PORT:-22220}
$S/sync-to-vm.sh "$LIMA_PYTHON_SRC" C:/dev/lima-python 2>&1 | grep -av cargo/env
ssh -p "$WINVM_PORT" "$WINVM" 'cmd /c C:\dev\build-wheel.cmd; C:\dev\testenv\Scripts\python.exe -m pip install --quiet pytest pytest-cov pytest-depends 2>$null; C:\dev\testenv\Scripts\python.exe -m pip install --quiet --force-reinstall --no-deps (Get-ChildItem C:\dev\wheelhouse\*.whl)[0].FullName 2>$null; Remove-Item -Recurse -Force C:\dev\pytests -ErrorAction SilentlyContinue; New-Item -ItemType Directory C:\dev\pytests | Out-Null; Copy-Item -Recurse C:\dev\lima-python\tests C:\dev\pytests\tests; Copy-Item C:\dev\lima-python\pytest.ini C:\dev\pytests\; $env:PATH="C:\Windows\system32;C:\Windows"; cd C:\dev\pytests; C:\dev\testenv\Scripts\python.exe -m pytest -p no:cacheprovider -q tests 2>&1 | Select-String -Pattern "^FAILED|^ERROR|passed|failed" | Select-Object -Last 15 | % { $_.Line.Substring(0, [math]::Min(220, $_.Line.Length)) }' 2>&1 | grep -av 'post-quantum\|store now\|upgraded. See\|cargo/env'
