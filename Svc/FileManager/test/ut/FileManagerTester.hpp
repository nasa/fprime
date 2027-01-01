// ======================================================================
// \title  FileManager/test/ut/Tester.hpp
// \author bocchino
// \brief  hpp file for FileManager test harness implementation class
//
// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#ifndef TESTER_HPP
#define TESTER_HPP

#include <map>
#include <set>
#include <string>
#include "FileManagerGTestBase.hpp"
#include "Svc/FileManager/FileManager.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

namespace Svc {

class FileManagerTester : public FileManagerGTestBase {
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

  public:
    // Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;

    // Queue depth supplied to the component instance under test
    static const FwSizeType TEST_INSTANCE_QUEUE_DEPTH = 10;
    //! Construct object FileManagerTester
    //!
    FileManagerTester();

    //! Destroy object FileManagerTester
    //!
    ~FileManagerTester();

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    //! Create directory (succeed)
    //!
    void createDirectorySucceed();

    //! Create directory (fail)
    //!
    void createDirectoryFail();

    //! Move file (succeed)
    //!
    void moveFileSucceed();

    //! Move file (fail)
    //!
    void moveFileFail();

    //! Remove directory (succeed)
    //!
    void removeDirectorySucceed();

    //! Remove directory (fail)
    //!
    void removeDirectoryFail();

    //! Remove file (succeed)
    //!
    void removeFileSucceed();

    //! Remove file (fail)
    //!
    void removeFileFail();

    //! Append file (succeed, append to new file)
    //!
    void appendFileSucceed_newFile();

    //! Append file (succeed, append to existing file)
    //!
    void appendFileSucceed_existingFile();

    //! Append file (fail)
    //!
    void appendFileFail();

    //! File size (succeed)
    //!
    void fileSizeSucceed();

    //! File size (fail)
    //!
    void fileSizeFail();

    //! Calculate CRC (succeed)
    //!
    void calculateCrcSucceed();

    //! List directory (succeed)
    //!
    void listDirectorySucceed();

    //! List directory (fail)
    //!
    void listDirectoryFail();

    //! List directory with subdirectories (enhanced listing)
    //!
    void listDirectoryWithSubdirs();

    //! An entry whose canonical path has FileNameStringSize characters is listed with its size,
    //! a longer one is reported with FileNameFormatError, and the listing continues
    void listDirectoryLongEntryPath();

    //! Entry types and sizes come from the canonical directory when the commanded path
    //! has a symlink followed by ".."
    void listDirectorySymlinkDotDot();

    //! Generate a data product from a file and check the emitted chunks
    void generateDpSucceed();

    //! Generate a data product from a file that does not exist
    void generateDpFileNotFound();

    //! Generate a data product from an empty file
    void generateDpEmptyFile();

    //! Generate a data product with a chunk size larger than the read buffer
    void generateDpChunkSizeClamped();

    //! Generate a data product from part of a file using begin and end offsets
    void generateDpPartialRange();

    //! Reject a data product request with an invalid offset range
    void generateDpInvalidRange();

    //! A chunk size of GENERATE_DP_MAX_CHUNK_SIZE is used as given and one past it is clamped
    void generateDpChunkSizeLimits();

    //! A begin offset equal to the end offset is rejected and one byte below it is accepted
    void generateDpBeginAtEnd();

    //! Each schedIn call emits exactly CHUNKS_PER_RATE_TICK chunks
    void generateDpChunksPerTick();

    //! Each schedIn call lists exactly FILES_PER_RATE_TICK directory entries
    void listDirectoryFilesPerTick();

    //! Report a data product container allocation failure without failing the command
    void generateDpBufferFailure();

    //! Reject a data product request that arrives while another is in progress
    void generateDpWhileBusy();

    //! Emit all chunks in the command handler instead of pacing them
    void generateDpImmediateMode();

    //! Use a container priority supplied by the command
    void generateDpCustomPriority();

    //! Report a serialization failure without failing the command
    void generateDpSerializationFailure();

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

    //! Perform a system call and assert success
    //!
    static void system(const char* const cmd);

    //! Write a string to a file with Os::File, creating or truncating it
    static void writeFile(const char* const fileName, const char* const content);

    //! Create a directory
    void createDirectory(const char* const dirName);

    //! Move a file
    void moveFile(const char* const sourceFileName, const char* const destFileName);

    //! Remove a directory
    void removeDirectory(const char* const dirName);

    //! Remove a file
    void removeFile(const char* const fileName, bool ignoreErrors);

    //! Append 2 files together
    void appendFile(const char* const source, const char* const target);

    //! List the contents of a directory
    void listDirectory(const char* const dirName);

    //! Simulate rate group execution for asynchronous directory listing
    //! This method simulates Rate Group 2 (0.5Hz) execution by repeatedly
    //! calling the schedule handler until the directory listing completes.
    //! Each cycle processes one directory entry to test the bounded execution.
    void runRateGroupCycles(const U32 cycles);

    //! Assert successful command execution
    void assertSuccess(const FwOpcodeType opcode,
                       const U32 eventSize = 2  // Starting event + Error or Success msg
    ) const;

    //! Assert file content matches the expected string (up to the given size)
    void assertFileContent(const char* const fileName, const char* const expectedString, const U32 length) const;

    //! Assert failed command execution
    void assertFailure(const FwOpcodeType opcode) const;

    //! Assert that the last command was rejected by the sandbox: PathOutsideSandbox event,
    //! VALIDATION_ERROR response, error counted, and no other events
    void assertSandboxRejection(const FwOpcodeType opcode, const char* const path);

  public:
    // ----------------------------------------------------------------------
    // Sandbox tests
    // ----------------------------------------------------------------------

    //! Escaping and absolute-outside paths are rejected by every command; contained paths work
    void sandboxRejectsOutsidePaths();

    //! An unconfigured FileManager rejects every command (fail-closed)
    void sandboxFailClosed();

    //! A path resolving to MAX_PATH_LENGTH - 1 characters is accepted; one more is rejected
    void sandboxPathLengthLimits();

    //! A sandbox directory of MAX_PATH_LENGTH - 2 characters is accepted; one more asserts
    void sandboxDirLengthLimits();

    //! Relative paths and internal '..' segments resolve before containment is checked
    void sandboxResolvesPaths();

    //! configure("/") — the subtopology default — preserves the historical unrestricted
    //! behavior: absolute paths anywhere on the filesystem are accepted
    void sandboxOpenRootIsUnrestricted();

    // ----------------------------------------------------------------------
    // Data product test support
    // ----------------------------------------------------------------------

    //! Handler for the data product get port; hands out the local buffer
    Fw::Success::T productGet_handler(FwDpIdType id,      //!< The container ID
                                      FwSizeType size,    //!< The requested size
                                      Fw::Buffer& buffer  //!< The buffer (output)
                                      ) override;

    //! Handler for the data product send port; records the sent container
    void productSend_handler(FwDpIdType id,            //!< The container ID
                             const Fw::Buffer& buffer  //!< The buffer
                             ) override;

    //! Reset the data product bookkeeping between tests
    void resetDpState();

    //! Data size of a container holding one chunk: the header record, then the data record
    static FwSizeType chunkPayloadSize(const Fw::StringBase& fileName,  //!< The source file name
                                       FwSizeType chunkBytes            //!< The number of file bytes in the chunk
    );

    //! Backing store for the data product container handed to the component
    //! Sized to hold a chunk of GENERATE_DP_MAX_CHUNK_SIZE bytes with its records and header
    U8 m_dpContainerData[FileManagerConfig::GENERATE_DP_MAX_CHUNK_SIZE + FW_COM_BUFFER_MAX_SIZE] = {};

    //! Buffer wrapping m_dpContainerData
    Fw::Buffer m_dpContainerBuffer;

    //! Number of containers sent by the component
    U32 m_dpSendCount = 0;

    //! Total number of data bytes observed across sent containers
    FwSizeType m_dpBytesSent = 0;

    //! Whether the get port should fail, for testing the failure path
    bool m_dpGetShouldFail = false;

    //! Whether the get port should hand out a buffer too small for a chunk
    bool m_dpGetUndersizedBuffer = false;

    //! Priority carried by the most recently sent container
    FwDpPriorityType m_dpLastPriority = 0;

    //! Total data-product payload bytes observed across all sent containers,
    //! i.e. the sum of each container's data size (header + data records)
    FwSizeType m_dpPayloadBytes = 0;

    //! Smallest container data size seen, used to confirm every chunk carried
    //! a real (non-empty) header-plus-data payload
    FwSizeType m_dpMinPayloadBytes = 0;

    //! Last file byte carried by the most recently sent container
    U8 m_dpLastDataByte = 0;

    //! Handler for from_pingOut
    //!
    void from_pingOut_handler(const FwIndexType portNum, /*!< The port number*/
                              U32 key                    /*!< Value to return to pinger*/
                              ) override;

  private:
    // ----------------------------------------------------------------------
    // Variables
    // ----------------------------------------------------------------------

    //! The component under test
    //!
    FileManager component;

  public:
    // ----------------------------------------------------------------------
    // Rules (group: Files)
    // ----------------------------------------------------------------------

    //! Write a file, without the component
    FW_RBT_DEFINE_RULE(FileManagerTester, Files, WriteFile);

    //! Command the creation of a directory
    FW_RBT_DEFINE_RULE(FileManagerTester, Files, CreateDirectory);

    //! Command the removal of a directory
    FW_RBT_DEFINE_RULE(FileManagerTester, Files, RemoveDirectory);

    //! Command the removal of a file, with errors ignored or not
    FW_RBT_DEFINE_RULE(FileManagerTester, Files, RemoveFile);

    //! Command the move of a file
    FW_RBT_DEFINE_RULE(FileManagerTester, Files, MoveFile);

    //! Command the append of a file to another
    FW_RBT_DEFINE_RULE(FileManagerTester, Files, AppendFile);

    //! Command the report of the size of a file
    FW_RBT_DEFINE_RULE(FileManagerTester, Files, FileSize);

    //! Command the computation of the CRC of a file
    FW_RBT_DEFINE_RULE(FileManagerTester, Files, CalculateCrc);

    //! Command the listing of a directory
    FW_RBT_DEFINE_RULE(FileManagerTester, Files, ListDirectory);

    //! Command the generation of data products from a file
    FW_RBT_DEFINE_RULE(FileManagerTester, Files, GenerateDp);

    //! Shorten the file whose data products are generated, so that it cannot be read
    FW_RBT_DEFINE_RULE(FileManagerTester, Files, TruncateDpFile);

    //! Send a command with a path that the component may not use
    FW_RBT_DEFINE_RULE(FileManagerTester, Files, OutsideSandbox);

    //! Run a cycle: one entry of the listing, one data product
    FW_RBT_DEFINE_RULE(FileManagerTester, Files, Sched);

    //! Run a cycle while the queue is full: the cycle is lost, and the next ones are not
    FW_RBT_DEFINE_RULE(FileManagerTester, Files, SchedQueueFull);

    //! Ping the component
    FW_RBT_DEFINE_RULE(FileManagerTester, Files, Ping);

  public:
    //! Apply the Files rules in a random order
    void runRandomRules(U32 steps);

  private:
    // ----------------------------------------------------------------------
    // Rules helpers and shadow model. The rules check only what leaves the
    // component: events, telemetry, command responses, data products, files.
    // ----------------------------------------------------------------------

    //! Run the component task once
    void rulesDispatch();

    //! Forget what the component sent so far
    void rulesClear();

    std::string rulesPath(const std::string& name) const;
    std::string rulesFileName(U32 index) const;
    std::string rulesDirName(U32 index) const;
    std::string rulesFilePath(U32 index) const;
    std::string rulesDirPath(U32 index) const;

    //! Whether a file exists, in the model
    bool rulesHasFile(U32 index) const;

    //! Whether the files and directories may change: not during a listing or a generation
    bool rulesQuiet() const;

    //! Write a file of a given size
    void rulesWriteFile(U32 index, U32 size);

    //! Check the size of a file on disk against the model
    void rulesCheckFileOnDisk(U32 index);

    //! Check the telemetry and the response that end a file system command
    void rulesCheckOutcome(FwOpcodeType opcode, U32 cmdSeq, bool success);

    //! Check the end of a data product generation
    void rulesCheckDpDone();

    //! Check the cycle of a paced generation: one data product, or the failure to read
    void rulesCheckDpCycle();

    //! Check the cycle of a listing: one entry, or the end.
    //! The order of the entries is up to the file system.
    void rulesCheckListCycle();

  private:
    //! Restrict the component to a directory of this process, with the entries that the listings need
    void rulesSetUp();

    //! Remove what the rules left in the file system
    void rulesTearDown();

    bool m_rulesActive = false;   //!< Whether the rules drive the component
    std::string m_rulesRoot;      //!< The directory that the component may use
    std::string m_rulesLinkName;  //!< The name of the link to nothing
    std::string m_rulesLongName;  //!< The name too long to be joined

    U8 m_rulesProductData[2048] = {};  //!< The storage of a data product
    U32 m_rulesProductsSent = 0;       //!< The data products since the last clear

    // Model
    std::map<U32, U32> m_rulesFiles;             //!< The files and their sizes
    std::set<U32> m_rulesDirs;                   //!< The directories
    U32 m_rulesCommandsExecuted = 0;             //!< Telemetry: commands executed
    U32 m_rulesErrors = 0;                       //!< Telemetry: errors
    bool m_rulesListing = false;                 //!< Whether a listing is under way
    U32 m_rulesListCmdSeq = 0;                   //!< The sequence number of its command
    std::set<std::string> m_rulesListRemaining;  //!< The entries not listed yet
    U32 m_rulesListTotal = 0;                    //!< The entries listed
    bool m_rulesDpActive = false;                //!< Whether a paced generation is under way
    bool m_rulesDpTruncated = false;             //!< Whether its file was shortened
    U32 m_rulesDpCmdSeq = 0;                     //!< The sequence number of its command
    U32 m_rulesDpFile = 0;                       //!< Its file
    U64 m_rulesDpOffset = 0;                     //!< The next byte to package
    U64 m_rulesDpEnd = 0;                        //!< The byte after the last one to package
    U32 m_rulesDpChunkSize = 0;                  //!< The bytes in a data product
    U32 m_rulesDpChunks = 0;                     //!< The data products sent
};

}  // end namespace Svc

#endif
