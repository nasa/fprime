####
# Svc/Version/test/ut/config/CMakeLists.txt:
#
# Unit-test configuration of Svc::Version. Replaces the default VersionCfg.fpp with one that has an
# entry for each of the 32 custom version slots.
####
register_fprime_config(
        Svc_Version_UtConfig
    INTERFACE
    CONFIGURATION_OVERRIDES
        "${CMAKE_CURRENT_LIST_DIR}/VersionCfg.fpp"
)
