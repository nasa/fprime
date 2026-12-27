####
# F prime CMakeLists.txt:
#
# SOURCE_FILES: combined list of source and autocoding files
# MOD_DEPS: (optional) module dependencies
#
####
add_compile_options(
  -Wno-double-promotion
)
register_fprime_module(
  AUTOCODER_INPUTS
    "${CMAKE_CURRENT_LIST_DIR}/TypeDemo.fpp"
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/TypeDemo.cpp"
  HEADERS
    "${CMAKE_CURRENT_LIST_DIR}/TypeDemo.hpp"
  DEPENDS
    Os
)

register_fprime_ut(
  AUTOCODER_INPUTS
    "${CMAKE_CURRENT_LIST_DIR}/TypeDemo.fpp"
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/TypeDemoTester.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/TypeDemoTestMain.cpp"
  DEPENDS
    STest
  UT_AUTO_HELPERS
)
