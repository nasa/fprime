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
    register_fprime_module(
      AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/LinuxGpioDriver.fpp"
      SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/LinuxGpioDriverCommon.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/LinuxGpioDriverStub.cpp"
      HEADERS
        "${CMAKE_CURRENT_LIST_DIR}/LinuxGpioDriver.hpp"
    )

    ### UTs ###
    register_fprime_ut(
      AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/LinuxGpioDriver.fpp"
      SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/LinuxGpioDriverStubTestMain.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/LinuxGpioDriverTester.cpp"
      DEPENDS
        STest
      UT_AUTO_HELPERS
    )
elseif(${CMAKE_SYSTEM_NAME} STREQUAL "Linux")
    register_fprime_module(
      AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/LinuxGpioDriver.fpp"
      SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/LinuxGpioDriverCommon.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/LinuxGpioDriver.cpp"
      HEADERS
        "${CMAKE_CURRENT_LIST_DIR}/LinuxGpioDriver.hpp"
      DEPENDS
        Os_File_Posix
    )

    ### UTs ###
    register_fprime_ut(
      AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/LinuxGpioDriver.fpp"
      SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/LinuxGpioDriverTestMain.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/LinuxGpioDriverTester.cpp"
      DEPENDS
        STest
      UT_AUTO_HELPERS
    )
endif()
