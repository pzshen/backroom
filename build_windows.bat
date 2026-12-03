@echo off
setlocal
cd /d %~dp0

where cmake >nul 2>nul
if errorlevel 1 goto NOCMAKE

cmake -B build -S .
if errorlevel 1 goto CFGFAIL

cmake --build build --config Release
if errorlevel 1 goto BUILDFAIL

echo.
echo Build OK. Now run: build\Release\backrooms.exe
echo (shaders folder is copied next to the exe automatically)
pause
exit /b 0

:NOCMAKE
echo [ERROR] cmake not found in PATH.
echo 1. Install CMake from the teacher's cmake-4.x_64.msi,
echo    and CHECK the option "Add CMake to the system PATH".
echo 2. Install Visual Studio 2022 with "Desktop development with C++".
echo Then run this bat again.
pause
exit /b 1

:CFGFAIL
echo [ERROR] CMake configure failed. Read the messages above.
echo Usually this means VS2022 C++ workload is not installed.
pause
exit /b 1

:BUILDFAIL
echo [ERROR] Build failed. Read the messages above.
pause
exit /b 1
