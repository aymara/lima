<!--
SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>

SPDX-License-Identifier: MIT
-->

# Building LIMA and the aymara wheel in a Windows VM

Helper scripts to build and test LIMA and the Windows `aymara` wheel natively,
in a Windows 11 virtual machine driven from a Linux host over SSH. They are
developer tools, not used by the CI (see `.github/workflows/build-win.yml`);
the native Windows build itself is documented in
[`docs/install/windows.md`](../../docs/install/windows.md).

## The virtual machine

- A Windows 11 VM (e.g. made with [quickemu](https://github.com/quickemu-project/quickemu))
  with the OpenSSH server enabled and PowerShell as the SSH shell.
- The host scripts reach it with `ssh -p $WINVM_PORT $WINVM`, by default
  `quickemu@localhost` on port `22220` (quickemu's forwarded port). Set
  `WINVM` and `WINVM_PORT` to use another one.
- Everything lives in `C:\dev` on the VM: the sources (`C:\dev\lima`,
  `C:\dev\lima-python`), the build (`C:\dev\build`), the install
  (`C:\dev\dist`), the dependencies, the wheel (`C:\dev\wheelhouse`), the
  logs (`C:\dev\*.log`) and the test venv (`C:\dev\testenv`).

## Setting up the VM (once)

Run in the VM, in this order (as administrator for the first one):

1. `install-tools.ps1`: Git, CMake, Ninja, Python 3.12, 7-Zip and the Visual
   Studio 2022 Build Tools (C++ workload, Windows 11 SDK), with winget.
2. `deps-vcpkg.ps1`: vcpkg and the Boost and ICU libraries
   (`x64-windows-release` triplet).
3. `deps-eigen.ps1`: Eigen 3.4.0, installed from its sources (instead of
   vcpkg's Eigen).
4. `deps-qt-torch.ps1`: Qt 6.12.0 (with aqtinstall) and libtorch 2.1.0 (CPU).
   `deps-qt.ps1` installs the same Qt from the Qt online repository archives
   instead, when aqtinstall does not know the Qt version yet.
5. Copy the `.cmd` scripts and `wheel_smoke.py` to `C:\dev`: the host scripts
   call them there.

## Daily use, from the Linux host

| Script | What it does |
| --- | --- |
| `sync-to-vm.sh <checkout> <C:/dev/target>` | Copies the tracked and untracked (not ignored) files of a checkout to the VM |
| `rebuild.sh` | Syncs LIMA (`$LIMA_SRC`, default: this checkout) to `C:\dev\lima`, configures and builds it, and summarizes the errors |
| `wheel-cycle.sh` | `rebuild.sh`, then a clean install, the wheel (lima-python's `scripts\build-wheel-windows.ps1`) and `wheel_smoke.py` in a fresh venv |
| `wheel-test.sh` | Rebuilds the wheel only, reinstalls it in the test venv and runs lima-python's pytest suite |

`wheel-cycle.sh` and `wheel-test.sh` sync lima-python from
`$LIMA_PYTHON_SRC` (default: `lima-python` next to this LIMA checkout).
Sync a clean checkout or worktree: untracked files are copied too.

## In the VM

| Script | What it does |
| --- | --- |
| `build-lima.cmd [configure\|build\|install\|package <generator>]` | Configures (Release with debug info), builds, installs or packages LIMA (logs in `C:\dev`) |
| `ctest-lima.cmd [ctest options]` | Runs the tests of the build tree |
| `limaenv.cmd <command>` | Runs a command with the LIMA runtime environment of the build tree |
| `build-wheel.cmd` | Builds the aymara wheel into `C:\dev\wheelhouse` |

## Python helpers

| Script | What it checks |
| --- | --- |
| `wheel_smoke.py` | An analysis with the installed wheel (`ud-eng`, `deepud`) |
| `wheel_text.py` | The character offsets of the tokens and entities |
| `torch_coexist.py torch-first\|lima-first` | LIMA and PyTorch in the same process, in both import orders |
| `plugin_check.py` | That the LIMA plugin DLLs of the installed wheel load |
| `wheel_summary.py <wheel>` | The content of a wheel and the size of its bundled DLLs |
| `check_mangled.py <wheel>` | That the bundled non-LIMA DLLs have delvewheel's hashed names |
| `lima_dll_graph.py <bin dir>` | Which LIMA DLLs are libraries and which are leaf plugins (needs `pefile`) |
