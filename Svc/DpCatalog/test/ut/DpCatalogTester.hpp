// ======================================================================
// \title  DpCatalogTester.hpp
// \author tcanham
// \brief  hpp file for DpCatalog component test harness implementation class
// ======================================================================

#ifndef Svc_DpCatalogTester_HPP
#define Svc_DpCatalogTester_HPP

#include <STest/Pick/Pick.hpp>
#include <limits>
#include <string>
#include <vector>
#include "Fw/Types/MallocAllocator.hpp"
#include "Svc/DpCatalog/DpCatalog.hpp"
#include "Svc/DpCatalog/DpCatalogGTestBase.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

namespace Svc {

class DpCatalogTester : public DpCatalogGTestBase {
  public:
    // ----------------------------------------------------------------------
    // Constants
    // ----------------------------------------------------------------------

    // Maximum size of histories storing events, telemetry, and port outputs
    static const U32 MAX_HISTORY_SIZE = 1000;

    // Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;

    // Queue depth supplied to the component instance under test
    static const FwSizeType TEST_INSTANCE_QUEUE_DEPTH = 10;

    // Highest priority value; with a start of 0 this requests the whole catalog
    static const FwDpPriorityType PRIORITY_MAX = std::numeric_limits<FwDpPriorityType>::max();

  public:
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

    //! Construct object DpCatalogTester
    DpCatalogTester();

    //! Destroy object DpCatalogTester
    ~DpCatalogTester();

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    //! Initialization/teardown smoke test
    void doInit();

    //! Test tree construction
    void testTree(DpCatalog::DpStateEntry* input, FwIndexType numEntries);

    struct DpSet {
        FwDpIdType id;
        FwDpPriorityType prio;
        Fw::Time time;
        FwSizeType dataSize;
        Fw::DpState state;
        const char* dir;
    };

    //! Read a set of DPs
    //! Runtime addition and stopAfter should not be used together
    void readDps(Fw::FileNameString* dpDirs,
                 FwSizeType numDirs,
                 Fw::FileNameString& stateFile,
                 const DpSet* dpSet,
                 FwSizeType numDps,
                 FwSizeType numRuntime = 0,
                 FwSizeType stopAfter = 0,
                 Fw::Wait wait = Fw::Wait::NO_WAIT);

    //! Verify transmitted state is preserved across catalog rebuilds
    void stateFileSkipsTransmitted();

    //! configure the component on one directory and build the catalog as the first command
    void configureAndBuild(Fw::FileNameString& dir, Fw::FileNameString& stateFile, U32 cmdSeq, Fw::MemAllocator& alloc);

    //! overwrite the state file with one transmitted record per (directory index, id), without checking the index
    void writeStateFileRecords(Fw::FileNameString& stateFile,
                               const FwIndexType* dirs,
                               const FwDpIdType* ids,
                               FwSizeType count);

    //! Generate some data product files
    Fw::String genDP(FwDpIdType id,
                     FwDpPriorityType prio,
                     const Fw::Time& time,
                     FwSizeType dataSize,
                     Fw::DpState dpState,
                     bool hdrHashError,
                     const char* dir);

    void delDp(FwDpIdType id, const Fw::Time& time, const char* dir);

    void makeDpDir(const char* dir);

  private:
    // ----------------------------------------------------------------------
    // Handlers for typed from ports
    // ----------------------------------------------------------------------

    //! Handler implementation for fileOut
    Svc::SendFileResponse from_fileOut_handler(
        FwIndexType portNum,                   //!< The port number
        const Fw::StringBase& sourceFileName,  //!< Path of file to downlink
        const Fw::StringBase& destFileName,    //!< Path to store downlinked file at
        U32 offset,  //!< Amount of data in bytes to downlink from file. 0 to read until end of file
        U32 length   //!< Amount of data in bytes to downlink from file. 0 to read until end of file
        ) override;

    //! Handler implementation for pingOut
    void from_pingOut_handler(FwIndexType portNum,  //!< The port number
                              U32 key               //!< Value to return to pinger
                              ) override;

    void textLogIn(FwEventIdType id,                //!< The event ID
                   const Fw::Time& timeTag,         //!< The time
                   const Fw::LogSeverity severity,  //!< The severity
                   const Fw::TextLogString& text    //!< The event string
                   ) override;

  private:
    // ----------------------------------------------------------------------
    // Helper functions
    // ----------------------------------------------------------------------

    //! Connect ports
    void connectPorts();

    //! Initialize components
    void initComponents();

  private:
    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    //! The component under test
    DpCatalog component;

    //! When true, from_fileOut_handler invokes a successful fileDone automatically
    bool m_autoFileDone = true;

    //! Context handed back by from_fileOut_handler for each send, as FileDownlink does
    U32 m_nextContext = 1;

    //! Context of the most recent send, so tests can build matching or stale fileDone responses
    U32 m_lastContext = 0;

  public:
    // ----------------------------------------------------------------------
    // Moved Tests due to private/protected access
    // ----------------------------------------------------------------------
    void test_TreeTestRandomTransmitted();
    void test_TreeTestManual1();
    void test_TreeTestManual2();
    void test_TreeTestManual3();
    void test_TreeTestManual5();
    void test_TreeTestManual1_Transmitted();
    void test_TreeTestManual_All_Transmitted();
    void test_TreeTestRandomPriority();
    void test_TreeTestRandomTime();
    void test_TreeTestRandomId();
    void test_TreeTestRandomPrioIdTime();
    void test_RandomDp();
    void test_XmitBeforeInit();
    void test_StopWarn();
    void test_CompareEntries();
    void test_PingIn();
    void test_BadFileDone();
    void test_StaleFileDoneAfterStopBuild();
    void test_StaleFileDoneAfterClear();
    void test_LateFileDoneNotAppliedToNewSend();
    void test_StopRecordsInFlightCompletion();
    void test_StartAfterStopResumesInFlight();
    void test_StopThenErrorCompletion();
    void test_ProcessFileInvalidDir();
    void test_MalformedFile();

    void test_TruncatedDpRejected();
    void test_NonCanonicalDpRejected();
    void test_BadHeaderHashRejected();
    void test_NonDpFilesDoNotConsumeSlots();
    void test_InsertIntoEmptyBuiltCatalog();
    void test_InsertDuringTransmitInPriorityOrder();
    void test_InsertWhenFull();
    void test_InsertBeforeBuild();
    void test_InsertDuplicate();
    void test_InsertPreservesTransmittedState();
    void test_InsertAlreadyTransmitted();
    void test_XmitPriorityRangeAll();
    void test_XmitPriorityRangeSubset();
    void test_XmitPriorityRangeBoundary();
    void test_XmitPriorityRangeInverted();
    void test_XmitPriorityRangeRuntimeAdd();
    void test_XmitPriorityRangeStopThenRuntimeAdd();
    void test_XmitPriorityRangeStartAfterStopAppliesRangeToNextFile();
    void test_XmitLegacyCommandSendsFullRange();

    //! SET_DP_PRIORITY to a lower number moves the product earlier in the transmit order
    void test_SetPriorityRaise();

    //! SET_DP_PRIORITY to a higher number moves the product later in the transmit order
    void test_SetPriorityLower();

    //! SET_DP_PRIORITY for a product not in the catalog is rejected with DpNotFound
    void test_SetPriorityNotFound();

    //! SET_DP_PRIORITY to the current priority is a reported no-op
    void test_SetPrioritySameNoOp();

    //! SET_DP_PRIORITY during a transmit reorders the pending products and leaves the send in flight intact
    void test_SetPriorityDuringXmit();

    //! SET_DP_PRIORITY change is kept across restart, rebuild and CLEAR_CATALOG
    void test_SetPriorityPersisted();

    //! Runtime addToCat after SET_DP_PRIORITY and after transmit keeps the state file consistent
    void test_SetPriorityRuntimeAdd();

    //! SET_DP_PRIORITY with a state file that cannot be opened for writing
    void test_SetPriorityStateFileOpenError();

    //! SET_DP_PRIORITY with full state file data
    void test_SetPriorityStateFileFull();

    //! SET_DP_PRIORITY with no state file and full state file data: a runtime addToCat is still a duplicate
    void test_SetPriorityNoStateFileTableFull();

    //! Two directories holding a file of the same name at different header priorities: both are transmitted
    //! after SET_DP_PRIORITY moves the one in flight onto the other's priority
    void test_SetPriorityNamesakeDirs();

    //! Two directories holding a file of the same name at the same header priority: both are cataloged and sent
    void test_NamesakeDirsSamePriority();

    //! loadStateFile with more products in the state file than slots: later records for slotted products still
    //! apply, the slotless transmitted product is re-added, and the read offset stays exact past the skipped record
    void test_LoadStateFileSlotExhausted();
    //! loadStateFile with records whose directory index is negative or past the configured list: each is skipped
    //! with an event at its offset, the valid record still applies, and the event throttle is reset per load
    void test_LoadStateFileDirectoryInvalid();

    //! loadStateFile with a state file one record larger than the largest one loaded: the build fails with an
    //! event and the file is left as it was; a file of exactly that size is loaded
    void test_LoadStateFileTooLarge();

    //! A completed transmission that would take the state file past the largest one loaded rewrites the file
    //! instead of appending to it, so the next build loads it
    void test_StateFileRewrittenAtLimit();

    //! After a build refused the state file, a transmission completed from the catalog built earlier neither
    //! rewrites the refused file nor appends to it, and is reported
    void test_StateFileKeptAfterRefusedLoad();

    //! After a build that could not load a state file within the limit, completions from the catalog built
    //! earlier append only up to the record limit, so the next build loads the file
    void test_StateFileBoundedAfterFailedLoad();

    //! Completions, through fileDone, whose rewrite of the state file at the record limit fails on the open
    //! and on a write: each is reported as a failed rewrite, and the next completion rewrites the file
    void test_StateFileRewriteFailsAtLimit();

    //! A completion, through fileDone, of a product with no slot in the state file data, with the state file
    //! at the record limit: the file is rewritten and the product's record is appended
    void test_StateFileNoSlotAtLimit();

    //! SET_DP_PRIORITY before configure
    void test_SetPriorityNotInit();

    //! SET_DP_PRIORITY tells apart products of one container (same ID) by their time tags
    void test_SetPrioritySameIdByTime();

    //! SET_DP_PRIORITY moves products into and out of a START_XMIT_CATALOG_WITH_PRIORITY range
    void test_SetPriorityWithXmitRange();
    //! DELETE_DP removes the file and the catalog entry; the product is no longer transmitted
    void test_DeleteDp();
    //! DELETE_DP is refused before configure and reports DpNotFound before the build and for an unknown product
    void test_DeleteDpNotFound();
    //! The product being sent cannot be deleted, before and after STOP; a pending one can
    void test_DeleteDpInFlight();
    //! Deleting a transmitted product drops its state file record, so a rebuild no longer sees it
    void test_DeleteDpStateFileReload();
    void test_DeleteDpStaleDirectory();
    void test_DeleteDpPendingWithStateFile();
    void test_DeleteDpNamesakeDirs();
    //! A file that cannot be removed leaves the catalog untouched
    void test_DeleteDpRemoveError();
    //! A state file that cannot be rewritten fails the command after the product is deleted
    void test_DeleteDpStateFileWriteError();

    //! A product transmitted in an earlier session (record loaded by the rebuild) is rescheduled, resent and skipped
    //! again
    void test_RetransmitAfterRebuild();
    //! The reset is recorded in the state file and survives rebuilds until the product is sent again
    void test_RetransmitPersistsAcrossRebuild();
    //! A product transmitted since the build is rescheduled and resent; the rebuild skips it again
    void test_RetransmitSameSession();
    //! A retransmit during a transmission is sent in priority order after the file in flight
    void test_RetransmitDuringTransmit();
    //! With remainActive set, a retransmit after the transmission finished resumes it
    void test_RetransmitRemainActiveResumes();
    //! Every rejection answers EXECUTION_ERROR with DpRetransmitError naming the reason and changes nothing
    void test_RetransmitRejected();
    //! A file that cannot be cataloged is reported FILE_ERROR and the record is left as it was
    void test_RetransmitFileError();
    //! A directory too long for the canonical file name is skipped with DpRetransmitNameError and the search goes on
    void test_RetransmitNameError();
    //! A state file that cannot be rewritten fails the command after the product is rescheduled
    void test_RetransmitNoStateFileDir();
    //! A retransmit after STOP_XMIT_CATALOG resumes the stopped transmission once the file in flight completes
    void test_RetransmitAfterStop();
    //! The product file is searched in every managed directory
    void test_RetransmitSecondDirectory();
    //! A retransmit with every state file slot in use survives a rebuild without growing the file
    void test_RetransmitFullStateFile();
    //! A product reprioritized before its downlink is rescheduled at the header priority
    void test_RetransmitHeaderPriority();
    //! Without a state file nothing is written; without a record one is added, or StateFileFull reported, and the file
    //! rewritten
    void test_RetransmitWithoutRecord();
    void test_RejectedStartKeepsWaitedResponse();
    void test_FilePathTooLong();
    void test_ClearEventThrottle();

  private:
    //! Generate one DP per priority (ids 1..numPrios) in dir, configure the component, and build the catalog
    void buildPriorityCatalog(const char* dir, const FwDpPriorityType* prios, FwSizeType numPrios);

    //! Send a waited START_XMIT_CATALOG over [startPriority, endPriority], drain the queue, and check that
    //! exactly the products with expectedPrios were sent, in order
    void xmitPriorityRange(U32 cmdSeq,
                           FwDpPriorityType startPriority,
                           FwDpPriorityType endPriority,
                           const FwDpPriorityType* expectedPrios,
                           FwSizeType numExpected);

    //! Shut the component down and remove the DPs and state file created by buildPriorityCatalog
    void cleanPriorityCatalog(const char* dir, FwSizeType numPrios);

    static const Fw::Time PRIORITY_RANGE_TIME;
    static constexpr FwSizeType PRIORITY_RANGE_DATA_SIZE = 100;  //!< data size of each priority-range test DP

    //! Allocator handed to configure() by buildPriorityCatalog; the component keeps a pointer to it until shutdown()
    Fw::MallocAllocator m_priorityRangeAlloc;

    //! Generate three DPs with priorities 10, 20, 30 in dir, configure the component, and build the catalog
    void setPriorityBuild(Fw::FileNameString& dir, Fw::FileNameString& stateFile, Fw::String (&dpFiles)[3]);

    //! Restart the component and rebuild the catalog
    void setPriorityRebuild(Fw::FileNameString& dir, Fw::FileNameString& stateFile, U32 cmdSeq);

    //! Transmit the whole catalog
    void setPriorityXmitAll(U32 cmdSeq);

    //! generate a file of the same name in two directories (header priorities prio0, prio1), configure on both,
    //! and build the catalog: both files are added
    void namesakeBuild(Fw::FileNameString (&dirs)[2],
                       FwDpPriorityType prio0,
                       FwDpPriorityType prio1,
                       Fw::String (&dpFiles)[2]);

    //! remove the namesake files
    void namesakeClean(Fw::FileNameString (&dirs)[2]);

    //! Size of a generated DP file, as reported by SendingProduct
    U32 setPriorityFileSize(const Fw::String& dpFile);

    //! Send RETRANSMIT_DP for one product and dispatch it; the command response is at index 0 of a cleared history
    void retransmit(U32 cmdSeq, FwDpIdType id, const Fw::Time& time, Fw::CmdResponse expected);

    //! Send START_XMIT_CATALOG (no wait) and drain the queue so every auto-completed send is processed
    void xmitAll(U32 cmdSeq, bool remainActive);

    //! Create dirName with one product (id, time, prio, 16 data bytes), configure with its dpState.dat state file,
    //! build the catalog (cmdSeq 10) and transmit it (cmdSeq 11); returns the product file name
    Fw::String transmitOneProduct(const char* dirName,
                                  FwDpIdType id,
                                  const Fw::Time& time,
                                  FwDpPriorityType prio,
                                  bool remainActive,
                                  Fw::FileNameString& dir,
                                  Fw::FileNameString& stateFile,
                                  Fw::MemAllocator& alloc);

    //! Size of one state file record (directory index and DpRecord)
    static constexpr FwSizeType STATE_ENTRY_SIZE = sizeof(FwIndexType) + DpRecord::SERIALIZED_SIZE;

  public:
    //! Configure the component with the two directories and the state file
    void rulesConfigure(Fw::MemAllocator& allocator);

    // ----------------------------------------------------------------------
    // Rules (group: Catalog)
    // ----------------------------------------------------------------------

    //! Write the file of a data product that has none, and sometimes tell the component
    FW_RBT_DEFINE_RULE(DpCatalogTester, Catalog, WriteProduct);

    //! Tell the component of a data product file that exists
    FW_RBT_DEFINE_RULE(DpCatalogTester, Catalog, AddToCatalog);

    //! Build the catalog
    FW_RBT_DEFINE_RULE(DpCatalogTester, Catalog, Build);

    //! Start the transmission: waiting or not, for all priorities or a range, valid or not
    FW_RBT_DEFINE_RULE(DpCatalogTester, Catalog, StartXmit);

    //! Report the end of a file transmission: good, failed, or one that is not under way
    FW_RBT_DEFINE_RULE(DpCatalogTester, Catalog, FileDone);

    //! Stop the transmission
    FW_RBT_DEFINE_RULE(DpCatalogTester, Catalog, StopXmit);

    //! Clear the catalog
    FW_RBT_DEFINE_RULE(DpCatalogTester, Catalog, Clear);

    //! Set the priority of a data product
    FW_RBT_DEFINE_RULE(DpCatalogTester, Catalog, SetPriority);

    //! Delete a data product
    FW_RBT_DEFINE_RULE(DpCatalogTester, Catalog, Delete);

    //! Ask for a data product to be transmitted again
    FW_RBT_DEFINE_RULE(DpCatalogTester, Catalog, Retransmit);

    //! Make the next request to send a file fail
    FW_RBT_DEFINE_RULE(DpCatalogTester, Catalog, RefuseNextSend);

    //! Ping the component
    FW_RBT_DEFINE_RULE(DpCatalogTester, Catalog, Ping);

  public:
    //! Apply the Catalog rules in a random order
    void runRandomRules(U32 steps);

    // ----------------------------------------------------------------------
    // Helpers, public for the tests of a single path
    // ----------------------------------------------------------------------
    //! Run the component task once
    void rulesDispatch();

    //! Make the directories of the rules, and take over the answers to the requests to send a file
    void rulesSetUp();

    //! Give the memory back and remove the directories of the rules
    void rulesTearDown();

    //! Write the file of a data product. The name is that of the product, unless another is given.
    void rulesWriteFile(U32 index,
                        U32 priority,
                        U32 dataSize,
                        bool transmitted,
                        bool corrupt,
                        const std::string& otherName = "",
                        U32 extraBytes = 0);

    //! Send a command, run it, and check its only response
    void rulesCheckBuild(Fw::CmdResponse response);

    //! Start the transmission of all priorities without waiting, and check the response
    void rulesCheckStart(Fw::CmdResponse response);

    //! Report the good end of the file transmission under way
    void rulesFinishFile();

    //! Configure the component with the older form of the call: a plain array of directories
    void rulesConfigureWithPlainArray(Fw::MemAllocator& allocator);

    //! Configure the component with one directory, and the state file
    void rulesConfigureWithDirectory(const std::string& directory, Fw::MemAllocator& allocator);

    //! Tell the component of a file, by name
    void rulesAddFile(const std::string& name);

    //! Set the priority of a product, and check the response
    void rulesCheckSetPriority(U32 index, U32 priority, Fw::CmdResponse response);

    // Check the number of events of one kind since the last command or port call
    void rulesAssertNoMemory(U32 size);
    void rulesAssertAdded(U32 size);
    void rulesAssertSkipped(U32 size);
    void rulesAssertCompleted(U32 size);
    void rulesAssertCatalogFull(U32 size);
    void rulesAssertDpCatalogFull(U32 size);
    void rulesAssertStateFileOpenError(U32 size);
    void rulesAssertStateFileReadError(U32 size);
    void rulesAssertStateFileWriteError(U32 size);
    void rulesAssertDirectoryOpenError(U32 size);
    void rulesAssertFileNameFormatError(U32 size);
    void rulesAssertDirectoryNotManaged(U32 size);
    void rulesAssertFileSizeError(U32 size);
    void rulesAssertFileOpenError(U32 size);
    void rulesAssertFileCorruptedDataError(U32 size);
    void rulesAssertFileReadError(U32 size);
    void rulesAssertFileHdrDesError(U32 size);

    const std::string& rulesRoot() const;
    const std::string& rulesDir(U32 index) const;
    const std::string& rulesStateFile() const;
    const std::string& rulesProductName(U32 index) const;

  public:
    static constexpr U32 RULES_NUM_PRODUCTS = 12;  //!< Data products that may exist in the rules model

  private:
    // ----------------------------------------------------------------------
    // Rules helpers and shadow model. The rules check only what leaves the
    // component: requests to send a file, events, telemetry, command
    // responses and the files.
    // ----------------------------------------------------------------------

    //! A data product, in the model
    struct RulesProduct {
        // What it is
        U32 dir;           //!< The directory of its file
        FwDpIdType id;     //!< Its id
        U32 sec;           //!< The seconds of its time
        U32 usec;          //!< The microseconds of its time
        std::string name;  //!< The name of its file
        // Its file
        bool onDisk = false;           //!< Whether the file exists
        U32 filePriority = 0;          //!< The priority in the file
        bool fileTransmitted = false;  //!< Whether the file says that it was transmitted
        bool corrupt = false;          //!< Whether the checksum of the header is wrong
        U32 size = 0;                  //!< The size of the file
        // Its record in the state file
        bool recorded = false;           //!< Whether there is a record
        U32 recordPriority = 0;          //!< The priority in the record
        bool recordTransmitted = false;  //!< Whether the record says that it was transmitted
        // Its entry in the catalog
        bool inCatalog = false;  //!< Whether it is in the catalog
        U32 priority = 0;        //!< The priority in the catalog
    };

    //! A command response that the component owes
    struct RulesResponse {
        FwOpcodeType opcode;
        U32 seq;
        Fw::CmdResponse response;
    };

    // ----------------------------------------------------------------------
    // The model
    // ----------------------------------------------------------------------
    //! Forget what the component sent, and what the model expects it to send
    void rulesBegin();

    //! Check what the component sent against what the model expects
    void rulesCheck();

    void rulesExpectResponse(FwOpcodeType opcode, U32 seq, Fw::CmdResponse response);

    //! The component answers the command that waits for the transmission, if any
    void rulesAnswerWaiting(Fw::CmdResponse response);

    //! The transmission is abandoned
    void rulesAbortXmit();

    //! Whether a product goes before another in the catalog
    bool rulesGoesBefore(const RulesProduct& a, const RulesProduct& b) const;

    //! The component takes the next product of the catalog, and asks for its file to be sent
    void rulesSendNext();

    //! The component reads the file of a product, to put it in the catalog
    //! \return Whether the product was put in the catalog
    bool rulesProcessFile(U32 index, bool useRecord = true);

    //! The transmission starts again, if it is to remain active and there is a product to send
    void rulesResumeIfRemainActive();

    //! Tell the component of the file of a product, and check what it does
    void rulesAddToCatalog(U32 index);

    //! Pick a product: one with a file if there is one
    U32 rulesPickProduct(bool onDisk) const;

    bool rulesHasProduct(bool onDisk) const;

  private:
    std::string m_rulesRoot;             //!< The directory of this test
    std::string m_rulesDirs[2];          //!< The directories of the data products
    std::string m_rulesStateFile;        //!< The state file
    bool m_rulesRefuseNextSend = false;  //!< Whether the next request to send a file is refused

    // Model
    RulesProduct m_rulesProducts[RULES_NUM_PRODUCTS];  //!< The data products
    bool m_rulesBuilt = false;                         //!< Whether the catalog is built
    bool m_rulesXmit = false;                          //!< Whether the transmission is in progress
    bool m_rulesHasCurrent = false;                    //!< Whether a file is being sent
    U32 m_rulesCurrent = 0;                            //!< The product whose file is being sent
    U32 m_rulesModelContext = 0;                       //!< The context of the last request that the tester accepted
    U32 m_rulesCurrentContext = 0;                     //!< The context of the file being sent
    bool m_rulesWaiting = false;                       //!< Whether a command waits for the transmission
    FwOpcodeType m_rulesWaitOpcode = 0;                //!< The opcode of the command that waits
    U32 m_rulesWaitSeq = 0;                            //!< The sequence number of the command that waits
    bool m_rulesRemainActive = false;  //!< Whether the transmission starts again when a product is added
    U32 m_rulesStartPriority = 0;      //!< The first priority to transmit
    U32 m_rulesEndPriority = std::numeric_limits<FwDpPriorityType>::max();  //!< The last priority to transmit
    U32 m_rulesPendingFiles = 0;                                            //!< Products in the catalog
    U64 m_rulesPendingBytes = 0;                                            //!< Bytes in the catalog
    U32 m_rulesSeq = 0;                                                     //!< The sequence number of the last command

    // What the model expects the component to send in a step
    U32 m_rulesExpectAdded = 0;                         //!< DpFileAdded events
    U32 m_rulesExpectSkipped = 0;                       //!< DpFileSkipped events
    U32 m_rulesExpectSends = 0;                         //!< Requests to send a file, each with a SendingProduct event
    U32 m_rulesExpectCompleted = 0;                     //!< ProductComplete events
    U32 m_rulesExpectXmitDone = 0;                      //!< CatalogXmitCompleted events
    bool m_rulesRefusedBefore = false;                  //!< Whether the first request of the step is refused
    std::vector<RulesResponse> m_rulesExpectResponses;  //!< Command responses
};

}  // namespace Svc

#endif
