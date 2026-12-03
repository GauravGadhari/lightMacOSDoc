@echo off
setlocal

REM Adjust QT_DIR if your Qt 6 installation is in a different path
if "%QT_DIR%"=="" set QT_DIR=C:\Qt\6.8.0\msvc2022_64

set PATH=%QT_DIR%\bin;%PATH%

cmake -B build -DCMAKE_PREFIX_PATH="%QT_DIR%" -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 exit /b 1

cmake --build build --config Release --parallel
if errorlevel 1 exit /b 1

"%QT_DIR%\bin\windeployqt.exe" --qmldir qml build\Release\macos-dock-windows.exe
if errorlevel 1 (
    "%QT_DIR%\bin\windeployqt.exe" --qmldir qml build\macos-dock-windows.exe
)

echo Build complete! Run build\Release\macos-dock-windows.exe (or build\macos-dock-windows.exe)
