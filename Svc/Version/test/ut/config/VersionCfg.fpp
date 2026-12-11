# ======================================================================
# Unit-test configuration of Svc::Version: one entry per custom version slot
#
# Replaces default/config/VersionCfg.fpp in the unit-test build of the framework,
# so that every one of the 32 custom version channels is reached.
# ======================================================================

module Svc {

  module VersionCfg {

    @ One Version entry for each of the 32 custom version slots
    enum VersionEnum: U32 {
      @ Entry 0
      PROJECT_VERSION_00
      @ Entry 1
      PROJECT_VERSION_01
      @ Entry 2
      PROJECT_VERSION_02
      @ Entry 3
      PROJECT_VERSION_03
      @ Entry 4
      PROJECT_VERSION_04
      @ Entry 5
      PROJECT_VERSION_05
      @ Entry 6
      PROJECT_VERSION_06
      @ Entry 7
      PROJECT_VERSION_07
      @ Entry 8
      PROJECT_VERSION_08
      @ Entry 9
      PROJECT_VERSION_09
      @ Entry 10
      PROJECT_VERSION_10
      @ Entry 11
      PROJECT_VERSION_11
      @ Entry 12
      PROJECT_VERSION_12
      @ Entry 13
      PROJECT_VERSION_13
      @ Entry 14
      PROJECT_VERSION_14
      @ Entry 15
      PROJECT_VERSION_15
      @ Entry 16
      PROJECT_VERSION_16
      @ Entry 17
      PROJECT_VERSION_17
      @ Entry 18
      PROJECT_VERSION_18
      @ Entry 19
      PROJECT_VERSION_19
      @ Entry 20
      PROJECT_VERSION_20
      @ Entry 21
      PROJECT_VERSION_21
      @ Entry 22
      PROJECT_VERSION_22
      @ Entry 23
      PROJECT_VERSION_23
      @ Entry 24
      PROJECT_VERSION_24
      @ Entry 25
      PROJECT_VERSION_25
      @ Entry 26
      PROJECT_VERSION_26
      @ Entry 27
      PROJECT_VERSION_27
      @ Entry 28
      PROJECT_VERSION_28
      @ Entry 29
      PROJECT_VERSION_29
      @ Entry 30
      PROJECT_VERSION_30
      @ Entry 31
      PROJECT_VERSION_31
    }

  }

}
