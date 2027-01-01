// ======================================================================
// \title  FileDownlink/test/ut/Tester.hpp
// \author bocchino
// \brief  hpp file for FileDownlink test harness implementation class
//
// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
// ======================================================================

#ifndef TESTER_HPP
#define TESTER_HPP

#include <CFDP/Checksum/Checksum.hpp>
#include <Fw/Test/UnitTest.hpp>
#include <Fw/Types/Assert.hpp>
#include <Svc/FileDownlink/FileDownlink.hpp>
#include <deque>
#include <string>
#include <vector>
#include "FileDownlinkGTestBase.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

#define MAX_HISTORY_SIZE 10
#define FILE_BUFFER_CAPACITY 100

namespace Svc {

class FileDownlinkTester : public FileDownlinkGTestBase {
  private:
    // ----------------------------------------------------------------------
    // Types
    // ----------------------------------------------------------------------

    // A buffer for assembling files
    class FileBuffer {
      public:
        //! Construct a FileBuffer from raw data
        FileBuffer(const U8* const data, const size_t size);

        //! Construct a FileBuffer from a history of data packets
        FileBuffer(const History<Fw::FilePacket::DataPacket>& dataPackets);

      public:
        //! Write the buffer to file
        void write(const char* const fileName);

        //! Get the checksum for the file
        void getChecksum(CFDP::Checksum& checksum);

      public:
        //! Compare two file buffers
        static bool compare(const FileBuffer& fb1, const FileBuffer& fb2);

      private:
        //! Push data onto the buffer
        void push(const U8* const data, const size_t size);

      private:
        //! The data
        U8 m_data[FILE_BUFFER_CAPACITY];

        //! The index into the buffer
        size_t m_index;
    };

    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

  public:
    //! Construct object FileDownlinkTester
    //!
    FileDownlinkTester(U32 packetSize = FILEDOWNLINK_INTERNAL_BUFFER_SIZE  //!< The downlink packet size
    );

    //! Destroy object FileDownlinkTester
    //!
    ~FileDownlinkTester();

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    //! Create a file F
    //! Downlink F
    //! Verify that the downlinked file matches F
    //!
    void downlink();

    //! Cause a file open error
    //!
    void fileOpenError();

    //! Start and then cancel a downlink
    //!
    void cancelDownlink();

    //! Send a cancel command in idle mode
    //!
    void cancelInIdleMode();

    //! Create a file F
    //! Downlink partial F
    //! Verify that the downlinked file matches F
    //!
    void downlinkPartial();

    //! Downlink a partial file whose startOffset + length overflows U32
    void downlinkPartialOffsetLengthOverflow();

    //! sendDataPacket rejects a byteOffset at or past m_endOffset
    void sendDataPacketRejectsExhaustedRange();

    //! sendFilePort
    //! Test downlinking a file via a port
    //!
    void sendFilePort();

    //! Reject a source path outside the configured read sandbox
    void sourceOutOfSandbox();

    //! Send a file that has no bytes
    void zeroSizeFile();

    //! Downlink a file with a configured packet size
    //! Verify that no packet exceeds that size and that the downlinked file matches
    void downlinkConfiguredPacketSize(U32 packetSize  //!< The packet size the tester was constructed with
    );

    //! Refuse a file whose start packet does not fit in the configured packet size
    void startPacketTooLarge();

    //! Size in bytes of the downlink packet holding the start packet of a file, descriptor included
    static U32 startPacketSize(const char* const sourceFileName,  //!< The source file name
                               const char* const destFileName     //!< The destination file name
    );

    //! Refuse a start packet one byte larger than the configured packet size, then send one that
    //! fits it exactly
    void startPacketBoundary(U32 packetSize  //!< The packet size the tester was constructed with
    );

  private:
    // ----------------------------------------------------------------------
    // Handlers for from ports
    // ----------------------------------------------------------------------

    //! Handler for from_bufferSendOut
    //!
    void from_bufferSendOut_handler(const FwIndexType portNum,  //!< The port number
                                    Fw::Buffer& buffer);

    //! Handler for from_bufferSendOut
    //!
    void from_pingOut_handler(const FwIndexType portNum, U32 key);

    //! Handler for from_FileComplete
    //!
    void from_FileComplete_handler(const FwIndexType portNum, const Svc::SendFileResponse& resp);

  private:
    // ----------------------------------------------------------------------
    // Private instance methods
    // ----------------------------------------------------------------------

    //! Connect ports
    //!
    void connectPorts();

    //! Initialize components
    //!
    void initComponents();

    //! Command the FileDownlink component to send a file
    //! Assert a command response
    //!
    void sendFile(const char* const sourceFileName,  //!< The source file name
                  const char* const destFileName,    //!< The destination file name
                  const Fw::CmdResponse response     //!< The expected command response
    );

    //! Command the FileDownlink component to send a file
    //! Assert a command response
    //!
    void sendFilePartial(const char* const sourceFileName,  //!< The source file name
                         const char* const destFileName,    //!< The destination file name
                         const Fw::CmdResponse response,    //!< The expected command response
                         U32 startIndex,                    //!< The starting index
                         U32 length                         //!< The amount of bytes to downlink
    );

    //! Command the FileDownlink component to cancel a file downlink
    //! Assert a command response
    //!
    void cancel(const Fw::CmdResponse response  //!< The expected command response
    );

    //! Remove a file
    //!
    void removeFile(const char* const name  //!< The file name
    );

    // ----------------------------------------------------------------------
    // Private static methods
    // ----------------------------------------------------------------------

    //! Validate a packet history and accumulate the data packets
    //!
    static void validatePacketHistory(const History<FromPortEntry_bufferSendOut>& historyIn,  //!< The incoming history
                                      History<Fw::FilePacket::DataPacket>& historyOut,        //!< The outgoing history
                                      const Fw::FilePacket::Type endPacketType,  //!< The expected ending packet type
                                      const size_t numPackets,                   //!< The expected number of packets
                                      const CFDP::Checksum& checksum,            //!< The expected checksum,
                                      U32 startOffset                            //!< Starting byte offset
    );

    //! Validate a file packet buffer and convert it to a file packet
    //!
    static void validateFilePacket(const Fw::Buffer& buffer,   //!< The buffer
                                   Fw::FilePacket& filePacket  //!< The buffer as a FilePacket
    );

    //! Validate a start packet buffer
    //!
    static void validateStartPacket(const Fw::Buffer& buffer  //!< The buffer
    );

    //! Validate a data packet buffer, convert it to a data packet,
    //! and update the byte offset
    //!
    static void validateDataPacket(const Fw::Buffer& buffer,                //!< The buffer
                                   Fw::FilePacket::DataPacket& dataPacket,  //!< The buffer as a data packet
                                   const U32 sequenceIndex,                 //!< The expected sequence index
                                   U32& byteOffset                          //!< The expected byte offset
    );

    //! Validate an end data packet buffer
    //!
    static void validateEndPacket(const Fw::Buffer& buffer,       //!< The buffer
                                  const U32 sequenceIndex,        //!< The expected sequence index
                                  const CFDP::Checksum& checksum  //!< The expected checksum
    );

    //! Validate a cancel packet buffer
    //!
    static void validateCancelPacket(const Fw::Buffer& buffer,  //!< The buffer
                                     const U32 sequenceIndex    //!< The expected sequence index
    );

  private:
    // ----------------------------------------------------------------------
    // Variables
    // ----------------------------------------------------------------------

    //! The component under test
    //!
    FileDownlink component;

    // Allocated buffers storage
    U8* buffers[1000];

    //! Buffers index
    //!
    U32 buffers_index;

    //! The current sequence index
    //!
    U32 sequenceIndex;

  public:
    // ----------------------------------------------------------------------
    // Rules (group: Downlink)
    // ----------------------------------------------------------------------

    //! Command the downlink of a whole file
    FW_RBT_DEFINE_RULE(FileDownlinkTester, Downlink, SendFileCommand);

    //! Command the downlink of a part of a file
    FW_RBT_DEFINE_RULE(FileDownlinkTester, Downlink, SendPartialCommand);

    //! Ask for a downlink through the port; the names may be too long
    FW_RBT_DEFINE_RULE(FileDownlinkTester, Downlink, SendFilePort);

    //! Run a cycle: start the next file, or count the cooldown down
    FW_RBT_DEFINE_RULE(FileDownlinkTester, Downlink, Run);

    //! Return the buffer of the last packet: the next packet goes out, or the file is done
    FW_RBT_DEFINE_RULE(FileDownlinkTester, Downlink, ReturnBuffer);

    //! Return a buffer that is not the one of the last packet
    FW_RBT_DEFINE_RULE(FileDownlinkTester, Downlink, ReturnStaleBuffer);

    //! Command the cancellation of the downlink
    FW_RBT_DEFINE_RULE(FileDownlinkTester, Downlink, Cancel);

    //! Shorten the file whose downlink is under way, so that it cannot be read
    FW_RBT_DEFINE_RULE(FileDownlinkTester, Downlink, TruncateFile);

    //! Ping the component
    FW_RBT_DEFINE_RULE(FileDownlinkTester, Downlink, Ping);

  public:
    //! Apply the Downlink rules in a random order
    void runRandomRules(U32 steps);

  private:
    // ----------------------------------------------------------------------
    // Rules helpers and shadow model. The rules check only what leaves the
    // component: packets, events, telemetry, command responses, port calls.
    // ----------------------------------------------------------------------

    //! The files that the rules ask for
    enum RulesFileKind {
        FILE_SMALL,    //!< Fits in one packet
        FILE_EXACT,    //!< Fills one packet exactly
        FILE_LARGE,    //!< Takes several packets
        FILE_EMPTY,    //!< Has no data
        FILE_MISSING,  //!< Does not exist
        FILE_OUTSIDE,  //!< Is outside of the directory that the component may read
        RULES_NUM_FILES
    };

    enum class RulesMode { IDLE, WAIT, CANCEL, COOLDOWN };
    enum class RulesStep { START, DATA, END, CANCEL };

    //! A request for a downlink
    struct RulesRequest {
        bool isCommand;       //!< By command, or by port
        FwOpcodeType opcode;  //!< The opcode of the command
        U32 cmdSeq;           //!< The sequence number of the command
        U32 context;          //!< The context returned to the caller of the port
        U32 file;             //!< The file asked for
        std::string dest;     //!< The destination name
        U32 offset;           //!< The first byte to send
        U32 length;           //!< The number of bytes to send: 0 for all
    };

    //! Create the files that the rules ask for, and keep the packets instead of returning their buffers
    void rulesSetUp();

    //! Remove the files of the rules
    void rulesTearDown();

    //! Run the component task once
    void rulesDispatch();

    //! Forget what the component sent so far
    void rulesClear();

    //! Write a file with its contents
    void rulesWriteFile(U32 kind);

    //! Pick the file and the destination of a request
    void rulesPickRequest(RulesRequest& request);

    //! Pick the part of the file that a request asks for: within the file, at its end, or beyond
    void rulesPickPart(RulesRequest& request);

    //! Check that a command is queued, or refused when no more files can wait
    void rulesCheckCommandQueued(const RulesRequest& request);

    //! Check the report that ends the request under way.
    //! The default configuration reports success, whatever the outcome.
    void rulesCheckDone();

    //! Check that one more warning is counted
    void rulesCheckWarning();

    //! Check that one packet went out, and read it
    void rulesCheckPacket(Fw::FilePacket& packet, Fw::FilePacket::Type type, U32 sequenceIndex);

    //! The downlink under way is over: the cooldown starts
    void rulesStartCooldown();

    //! Check the start of the next file in the queue
    void rulesCheckStart();

  private:
    // The files
    std::string m_rulesDirectory;
    std::string m_rulesNames[RULES_NUM_FILES];
    std::vector<U8> m_rulesContents[RULES_NUM_FILES];

    // What the component sent
    bool m_rulesHoldBuffers = false;              //!< Whether the rules return the buffers of the packets themselves
    std::vector<std::vector<U8>> m_rulesPackets;  //!< The packets since the last clear
    Fw::Buffer m_rulesLastBuffer;                 //!< The buffer of the last packet

    // Model
    std::deque<RulesRequest> m_rulesQueue;     //!< The requests that wait
    RulesRequest m_rulesCurrent = {};          //!< The request under way
    RulesMode m_rulesMode = RulesMode::IDLE;   //!< What the component is doing
    RulesStep m_rulesStep = RulesStep::START;  //!< The last packet sent for the file under way
    U32 m_rulesSequenceIndex = 0;              //!< The sequence index of the next packet
    U32 m_rulesOffset = 0;                     //!< The next byte to send
    U32 m_rulesEnd = 0;                        //!< The byte after the last one to send
    CFDP::Checksum m_rulesChecksum;            //!< The checksum of the bytes sent
    U32 m_rulesTimer = 0;                      //!< The time spent in the cooldown
    bool m_rulesTruncated = false;             //!< Whether the file under way was shortened
    U32 m_rulesNextContext = 0;                //!< The context of the next request by port
    U32 m_rulesPacketsSent = 0;                //!< Telemetry: packets sent
    U32 m_rulesFilesSent = 0;                  //!< Telemetry: files sent
    U32 m_rulesWarnings = 0;                   //!< Telemetry: warnings
};

}  // end namespace Svc

#endif
