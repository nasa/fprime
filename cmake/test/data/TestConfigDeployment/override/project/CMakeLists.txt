
# Derive the subtopology FPP override from the framework model so that it cannot drift from it
set(SUBTOPOLOGY_CONFIG_SOURCE
    "${FPRIME_FRAMEWORK_PATH}/Svc/Subtopologies/FileHandlingCfdp/FileHandlingCfdpConfig/FileHandlingCfdpConfig.fpp")
set(SUBTOPOLOGY_CONFIG_OVERRIDE "${CMAKE_CURRENT_BINARY_DIR}/FileHandlingCfdpConfig.fpp")
file(READ "${SUBTOPOLOGY_CONFIG_SOURCE}" SUBTOPOLOGY_CONFIG_CONTENT)
string(REGEX REPLACE "constant BASE_ID = [0-9A-Fa-fx]+" "constant BASE_ID = 0x0A000000"
    SUBTOPOLOGY_CONFIG_OVERRIDE_CONTENT "${SUBTOPOLOGY_CONFIG_CONTENT}")
if (SUBTOPOLOGY_CONFIG_OVERRIDE_CONTENT STREQUAL SUBTOPOLOGY_CONFIG_CONTENT)
    message(FATAL_ERROR "Failed to derive an override of ${SUBTOPOLOGY_CONFIG_SOURCE}")
endif()
# Write only on change so that a reconfigure does not retrigger the autocoder
set(SUBTOPOLOGY_CONFIG_EXISTING "")
if (EXISTS "${SUBTOPOLOGY_CONFIG_OVERRIDE}")
    file(READ "${SUBTOPOLOGY_CONFIG_OVERRIDE}" SUBTOPOLOGY_CONFIG_EXISTING)
endif()
if (NOT SUBTOPOLOGY_CONFIG_EXISTING STREQUAL SUBTOPOLOGY_CONFIG_OVERRIDE_CONTENT)
    file(WRITE "${SUBTOPOLOGY_CONFIG_OVERRIDE}" "${SUBTOPOLOGY_CONFIG_OVERRIDE_CONTENT}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${SUBTOPOLOGY_CONFIG_SOURCE}")

set(PROJECT_CONFIG_OVERRIDES
        # Test FPP override from F Prime
        "${CMAKE_CURRENT_LIST_DIR}/FpConfig.fpp"
        # Test the library source was overridden
        "${CMAKE_CURRENT_LIST_DIR}/config.cpp"
        # Test subtopology FPP override from F Prime
        "${SUBTOPOLOGY_CONFIG_OVERRIDE}"
)
# Dropping the header override lets a test check that the destination goes back
# to the file it was shadowing
if (NOT _TEST_CONFIG_DROP_HEADER_OVERRIDE)
    list(PREPEND PROJECT_CONFIG_OVERRIDES
        # Test header override from F Prime
        "${CMAKE_CURRENT_LIST_DIR}/DpCfg.hpp"
    )
endif()

register_fprime_config(
        project_config
    CONFIGURATION_OVERRIDES
        ${PROJECT_CONFIG_OVERRIDES}
    INTERFACE
)
# Special config to test bad overrides
if (_TEST_CONFIG_BAD_OVERRIDE)
    register_fprime_config(
            project_config_bad_override
        HEADERS
            # Test new header that accidentally overrides F Prime
            "${CMAKE_CURRENT_LIST_DIR}/DpCfg.hpp"
        INTERFACE
    )
endif()
# Special config to test the deprecated BASE_CONFIG spelling of GLOBAL_IMPLICIT_DEPENDENCY
if (_TEST_CONFIG_DEPRECATED_BASE_CONFIG)
    register_fprime_config(
            project_config_deprecated_base
        HEADERS
            "${CMAKE_CURRENT_LIST_DIR}/DeprecatedBaseCfg.hpp"
        INTERFACE
        BASE_CONFIG
    )
endif()
# Special config to test bad overrides
if (_TEST_CONFIG_BAD_NEW_FILE)
    register_fprime_config(
            project_config_bad_new_config
        CONFIGURATION_OVERRIDES
            # Test header override from F Prime
            "${CMAKE_CURRENT_LIST_DIR}/DoesNotExist.hpp"
        INTERFACE
    )
endif()