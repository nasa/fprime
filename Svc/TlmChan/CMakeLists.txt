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
    "${CMAKE_CURRENT_LIST_DIR}/TlmChan.fpp"
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/TlmChan.cpp"
  HEADERS
    "${CMAKE_CURRENT_LIST_DIR}/TlmChan.hpp"
)

### UTs ###
register_fprime_ut(
  AUTOCODER_INPUTS
    "${CMAKE_CURRENT_LIST_DIR}/TlmChan.fpp"
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/TlmChanMain.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/TlmChanTester.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/TlmChanHashTester.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/TlmChanWhiteBoxTester.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/Rules/Chan.cpp"
  DEPENDS
    STest
)

# The same tests against a per-run cap below the bucket count, which the default configuration
# cannot reach. The component is compiled into the test so that it sees the test configuration.
register_fprime_ut(Svc_TlmChan_capped_ut_exe
  AUTOCODER_INPUTS
    "${CMAKE_CURRENT_LIST_DIR}/TlmChan.fpp"
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/TlmChan.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/TlmChanMain.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/TlmChanTester.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/TlmChanHashTester.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/TlmChanWhiteBoxTester.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/Rules/Chan.cpp"
  DEPENDS
    STest
)
if (TARGET Svc_TlmChan_capped_ut_exe)
    target_include_directories(Svc_TlmChan_capped_ut_exe BEFORE PRIVATE "${CMAKE_CURRENT_LIST_DIR}/test/ut/capped")
    # This executable compiles the component and its autocode itself. It must not also link the
    # component library, which is built with the default configuration.
    get_target_property(CAPPED_UT_LIBRARIES Svc_TlmChan_capped_ut_exe LINK_LIBRARIES)
    list(REMOVE_ITEM CAPPED_UT_LIBRARIES Svc_TlmChan)
    set_property(TARGET Svc_TlmChan_capped_ut_exe PROPERTY LINK_LIBRARIES "${CAPPED_UT_LIBRARIES}")
endif()
