####
# F prime CMakeLists.txt:
#
# SOURCE_FILES: combined list of source and autocoding files
# MOD_DEPS: (optional) module dependencies
# UT_SOURCE_FILES: list of source files for unit tests
#
####

register_fprime_library(
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/FrameAccumulator.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/FrameDetector/FprimeFrameDetector.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/FrameDetector/CcsdsTcFrameDetector.cpp"
  AUTOCODER_INPUTS
    "${CMAKE_CURRENT_LIST_DIR}/FrameAccumulator.fpp"
  DEPENDS
    Utils_Types
    Svc_FprimeProtocol
    Svc_Ccsds_Types
    Svc_Ccsds_Utils
    Utils_Hash
)
target_compile_options(${FPRIME_CURRENT_MODULE} PRIVATE -Wno-tautological-constant-out-of-range-compare -Wno-type-limits)

#### UTs ####
register_fprime_ut(
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/FrameAccumulatorTester.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/FrameAccumulatorTestMain.cpp"
  AUTOCODER_INPUTS
    "${CMAKE_CURRENT_LIST_DIR}/FrameAccumulator.fpp"
  DEPENDS
    STest
    Svc_Ccsds_Utils
  UT_AUTO_HELPERS
)

#### FrameDetector tests ####

register_fprime_ut(
  "Svc_FrameAccumulator_FprimeFrameDetector_test"
  SOURCES 
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/detectors/FprimeFrameDetectorTestMain.cpp"
  HEADERS
    "${CMAKE_CURRENT_LIST_DIR}/FrameDetector/FprimeFrameDetector.hpp"
  DEPENDS
    STest
    Utils_Hash
  UT_AUTO_HELPERS
)

register_fprime_ut(
  "Svc_FrameAccumulator_CcsdsTcFrameDetector_test"
  SOURCES 
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/detectors/CcsdsTcFrameDetectorTestMain.cpp"
  HEADERS
    "${CMAKE_CURRENT_LIST_DIR}/FrameDetector/CcsdsTcFrameDetector.hpp"
  DEPENDS
    STest
    Svc_Ccsds_Utils
  UT_AUTO_HELPERS
)
