# ======================================================================
# FPP file for DpCatalog configuration
# ======================================================================

module Svc {

  module DpCatalogCfg {

    @ The per-file DpCatalog events (ProcessingFile, DpFileAdded and DpFileSkipped)
    @ are each emitted at most this many times per throttle period. A build over
    @ many files can therefore emit up to 3 times this many per-file events per
    @ period: choose a value the event queues of the deployment can absorb
    constant FILE_EVENT_THROTTLE = 10

    @ Length of the per-file event throttle period in seconds. A period starts with
    @ the first event; once the limit is reached, further events are suppressed until
    @ the period has elapsed, and the next event after that starts a new period.
    @ The period is measured with the component's time port: if time is not
    @ running, events past the limit stay suppressed; each CLEAR_EVENT_THROTTLE
    @ then allows FILE_EVENT_THROTTLE more of each event. Must be at least 1
    @ (0 turns the throttle off)
    constant FILE_EVENT_THROTTLE_SECONDS = 1

  }

}
