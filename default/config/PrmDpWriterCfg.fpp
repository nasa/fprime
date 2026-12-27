# ======================================================================
# FPP file for PrmDpWriter configuration
# ======================================================================

module Svc {

  module PrmDpWriterCfg {

    @ The default priority of parameter snapshot data product containers.
    @ Projects can adjust this value.
    constant DEFAULT_DP_PRIORITY = 10;

    @ The largest number of parameter IDs a single REQUEST_DP command may probe.
    @ PrmDpWriter has no way to enumerate the parameter database: it queries the getPrm port
    @ once per ID across the whole requested range, so the cost of a request grows with
    @ the width of the range rather than with the number of entries that exist. This cap
    @ bounds the work a single command can do; a wider range is rejected outright.
    @ Projects can adjust this value.
    constant MAX_IDS_PER_REQUEST = 1024;

  }

}
