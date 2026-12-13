cmake_minimum_required(VERSION 3.16)
option(SKYRAIL_EN "Build English graphics and device logs" OFF)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

idf_build_set_property(MINIMAL_BUILD ON)
project(FoloToy-AI-Passport)
