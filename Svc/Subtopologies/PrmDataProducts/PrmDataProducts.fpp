module PrmDataProducts {

    # ----------------------------------------------------------------------
    # Active Components
    # ----------------------------------------------------------------------

    @ Generates data product snapshots of the parameter values held by a parameter database
    instance prmDpWriter: Svc.PrmDpWriter base id PrmDataProductsConfig.BASE_ID + 0x00000 \
        queue size PrmDataProductsConfig.QueueSizes.prmDpWriter \
        stack size PrmDataProductsConfig.StackSizes.prmDpWriter \
        priority PrmDataProductsConfig.Priorities.prmDpWriter \
        cpu PrmDataProductsConfig.CpuAffinities.prmDpWriter \
    {
        phase Fpp.ToCpp.Phases.configComponents """
        // The container size requested from prmDpMgr must match the prmDpBufferManager bin
        // size, so both come from the same constant.
        PrmDataProducts::prmDpWriter.configureDp(PrmDataProductsConfig::BuffMgr::dpBufferStoreSize);
        """
    }

    @ Allocates and forwards the data product containers the snapshots are packed into
    instance prmDpMgr: Svc.DpManager base id PrmDataProductsConfig.BASE_ID + 0x01000 \
        queue size PrmDataProductsConfig.QueueSizes.prmDpMgr \
        stack size PrmDataProductsConfig.StackSizes.prmDpMgr \
        priority PrmDataProductsConfig.Priorities.prmDpMgr \
        cpu PrmDataProductsConfig.CpuAffinities.prmDpMgr

    @ Writes the filled parameter data product containers to disk
    instance prmDpFileWriter: Svc.DpWriter base id PrmDataProductsConfig.BASE_ID + 0x02000 \
        queue size PrmDataProductsConfig.QueueSizes.prmDpFileWriter \
        stack size PrmDataProductsConfig.StackSizes.prmDpFileWriter \
        priority PrmDataProductsConfig.Priorities.prmDpFileWriter \
        cpu PrmDataProductsConfig.CpuAffinities.prmDpFileWriter \
    {
        phase Fpp.ToCpp.Phases.configObjects """
            Fw::FileNameString dpDir(PrmDataProductsConfig::Paths::dpDir);
        """

        phase Fpp.ToCpp.Phases.configComponents """
            // Creating the directory is idempotent, so sharing it with another subtopology's
            // writer (the default) is safe whichever of the two is configured first.
            // Status deliberately discarded: if the directory cannot be created, prmDpFileWriter
            // reports FileOpenError on its first write.
            (void)Os::FileSystem::createDirectory(dpDir.toChar());
            PrmDataProducts::prmDpFileWriter.configure(dpDir);
        """
    }

    # ----------------------------------------------------------------------
    # Passive Components
    # ----------------------------------------------------------------------

    @ Supplies the buffers the parameter data product containers are built in
    instance prmDpBufferManager: Svc.BufferManager base id PrmDataProductsConfig.BASE_ID + 0x03000 \
    {
        phase Fpp.ToCpp.Phases.configObjects """
        Svc::BufferManager::BufferBins bins;
        """
        phase Fpp.ToCpp.Phases.configComponents """
        memset(&ConfigObjects::PrmDataProducts_prmDpBufferManager::bins, 0, sizeof(ConfigObjects::PrmDataProducts_prmDpBufferManager::bins));
        ConfigObjects::PrmDataProducts_prmDpBufferManager::bins.bins[0].bufferSize = PrmDataProductsConfig::BuffMgr::dpBufferStoreSize;
        ConfigObjects::PrmDataProducts_prmDpBufferManager::bins.bins[0].numBuffers = PrmDataProductsConfig::BuffMgr::dpBufferStoreCount;
        PrmDataProducts::prmDpBufferManager.setup(
            PrmDataProductsConfig::BuffMgr::dpBufferManagerId,
            0,
            PrmDataProducts::Allocation::memAllocator,
            ConfigObjects::PrmDataProducts_prmDpBufferManager::bins
        );
        """
        phase Fpp.ToCpp.Phases.tearDownComponents """
        PrmDataProducts::prmDpBufferManager.cleanup();
        """
    }

    topology Subtopology {

        # Active Components
        instance prmDpWriter
        instance prmDpMgr
        instance prmDpFileWriter

        # Passive Components
        instance prmDpBufferManager

        connections PrmDataProducts {
            # Snapshot generation: synchronous container get, then send of the filled container
            prmDpWriter.productGetOut  -> prmDpMgr.productGetIn
            prmDpWriter.productSendOut -> prmDpMgr.productSendIn

            # Container allocation
            prmDpMgr.bufferGetOut -> prmDpBufferManager.bufferGetCallee

            # Filled containers to disk, then buffers back to the pool
            prmDpMgr.productSendOut                 -> prmDpFileWriter.bufferSendIn
            prmDpFileWriter.deallocBufferSendOut    -> prmDpBufferManager.bufferSendIn
        }

        # ----------------------------------------------------------------------
        # Topology ports
        # ----------------------------------------------------------------------

        @ Output port for querying parameter values; connect to a parameter database
        @ (e.g. FileHandling.Subtopology's prmDb getPrm port). Until it is connected,
        @ REQUEST_DP is rejected with a NotConfigured event.
        port getPrmOut = prmDpWriter.getPrm

        @ Output port reporting each parameter data product file written. Connect to a
        @ DpCatalog addToCat port for the files to be added to that catalog as they are written.
        @ The writer guards on connection, so the port may be left unconnected. That does not
        @ keep the files out of a catalog: one that scans Paths.dpDir (the default ./DpCat is
        @ the DataProducts catalog directory) still catalogs and downlinks them.
        port dpWrittenOut = prmDpFileWriter.dpWrittenOut

        @ Output port for processing written parameter data products (e.g. compression)
        port prmDpFileWriterProcOut = prmDpFileWriter.procBufferSendOut

        @ Input port for scheduling prmDpBufferManager telemetry output
        port prmDpBufferManagerSchedIn = prmDpBufferManager.schedIn

        @ Input port for scheduling prmDpFileWriter telemetry output
        port prmDpFileWriterSchedIn    = prmDpFileWriter.schedIn

        @ Input port for scheduling prmDpMgr telemetry output
        port prmDpMgrSchedIn           = prmDpMgr.schedIn

    } # end topology
} # end PrmDataProducts Subtopology
