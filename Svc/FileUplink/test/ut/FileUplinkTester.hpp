// ======================================================================
// \title  FileUplink/test/ut/Tester.hpp
// \author bocchino
// \brief  hpp file for FileUplink test harness implementation class
//
// \copyright
// Copyright 2009-2016, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#ifndef TESTER_HPP
#define TESTER_HPP

#include <CFDP/Checksum/Checksum.hpp>
#include <Svc/FileUplink/FileUplink.hpp>
#include <map>
#include <string>
#include <vector>
#include "FileUplinkGTestBase.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

#define PACKET_SIZE 5

namespace Svc {

class FileUplinkTester : public FileUplinkGTestBase {
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

  public:
    //! Construct object FileUplinkTester
    //!
    FileUplinkTester();

    //! Destroy object FileUplinkTester
    //!
    ~FileUplinkTester();

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    //! Send a file
    //!
    void sendFile();

    //! Send a file with a bad checksum value
    //!
    void badChecksum();

    //! Omit a packet of zeros, which leaves the checksum unchanged, then send the whole file
    //!
    void fileIncomplete();

    //! Send the packets of a file in reverse order, one of them twice
    //!
    void packetsReversedAndRepeated();

    //! Receive more separate ranges than the component can track
    //!
    void tooManyRanges();

    //! Send a DATA packet whose offset is above the range of an I32
    //!
    void packetOffsetAboveI32Range();

    //! Cause a file open error
    //!
    void fileOpenError();

    //! Cause a file write error
    //!
    void fileWriteError();

    //! Send a START packet in DATA mode
    //!
    void startPacketInDataMode();

    //! Send a DATA packet in START mode
    //!
    void dataPacketInStartMode();

    //! Send an END packet in START mode
    //!
    void endPacketInStartMode();

    //! Send a file with an out-of-bounds packet
    //!
    void packetOutOfBounds();

    //! Send a file with an out-of-order packet
    //!
    void packetOutOfOrder();

    //! Send a file with an duplicated packet
    //!
    void packetDuplicated();

    //! Duplicate a packet more often than the warning throttle allows, then start a new file
    //!
    void packetDuplicateThrottleCleared();

    //! Send a CANCEL packet in START mode
    //!
    void cancelPacketInStartMode();

    //! Send a CANCEL packet in DATA mode
    //!
    void cancelPacketInDataMode();
    void tooShortPacket();
    void descriptorOnlyPacket();
    void truncatedBodyPacket();

  private:
    // ----------------------------------------------------------------------
    // Handlers for from ports
    // ----------------------------------------------------------------------

    //! Handler for from_bufferSendOut
    //!
    void from_bufferSendOut_handler(const FwIndexType portNum,  //!< The port number
                                    Fw::Buffer& buffer);

    //! Handler for from_pingOut
    //!
    void from_pingOut_handler(const FwIndexType portNum, /*!< The port number*/
                              U32 key                    /*!< Value to return to pinger*/
    );

  private:
    // ----------------------------------------------------------------------
    // Helper methods
    // ----------------------------------------------------------------------

    //! Connect ports
    //!
    void connectPorts();

    //! Initialize components
    //!
    void initComponents();

    //! Send a FilePacket
    //!
    void sendFilePacket(const Fw::FilePacket& filePacket);

    //! Send a StartPacket
    //!
    void sendStartPacket(const char* const sourcePath,  //!< The source path
                         const char* const destPath,    //!< The destination path
                         const size_t fileSize          //!< The file size
    );

    //! Send a DataPacket
    //!
    void sendDataPacket(const size_t byteOffset, U8* const packetData);

    //! Send an EndPacket
    //!
    void sendEndPacket(const CFDP::Checksum& checksum);

    //! Send a CancelPacket
    //!
    void sendCancelPacket();
    void sendRawPacket(U8* const data, const size_t size);
    void writeFileDescriptor(U8* const data);

    //! Verify file data
    //!
    void verifyFileData(const char* const path, const U8* const sentData, const size_t sentDataSize);

    //! Remove a file
    //!
    void removeFile(const char* const path);

  private:
    // ----------------------------------------------------------------------
    // Variables
    // ----------------------------------------------------------------------

    //! The component under test
    //!
    FileUplink component;

    //! The expected number of packets received so far
    //!
    U32 expectedPacketsReceived;

    //! The current sequence index
    //!
    U32 sequenceIndex;

  public:
    // ----------------------------------------------------------------------
    // Rules (group: Uplink)
    // ----------------------------------------------------------------------

    //! Send a START packet: a file is opened, unless its path is unusable
    FW_RBT_DEFINE_RULE(FileUplinkTester, Uplink, Start);

    //! Send a DATA packet: in order, duplicated, out of order or out of bounds
    FW_RBT_DEFINE_RULE(FileUplinkTester, Uplink, Data);

    //! Send an END packet with a right or a wrong checksum
    FW_RBT_DEFINE_RULE(FileUplinkTester, Uplink, End);

    //! Send a CANCEL packet
    FW_RBT_DEFINE_RULE(FileUplinkTester, Uplink, Cancel);

    //! Send a buffer too short to hold a packet type
    FW_RBT_DEFINE_RULE(FileUplinkTester, Uplink, ShortBuffer);

    //! Send a packet that is not a file packet
    FW_RBT_DEFINE_RULE(FileUplinkTester, Uplink, WrongType);

    //! Send a file packet that cannot be decoded
    FW_RBT_DEFINE_RULE(FileUplinkTester, Uplink, Undecodable);

    //! Ping the component
    FW_RBT_DEFINE_RULE(FileUplinkTester, Uplink, Ping);

  public:
    //! Apply the Uplink rules in a random order
    void runRandomRules(U32 steps);

  private:
    // ----------------------------------------------------------------------
    // Rules helpers and shadow model. The rules check only what leaves the
    // component: events, telemetry, returned buffers and the files written.
    // ----------------------------------------------------------------------

    //! Restrict the component to a directory of this process
    void rulesSetUp();

    //! Remove what the rules left in the file system
    void rulesTearDown();

    //! Start a frame holding a packet type, and return the space for the rest
    Fw::Buffer rulesStartFrame(FwPacketDescriptorType descriptor);

    //! Send the first bytes of the frame and run the component task once
    void rulesSendFrame(U32 size);

    //! Send a file packet in a frame
    template <typename Packet>
    void rulesSendPacket(const Packet& packet);

    //! Model a warning. Return whether its event is emitted.
    bool rulesWarn(U32* throttleCount = nullptr, U32 throttle = 0);

    //! Model the receipt of a sequence index in DATA mode
    void rulesCheckSequenceIndex(U32 seqIndex);

    //! Model the receipt of a packet that START mode does not accept
    void rulesInvalidInStartMode(Fw::FilePacket::Type type);

    //! Model the return to START mode
    void rulesGoToStartMode();

    //! Check the totals that every rule leaves behind
    void rulesCheckTotals();

    //! Pick the sequence index of the next packet: usually the expected one
    U32 rulesPickSequenceIndex() const;

  private:
    U8 m_rulesFrame[512];          //!< The frame being sent
    std::string m_rulesDirectory;  //!< The directory that the uplinked files go to; empty unless the rules ran

    // Model
    bool m_rulesDataMode = false;                            //!< Whether a file is being received
    U32 m_rulesLastSequenceIndex = 0;                        //!< Sequence index of the last packet
    bool m_rulesLastWriteOk = false;                         //!< Whether the last data packet was written
    std::string m_rulesName;                                 //!< Path of the file being received
    U32 m_rulesFileSize = 0;                                 //!< Announced size of the file being received
    std::vector<bool> m_rulesReceived;                       //!< Whether each byte of the file was received
    CFDP::Checksum m_rulesChecksum;                          //!< Checksum of the data written so far
    std::map<std::string, std::vector<U8>> m_rulesContents;  //!< Contents of each file written
    U32 m_rulesPackets = 0;                                  //!< File packets received
    U32 m_rulesWarnings = 0;                                 //!< Warnings raised
    U32 m_rulesFilesReceived = 0;                            //!< Files received
    U32 m_rulesFilesFailed = 0;                              //!< Files that were rejected at END
    U32 m_rulesInvalidModeCount = 0;                         //!< Throttle count of InvalidReceiveMode
    U32 m_rulesOutOfBoundsCount = 0;                         //!< Throttle count of PacketOutOfBounds
    U32 m_rulesOutOfOrderCount = 0;                          //!< Throttle count of PacketOutOfOrder
    U32 m_rulesDuplicateCount = 0;                           //!< Throttle count of PacketDuplicate
    U32 m_rulesEvents = 0;                                   //!< Events expected from the current rule
    U32 m_rulesWarningsBefore = 0;                           //!< Warnings before the current rule
};

}  // namespace Svc

#endif
