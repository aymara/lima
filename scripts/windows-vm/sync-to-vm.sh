#!/bin/bash
# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT

# Usage: sync-to-vm.sh <worktree> <C:/dev/target>   — copies tracked + modified files
set -e
WINVM=${WINVM:-quickemu@localhost}; WINVM_PORT=${WINVM_PORT:-22220}
src=$1; dst=$2; tarball=$(mktemp --suffix=.tar.gz)
{ git -C "$src" ls-files -z --recurse-submodules; git -C "$src" ls-files -z --others --exclude-standard; } \
  | tar -C "$src" --null -T - -czf "$tarball"
scp -P "$WINVM_PORT" -q "$tarball" "$WINVM:C:/dev/sync.tar.gz"
ssh -p "$WINVM_PORT" "$WINVM" "New-Item -ItemType Directory -Force $dst | Out-Null; tar -xzf C:/dev/sync.tar.gz -C $dst; Remove-Item C:/dev/sync.tar.gz; 'synced ' + (Get-ChildItem -Recurse -File $dst | Measure-Object).Count + ' files'" 2>&1 | grep -av 'post-quantum\|store now\|upgraded. See'
rm -f "$tarball"
