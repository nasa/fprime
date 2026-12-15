####
# F prime CMakeLists.txt:
#
# SOURCE_FILES: combined list of source and autocoding files
# MOD_DEPS: (optional) module dependencies
#
####
if (NOT FPRIME_USE_STUBBED_DRIVERS)
    restrict_platforms(Linux)
endif()

if(FPRIME_USE_STUBBED_DRIVERS)
    add_definitions(-DSTUBBED_LINUX_I2C_DRIVER)
    register_fprime_module(
      AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/LinuxI2cDriver.fpp"
      SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/LinuxI2cDriverStub.cpp"
      HEADERS
        "${CMAKE_CURRENT_LIST_DIR}/LinuxI2cDriver.hpp"
    )

    ### UTs ###
    register_fprime_ut(
      AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/LinuxI2cDriver.fpp"
      SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/LinuxI2cDriverStubTestMain.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/LinuxI2cDriverTester.cpp"
      DEPENDS
        STest
      UT_AUTO_HELPERS
    )
elseif(${CMAKE_SYSTEM_NAME} STREQUAL "Linux")
    register_fprime_module(
      AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/LinuxI2cDriver.fpp"
      SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/LinuxI2cDriver.cpp"
      HEADERS
        "${CMAKE_CURRENT_LIST_DIR}/LinuxI2cDriver.hpp"
    )

    ### UTs ###
    register_fprime_ut(
      AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/LinuxI2cDriver.fpp"
      SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/LinuxI2cDriverTestMain.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/LinuxI2cDriverTester.cpp"
      DEPENDS
        STest
      UT_AUTO_HELPERS
    )
endif()
