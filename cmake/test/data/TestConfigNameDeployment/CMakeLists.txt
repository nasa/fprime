####
# 'TestConfigNameDeployment' Deployment:
#
# A deployment used to test that a project may keep its configuration overrides in a directory
# named "config" directly under the project root.
####

# Base settings
cmake_minimum_required(VERSION 3.18)
cmake_policy(SET CMP0048 NEW)
project(TestConfigNameDeployment VERSION 1.0.0 LANGUAGES C CXX)

include("${FPRIME_FRAMEWORK_PATH}/cmake/FPrime.cmake")
# NOTE: register custom targets between these two lines
include("${FPRIME_FRAMEWORK_PATH}/cmake/FPrime-Code.cmake")
# The project root is this directory, thus "config/DpCfg.hpp" is available both from the source
# tree and from the build cache. Both are the project's override, so no conflict exists.
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/config")

register_fprime_library(
        TestModelOverride
    SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/TestFPrimeModelOverride.cpp"
    DEPENDS
        project_config
)
register_fprime_library(
        TestHeaderOverride
    SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/TestFPrimeHeaderOverride.cpp"
    DEPENDS
        project_config
)
