@echo off
setlocal
set "PROJECT_DIR=%~dp0"
set "TOOLS_DIR=%PROJECT_DIR%.deps\Tools"
set "COMPILER_DIR=%TOOLS_DIR%\Tools\mingw1310_64\bin"

if not exist "%COMPILER_DIR%\g++.exe" goto missing
if not exist "%TOOLS_DIR%\bin\cmake.exe" goto missing
if not exist "%TOOLS_DIR%\ninja.exe" goto missing

set "PATH=%COMPILER_DIR%;%TOOLS_DIR%\bin;%TOOLS_DIR%;%PATH%"
cmake -S "%PROJECT_DIR%." -B "%PROJECT_DIR%build-tests" -G Ninja -DBUILD_GUI=OFF -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER="%COMPILER_DIR%\g++.exe" -DCMAKE_MAKE_PROGRAM="%TOOLS_DIR%\ninja.exe"
if errorlevel 1 exit /b 1
cmake --build "%PROJECT_DIR%build-tests" --target scheduler_tests --parallel 2
if errorlevel 1 exit /b 1
"%PROJECT_DIR%build-tests\scheduler_tests.exe"
exit /b %errorlevel%

:missing
echo Local compiler or CMake is missing. See TESTING.md for build instructions.
exit /b 1
