####
# Svc/Ccsds/CfdpManager/config/CfdpManagerConfig/CMakeLists.txt:
#
# Sets a list of source files for cmake to process as part of autocoding.
####
register_fprime_config(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/CfdpManagerCfg.fpp"
    DEPENDS
        Svc_Ccsds_CfdpManager_Types
)
