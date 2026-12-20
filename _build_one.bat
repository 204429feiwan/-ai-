@echo off
setlocal EnableExtensions EnableDelayedExpansion
set "ROOT=%~dp0"
set "PRESET=mingw64-debug"
set "TARGET=SCJ_design02_1"
set "OUT=%ROOT%_build_err.txt"

pushd "%ROOT%" || exit /b 1
if not defined CMAKE_EXE set "CMAKE_EXE=cmake"

"%CMAKE_EXE%" --version >nul 2>&1
if errorlevel 1 (
    echo ERROR: CMake was not found. Add cmake to PATH or set CMAKE_EXE. > "%OUT%"
    popd
    exit /b 1
)

"%CMAKE_EXE%" --preset "%PRESET%" > "%OUT%" 2>&1
if errorlevel 1 (
    echo EXIT=%ERRORLEVEL%>> "%OUT%"
    popd
    exit /b 1
)

"%CMAKE_EXE%" --build --preset "%PRESET%" --target "%TARGET%" >> "%OUT%" 2>&1
set "RESULT=%ERRORLEVEL%"
echo EXIT=!RESULT!>> "%OUT%"
popd
exit /b !RESULT!