module Svc {

    @ Component for generating data products with current parameter values
    active component PrmDpWriter {

        # ----------------------------------------------------------------------
        # General ports
        # ----------------------------------------------------------------------

        @ Port to get parameter values from a parameter database (e.g. Svc.PrmDb)
        output port getPrm: Fw.PrmGet

        @ Internal port by which REQUEST_DP continues a snapshot in its next slice. The
        @ component posts it to its own queue between slices, so that other messages, such as
        @ a health ping, are serviced in between.
        internal port continueDp() hook

        @ Ping input port
        async input port pingIn: Svc.Ping drop

        @ Ping output port
        output port pingOut: Svc.Ping

        @ Data product ports (synchronous get/send)
        import Fw.DataProductSync

        # ----------------------------------------------------------------------
        # Data products
        # ----------------------------------------------------------------------

        @ Record holding one parameter entry: the serialized parameter ID
        @ followed by the serialized parameter value bytes
        product record EntryRecord: U8 array id 0

        @ Container for a snapshot of a range of parameter entries
        product container EntryContainer id 0 default priority PrmDpWriterCfg.DEFAULT_DP_PRIORITY

        # ----------------------------------------------------------------------
        # Special ports
        # ----------------------------------------------------------------------

        @ Port for requesting the current time
        time get port timeCaller

        @ Enables command handling
        import Fw.Command

        @ Enables event handling
        import Fw.Event

        # ----------------------------------------------------------------------
        # Commands
        # ----------------------------------------------------------------------

        @ Requests a data product snapshot of the parameter values whose IDs fall
        @ within [startId, endId]
        async command REQUEST_DP(
            startId: FwPrmIdType @< The first parameter ID in the requested range (inclusive)
            endId: FwPrmIdType @< The last parameter ID in the requested range (inclusive)
            dpPriority: FwDpPriorityType @< The priority of every container generated; 0 selects the default
          ) \
          opcode 0x00 \
          hook

        @ Clears the throttling of every throttled event, so that throttled conditions
        @ are reported again
        async command CLEAR_EVENT_THROTTLE \
          opcode 0x01 \
          hook

        # ----------------------------------------------------------------------
        # Events
        # ----------------------------------------------------------------------

        @ Invalid parameter ID range requested for a data product snapshot
        event InvalidRange(
                              startId: FwPrmIdType @< The requested start ID
                              endId: FwPrmIdType @< The requested end ID
                          ) \
            severity warning low \
            id 0 \
            format "Invalid parameter DP range requested: start 0x{x}, end 0x{x}"

        @ The requested parameter ID range spans more IDs than a single request may probe
        event RangeTooWide(
                              startId: FwPrmIdType @< The requested start ID
                              endId: FwPrmIdType @< The requested end ID
                              maxIds: U32 @< The largest number of IDs a single request may probe
                          ) \
            severity warning low \
            id 1 \
            format "Parameter DP range [0x{x}, 0x{x}] spans more than the {} IDs a request may probe"

        @ No parameter values were available within the requested parameter DP range
        event NoEntriesInRange(
                                  startId: FwPrmIdType @< The requested start ID
                                  endId: FwPrmIdType @< The requested end ID
                              ) \
            severity activity low \
            id 2 \
            format "No parameter entries found in requested DP range: start 0x{x}, end 0x{x}"

        @ The dpGet() call site that failed to allocate a parameter DP container
        enum BufferFailStage : U8 {
            FIRST_CONTAINER @< Allocation of the first container for the snapshot
            NEXT_CONTAINER @< Allocation of a replacement container after the prior one filled up
        }

        @ Failed to allocate a data product buffer for a parameter DP snapshot
        event BufferFailed(
                              $size: FwSizeType @< The requested buffer size
                              stage: BufferFailStage @< Which dpGet() call site failed
                          ) \
            severity warning high \
            id 3 \
            format "Failed to allocate parameter DP buffer of size {} at stage {}"

        @ The precondition that made data product generation unusable. These are all topology
        @ or initialization faults, so at most one is reported per command: the checks run in
        @ a fixed order and the first to fail names itself.
        enum NotConfiguredReason : U8 {
            GET_PRM_UNCONNECTED @< The getPrm output port is not connected
            PRODUCT_GET_UNCONNECTED @< The productGetOut output port is not connected
            PRODUCT_SEND_UNCONNECTED @< The productSendOut output port is not connected
            DP_NOT_CONFIGURED @< configureDp() was never called
        }

        @ A parameter DP snapshot was requested, but data product generation is not usable:
        @ either the getPrm or the data product ports are not connected, or configureDp() was
        @ never called
        event NotConfigured(
                               reason: NotConfiguredReason @< Which precondition failed
                           ) \
            severity warning high \
            id 4 \
            format "Parameter DP snapshot requested, but data product generation is not configured: {}"

        @ A parameter entry was too large to fit in a data product container at the configured
        @ buffer size, and was dropped from the snapshot
        event RecordTooLarge(
                                droppedId: FwPrmIdType @< The parameter ID that was dropped
                            ) \
            severity warning low \
            id 5 \
            format "Parameter ID 0x{x} too large for configured DP container size; entry dropped" \
            throttle 5

        @ Parameter DP snapshot generation complete
        event DpComplete(
                            startId: FwPrmIdType @< The requested start ID
                            endId: FwPrmIdType @< The requested end ID
                            numRecords: U32 @< The number of records in the snapshot
                            numContainers: U32 @< The number of DP containers sent for the snapshot
                            numDropped: U32 @< The number of in-range entries dropped for being too large for any container
                            dpPriority: FwDpPriorityType @< The priority applied to every container of the snapshot
                        ) \
            severity activity high \
            id 6 \
            format "Parameter DP snapshot complete: range [0x{x}, 0x{x}], {} records in {} containers, {} dropped, priority {}"

        @ A parameter DP snapshot was truncated, either by a data product container allocation
        @ failure or by a continuation the component's queue could not accept. The records and
        @ containers reported here were sent on productSendOut, which does not confirm that they
        @ were stored or downlinked; the cause is reported separately by BufferFailed or
        @ ContinuationFailed.
        event DpTruncated(
                             startId: FwPrmIdType @< The requested start ID
                             endId: FwPrmIdType @< The requested end ID
                             stoppedId: FwPrmIdType @< The first ID of the range not captured; re-request [stoppedId, endId] for the remainder
                             numRecords: U32 @< The number of records sent before the failure
                             numContainers: U32 @< The number of DP containers sent before the failure
                             numDropped: U32 @< The number of in-range entries dropped for being too large for any container
                             dpPriority: FwDpPriorityType @< The priority applied to every container of the snapshot
                         ) \
            severity activity high \
            id 7 \
            format "Parameter DP snapshot of range [0x{x}, 0x{x}] truncated at ID 0x{x}: {} records in {} containers sent, {} dropped, priority {}"

        @ Event throttling was cleared by command
        event EventThrottleCleared() \
            severity activity high \
            id 8 \
            format "Event throttling cleared"

        @ A parameter DP snapshot was abandoned between slices because the component's queue
        @ had no room for its continuation. The snapshot is reported as truncated.
        event ContinuationFailed(
                                    stoppedId: FwPrmIdType @< The first ID of the range not captured
                                ) \
            severity warning high \
            id 9 \
            format "Parameter DP snapshot abandoned at ID 0x{x}: component queue full"

    }
}
