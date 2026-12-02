# SPDX-FileCopyrightText: 2026 CuteStats contributors
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.16)

project(cutestats VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CTest)

find_package(CutefishToolkit REQUIRED)

add_executable(cutestats
    src/app.cpp
    src/collector.cpp
    src/gpu_reader.cpp
    src/i18n.cpp
    src/icons.cpp
    src/main.cpp
    src/metric_item.cpp
)

target_compile_definitions(cutestats PRIVATE
    CUTESTATS_LOCALE_DIR="${CMAKE_INSTALL_FULL_LOCALEDIR}"
)

target_link_libraries(cutestats PRIVATE
    Cutefish::Toolkit
    ${CMAKE_DL_LIBS}
)

cutefish_add_translations(cutefish-cutestats
    SOURCES src
    DESKTOP_FILES
        data/cutefish-cutestats.desktop
        data/cutefish-cutestats-autostart.desktop
)

# XDG autostart entries are read from /etc/xdg/autostart, not from a path
# below a /usr prefix. An absolute default keeps `cmake --install --prefix
# /usr` from writing to /usr/etc.
set(CUTESTATS_AUTOSTART_DIR "/etc/xdg/autostart" CACHE PATH
    "Directory for the XDG autostart entry")

install(TARGETS cutestats RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/cutefish-cutestats.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/cutefish-cutestats-autostart.desktop
        DESTINATION "${CUTESTATS_AUTOSTART_DIR}")
