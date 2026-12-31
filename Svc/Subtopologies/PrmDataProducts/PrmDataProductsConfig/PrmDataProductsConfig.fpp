module PrmDataProductsConfig {
    # Base ID for the PrmDataProducts Subtopology, all components are offsets from this base ID
    constant BASE_ID = 0x08000000

    module QueueSizes {
        constant prmDpWriter       = 10
        # prmDpMgr and prmDpFileWriter must be deeper than BuffMgr.dpBufferStoreCount, with room for
        # commands: every buffer can be queued at once, and their input ports assert on a full queue.
        constant prmDpMgr          = 20
        constant prmDpFileWriter   = 20
    }

    module StackSizes {
        constant prmDpWriter       = 64 * 1024
        constant prmDpMgr          = 64 * 1024
        constant prmDpFileWriter   = 64 * 1024
    }

    module Priorities {
        constant prmDpWriter       = 19
        constant prmDpMgr          = 18
        constant prmDpFileWriter   = 17
    }

    module CpuAffinities {
        constant prmDpWriter       = Os.TASK_DEFAULT
        constant prmDpMgr          = Os.TASK_DEFAULT
        constant prmDpFileWriter   = Os.TASK_DEFAULT
        # prmDpBufferManager is intentionally omitted because it is passive.
    }

    # Buffer management constants
    module BuffMgr {
        @ The size, in bytes, of each parameter data product buffer. This is both the bin size
        @ of prmDpBufferManager and the size passed to prmDpWriter.configureDp(), so the two
        @ cannot drift: a parameter entry larger than
        @ (dpBufferStoreSize - Fw::DpContainer::MIN_PACKET_SIZE) is dropped from the snapshot
        @ with a throttled RecordTooLarge warning. Projects can adjust this value.
        constant dpBufferStoreSize  = 10000

        @ The number of parameter data product buffers. A snapshot holds one buffer at a time
        @ and the rest are in flight toward prmDpFileWriter, so this bounds how far a snapshot
        @ may run ahead of the writer. Projects can adjust this value.
        constant dpBufferStoreCount = 10

        @ Allocator identifier for prmDpBufferManager. Must be unique among the allocator IDs
        @ a deployment passes to a single allocator (DataProducts uses 300 and 301,
        @ DpCompression uses 301).
        constant dpBufferManagerId  = 302
    }

    # Directory and file paths
    module Paths {
        @ The directory parameter data product files are written to. This defaults to the
        @ DataProducts subtopology's catalog directory so that a deployment including both
        @ subtopologies catalogs and downlinks parameter snapshots alongside every other data
        @ product. Keep this in sync with the dpDirs list of the DpCatalog that is to catalog
        @ these files; a project without that catalog can point it anywhere.
        constant dpDir    = "./DpCat"
    }
}
