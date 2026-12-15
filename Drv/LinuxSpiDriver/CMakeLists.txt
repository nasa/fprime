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
        "${CMAKE_CURRENT_LIST_DIR}/LinuxSpiDriver.fpp"
      SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/LinuxSpiDriverComponentImplCommon.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/LinuxSpiDriverComponentImplStub.cpp"
      HEADERS
        "${CMAKE_CURRENT_LIST_DIR}/LinuxSpiDriver.hpp"
        "${CMAKE_CURRENT_LIST_DIR}/LinuxSpiDriverComponentImpl.hpp"
    )

    ### UTs ###
    register_fprime_ut(
      AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/LinuxSpiDriver.fpp"
      SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/LinuxSpiDriverStubTestMain.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/LinuxSpiDriverTester.cpp"
      DEPENDS
        STest
      UT_AUTO_HELPERS
    )
elseif(${CMAKE_SYSTEM_NAME} STREQUAL "Linux")
    register_fprime_module(
      AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/LinuxSpiDriver.fpp"
      SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/LinuxSpiDriverComponentImplCommon.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/LinuxSpiDriverComponentImpl.cpp"
      HEADERS
        "${CMAKE_CURRENT_LIST_DIR}/LinuxSpiDriver.hpp"
        "${CMAKE_CURRENT_LIST_DIR}/LinuxSpiDriverComponentImpl.hpp"
    )

    ### UTs ###
    register_fprime_ut(
      AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/LinuxSpiDriver.fpp"
      SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/LinuxSpiDriverTestMain.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/LinuxSpiDriverTester.cpp"
      DEPENDS
        STest
      UT_AUTO_HELPERS
    )
endif()
