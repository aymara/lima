#!/bin/bash
# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT

# sync worktree → VM, configure, build, summarize
# LIMA_SRC: the LIMA checkout to build (default: the one of this script)
W=$(dirname "$0")
LIMA_SRC=${LIMA_SRC:-$(git -C "$W" rev-parse --show-toplevel)}
WINVM=${WINVM:-quickemu@localhost}; WINVM_PORT=${WINVM_PORT:-22220}
$W/sync-to-vm.sh "$LIMA_SRC" C:/dev/lima 2>&1 | grep -av cargo/env
ssh -p "$WINVM_PORT" "$WINVM" '$t=Get-Date; cmd /c C:\dev\build-lima.cmd configure; cmd /c C:\dev\build-lima.cmd build; "elapsed: " + ((Get-Date)-$t).ToString(); $l = Get-Content C:\dev\build.log; "FAILED: " + ($l | Select-String "^FAILED:").Count; $l | Select-String "ninja: (error|build stopped|no work)" | % Line; $l | Select-String ": (fatal )?error [A-Z]+[0-9]+" | % { $x = $_.Line -replace "^.*?\\lima\\",""; $x.Substring(0, [math]::Min(500, $x.Length)) } | Sort-Object -Unique | Select-Object -First 40; $l | Select-Object -Last 2' 2>&1 | grep -av 'post-quantum\|store now\|upgraded. See\|cargo/env'
