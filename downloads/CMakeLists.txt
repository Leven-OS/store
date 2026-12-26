# SPDX-FileCopyrightText: 2026 Leven OS contributors
# SPDX-License-Identifier: GPL-3.0-or-later
# Small window for downloaded installers; Windows programs run sandboxed (windows.cpp)
apps(downloads DownloadsApp
    FILES src/main.cpp src/downloads.cpp src/downloads.h src/bundle.cpp src/bundle.h ../store/src/catalog.cpp ../store/src/catalog.h
    QML qml/Main.qml qml/DebStatus.qml
    LIBRARIES programs programList programListplugin KF6::ConfigCore KF6::Service KF6::KIOCore KF6::KIOGui)
target_include_directories(leven-downloads PRIVATE ../store/src)

add_executable(trial-appimage tests/appimage.cpp)
target_link_libraries(trial-appimage PRIVATE programs KF6::Service KF6::KIOGui Qt6::Test)
add_test(NAME appimage COMMAND trial-appimage)
add_executable(trial-deb tests/deb.cpp)
target_link_libraries(trial-deb PRIVATE programs KF6::Service KF6::KIOGui KF6::CoreAddons Qt6::Test)
add_test(NAME deb COMMAND trial-deb)
add_executable(trial-bundle tests/bundle.cpp src/bundle.cpp src/bundle.h)
target_include_directories(trial-bundle PRIVATE src)
target_link_libraries(trial-bundle PRIVATE programs Qt6::Core Qt6::Test)
add_test(NAME bundle COMMAND trial-bundle)
