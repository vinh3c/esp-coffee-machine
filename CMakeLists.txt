cmake_minimum_required(VERSION 3.16)

if(NOT DEFINED IDF_TARGET)
    set(IDF_TARGET esp32s3)
endif()
# CI sets FIRMWARE_VERSION from the tag. Local builds rank below every release.
if(DEFINED ENV{FIRMWARE_VERSION})
    set(PROJECT_VER "$ENV{FIRMWARE_VERSION}")
else()
    set(PROJECT_VER "0.0.0-dev")
endif()
set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Keep the same target-based artifact names as the development CLI and CI.
string(REGEX REPLACE "^esp32(.+)$" "esp32-\\1" FIRMWARE_NAME "${IDF_TARGET}")
project(${FIRMWARE_NAME})
