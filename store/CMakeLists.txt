# SPDX-FileCopyrightText: 2026 Leven OS contributors
# SPDX-License-Identifier: GPL-3.0-or-later
# Store window; the service in service/ installs, catalog.cpp reads the app list
find_package(Qt6 REQUIRED COMPONENTS Network)
file(GLOB windows RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS qml/*.qml)
apps(store StoreApp
    FILES src/main.cpp src/store.cpp src/store.h src/catalog.cpp src/catalog.h
    QML ${windows}
    LIBRARIES programs programList programListplugin KF6::ConfigCore KF6::Service KF6::KIOGui Qt6::Network)
add_subdirectory(service)
add_subdirectory(confirm)

add_executable(trial-catalog tests/catalog.cpp src/catalog.cpp src/catalog.h)
target_include_directories(trial-catalog PRIVATE src)
target_link_libraries(trial-catalog PRIVATE Qt6::Core Qt6::Test)
add_test(NAME store-catalog COMMAND trial-catalog)
