@echo off
rem build.cmd - fallback build without CMake.
rem Usage: build.cmd [test] [cl|g++|clang++]
rem Picks the first compiler found in this order: cl, g++, clang++.
rem Output goes to build\cmd\. "test" also runs the smoke test.

setlocal EnableDelayedExpansion
cd /d "%~dp0"

set RUN_TESTS=0
set CXX=
for %%A in (%*) do (
    if /i "%%~A"=="test" set RUN_TESTS=1
    if /i "%%~A"=="cl" set CXX=cl
    if /i "%%~A"=="g++" set CXX=g++
    if /i "%%~A"=="clang++" set CXX=clang++
)

if "%CXX%"=="" (
    where cl >nul 2>nul && set CXX=cl
)
if "%CXX%"=="" (
    where g++ >nul 2>nul && set CXX=g++
)
if "%CXX%"=="" (
    where clang++ >nul 2>nul && set CXX=clang++
)
if "%CXX%"=="" (
    echo build.cmd: no C++ compiler found. Install Visual Studio Build Tools or a MinGW toolchain,
    echo or run this script from a "Developer Command Prompt for VS".
    exit /b 1
)

set OUT=build\cmd
if not exist "%OUT%" mkdir "%OUT%"

set CORE=
for %%F in (src\*.cpp) do (
    if /i not "%%~nxF"=="main.cpp" set CORE=!CORE! %%F
)

echo build.cmd: compiler %CXX%

if /i "%CXX%"=="cl" (
    cl /nologo /std:c++17 /EHsc /W3 /D_CRT_SECURE_NO_WARNINGS /Isrc /Fo"%OUT%\\" /Fe"%OUT%\fwpe.exe" src\main.cpp !CORE! || exit /b 1
    cl /nologo /std:c++17 /EHsc /W3 /D_CRT_SECURE_NO_WARNINGS /Isrc /Itests /Fo"%OUT%\\" /Fe"%OUT%\smoke_test.exe" tests\smoke_test.cpp !CORE! || exit /b 1
) else (
    %CXX% -std=c++17 -Wall -Isrc -o "%OUT%\fwpe.exe" src\main.cpp !CORE! -pthread || exit /b 1
    %CXX% -std=c++17 -Wall -Isrc -Itests -o "%OUT%\smoke_test.exe" tests\smoke_test.cpp !CORE! -pthread || exit /b 1
)

echo build.cmd: built %OUT%\fwpe.exe and %OUT%\smoke_test.exe

if "%RUN_TESTS%"=="1" (
    "%OUT%\smoke_test.exe"
    exit /b !ERRORLEVEL!
)
exit /b 0
