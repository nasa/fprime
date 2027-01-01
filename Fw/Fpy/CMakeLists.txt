####
# F prime CMakeLists.txt:
#
# SOURCE_FILES: combined list of source and autocoding files
# MOD_DEPS: (optional) module dependencies
#
####
register_fprime_module(
  AUTOCODER_INPUTS
    "${CMAKE_CURRENT_LIST_DIR}/StatementArgBuffer.fpp"
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/StatementArgBuffer.cpp"
  HEADERS
    "${CMAKE_CURRENT_LIST_DIR}/StatementArgBuffer.hpp"
)

register_fprime_ut(
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/StatementArgBufferRulesTest.cpp"
  DEPENDS
    Fw_Fpy
    Fw_Types
    STest
)
