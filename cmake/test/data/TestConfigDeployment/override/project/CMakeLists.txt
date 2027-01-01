
set(PROJECT_CONFIG_OVERRIDES
        # Test FPP override from F Prime
        "${CMAKE_CURRENT_LIST_DIR}/FpConfig.fpp"
        # Test the library source was overridden
        "${CMAKE_CURRENT_LIST_DIR}/config.cpp"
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
# Special configs to test that FPP errors are reported at the source file, not the build cache copy
if (_TEST_CONFIG_BAD_MODEL)
    register_fprime_config(
            project_config_bad_model
        AUTOCODER_INPUTS
            "${CMAKE_CURRENT_LIST_DIR}/BadModelConfig.fpp"
        INTERFACE
    )
endif()
if (_TEST_CONFIG_BAD_SYNTAX)
    register_fprime_config(
            project_config_bad_syntax
        AUTOCODER_INPUTS
            "${CMAKE_CURRENT_LIST_DIR}/BadSyntaxConfig.fpp"
        INTERFACE
    )
endif()
if (_TEST_CONFIG_BAD_MODEL_OVERRIDE)
    register_fprime_config(
            project_config_bad_model_override
        CONFIGURATION_OVERRIDES
            "${CMAKE_CURRENT_LIST_DIR}/../bad_model/ComLoggerDpCfg.fpp"
        INTERFACE
    )
endif()
