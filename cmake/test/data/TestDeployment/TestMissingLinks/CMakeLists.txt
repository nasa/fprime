# Must fail configuration: the LINKS entry does not exist
register_fprime_library(
        TestMissingLinks
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/stub.cpp"
    LINKS
        prebuilt/libDoesNotExist.a
)
