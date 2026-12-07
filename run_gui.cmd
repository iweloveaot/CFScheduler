@echo off
setlocal
set "PROJECT_DIR=%~dp0"
set "QT_DIR=%PROJECT_DIR%.deps\Qt"
set "TOOLS_DIR=%PROJECT_DIR%.deps\Tools"
set "COMPILER_DIR=%TOOLS_DIR%\Tools\mingw1310_64\bin"

if not exist "%QT_DIR%\lib\cmake\Qt6\Qt6Config.cmake" goto missing
if not exist "%COMPILER_DIR%\g++.exe" goto missing
if not exist "%TOOLS_DIR%\bin\cmake.exe" goto missing
if not exist "%TOOLS_DIR%\ninja.exe" goto missing

set "PATH=%QT_DIR%\bin;%COMPILER_DIR%;%TOOLS_DIR%\bin;%TOOLS_DIR%;%PATH%"
cmake -S "%PROJECT_DIR%." -B "%PROJECT_DIR%build-local" -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH="%QT_DIR%" -DCMAKE_CXX_COMPILER="%COMPILER_DIR%\g++.exe" -DCMAKE_MAKE_PROGRAM="%TOOLS_DIR%\ninja.exe"
if errorlevel 1 goto failed
cmake --build "%PROJECT_DIR%build-local" --parallel 2
if errorlevel 1 goto failed
if /I "%~1"=="test" goto tests
"%PROJECT_DIR%build-local\cfs_simulator.exe"
exit /b %errorlevel%

:tests
"%PROJECT_DIR%build-local\scheduler_tests.exe"
exit /b %errorlevel%

:missing
echo Local Qt dependencies are missing. See GUI_GUIDE.md for Qt Creator or Linux instructions.
pause
exit /b 1

:failed
echo Build failed. See the messages above.
pause
exit /b 1
