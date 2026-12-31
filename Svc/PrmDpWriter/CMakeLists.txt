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
    "${CMAKE_CURRENT_LIST_DIR}/PrmDpWriter.fpp"
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/PrmDpWriter.cpp"
  HEADERS
    "${CMAKE_CURRENT_LIST_DIR}/PrmDpWriter.hpp"
)

### UTs ###
register_fprime_ut(
  AUTOCODER_INPUTS
    "${CMAKE_CURRENT_LIST_DIR}/PrmDpWriter.fpp"
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/PrmDpWriterTester.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/PrmDpWriterTestMain.cpp"
)
