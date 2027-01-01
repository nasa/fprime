module FileHandlingCfdp {

    # ----------------------------------------------------------------------
    # Active Components
    # ----------------------------------------------------------------------
    instance cfdpManager: Svc.Ccsds.Cfdp.CfdpManager base id FileHandlingCfdpConfig.BASE_ID + 0x00000 \
        queue size FileHandlingCfdpConfig.QueueSizes.cfdpManager \
        stack size FileHandlingCfdpConfig.StackSizes.cfdpManager \
        priority FileHandlingCfdpConfig.Priorities.cfdpManager \
        cpu FileHandlingCfdpConfig.CpuAffinities.cfdpManager \
    {
        phase Fpp.ToCpp.Phases.configComponents """
        FileHandlingCfdp::cfdpManager.configure(
            FileHandlingCfdp::Allocation::memAllocator,
            FileHandlingCfdpConfig::CfdpConfig::fileQueueDepth
        );
        """
        phase Fpp.ToCpp.Phases.tearDownComponents """
        FileHandlingCfdp::cfdpManager.cleanup();
        // Release the fileIn queue now: its allocator may be gone by static destruction
        FileHandlingCfdp::cfdpManager.deinit();
        """
    }

    instance fileManager: Svc.FileManager base id FileHandlingCfdpConfig.BASE_ID + 0x01000 \
        queue size FileHandlingCfdpConfig.QueueSizes.fileManager \
        stack size FileHandlingCfdpConfig.StackSizes.fileManager \
        priority FileHandlingCfdpConfig.Priorities.fileManager \
        cpu FileHandlingCfdpConfig.CpuAffinities.fileManager \
    {
        phase Fpp.ToCpp.Phases.configComponents """
        // Sandbox for file-management command paths; "/" is unrestricted. Re-configure to restrict.
        FileHandlingCfdp::fileManager.configure("/");
        """
    }

    instance prmDb: Svc.PrmDb base id FileHandlingCfdpConfig.BASE_ID + 0x02000 \
        queue size FileHandlingCfdpConfig.QueueSizes.prmDb \
        stack size FileHandlingCfdpConfig.StackSizes.prmDb \
        priority FileHandlingCfdpConfig.Priorities.prmDb \
        cpu FileHandlingCfdpConfig.CpuAffinities.prmDb \
    {
        phase Fpp.ToCpp.Phases.configComponents """
            FileHandlingCfdp::prmDb.configure("PrmDb.dat");
            // Sandbox for all PrmDb file access; "/" is unrestricted. Re-configure to restrict.
            FileHandlingCfdp::prmDb.configureSandbox("/");
        """
        phase Fpp.ToCpp.Phases.readParameters """
            FileHandlingCfdp::prmDb.readParamFile();
        """
    }

    topology Subtopology {
        # Active Components
        instance cfdpManager
        instance fileManager
        instance prmDb

        # ----------------------------------------------------------------------
        # Topology ports
        # ----------------------------------------------------------------------

        @ Output port for sending CFDP PDUs to a downlink component
        port cfdpManagerDataOut          = cfdpManager.dataOut

        @ Input port for returning ownership of buffers sent on cfdpManagerDataOut
        port cfdpManagerDataReturnIn     = cfdpManager.dataReturnIn

        @ Input port for receiving uplinked CFDP PDUs
        port cfdpManagerDataIn           = cfdpManager.dataIn

        @ Output port for returning ownership of buffers received on cfdpManagerDataIn
        port cfdpManagerDataInReturn     = cfdpManager.dataInReturn

        @ Output port for allocating buffers for outgoing CFDP PDUs
        port cfdpManagerBufferAllocate   = cfdpManager.bufferAllocate

        @ Output port for deallocating buffers obtained on cfdpManagerBufferAllocate
        port cfdpManagerBufferDeallocate = cfdpManager.bufferDeallocate

        @ Input port for scheduling cfdpManager, must be invoked at 1 Hz
        port cfdpManagerRun1Hz           = cfdpManager.run1Hz

        @ Guarded input port for requesting a file send
        port cfdpManagerFileIn           = cfdpManager.fileIn

        @ Output port for notifying that a requested file send has completed
        port cfdpManagerFileDoneOut      = cfdpManager.fileDoneOut

        @ Input port for scheduling fileManager operations
        port fileManagerSchedIn          = fileManager.schedIn

    } # end topology
} # end FileHandlingCfdp Subtopology
