# SPDX-FileCopyrightText: 2026 Leven OS contributors
# SPDX-License-Identifier: GPL-3.0-or-later
find_package(LayerShellQt REQUIRED)
# Window where the user approves an install requested by another program
add_executable(leven-confirm main.cpp)
qt_add_qml_module(leven-confirm URI ConfirmApp VERSION 1.0 RESOURCE_PREFIX / QML_FILES Confirmation.qml)
target_link_libraries(leven-confirm PRIVATE design designplugin Qt6::Quick LayerShellQt::Interface)
translate(leven-confirm confirm)
install(TARGETS leven-confirm ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
