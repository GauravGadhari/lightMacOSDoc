cmake_minimum_required(VERSION 3.16)

project(macos-dock-windows VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    Quick
    Qml
    QuickControls2
)

qt_add_executable(macos-dock-windows WIN32
    src/main.cpp
    src/app_item.h
    src/app_item.cpp
    src/app_list_model.h
    src/app_list_model.cpp
    src/dock_manager.h
    src/dock_manager.cpp
    src/dwm_thumbnail_item.h
    src/dwm_thumbnail_item.cpp
    src/win_icon_provider.h
    src/win_icon_provider.cpp
    src/telemetry.h
    src/telemetry.cpp
    src/updater.h
    src/updater.cpp
    resources.qrc
)

target_link_libraries(macos-dock-windows PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Quick
    Qt6::Qml
    Qt6::QuickControls2
)

if(WIN32)
    target_link_libraries(macos-dock-windows PRIVATE
        dwmapi
        user32
        shell32
        psapi
        ole32
        gdi32
        advapi32
        winhttp
    )
    target_compile_definitions(macos-dock-windows PRIVATE
        UNICODE
        _UNICODE
        NOMINMAX
    )
endif()

target_include_directories(macos-dock-windows PRIVATE src)

install(TARGETS macos-dock-windows DESTINATION bin)
