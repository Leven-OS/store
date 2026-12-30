# SPDX-FileCopyrightText: 2026 Project authors
# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.24)
project(store VERSION 26.12.8 LANGUAGES C CXX)
if(PROJECT_IS_TOP_LEVEL)
    set(PLATFORM_CASTI "services;programs")
    include(cmake/parts.cmake)
    parts(platform design)
    enable_testing()
endif()

add_subdirectory(store)
add_subdirectory(downloads)
