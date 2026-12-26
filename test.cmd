@echo off
setlocal
pushd "%~dp0" || exit /b 1
if not exist build mkdir build || goto failed
set "ZIG_GLOBAL_CACHE_DIR=%CD%\build\zig-cache"

set "compiler="
where.exe zig.exe >nul 2>&1 && set "compiler=zig.exe c++"
where.exe g++.exe >nul 2>&1 && set "compiler=g++.exe"
if exist ".tools\zig\zig.exe" set "compiler=.\.tools\zig\zig.exe c++"
if not defined compiler (
    echo No C++ compiler found. See "Test without hardware" in README.md.
    goto failed
)

echo Building bridge tests with %compiler%...
%compiler% -std=c++11 -Wall -Wextra tests\bridge_test.cpp -o build\bridge_test.exe || goto failed
build\bridge_test.exe || goto failed
echo Bridge tests passed.
popd
exit /b 0

:failed
popd
exit /b 1
