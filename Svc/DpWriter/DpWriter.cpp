// ======================================================================
// \title  DpWriter.cpp
// \author bocchino
// \brief  cpp file for DpWriter component implementation class
// ======================================================================

#include "Svc/DpWriter/DpWriter.hpp"
#include "Fw/Com/ComPacket.hpp"
#include "Fw/FPrimeBasicTypes.hpp"
#include "Fw/Types/FileNameString.hpp"
#include "Fw/Types/Serializable.hpp"
#include "Os/File.hpp"
#include "Utils/Hash/Hash.hpp"
#include "config/DpCfg.hpp"

namespace Svc {

// ----------------------------------------------------------------------
// Construction, initialization, and destruction
// ----------------------------------------------------------------------

DpWriter::DpWriter(const char* const compName) : DpWriterComponentBase(compName), m_dpFileNamePrefix() {}

DpWriter::~DpWriter() {}

void DpWriter::configure(const Fw::ConstStringBase& dpFileNamePrefix) {
    this->m_dpFileNamePrefix = dpFileNamePrefix;
}

// ----------------------------------------------------------------------
// Handler implementations for user-defined typed input ports
// ----------------------------------------------------------------------

void DpWriter::bufferSendIn_handler(const FwIndexType portNum, Fw::Buffer& buffer) {
    Fw::Success::T status = Fw::Success::SUCCESS;
    // Update num buffers received
    ++this->m_numBuffersReceived;
    // Check that the buffer is valid
    if (!buffer.isValid()) {
        this->log_WARNING_HI_InvalidBuffer();
        status = Fw::Success::FAILURE;
    }
    // Check that the buffer is large enough to hold a data product packet
    const FwSizeType bufferSize = buffer.getSize();
    if (status == Fw::Success::SUCCESS) {
        if (bufferSize < Fw::DpContainer::MIN_PACKET_SIZE) {
            this->log_WARNING_HI_BufferTooSmallForPacket(static_cast<U32>(bufferSize),
                                                         Fw::DpContainer::MIN_PACKET_SIZE);

            status = Fw::Success::FAILURE;
        }
    }
    // Set up the container and check that the header hash is valid
    Fw::DpContainer container;
    if (status == Fw::Success::SUCCESS) {
        container.setBuffer(buffer);
        Utils::HashBuffer storedHash;
        Utils::HashBuffer computedHash;
        status = container.checkHeaderHash(storedHash, computedHash);
        if (status != Fw::Success::SUCCESS) {
            this->log_WARNING_HI_InvalidHeaderHash(static_cast<U32>(bufferSize), storedHash.asBigEndianU32(),
                                                   computedHash.asBigEndianU32());
        }
    }
    // Deserialize the packet header
    if (status == Fw::Success::SUCCESS) {
        status = this->deserializePacketHeader(buffer, container);
    }
    // Check that the packet size fits in the buffer
    if (status == Fw::Success::SUCCESS) {
        const FwSizeType packetSize = container.getPacketSize();
        if (bufferSize < packetSize) {
            this->log_WARNING_HI_BufferTooSmallForData(static_cast<U32>(bufferSize), static_cast<U32>(packetSize));
            status = Fw::Success::FAILURE;
        }
    }
    // Perform the requested processing
    U32 numSkippedPorts = 0;
    if (status == Fw::Success::SUCCESS) {
        numSkippedPorts = this->performProcessing(container);
    }
    // Construct the file name
    Fw::FileNameString fileName;
    if (status == Fw::Success::SUCCESS) {
        const FwDpIdType containerId = container.getId();
        const Fw::Time timeTag = container.getTimeTag();
        const Fw::FormatStatus formatStatus = fileName.format(DP_FILENAME_FORMAT, this->m_dpFileNamePrefix.toChar(),
                                                              containerId, timeTag.getSeconds(), timeTag.getUSeconds());
        if (formatStatus != Fw::FormatStatus::SUCCESS) {
            this->log_WARNING_HI_FileNameFormatError(static_cast<Fw::StringFormatStatus::T>(formatStatus));
            status = Fw::Success::FAILURE;
        }
    }
    // Calculate and populate the file data checksum
    if (status == Fw::Success::SUCCESS) {
        container.updateDataHash();
    }
    // Write the file
    FwSizeType fileSize = 0;
    if (status == Fw::Success::SUCCESS) {
        status = this->writeFile(container, fileName, fileSize);
    }
    // Send the DpWritten notification on the path matching the input port
    if (status == Fw::Success::SUCCESS) {
        this->sendNotification(portNum, container, fileName, fileSize);
    }
    // Return the buffer on the path matching the input port
    if (buffer.isValid()) {
        this->deallocBufferSendOut_out(portNum, buffer);
    }
    // Update the error count (one per failed buffer, plus one per skipped unconnected processing port)
    this->m_numErrors += numSkippedPorts;
    if (status != Fw::Success::SUCCESS) {
        this->m_numErrors++;
    }
}

void DpWriter::schedIn_handler(const FwIndexType portNum, U32 context) {
    // portNum and context are not used
    (void)portNum;
    (void)context;
    bool expected = false;
    if (this->m_schedInQueued.compare_exchange_strong(expected, true)) {
        this->schedInInternal_internalInterfaceInvoke();
    }
}

void DpWriter::schedInInternal_overflowHook() {
    this->m_schedInQueued = false;
}

void DpWriter::schedInInternal_internalInterfaceHandler() {
    this->m_schedInQueued = false;
    // Write telemetry
    this->tlmWrite_NumBuffersReceived(this->m_numBuffersReceived);
    this->tlmWrite_NumBytesWritten(this->m_numBytesWritten);
    this->tlmWrite_NumSuccessfulWrites(this->m_numSuccessfulWrites);
    this->tlmWrite_NumFailedWrites(this->m_numFailedWrites);
    this->tlmWrite_NumErrors(this->m_numErrors);
    this->tlmWrite_ProcOverrideState(this->m_procOverrideState);
    this->tlmWrite_ProcOverrideMask(static_cast<U8>(this->m_procOverrideMask));
}

// ----------------------------------------------------------------------
// Handler implementations for commands
// ----------------------------------------------------------------------

void DpWriter::CLEAR_EVENT_THROTTLE_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    // opCode and cmdSeq are not used
    (void)opCode;
    (void)cmdSeq;
    // Clear throttling
    this->log_WARNING_HI_BufferTooSmallForData_ThrottleClear();
    this->log_WARNING_HI_BufferTooSmallForPacket_ThrottleClear();
    this->log_WARNING_HI_FileOpenError_ThrottleClear();
    this->log_WARNING_HI_FileWriteError_ThrottleClear();
    this->log_WARNING_HI_InvalidBuffer_ThrottleClear();
    this->log_WARNING_HI_InvalidHeaderHash_ThrottleClear();
    this->log_WARNING_HI_InvalidHeader_ThrottleClear();
    this->log_WARNING_HI_ProcPortNotConnected_ThrottleClear();
    // Return command response
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void DpWriter::SET_PROC_OVERRIDE_STATE_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, const Fw::Enabled& state) {
    this->m_procOverrideState = state;
    this->log_ACTIVITY_HI_ProcOverrideStateSet(this->m_procOverrideState, static_cast<U8>(this->m_procOverrideMask));
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void DpWriter::ADD_PROC_OVERRIDE_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, const Fw::DpCfg::ProcType& procType) {
    const Fw::DpCfg::ProcType::SerialType bits = static_cast<Fw::DpCfg::ProcType::SerialType>(procType.e);
    const Fw::DpCfg::ProcType::SerialType mask =
        static_cast<Fw::DpCfg::ProcType::SerialType>(this->m_procOverrideMask | bits);
    this->handleProcOverrideMaskCmd(opCode, cmdSeq, mask);
}

void DpWriter::REMOVE_PROC_OVERRIDE_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, const Fw::DpCfg::ProcType& procType) {
    const Fw::DpCfg::ProcType::SerialType bits = static_cast<Fw::DpCfg::ProcType::SerialType>(procType.e);
    const Fw::DpCfg::ProcType::SerialType mask = static_cast<Fw::DpCfg::ProcType::SerialType>(
        this->m_procOverrideMask & static_cast<Fw::DpCfg::ProcType::SerialType>(~bits));
    this->handleProcOverrideMaskCmd(opCode, cmdSeq, mask);
}

void DpWriter::SET_PROC_OVERRIDE_MASK_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U8 procTypes) {
    this->handleProcOverrideMaskCmd(opCode, cmdSeq, static_cast<Fw::DpCfg::ProcType::SerialType>(procTypes));
}

// ----------------------------------------------------------------------
// Private helper functions
// ----------------------------------------------------------------------

Fw::Success::T DpWriter::deserializePacketHeader(Fw::Buffer& buffer, Fw::DpContainer& container) {
    Fw::Success::T status = Fw::Success::SUCCESS;
    container.setBuffer(buffer);
    const Fw::SerializeStatus serialStatus = container.deserializeHeader();
    if (serialStatus != Fw::FW_SERIALIZE_OK) {
        this->log_WARNING_HI_InvalidHeader(static_cast<U32>(buffer.getSize()), static_cast<U32>(serialStatus));
        status = Fw::Success::FAILURE;
    }
    return status;
}

Fw::DpCfg::ProcType::SerialType DpWriter::getConnectedProcMask() const {
    Fw::DpCfg::ProcType::SerialType connectedMask = 0;
    for (FwIndexType portNum = 0; portNum < NUM_PROCBUFFERSENDOUT_OUTPUT_PORTS; ++portNum) {
        if (this->isConnected_procBufferSendOut_OutputPort(portNum)) {
            connectedMask = static_cast<Fw::DpCfg::ProcType::SerialType>(
                connectedMask | static_cast<Fw::DpCfg::ProcType::SerialType>(1U << portNum));
        }
    }
    return connectedMask;
}

void DpWriter::handleProcOverrideMaskCmd(FwOpcodeType opCode, U32 cmdSeq, Fw::DpCfg::ProcType::SerialType procTypes) {
    Fw::CmdResponse response = Fw::CmdResponse::OK;
    const Fw::DpCfg::ProcType::SerialType connectedMask = this->getConnectedProcMask();
    if ((procTypes & static_cast<Fw::DpCfg::ProcType::SerialType>(~connectedMask)) != 0) {
        this->log_WARNING_LO_ProcOverrideInvalid(static_cast<U8>(procTypes), static_cast<U8>(connectedMask));
        response = Fw::CmdResponse::VALIDATION_ERROR;
    } else {
        this->m_procOverrideMask = procTypes;
        this->log_ACTIVITY_HI_ProcOverrideMaskSet(this->m_procOverrideState, static_cast<U8>(this->m_procOverrideMask));
    }
    this->cmdResponse_out(opCode, cmdSeq, response);
}

Fw::DpCfg::ProcType::SerialType DpWriter::applyProcOverride(Fw::DpCfg::ProcType::SerialType procTypes) const {
    return (this->m_procOverrideState == Fw::Enabled::ENABLED) ? this->m_procOverrideMask : procTypes;
}

U32 DpWriter::performProcessing(Fw::DpContainer& container) {
    // Get the buffer
    Fw::Buffer buffer = container.getBuffer();
    // Get the bit mask for the processing types, with the override applied
    const Fw::DpCfg::ProcType::SerialType requestedProcTypes = container.getProcTypes();
    const Fw::DpCfg::ProcType::SerialType selectedProcTypes = this->applyProcOverride(requestedProcTypes);
    // Start from the selected bits that have no processing port (kept as-is in the header);
    // the loop below adds back the bit of each port that is actually invoked
    Fw::DpCfg::ProcType::SerialType effectiveProcTypes = static_cast<Fw::DpCfg::ProcType::SerialType>(
        selectedProcTypes & static_cast<Fw::DpCfg::ProcType::SerialType>(~DPWRITER_CONFIGURED_PROC_MASK));
    // Do the processing on connected ports; report and skip unconnected ports
    bool did_process = false;
    U32 numSkippedPorts = 0;
    for (FwIndexType portNum = 0; portNum < NUM_PROCBUFFERSENDOUT_OUTPUT_PORTS; ++portNum) {
        const Fw::DpCfg::ProcType::SerialType bit = static_cast<Fw::DpCfg::ProcType::SerialType>(1U << portNum);
        if ((selectedProcTypes & bit) != 0) {
            if (this->isConnected_procBufferSendOut_OutputPort(portNum)) {
                this->procBufferSendOut_out(portNum, buffer);
                effectiveProcTypes = static_cast<Fw::DpCfg::ProcType::SerialType>(effectiveProcTypes | bit);
                did_process = true;
            } else {
                this->log_WARNING_HI_ProcPortNotConnected(portNum);
                ++numSkippedPorts;
            }
        }
    }
    const bool procTypesChanged = (effectiveProcTypes != requestedProcTypes);

    if (did_process) {
        // Updated DpContainer object state with the returned value in the
        // container buffer
        Fw::SerializeStatus stat = container.deserializeHeader();
        FW_ASSERT(stat == Fw::FW_SERIALIZE_OK, stat);

        // Check that the buffer size is compatible with the packet size in
        // the container header
        FW_ASSERT(container.getPacketSize() <= buffer.getSize(),
                  static_cast<FwAssertArgType>(container.getPacketSize()),
                  static_cast<FwAssertArgType>(buffer.getSize()));
    }

    if (did_process || procTypesChanged) {
        if (procTypesChanged) {
            // Record the effective processing types. This must follow the
            // deserializeHeader() above, which reloads the requested types from the buffer.
            container.setProcTypes(effectiveProcTypes);
        }

        // Re-compute and serialize the container header into the buffer
        container.updateHeaderHash();
        container.serializeHeader();

        // Shrink internal Fw::Buffer
        container.shrinkBufferSize();
    }
    return numSkippedPorts;
}

Fw::Success::T DpWriter::writeFile(const Fw::DpContainer& container,
                                   const Fw::FileNameString& fileName,
                                   FwSizeType& fileSize) {
    Fw::Success::T status = Fw::Success::SUCCESS;
    // Get the buffer
    Fw::Buffer buffer = container.getBuffer();
    // Get the file size
    fileSize = container.getPacketSize();
    // Open the file
    Os::File file;
    Os::File::Status fileStatus = file.open(fileName.toChar(), Os::File::OPEN_CREATE);
    if (fileStatus != Os::File::OP_OK) {
        this->log_WARNING_HI_FileOpenError(static_cast<U32>(fileStatus), fileName);
        status = Fw::Success::FAILURE;
    }
    // Write the file
    if (status == Fw::Success::SUCCESS) {
        // Set write size to file size
        // On entry to the write call, this is the number of bytes to write
        // On return from the write call, this is the number of bytes written
        FwSizeType writeSize = static_cast<FwSizeType>(fileSize);
        fileStatus = file.write(buffer.getData(), writeSize);
        // If a successful write occurred, then update the number of bytes written
        if (fileStatus == Os::File::OP_OK) {
            this->m_numBytesWritten += static_cast<U64>(writeSize);
        }
        if ((fileStatus == Os::File::OP_OK) and (writeSize == static_cast<FwSizeType>(fileSize))) {
            // If the write status is success, and the number of bytes written
            // is the expected number, then record the success
            this->log_ACTIVITY_LO_FileWritten(static_cast<U32>(writeSize), fileName);
        } else {
            // Otherwise record the failure
            this->log_WARNING_HI_FileWriteError(static_cast<U32>(fileStatus), static_cast<U32>(writeSize),
                                                static_cast<U32>(fileSize), fileName);
            status = Fw::Success::FAILURE;
        }
    }
    // Update the count of successful or failed writes
    if (status == Fw::Success::SUCCESS) {
        this->m_numSuccessfulWrites++;
    } else {
        this->m_numFailedWrites++;
    }
    // Return the status
    return status;
}

void DpWriter::sendNotification(FwIndexType portNum,
                                const Fw::DpContainer& container,
                                const Fw::FileNameString& fileName,
                                FwSizeType fileSize) {
    if (isConnected_dpWrittenOut_OutputPort(portNum)) {
        // Get the priority
        const FwDpPriorityType priority = container.getPriority();
        this->dpWrittenOut_out(portNum, fileName, priority, fileSize);
    }
}

}  // end namespace Svc
