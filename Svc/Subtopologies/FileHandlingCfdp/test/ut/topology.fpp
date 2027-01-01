module FileHandlingCfdpTest {

    instance rateGroup: Svc.PassiveRateGroup base id 0x10000000

    instance dpCat: Svc.DpCatalog base id 0x10001000 \
        queue size 10 \
        stack size 64 * 1024 \
        priority 20

    @ Imports FileHandlingCfdp.Subtopology and wires it through its interface ports only
    deployment topology FileHandlingCfdpTest {
        instance ComCcsds.Subtopology
        instance FileHandlingCfdp.Subtopology
        instance rateGroup
        instance dpCat

        param connections instance FileHandlingCfdp.prmDb

        connections RateGroups {
            rateGroup.RateGroupMemberOut[0] -> FileHandlingCfdp.Subtopology.cfdpManagerRun1Hz
            rateGroup.RateGroupMemberOut[1] -> FileHandlingCfdp.Subtopology.fileManagerSchedIn
        }

        connections ComCcsds_FileHandlingCfdp {
            FileHandlingCfdp.Subtopology.cfdpManagerDataOut[0] -> ComCcsds.Subtopology.bufferQueueIn[ComCcsds.Ports_ComBufferQueue.FILE]
            ComCcsds.Subtopology.bufferReturnOut[ComCcsds.Ports_ComBufferQueue.FILE] -> FileHandlingCfdp.Subtopology.cfdpManagerDataReturnIn[0]

            ComCcsds.Subtopology.fileUplinkOut -> FileHandlingCfdp.Subtopology.cfdpManagerDataIn[0]
            FileHandlingCfdp.Subtopology.cfdpManagerDataInReturn[0] -> ComCcsds.Subtopology.fileUplinkReturnIn

            FileHandlingCfdp.Subtopology.cfdpManagerBufferAllocate[0] -> ComCcsds.Subtopology.commsBufferGetCallee
            FileHandlingCfdp.Subtopology.cfdpManagerBufferDeallocate[0] -> ComCcsds.Subtopology.commsBufferSendIn
        }

        connections FileRequests {
            dpCat.fileOut -> FileHandlingCfdp.Subtopology.cfdpManagerFileIn
            FileHandlingCfdp.Subtopology.cfdpManagerFileDoneOut -> dpCat.fileDone
        }
    }
}
