
module Svc {


  # This structure will use to store the state
  # in the component and to generate a catalog
  # data product

  @ Header validation error
  enum DpHdrField : U8 {
    DESCRIPTOR,
    ID,
    PRIORITY,
    CRC
  }

  @ Data structure representing a data product.
  struct DpRecord {
    $id: FwDpIdType # The ID of the data product
    tSec: U32 # Generation time in seconds
    tSub: U32 @< Generation time: microseconds part of the time tag
    $priority: U32 # Priority of the data product
    $size: U64 # Overall size of the data product
    blocks: U32 # Number of blocks transmitted
    $state: Fw.DpState # Transmission state of the data product
  }


  @ A component for managing downlink of data products
  active component DpCatalog {

    # Component specific ports

    @ Ping input port
    async input port pingIn: Svc.Ping drop

    @ Ping output port
    output port pingOut: Svc.Ping

    @ File Downlink send port
    output port fileOut: Svc.SendFileRequest

    @ File Downlink send complete port
    async input port fileDone: SendFileComplete

    @ DP Writer Add File to Cat
    async input port addToCat: DpWritten

    # ----------------------------------------------------------------------
    # F Prime infrastructure ports
    # ----------------------------------------------------------------------

    @ Command receive port
    command recv port CmdDisp

    @ Command registration port
    command reg port CmdReg

    @ Command response port
    command resp port CmdStatus

    @ Event port
    event port Log

    @ Text event port
    text event port LogText

    @ Time get port
    time get port Time

    @ Telemetry port
    telemetry port Tlm

    # ----------------------------------------------------------------------
    # Types
    # ----------------------------------------------------------------------

    @ Outcome of rewriting the state file from the state file data
    enum StateFileWriteStatus : U8 {
      WRITTEN = 0 @< The state file was rewritten
      OPEN_ERROR = 1 @< The state file could not be opened (StateFileOpenError reported)
      WRITE_ERROR = 2 @< A record could not be written (StateFileWriteError reported)
    }

    @ Outcome of recording an entry in the state file data
    enum StateFileUpdateStatus : U8 {
      RECORDED = 0 @< The entry was recorded in its own slot or a reused stale slot
      FULL = 1 @< The state file data has no free slot
    }

    @ Outcome of looking up a catalog entry by data product identity
    enum EntryLookupStatus : U8 {
      FOUND = 0 @< An entry with the identity is in the catalog
      NOT_FOUND = 1 @< No entry with the identity is in the catalog
    }

    @ Outcome of setting the transmit priority of a catalog entry
    enum PriorityChangeStatus : U8 {
      UNCHANGED = 0 @< The entry already had the priority (DpPriorityUnchanged reported)
      CHANGED = 1 @< The priority was changed and, if a state file is configured, recorded in it (DpPrioritySet reported)
      NOT_RECORDED = 2 @< The priority was changed but could not be recorded in the configured state file (error reported)
    }

    @ Reason a RETRANSMIT_DP request was rejected
    enum RetransmitRejectReason : U8 {
      NOT_BUILT = 0 @< The catalog has not been built
      IN_FLIGHT = 1 @< The data product is being transmitted
      PENDING = 2 @< The data product is pending in the catalog and will be transmitted
      NOT_FOUND = 3 @< No file of the data product exists in a managed directory
      FILE_ERROR = 4 @< The data product file could not be cataloged (see the preceding file event)
    }

    # ----------------------------------------------------------------------
    # Commands
    # ----------------------------------------------------------------------

    @ Build catalog from data product directory. Will block until complete
    async command BUILD_CATALOG \
      opcode 0

    @ Start transmitting the whole catalog in priority order
    @ (same as START_XMIT_CATALOG_WITH_PRIORITY over 0 through the maximum FwDpPriorityType value)
    async command START_XMIT_CATALOG (
                                    wait: Fw.Wait, @< have START_XMIT command complete wait for catalog to complete transmitting
                                    remainActive: bool @< should the catalog resume transmission when Dps are added at runtime
                                  ) \
      opcode 1

    @ Start transmitting only the catalog products whose priority is within [startPriority, endPriority]
    async command START_XMIT_CATALOG_WITH_PRIORITY (
                                    wait: Fw.Wait, @< have the command complete wait for the in-range products to finish transmitting
                                    remainActive: bool, @< resume transmission when a DP inside the active priority range is added at runtime
                                    startPriority: FwDpPriorityType, @< lowest priority value (most urgent) to transmit, inclusive
                                    endPriority: FwDpPriorityType @< highest priority value (least urgent) to transmit, inclusive
                                  ) \
      opcode 4

    @ Stop transmitting catalog
    async command STOP_XMIT_CATALOG \
      opcode 2

    @ clear existing catalog
    async command CLEAR_CATALOG \
      opcode 3

    @ Set the transmit priority of one data product (lower is higher priority); kept in the state file if one is configured
    async command SET_DP_PRIORITY (
                                    $id: FwDpIdType @< Container ID of the data product
                                    tSec: U32 @< Seconds of the data product time tag
                                    tSub: U32 @< Microseconds of the data product time tag
                                    $priority: FwDpPriorityType @< New transmit priority
                                  ) \
      opcode 5

    @ Delete one data product: its file, its catalog entry and its state file record. Refused while the product is being transmitted
    async command DELETE_DP (
                              $id: FwDpIdType @< Container ID of the data product
                              tSec: U32 @< Seconds of the data product time tag
                              tSub: U32 @< Microseconds of the data product time tag
                            ) \
      opcode 6

    @ Reschedule one transmitted data product for downlink at its recorded priority. Refused while the product is pending or being transmitted
    async command RETRANSMIT_DP (
                                  $id: FwDpIdType @< Container ID of the data product
                                  tSec: U32 @< Seconds of the data product time tag
                                  tSub: U32 @< Microseconds of the data product time tag
                                ) \
      opcode 7

    @ Clear event throttling
    async command CLEAR_EVENT_THROTTLE \
      opcode 8

    # ----------------------------------------------------------------------
    # Events
    # ----------------------------------------------------------------------

    @ Error opening directory
    event DirectoryOpenError(
                            loc: string size FileNameStringSize @< The directory
                            stat: I32 @< status
                          ) \
      severity warning high \
      id 0 \
      format "Unable to process directory {} status {}"

    @ Processing directory
    event ProcessingDirectory (
                            directory: string size FileNameStringSize @< The directory
                          ) \
      severity activity low \
      id 1 \
      format "Processing directory {}"

    @ Processing directory
    event ProcessingFile (
                            file: string size FileNameStringSize @< The file
                          ) \
      severity activity low \
      id 2 \
      format "Processing file {}"


    @ Directory Processing complete
    event ProcessingDirectoryComplete (
                            loc: string size FileNameStringSize @< The directory
                            total: U32 @< total data products
                            pending: U32 @< pending data products
                            pending_bytes: U64 @< pending data product volume
                          ) \
      severity activity high \
      id 3 \
      format "Completed processing directory {}. Total products: {} Pending products: {} Pending bytes: {}"

    @ Catalog processing complete
    event CatalogBuildComplete \
      severity activity high \
      id 4 \
      format "Catalog build complete"

    @ Error opening directory
    event DirectoryNotManaged(
                            file: string size FileNameStringSize @< The file
                          ) \
      severity warning high \
      id 5 \
      format "Unable to add file {}; directory not managed"

    @ Catalog transmission started
    event CatalogXmitStarted \
      severity activity high \
      id 10 \
      format "Catalog transmission started"

    @ Catalog transmission stopped
    event CatalogXmitStopped (
                            bytes: U64 @< data transmitted
                          ) \
      severity activity high \
      id 11 \
      format "Catalog transmission stopped. {} bytes transmitted."

    @ Catalog transmission completed
    event CatalogXmitCompleted (
                            bytes: U64 @< data transmitted
                          ) \
      severity activity high \
      id 12 \
      format "Catalog transmission completed.  {} bytes transmitted."

    @ Sending product
    event SendingProduct (
                            file: string size FileNameStringSize @< The file
                            bytes: U32 @< file size
                            prio: U32 @< DP priority
                          ) \
      severity activity low \
      id 13 \
      format "Sending product {} of size {} priority {}"

    @ Product send complete
    event ProductComplete (
                            file: string size FileNameStringSize @< The file
                            pending: U32 @< pending data products
                            pending_bytes: U64 @< pending data product volume
                          ) \
      severity activity low \
      id 14 \
      format "Product {} complete. Pending products: {} Pending bytes: {}"

    @ Catalog cleared by CLEAR_CATALOG; any transmit in progress was aborted
    event CatalogCleared (
                            pending: U32 @< pending data products dropped from the catalog
                            pending_bytes: U64 @< pending data product volume dropped
                          ) \
      severity activity high \
      id 15 \
      format "Catalog cleared. Dropped pending products: {} Pending bytes: {}"

    @ Component not initialized error
    event ComponentNotInitialized \
      severity warning high \
      id 20 \
      format "DpCatalog not initialized!" \
      throttle 10

    @ Component didn't get memory error
    event ComponentNoMemory \
      severity warning high \
      id 21 \
      format "DpCatalog couldn't get memory" \
      throttle 10

    @ Catalog is full
    event CatalogFull (
                            dir: string size FileNameStringSize @< last directory read
                          ) \
      severity warning high \
      id 22 \
      format "DpCatalog full during directory {}" \
      throttle 10

    @ Error opening file
    event FileOpenError(
                            loc: string size FileNameStringSize @< The directory
                            stat: I32 @< status
                          ) \
      severity warning high \
      id 23 \
      format "Unable to open DP file {} status {}" \
      throttle 10

    @ Error opening file
    event FileReadError(
                            file: string size FileNameStringSize @< The file
                            stat: I32 @< status
                          ) \
      severity warning high \
      id 24 \
      format "Error reading DP file {} status {}" \
      throttle 10

    @ Error reading header data from DP file
    event FileHdrError(
                            file: string size FileNameStringSize @< The file
                            field: DpHdrField, @< incorrect value
                            exp: U32 @< expected value
                            act: U32 @< expected value
                          ) \
      severity warning high \
      id 25 \
      format "Error reading DP {} header {} field. Expected: {} Actual: {}" \
      throttle 10

    @ Error deserializing header data
    event FileHdrDesError(
                            file: string size FileNameStringSize @< The file
                            stat: I32
                          ) \
      severity warning high \
      id 26 \
      format "Error deserializing DP {} header stat: {}" \
      throttle 10

    @ Error inserting entry into list
    event DpInsertError(
                            dp: DpRecord @< The DP
                          ) \
      severity warning high \
      id 27 \
      format "Error deserializing DP {}" \
      throttle 10

    @ Data product already in the catalog; the insert is ignored
    event DpDuplicate(
                            dp: DpRecord @< The DP
                          ) \
      severity diagnostic \
      id 28 \
      format "DP {} already in catalog" \
      throttle 10

    @ Error inserting entry into list
    event DpCatalogFull(
                            dp: DpRecord @< The DP
                          ) \
      severity warning high \
      id 29 \
      format "Catalog full trying to insert DP {}" \
      throttle 10

    @ Tried to build catalog while downlink process active
    event DpXmitInProgress \
      severity warning low \
      id 30 \
      format "Cannot build new catalog while DPs are being transmitted" \
      throttle 10

    @ Error getting file size
    event FileSizeError(
                            file: string size FileNameStringSize @< The file
                            stat: I32
                          ) \
      severity warning high \
      id 31 \
      format "Error getting file {} size. stat: {}" \
      throttle 10

    event NoDpMemory \
      severity warning high \
      id 32 \
      format "No memory for DP"

    event XmitNotActive \
      severity warning low \
      id 34 \
      format "DpCatalog transmit not active"

    event StateFileOpenError(
                            file: string size FileNameStringSize @< The file
                            stat: I32
                          ) \
      severity warning high \
      id 35 \
      format "Error opening state file {}, stat: {}"

    event StateFileReadError(
                            file: string size FileNameStringSize @< The file
                            stat: I32
                            offset: I32
                          ) \
      severity warning high \
      id 36 \
      format "Error reading state file {}, stat {}, offset: {}"

    event StateFileTruncated(
                            file: string size FileNameStringSize @< The file
                            offset: I32
                            $size: I32
                          ) \
      severity warning high \
      id 37 \
      format "Truncated state file {} size. offset: {} size: {}"

    event NoStateFileSpecified \
      severity warning low \
      id 38 \
      format "No specified state file"

    event StateFileWriteError(
                            file: string size FileNameStringSize @< The file
                            stat: I32
                          ) \
      severity warning high \
      id 39 \
      format "Error writing state file {}, stat {}"

    event NoStateFile(
                            file: string size FileNameStringSize @< The file
                          ) \
      severity warning low \
      id 40 \
      format "State file {} doesn't exist"

    event DpFileXmitError(
                            file: string size FileNameStringSize @< The file
                            stat: Svc.SendFileStatus
                          ) \
      severity warning high \
      id 41 \
      format "Error transmitting DP file {}, stat {}. Halting xmit." \
      throttle 10

    event DpFileSendError(
                            file: string size FileNameStringSize @< The file
                            stat: Svc.SendFileStatus
                          ) \
      severity warning high \
      id 42 \
      format "Error sending DP file {}, stat {}. Halting xmit." \
      throttle 10

    @ File added
    event DpFileAdded(
                          file: string size FileNameStringSize @< The file
      ) \
      severity activity high \
      id 43 \
      format "DP file {} added at runtime"

    event NotLoaded(
                            file: string size FileNameStringSize @< The file
    ) \
      severity activity high \
      id 44 \
      format "Not adding file {} now; Catalog not yet loaded"

    @ Skipped a transmitted file
    event DpFileSkipped(
                          file: string size FileNameStringSize @< The file
      ) \
      severity activity high \
      id 45 \
      format "Already Transmitted DP file {} not added"

    event XmitUnbuiltCatalog() \
      severity warning high \
      id 46 \
      format "Cannot Transmit a Catalog before Building"

    @ DP file name does not match the file's header metadata
    event InvalidFileName(
                            file: string size FileNameStringSize @< The invalid file
                            expected: string size FileNameStringSize @< The expected canonical file
                          ) \
      severity warning high \
      id 47 \
      format "Invalid DP file name {}. Expected {}" \
      throttle 10


    @ The file contained malformed or invalid data during deserialization
    event FileCorruptedDataError(
                             file: string size FileNameStringSize @< The file
                             stat: I32
      ) \
      severity warning high \
      id 48 \
      format "DP file {} contains malformed data (status {})"

    @ Error formatting a DP file name
    event FileNameFormatError(
                            file: string size FileNameStringSize @< The file whose name failed to format
                            status: Fw.StringFormatStatus @< The status returned from the format operation
                          ) \
      severity warning high \
      id 49 \
      format "Failed to format DP file name for {} with status {}" \
      throttle 10

    @ fileDone that does not match the send in flight, or arrives with no send in flight
    event StaleFileDone(
                            context: U32 @< FileDownlink context carried by the fileDone
                            status: Svc.SendFileStatus @< Downlink status
                          ) \
      severity warning low \
      id 50 \
      format "Stale fileDone context {} status {}, no matching transmit in flight" \
      throttle 10

    @ START_XMIT_CATALOG_WITH_PRIORITY rejected because the start priority exceeds the end priority
    event XmitPriorityRangeInvalid(
                            startPriority: FwDpPriorityType @< requested start of the priority range
                            endPriority: FwDpPriorityType @< requested end of the priority range
                          ) \
      severity warning low \
      id 51 \
      format "Invalid priority range: start {} exceeds end {}. Transmit not started."

    @ Catalog transmission started for a priority range (emitted on every accepted START_XMIT_CATALOG and
    @ START_XMIT_CATALOG_WITH_PRIORITY; START_XMIT_CATALOG reports the full range)
    event CatalogXmitRangeStarted(
                            startPriority: FwDpPriorityType @< start of the priority range, inclusive
                            endPriority: FwDpPriorityType @< end of the priority range, inclusive
                          ) \
      severity activity high \
      id 52 \
      format "Catalog transmission started for priorities {} through {}"

    @ Data product transmit priority changed by SET_DP_PRIORITY
    event DpPrioritySet(
                            $id: FwDpIdType @< Container ID of the data product
                            tSec: U32 @< Seconds of the data product time tag
                            tSub: U32 @< Microseconds of the data product time tag
                            oldPriority: FwDpPriorityType @< Priority before the command
                            newPriority: FwDpPriorityType @< Priority after the command
                          ) \
      severity activity high \
      id 53 \
      format "Priority of DP id {} time {}.{} set from {} to {}"

    @ SET_DP_PRIORITY or DELETE_DP named a data product that is not in the catalog
    event DpNotFound(
                            $id: FwDpIdType @< Container ID of the data product
                            tSec: U32 @< Seconds of the data product time tag
                            tSub: U32 @< Microseconds of the data product time tag
                          ) \
      severity warning high \
      id 54 \
      format "DP id {} time {}.{} not found in catalog"

    @ State file data is full, so the state of a data product could not be recorded
    event StateFileFull(
                         $id: FwDpIdType @< Container ID of the data product
                         tSec: U32 @< Seconds of the data product time tag
                         tSub: U32 @< Microseconds of the data product time tag
                       ) \
      severity warning high \
      id 55 \
      format "State file data full; state of DP {} time {}.{} not recorded"

    @ SET_DP_PRIORITY named the priority the data product already has; nothing was changed
    event DpPriorityUnchanged(
                               $id: FwDpIdType @< Container ID of the data product
                               tSec: U32 @< Seconds of the data product time tag
                               tSub: U32 @< Microseconds of the data product time tag
                               $priority: FwDpPriorityType @< The unchanged priority
                             ) \
      severity activity high \
      id 56 \
      format "Priority of DP id {} time {}.{} already {}"

    @ Data product deleted by DELETE_DP
    event DpDeleted(
                     file: string size FileNameStringSize @< The deleted data product file
                     $state: Fw.DpState @< The transmit state the data product had
                   ) \
      severity activity high \
      id 57 \
      format "Deleted DP file {} (state {})"

    @ DELETE_DP named the data product being transmitted; nothing was deleted
    event DpInFlight(
                      $id: FwDpIdType @< Container ID of the data product
                      tSec: U32 @< Seconds of the data product time tag
                      tSub: U32 @< Microseconds of the data product time tag
                    ) \
      severity warning high \
      id 58 \
      format "DP id {} time {}.{} is being transmitted; not deleted"

    @ Error removing a data product file; the catalog and state file are unchanged
    event DpFileRemoveError(
                             file: string size FileNameStringSize @< The data product file
                             stat: I32 @< The Os::FileSystem status returned from the remove operation
                           ) \
      severity warning high \
      id 59 \
      format "Failed to remove DP file {} with status {}"

    @ RETRANSMIT_DP rejected; nothing was rescheduled
    event DpRetransmitError(
                             $id: FwDpIdType @< Container ID of the data product
                             tSec: U32 @< Seconds of the data product time tag
                             tSub: U32 @< Microseconds of the data product time tag
                             reason: RetransmitRejectReason @< Why the request was rejected
                           ) \
      severity warning high \
      id 60 \
      format "Retransmit of DP id {} time {}.{} rejected: {}"

    @ Data product rescheduled for transmission by RETRANSMIT_DP
    event DpRetransmitScheduled(
                                 file: string size FileNameStringSize @< The data product file
                                 $priority: FwDpPriorityType @< Priority the product is transmitted at
                               ) \
      severity activity high \
      id 61 \
      format "DP file {} rescheduled for transmission at priority {}"

    @ RETRANSMIT_DP could not format the data product file name under a managed directory; the directory is skipped
    event DpRetransmitNameError(
                                 dir: string size FileNameStringSize @< The managed directory
                                 status: Fw.StringFormatStatus @< The status returned from the format operation
                               ) \
      severity warning low \
      id 62 \
      format "Failed to format DP file name under {} with status {}; directory skipped"

    @ A state file record names a directory index that is not in the configured directory list; the record is skipped
    event StateFileDirectoryInvalid(
                                     file: string size FileNameStringSize @< The state file
                                     offset: I32 @< Offset of the record in the state file
                                     dirIndex: FwIndexType @< The directory index in the record
                                   ) \
      severity warning high \
      id 63 \
      format "State file {} record at offset {} has unconfigured directory index {}; skipped" \
      throttle 10

    @ The path of a file is too long to name a data product file; the file is not cataloged
    event FilePathTooLong(
                           file: string size FileNameStringSize @< The start of the file path
                           length: FwSizeType @< The length of the file path
                         ) \
      severity warning high \
      id 64 \
      format "DP file path {} of length {} is too long" \
      throttle 10

    @ Event throttling was cleared by command
    event EventThrottleCleared \
      severity activity high \
      id 65 \
      format "Event throttling cleared"

    @ The state file holds more records than are read; its records are not applied and the catalog is not built
    event StateFileTooLarge(
                             file: string size FileNameStringSize @< The state file
                             fileSize: FwSizeType @< The size of the state file in bytes
                             maxSize: FwSizeType @< The largest state file that is read, in bytes
                           ) \
      severity warning high \
      id 66 \
      format "State file {} size {} is larger than the maximum {}; not loaded"

    @ The state file could not be rewritten when a completed transmission found it at the record limit
    @ or incomplete. Follows the StateFileOpenError or StateFileWriteError of the failed rewrite, and
    @ tells it from a failed append, which reports one of those events alone.
    event StateFileRewriteFailed(
                                  file: string size FileNameStringSize @< The state file
                                  $id: FwDpIdType @< Container ID of the data product that completed
                                  tSec: U32 @< Seconds of the data product time tag
                                  tSub: U32 @< Microseconds of the data product time tag
                                ) \
      severity warning high \
      id 67 \
      format "State file {} not rewritten; transmitted state of DP {} time {}.{} may not be in the file"

    @ A completed transmission was not recorded in the state file: the last load of the file failed, so
    @ the file is not rewritten, and it is at the record limit, so nothing is appended to it. The file
    @ is left as it is until a BUILD_CATALOG loads it.
    event StateFileRecordNotAppended(
                                      file: string size FileNameStringSize @< The state file
                                      $id: FwDpIdType @< Container ID of the data product that completed
                                      tSec: U32 @< Seconds of the data product time tag
                                      tSub: U32 @< Microseconds of the data product time tag
                                    ) \
      severity warning high \
      id 68 \
      format "State file {} not loaded and at the record limit; transmitted state of DP {} time {}.{} not recorded"


    # ----------------------------------------------------------------------
    # Telemetry
    # ----------------------------------------------------------------------

    @ Number of data products in catalog
    telemetry CatalogDps: U32 id 0

    @ Number of data products sent
    telemetry DpsSent: U32 id 1



  }

}
