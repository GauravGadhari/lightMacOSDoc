# macOS Dock for Windows 10 / 11 (Qt6 + Win32 + DWM)

A native Windows port of the macOS Dock, keeping the Linux version (`macos-dock-qt6`) completely separate.

## Features
- **Native 60 FPS Live Window Previews**: Uses Windows DWM (`DwmRegisterThumbnail` / `DwmUpdateThumbnailProperties`) for zero-copy GPU-composited live previews with ~0% CPU and 0 MB extra RAM.
- **Taskbar Replacement**: Automatically sets the native Windows Taskbar to auto-hide (`SHAppBarMessage` `ABS_AUTOHIDE`) on launch and restores it on exit.
- **Real-Time Window Tracking**: Uses Win32 `EnumWindows` + `SetWinEventHook` to track open windows, active focus, and titles.
- **Native `.exe` Icon Extraction**: Automatically extracts high-res icons from any running Windows `.exe` via `WinIconProvider` (`image://winicon/`).
- **macOS Physics & UI**: Same Qt Quick / QML dock pill, Popmotion magnification curve, Svelte spring ODE solver, drag-to-reorder, and auto-hide animations.

## Building on Windows
1. Install **Qt 6** (with Quick, QML, QuickControls2), **CMake**, and **Visual Studio 2022** (or MinGW).
2. Open a Developer Command Prompt and run:
   ```bat
   set QT_DIR=C:\Qt\6.8.0\msvc2022_64
   build_windows.bat
   ```
3. Launch `build\Release\macos-dock-windows.exe`.
