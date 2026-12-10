// ======================================================================
// \title  FileWorkerTester.hpp
// \author racheljt
// \brief  hpp file for FileWorker component test harness implementation class
// ======================================================================

#ifndef Svc_FileWorkerTester_HPP
#define Svc_FileWorkerTester_HPP

#include <map>
#include <string>
#include <vector>
#include "Os/ValidateFile.hpp"
#include "Svc/FileWorker/FileWorker.hpp"
#include "Svc/FileWorker/FileWorkerGTestBase.hpp"
#include "TestUtils/RuleBasedTesting.hpp"
#include "Utils/CRCChecker.hpp"
#include "Utils/RateLimiter.hpp"

namespace Svc {

class FileWorkerTester final : public FileWorkerGTestBase {
  public:
    // ----------------------------------------------------------------------
    // Constants
    // ----------------------------------------------------------------------

    // Maximum size of histories storing events, telemetry, and port outputs
    static const FwSizeType MAX_HISTORY_SIZE = 20;

    // Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;

    // Queue depth supplied to the component instance under test
    static const FwSizeType TEST_INSTANCE_QUEUE_DEPTH = 20;

  public:
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

    //! Construct object FileWorkerTester
    FileWorkerTester();

    //! Destroy object FileWorkerTester
    ~FileWorkerTester();

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    void testReadFile();
    //! White-box: a read request that the component handles while it is not idle. The state
    //! is idle whenever a handler starts, so the test sets the state member to reach this.
    void testReadNotIdle();
    void testClientDoneInvalid();
    void testCancel();
    void testFileError();
    void testVerify();
    void testTransfer();
    void testWriting();
    void testWritingOffset();
    void testWriteZeroLength();
    void testAppending();
    void testWriteReadRoundTrip();
    void testWriteTruncatesExisting();
    void testTimeout();
    //! Paths that leave no room for the hash extension are rejected as invalid input, not asserted
    void testPathTooLong();

  private:
    // ----------------------------------------------------------------------
    // Helper functions
    // ----------------------------------------------------------------------

    //! Connect ports
    void connectPorts();

    //! Initialize components
    void initComponents();

    Fw::Time getTestTime(void) const;

  private:
    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    //! The component under test
    FileWorker component;

    // ----------------------------------------------------------------------
    // Rules-based tests: rules, helpers and shadow state
    // ----------------------------------------------------------------------

  public:
    //! Prepare the state that the rules use
    void rulesSetUp();

    //! Release the state that the rules use
    void rulesTearDown();

    // ----------------------------------------------------------------------
    // Rules (group: Worker)
    // ----------------------------------------------------------------------

    //! Write or append a buffer to a file, from an offset in the buffer
    FW_RBT_DEFINE_RULE(FileWorkerTester, Worker, Write);

    //! Ask for a write that the component must refuse
    FW_RBT_DEFINE_RULE(FileWorkerTester, Worker, WriteInvalid);

    //! Read the start of a file into a buffer
    FW_RBT_DEFINE_RULE(FileWorkerTester, Worker, Read);

    //! Ask for a read that the component must refuse
    FW_RBT_DEFINE_RULE(FileWorkerTester, Worker, ReadInvalid);

    //! Verify a file against a checksum
    FW_RBT_DEFINE_RULE(FileWorkerTester, Worker, Verify);

    //! Ask for a verification that the component must refuse
    FW_RBT_DEFINE_RULE(FileWorkerTester, Worker, VerifyInvalid);

    //! Change a byte of a file, without the component: its checksum file no longer matches
    FW_RBT_DEFINE_RULE(FileWorkerTester, Worker, Corrupt);

    //! Cancel while nothing is under way: the next operation is not affected
    FW_RBT_DEFINE_RULE(FileWorkerTester, Worker, CancelIdle);

  public:
    //! Apply the Worker rules in a random order
    void runRandomScenario(U32 steps);

  private:
    //! What the clock does when the component reads the time
    enum class Clock {
        STOPPED,  //!< Time stands still
        RUN_OUT,  //!< Each reading is later than the time allowed for the whole operation
        CANCEL    //!< Each reading cancels the operation under way
    };

    //! A file, in the model
    struct File {
        std::vector<U8> data;  //!< Its bytes
        bool valid;            //!< Whether its checksum file matches
    };

    //! The clock: called when the component reads the time
    static void clockCallback(Fw::PassiveComponentBase* callComp, FwIndexType portNum, Fw::Time& time);

    //! Run the component task once
    void dispatch();

    std::string filePath(U32 index) const;
    std::string hashPath(U32 index) const;

    //! Whether a file exists, in the model
    bool hasFile(U32 index) const;

    //! Pick what the clock does: most often, time stands still
    Clock pickClock();

    //! Pick the name of a file that does not fit, or no name
    Fw::String pickBadPath(const char*& issue);

    //! Check the bytes of a file on disk against the model
    void checkFileOnDisk(U32 index);

    //! Check that the component refused a request for its input
    void checkInvalidInput(const char* handler, const char* issue);

  private:
    static constexpr U32 MAX_DATA_SIZE = 1000;  //!< Most bytes in a request

    Fw::InputTimePort m_clockPort;    //!< The port that gives the time to the component
    Clock m_clock = Clock::STOPPED;   //!< What the clock does
    U32 m_seconds = 0;                //!< The time
    std::string m_directory;          //!< Where the files are
    U8 m_buffer[MAX_DATA_SIZE] = {};  //!< The storage of a request
    std::map<U32, File> m_files;      //!< Model: the files

  private:
    //! Calls rulesTearDown when a tester that ran rulesSetUp is destroyed
    struct RulesGuard {
        ~RulesGuard() {
            if (this->m_tester != nullptr) {
                this->m_tester->rulesTearDown();
            }
        }
        FileWorkerTester* m_tester = nullptr;
    };
    RulesGuard m_rulesGuard;
};

}  // namespace Svc

#endif
