####
# TestDependsLinks:
#
# DEPENDS entries are target names and are used as written, even when a local file shares the name
# (see the TestLinkDepends file in this directory). LINKS entries are library files, resolved to
# absolute paths.
####
register_fprime_library(
        TestDependsLinks
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/stub.cpp"
    DEPENDS
        TestLinkDepends
    LINKS
        prebuilt/libTestPrebuilt.a
)

get_target_property(LINK_LIBS TestDependsLinks LINK_LIBRARIES)
if (NOT "TestLinkDepends" IN_LIST LINK_LIBS)
    message(FATAL_ERROR "DEPENDS entry TestLinkDepends was not kept as a target name: ${LINK_LIBS}")
endif()
if ("${CMAKE_CURRENT_LIST_DIR}/TestLinkDepends" IN_LIST LINK_LIBS)
    message(FATAL_ERROR "DEPENDS entry TestLinkDepends was resolved to a local file: ${LINK_LIBS}")
endif()
get_filename_component(PREBUILT_LIBRARY "${CMAKE_CURRENT_LIST_DIR}/prebuilt/libTestPrebuilt.a" REALPATH)
if (NOT "${PREBUILT_LIBRARY}" IN_LIST LINK_LIBS)
    message(FATAL_ERROR "LINKS entry was not resolved to ${PREBUILT_LIBRARY}: ${LINK_LIBS}")
endif()
