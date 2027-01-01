register_fprime_module(
    EXCLUDE_FROM_ALL
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/topology.fpp"
    HEADERS
        "${CMAKE_CURRENT_LIST_DIR}/FileHandlingCfdpTestTopologyDefs.hpp"
    DEPENDS
        Svc_Subtopologies_ComCcsds
        Svc_Subtopologies_FileHandlingCfdp
)

register_fprime_ut(
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/FileHandlingCfdpTestMain.cpp"
    DEPENDS
        Svc_Subtopologies_FileHandlingCfdp_test_ut
)
