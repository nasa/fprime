####
# F prime CMakeLists.txt:
#
# SOURCE_FILES: combined list of source and autocoding files
# MOD_DEPS: (optional) module dependencies
#
# Note: using PROJECT_NAME as EXECUTABLE_NAME
####


register_fprime_module(
  AUTOCODER_INPUTS
    "${CMAKE_CURRENT_LIST_DIR}/ActiveRateGroup.fpp"
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/ActiveRateGroup.cpp"
  HEADERS
    "${CMAKE_CURRENT_LIST_DIR}/ActiveRateGroup.hpp"
  DEPENDS
    Fw_DataStructures
)
### UTs ###
register_fprime_ut(
  AUTOCODER_INPUTS
    "${CMAKE_CURRENT_LIST_DIR}/ActiveRateGroup.fpp"
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/ActiveRateGroupTestMain.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/ActiveRateGroupTester.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/Rules/Group.cpp"
  DEPENDS
    STest
)
set (UT_TARGET_NAME "${FPRIME_CURRENT_MODULE}_ut_exe")
if (TARGET "${UT_TARGET_NAME}")
    target_compile_options("${UT_TARGET_NAME}" PRIVATE -Wno-conversion)
endif()
