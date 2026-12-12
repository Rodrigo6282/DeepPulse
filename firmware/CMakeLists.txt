cmake_minimum_required(VERSION 3.16.0)

# Firmware version comes from include/version.h (single source of truth).
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/include/version.h" _dp_ver_line REGEX "^#define DP_FW_VERSION ")
string(REGEX REPLACE ".*\"([^\"]+)\".*" "\\1" PROJECT_VER "${_dp_ver_line}")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(deeppulse_fw)
