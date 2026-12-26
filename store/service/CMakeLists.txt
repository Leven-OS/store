# SPDX-FileCopyrightText: 2026 Leven OS contributors
# SPDX-License-Identifier: GPL-3.0-or-later
# leven-installation service: installs, removes and updates Flathub apps via libflatpak
find_package(PkgConfig REQUIRED)
pkg_check_modules(FLATPAK REQUIRED IMPORTED_TARGET flatpak>=1.14)
find_package(KF6 REQUIRED COMPONENTS JobWidgets)
# Second build for tests only, can replace the question window; not installed
foreach(goal leven-installation trial-installation-window)
    add_executable(${goal} main.cpp work.cpp work.h queue.cpp queue.h requests.cpp requests.h ../src/catalog.cpp ../src/catalog.h)
    target_include_directories(${goal} PRIVATE ../src)
    target_link_libraries(${goal} PRIVATE PkgConfig::FLATPAK Qt6::Core Qt6::DBus KF6::CoreAddons KF6::ConfigCore KF6::JobWidgets)
    qt_add_resources(${goal} originSource_${goal} PREFIX /store FILES flathub.flatpakrepo)
    translate(${goal} installation)
endforeach()
target_compile_definitions(trial-installation-window PRIVATE TEST_WINDOW)
install(TARGETS leven-installation ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
set(services ${CMAKE_BINARY_DIR}/share/dbus-1/services)
set(INSTALL_BIN ${CMAKE_BINARY_DIR}/leven-installation)
configure_file(installation.service.in ${services}/${PROJECT_ID}.Installation.service @ONLY)
set(INSTALL_BIN ${KDE_INSTALL_FULL_BINDIR}/leven-installation)
configure_file(installation.service.in ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_ID}.Installation.service @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_ID}.Installation.service DESTINATION ${KDE_INSTALL_DBUSSERVICEDIR})

add_executable(leven-apps ../cli/main.cpp work.cpp work.h ../src/catalog.cpp ../src/catalog.h)
target_include_directories(leven-apps PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ../src)
target_link_libraries(leven-apps PRIVATE PkgConfig::FLATPAK Qt6::Core Qt6::DBus)
qt_add_resources(leven-apps source_apps PREFIX /store FILES flathub.flatpakrepo)
install(TARGETS leven-apps ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})

# Guide for AI agents in the Agent Skills format, in system locations
foreach(destination claude-code/.claude/skills codex/skills)
    install(DIRECTORY ../agent/leven-apps DESTINATION ${KDE_INSTALL_FULL_SYSCONFDIR}/${destination})
endforeach()
