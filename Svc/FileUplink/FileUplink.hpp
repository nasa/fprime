// ======================================================================
// \title  FileUplink.hpp
// \author bocchino
// \brief  hpp file for FileUplink component implementation class
//
// \copyright
// Copyright 2009-2016, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#ifndef Svc_FileUplink_HPP
#define Svc_FileUplink_HPP

#include <Fw/FilePacket/FilePacket.hpp>
#include <Os/File.hpp>
#include <Os/SandboxedFile.hpp>
#include <Svc/FileUplink/FileUplinkComponentAc.hpp>

namespace Svc {

class FileUplink final : public FileUplinkComponentBase {
    friend class FileUplinkTester;

  private:
    // ----------------------------------------------------------------------
    // Types
    // ----------------------------------------------------------------------

    //! The ReceiveMode type
    typedef enum { START, DATA } ReceiveMode;

    //! An object representing an incoming file
    class File {
        friend class FileUplinkTester;

      public:
        //! The file size
        // NOLINTNEXTLINE(fprime-public-data-member): File is a plain data struct with no invariant
        U32 size;

        //! The file name
        // NOLINTNEXTLINE(fprime-public-data-member): File is a plain data struct with no invariant
        Fw::LogStringArg name;

        //! The underlying OS file (sandboxed to restrict write locations)
        // NOLINTNEXTLINE(fprime-public-data-member): File is a plain data struct with no invariant
        Os::SandboxedFile osFile;

      private:
        //! A range of received bytes: start is included, end is not
        struct Range {
            U32 start;
            U32 end;
        };

        //! The maximum number of separate ranges tracked for one file
        static constexpr U32 MAX_RANGES = 32;

        //! The checksum for the file
        ::CFDP::Checksum m_checksum;

        //! The ranges of bytes received, in increasing order, with a gap between neighbors
        Range m_ranges[MAX_RANGES] = {};

        //! The number of ranges in use
        U32 m_rangeCount = 0;

        //! Add a range of bytes to the ranges received
        void recordRange(const U32 start, const U32 end);

      public:
        //! Open the OS file for writing and initialize the checksum and the ranges received
        Os::File::Status open(const Fw::FilePacket::StartPacket& startPacket);

        //! Write bytes into the OS file and update the checksum
        //! \return OP_OK on success, NO_SPACE on a short write, or the OS status on failure
        Os::File::Status write(const U8* const data, const U32 byteOffset, const U32 length);

        //! Get the checksum
        void getChecksum(::CFDP::Checksum& checksum) { checksum = this->m_checksum; }

        //! Get the number of distinct bytes of the file received
        U32 getBytesReceived() const;
    };

    //! Object to record files received
    class FilesReceived {
        friend class FileUplinkTester;

      public:
        //! Construct a FilesReceived object
        FilesReceived(FileUplink* const fileUplink) : m_received_files_counter(0), m_fileUplink(fileUplink) {}

      public:
        //! Record a received file
        void fileReceived() {
            ++this->m_received_files_counter;
            this->m_fileUplink->tlmWrite_FilesReceived(m_received_files_counter);
        }

      private:
        //! The total number of files received
        U32 m_received_files_counter;

        //! The enclosing FileUplink object
        FileUplink* const m_fileUplink;
    };

    //! Object to record files rejected at END
    class FilesReceivedFailed {
        friend class FileUplinkTester;

      public:
        //! Construct a FilesReceivedFailed object
        FilesReceivedFailed(FileUplink* const fileUplink) : m_failed_files_counter(0), m_fileUplink(fileUplink) {}

      public:
        //! Record a file rejected at END
        void fileReceivedFailed() {
            ++this->m_failed_files_counter;
            this->m_fileUplink->tlmWrite_FilesReceivedFailed(m_failed_files_counter);
        }

      private:
        //! The total number of files rejected at END
        U32 m_failed_files_counter;

        //! The enclosing FileUplink object
        FileUplink* const m_fileUplink;
    };

    //! Object to record packets received
    class PacketsReceived {
        friend class FileUplinkTester;

      public:
        //! Construct a PacketsReceived object
        PacketsReceived(FileUplink* const fileUplink) : m_received_packet_count(0), m_fileUplink(fileUplink) {}

      public:
        //! Record a packet received
        void packetReceived() {
            ++this->m_received_packet_count;
            this->m_fileUplink->tlmWrite_PacketsReceived(m_received_packet_count);
        }

      private:
        //! The total number of received packets
        U32 m_received_packet_count;

        //! The enclosing FileUplink object
        FileUplink* const m_fileUplink;
    };

    //! Object to record warnings
    class Warnings {
        friend class FileUplinkTester;

      public:
        //! Construct a Warnings object
        Warnings(FileUplink* const fileUplink) : m_warning_count(0), m_fileUplink(fileUplink) {}

      public:
        //! Record an Invalid Receive Mode warning
        void invalidReceiveMode(const Fw::FilePacket::Type packetType);

        //! Record a File Open warning
        void fileOpen(Fw::LogStringArg& fileName);

        //! Record a Packet Out of Bounds warning
        void packetOutOfBounds(const U32 sequenceIndex, Fw::LogStringArg& fileName);

        //! Record a Packet Out of Order warning
        void packetOutOfOrder(const U32 sequenceIndex, const U32 lastSequenceIndex);

        //! Record a Duplicate Packet warning
        void packetDuplicate(const U32 sequenceIndex);

        //! Record a File Write warning
        void fileWrite(Fw::LogStringArg& fileName);

        //! Record a Bad Checksum warning
        void badChecksum(const U32 computed, const U32 read);

        //! Record a File Incomplete warning
        void fileIncomplete(const U32 received, const U32 expected);

      private:
        //! Record a warning
        void warning() {
            ++this->m_warning_count;
            this->m_fileUplink->tlmWrite_Warnings(m_warning_count);
        }

      private:
        //! The total number of warnings
        U32 m_warning_count;

        //! The enclosing FileUplink object
        FileUplink* const m_fileUplink;
    };

  public:
    // ----------------------------------------------------------------------
    // Construction, initialization, and destruction
    // ----------------------------------------------------------------------

    //! Construct object FileUplink
    //!
    FileUplink(const char* const name  //!< The component name
    );

    //! Destroy object FileUplink
    //!
    ~FileUplink();

    //! Configure the allowed uplink directory
    //!
    //! Restricts all file writes to the given directory.
    //! Fail-closed: until called, every write is rejected. Configure `/` to allow any writable path.
    //! Must be called before any files are received.
    //! The directory must be an absolute path ending with `/`.
    //!
    //! \param directory: absolute path of the allowed uplink directory (must end with `/`)
    //!
    void configure(const char* directory);

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for user-defined typed input ports
    // ----------------------------------------------------------------------

    //! Handler implementation for bufferSendIn
    //!
    void bufferSendIn_handler(const FwIndexType portNum,  //!< The port number
                              Fw::Buffer& buffer          //!< Buffer wrapping data
    );

    //! Handler implementation for pingIn
    //!
    void pingIn_handler(const FwIndexType portNum, /*!< The port number*/
                        U32 key                    /*!< Value to return to pinger*/
    );

  private:
    // ----------------------------------------------------------------------
    // Private helper functions
    // ----------------------------------------------------------------------

    //! Handle a start packet
    void handleStartPacket(const Fw::FilePacket::StartPacket& startPacket);

    //! Handle a data packet
    void handleDataPacket(const Fw::FilePacket::DataPacket& dataPacket);

    //! Handle an end packet
    void handleEndPacket(const Fw::FilePacket::EndPacket& endPacket);

    //! Handle a cancel packet
    void handleCancelPacket();

    //! Check sequence index
    void checkSequenceIndex(const U32 sequenceIndex);

    //! Check if a received packet is a duplicate
    bool checkDuplicatedPacket(const U32 sequenceIndex);

    //! Compare checksums; returns true if the computed checksum matches the value in the END packet
    bool compareChecksums(const Fw::FilePacket::EndPacket& endPacket);

    //! Check that every byte of the file was received
    bool checkComplete();

    //! Go to START mode
    void goToStartMode();

    //! Go to DATA mode
    void goToDataMode();

  private:
    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    //! The receive mode
    ReceiveMode m_receiveMode;

    //! The sequence index of the last packet received
    U32 m_lastSequenceIndex;

    //! The write status of the last packet received
    Os::File::Status m_lastPacketWriteStatus;

    //! The file being assembled
    File m_file;

    //! The total number of files received
    FilesReceived m_filesReceived;

    //! The total number of files rejected at END
    FilesReceivedFailed m_filesReceivedFailed;

    //! The total number of packets received
    PacketsReceived m_packetsReceived;

    //! The total number of warnings
    Warnings m_warnings;
};

}  // namespace Svc

#endif
