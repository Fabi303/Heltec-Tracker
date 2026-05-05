# This is the project CMakeLists.txt file for the main app.
# The ESP-IDF build system is defined in tools/cmake/project.cmake
# which should be the only inclusion.

cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

project(heltec-ttnmapper)
