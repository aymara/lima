#!/bin/bash
# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT

# LIMA rebuild + clean install + wheel + smoke test in a fresh venv
S=$(dirname "$0")
# LIMA_PYTHON_SRC: the lima-python checkout (default: lima-python next to LIMA)
LIMA_PYTHON_SRC=${LIMA_PYTHON_SRC:-$(git -C "$S" rev-parse --show-toplevel)/../lima-python}
WINVM=${WINVM:-quickemu@localhost}; WINVM_PORT=${WINVM_PORT:-22220}
F='post-quantum\|store now\|upgraded. See\|cargo/env'
$S/rebuild.sh 2>&1 | grep -E 'exit|FAILED|error'
$S/sync-to-vm.sh "$LIMA_PYTHON_SRC" C:/dev/lima-python 2>&1 | grep -av cargo/env
ssh -p "$WINVM_PORT" "$WINVM" 'Remove-Item -Recurse -Force C:\dev\dist -ErrorAction SilentlyContinue; cmd /c C:\dev\build-lima.cmd install; cmd /c C:\dev\build-wheel.cmd; Get-ChildItem C:\dev\wheelhouse | % { $_.Name + "  " + [math]::Round($_.Length/1MB) + " MB" }; Remove-Item -Recurse -Force C:\dev\testenv -ErrorAction SilentlyContinue; python -m venv C:\dev\testenv; C:\dev\testenv\Scripts\python.exe -m pip install --quiet (Get-ChildItem C:\dev\wheelhouse\*.whl)[0].FullName 2>$null; $env:PATH="C:\Windows\system32;C:\Windows"; cd $env:TEMP; C:\dev\testenv\Scripts\python.exe C:\dev\wheel_smoke.py 2>&1 | % { "$_" }; "smoke exit $LASTEXITCODE"' 2>&1 | grep -av "$F" | cut -c1-250
