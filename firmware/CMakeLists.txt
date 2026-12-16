cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
if(DEFINED ENV{MURIS_VERSION})
    set(PROJECT_VER "$ENV{MURIS_VERSION}")
else()
    set(PROJECT_VER "1.0.0")
endif()
project(controlscreen_p4)
