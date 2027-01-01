# ======================================================================
# FPP file for FrameAccumulator configuration
# ======================================================================

module Svc {

  module FrameAccumulatorCfg {

    @ Maximum number of FrameChecksumError events emitted per throttle
    @ interval. Further checksum failures in the interval are still counted.
    constant ChecksumErrorThrottle = 5

    @ Length in seconds of the FrameChecksumError throttle interval
    constant ChecksumErrorThrottleSeconds = 60

  }

}
