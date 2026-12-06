# Copyright © 2019 Collabora Ltd.
# SPDX-License-Identifier: BSD-3-Clause
# (See debian/copyright)

cmake_minimum_required(VERSION 3.18)
project(Hello)
find_package(SDL2 REQUIRED)
include_directories(${SDL2_INCLUDE_DIRS})

add_executable(hello hello.c)
target_link_libraries(hello SDL2)
