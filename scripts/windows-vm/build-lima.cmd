@echo off
rem SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
rem
rem SPDX-License-Identifier: MIT
rem Usage: build-lima.cmd [configure|build|install]  (default: configure+build)
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set PATH=C:\dev\Qt\6.12.0\msvc2022_64\bin;C:\dev\vcpkg\installed\x64-windows-release\bin;C:\dev\libtorch\lib;%PATH%
set STEP=%1
if "%STEP%"=="build" goto build
if "%STEP%"=="install" goto install
if "%STEP%"=="package" goto package
cmake -G Ninja -S C:\dev\lima -B C:\dev\build ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_TOOLCHAIN_FILE=C:/dev/vcpkg/scripts/buildsystems/vcpkg.cmake ^
  -DVCPKG_TARGET_TRIPLET=x64-windows-release ^
  "-DCMAKE_PREFIX_PATH=C:/dev/Qt/6.12.0/msvc2022_64;C:/dev/libtorch" ^
  -DCMAKE_INSTALL_PREFIX=C:/dev/dist ^
  -DEigen3_DIR=C:/dev/eigen3/share/eigen3/cmake ^
  -DLIMA_VERSION_RELEASE=dev ^
  -DWITH_LIMA_RESOURCES=ON -DWITH_GUI=OFF -DWITH_DEBUG_MESSAGES=ON ^
  "-DCMAKE_CXX_FLAGS_RELEASE=/O2 /Ob2 /DNDEBUG /Z7" "-DCMAKE_C_FLAGS_RELEASE=/O2 /Ob2 /DNDEBUG /Z7" ^
  -DCMAKE_SHARED_LINKER_FLAGS_RELEASE=/DEBUG -DCMAKE_EXE_LINKER_FLAGS_RELEASE=/DEBUG -DCMAKE_MODULE_LINKER_FLAGS_RELEASE=/DEBUG ^
  -DWITH_ARCH=OFF -DWITH_ASAN=OFF > C:\dev\configure.log 2>&1
set RC=%ERRORLEVEL%
echo configure exit %RC%
if not "%RC%"=="0" exit /b %RC%
if "%STEP%"=="configure" exit /b 0
:build
cmake --build C:\dev\build -- -k 0 > C:\dev\build.log 2>&1
set RC=%ERRORLEVEL%
echo build exit %RC%
exit /b %RC%
:install
cmake --install C:\dev\build > C:\dev\install.log 2>&1
echo install exit %ERRORLEVEL%
exit /b 0
:package
rem Usage: build-lima.cmd package <cpack generator, e.g. ZIP or NSIS>
cd /d C:\dev\build
cpack -G %2 > C:\dev\cpack.log 2>&1
echo cpack exit %ERRORLEVEL%
