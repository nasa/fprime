// ======================================================================
// \title  CmdSequencerTester.hpp
// \author Bocchino/Canham
// \brief  CmdSequencer test interface
//
// \copyright
// Copyright (C) 2009-2018 California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
// ======================================================================

#ifndef Svc_Tester_HPP
#define Svc_Tester_HPP

#include <string>
#include <vector>
#include "CmdSequencerGTestBase.hpp"
#include "Fw/Types/MallocAllocator.hpp"
#include "Os/test/ut/interceptors/FileTestInterceptor.hpp"
#include "Svc/CmdSequencer/CmdSequencerImpl.hpp"
#include "Svc/CmdSequencer/formats/AMPCSSequence.hpp"
#include "Svc/CmdSequencer/test/ut/SequenceFiles/SequenceFiles.hpp"
#include "Svc/CmdSequencer/test/ut/UnitTest.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

#define ALLOCATOR_ID 100
#define BUFFER_SIZE 1024
#define INSTANCE 0
#define MAX_HISTORY_SIZE 10
#define QUEUE_DEPTH 10
#define TIMEOUT 100

namespace Svc {

class CmdSequencerTester : public CmdSequencerGTestBase {
  private:
    // ----------------------------------------------------------------------
    // Constants
    // ----------------------------------------------------------------------

    static const FwSizeType TEST_SEQ_BUFFER_SIZE = 255;

  protected:
    // ----------------------------------------------------------------------
    // Accessor methods for opcodes
    // ----------------------------------------------------------------------

    static FwOpcodeType getRunOpcode() { return CmdSequencerComponentBase::OPCODE_CS_RUN; }

    static FwOpcodeType getStartOpcode() { return CmdSequencerComponentBase::OPCODE_CS_START; }

    static FwOpcodeType getAutoOpcode() { return CmdSequencerComponentBase::OPCODE_CS_AUTO; }

    static FwOpcodeType getManualOpcode() { return CmdSequencerComponentBase::OPCODE_CS_MANUAL; }

    static FwOpcodeType getStepOpcode() { return CmdSequencerComponentBase::OPCODE_CS_STEP; }

    static FwOpcodeType getValidateOpcode() { return CmdSequencerComponentBase::OPCODE_CS_VALIDATE; }

  protected:
    // ----------------------------------------------------------------------
    // Types
    // ----------------------------------------------------------------------

    //! Mode for executing commands
    struct CmdExecMode {
        typedef enum {
            //! Don't start a new sequence
            NO_NEW_SEQUENCE,
            //! Start a new sequence
            NEW_SEQUENCE
        } t;
    };

    //! Sequences encoding binary formats
    struct Sequences {
        //! Construct a Sequences object
        Sequences(CmdSequencerComponentImpl& component  //!< The component under test
                  )
            : ampcsSequence(component) {}

        //! The AMPCS sequence
        AMPCSSequence ampcsSequence;
    };

  public:
    class Interceptor {
      public:
        // ----------------------------------------------------------------------
        // Types
        // ----------------------------------------------------------------------

        //! Type of injected errors
        struct EnableType {
            typedef enum {
                NONE,  // Don't enable interception
                OPEN,  // Intercept opens
                READ,  // Intercept reads
            } t;
        };

        //! Type of injected errors
        struct ErrorType {
            typedef enum {
                NONE,  // Don't inject any errors
                READ,  // Bad read status
                SIZE,  // Bad size
                DATA   // Unexpected data
            } t;
        };

      public:
        // ----------------------------------------------------------------------
        // Constructors
        // ----------------------------------------------------------------------

        Interceptor();

      public:
        // ----------------------------------------------------------------------
        // Public instance methods
        // ----------------------------------------------------------------------

        //! Enable the interceptor
        void enable(EnableType::t enableType);

        //! Disable the interceptor
        void disable();

        //! Intercepts the open and read calls of every Os::File while it exists
        class FileInterceptor : public Os::Test::FileTestInterceptor {
          public:
            explicit FileInterceptor(Interceptor& interceptor);

            Status open(Os::FileInterface& real, const char* path, Mode mode, OverwriteType overwrite) override;

            Status read(Os::FileInterface& real, U8* buffer, FwSizeType& size, WaitType wait) override;

          private:
            //! Settings controlling the interception
            Interceptor& m_interceptor;
        };

      public:
        // ----------------------------------------------------------------------
        // Public member variables
        // ----------------------------------------------------------------------
        EnableType::t enabled;

        //! Error type
        ErrorType::t errorType;

        //! How many read calls to let pass before modifying
        U32 waitCount;

        //! Read data
        BYTE data[TEST_SEQ_BUFFER_SIZE];

        //! Read size
        U32 size;

        //! Status
        Os::File::Status fileStatus;

        //! Os::File interceptor applying the settings above
        FileInterceptor fileInterceptor;
    };

    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

    //! Construct object CmdSequencerTester
    CmdSequencerTester(const SequenceFiles::File::Format::t a_format =
                           SequenceFiles::File::Format::F_PRIME  //!< The file format to use
    );

    //! Destroy object CmdSequencerTester
    ~CmdSequencerTester();

  private:
    // ----------------------------------------------------------------------
    // Handlers for typed from ports
    // ----------------------------------------------------------------------

    //! Handler for from_seqDone
    //!
    void from_seqDone_handler(const FwIndexType portNum,       //!< The port number
                              FwOpcodeType opCode,             //!< Command Op Code
                              U32 cmdSeq,                      //!< Command Sequence
                              const Fw::CmdResponse& response  //!< The command response argument
                              ) override;

    //! Handler for from_comCmdOut
    //!
    void from_comCmdOut_handler(const FwIndexType portNum,  //!< The port number
                                Fw::ComBuffer& data,        //!< Buffer containing packet data
                                U32 context                 //!< Call context value; meaning chosen by user
                                ) override;

    //! Handler for from_pingOut
    //!
    void from_pingOut_handler(const FwIndexType portNum,  //!< The port number
                              U32 key                     //!< Value to return to pinger
                              ) override;

#if VERBOSE
  protected:
    // ----------------------------------------------------------------------
    // TesterBase interface
    // ----------------------------------------------------------------------

    //! Handle a text event
    void textLogIn(const FwEventIdType id,          //!< The event ID
                   Fw::Time& timeTag,               //!< The time
                   const Fw::LogSeverity severity,  //!< The severity
                   const Fw::TextLogString& text    //!< The event string
    );
#endif

  protected:
    // ----------------------------------------------------------------------
    // Virtual function interface
    // ----------------------------------------------------------------------

    //! Execute sequence commands for an automatic sequence
    virtual void executeCommandsAuto(const char* const fileName,  //!< The file name
                                     const U32 numCommands,       //!< The number of commands in the sequence
                                     const U32 bound,             //!< The number of commands to run
                                     const CmdExecMode::t mode    //!< The mode
    );

    //! Execute sequence commands with a command response error
    virtual void executeCommandsError(const char* const fileName,  //!< The file name
                                      const U32 numCommands        //!< The number of commands in the sequence
    );

    //! Execute commands for a manual sequence
    virtual void executeCommandsManual(const char* const fileName,  //!< The file name
                                       const U32 numCommands        //!< The number of commands in the sequence
    );

  protected:
    // ----------------------------------------------------------------------
    // Tests parameterized by file type
    // ----------------------------------------------------------------------

    //! Run an automatic sequence by command
    virtual void parameterizedAutoByCommand(SequenceFiles::File& file,  //!< The file
                                            const U32 numCommands,      //!< The number of commands in the sequence
                                            const U32 bound             //!< The number of commands to execute
    );

    //! Inject data read errors
    void parameterizedDataReadErrors(SequenceFiles::File& file  //!< The file
    );

    //! Inject file errors
    void parameterizedFileErrors(SequenceFiles::File& file  //!< The file
    );

    //! Inject file open errors
    void parameterizedFileOpenErrors(SequenceFiles::File& file  //!< The file
    );

    //! Inject header read errors
    void parameterizedHeaderReadErrors(SequenceFiles::File& file  //!< The file
    );

    //! Run a sequence with failed commands
    void parameterizedFailedCommands(SequenceFiles::File& file,  //!< The file
                                     const U32 numCommands       //!< The number of commands to run
    );

    //! Don't load any sequence, then try to run a sequence
    void parameterizedNeverLoaded();

    //! Reject port-driven runs on an instance whose seqDone port is not connected
    void parameterizedRunWithoutSeqDone();

    //! Sequence timeout
    void parameterizedSequenceTimeout(SequenceFiles::File& file  //!< The file
    );

    //! Start and cancel a sequence
    void parameterizedCancel(SequenceFiles::File& file,  //!< The file
                             const U32 numCommands,      //!< The number of commands in the sequence
                             const U32 bound             //!< The number of commands to execute
    );

    //! Run a complete sequence and then issue a command response
    void parameterizedUnexpectedCommandResponse(SequenceFiles::File& file,  //!< The file
                                                const U32 numCommands,      //!< The number of commands in the sequence
                                                const U32 bound             //!< The number of commands to execute
    );

    //! Validate a sequence
    void parameterizedValidate(SequenceFiles::File& file  //!< The file
    );

    //! Restrict sequence loads with configureSandbox
    void parameterizedSandbox(SequenceFiles::File& file  //!< The file
    );

  protected:
    // ----------------------------------------------------------------------
    // Instance helper methods
    // ----------------------------------------------------------------------

    //! Cancel a sequence
    void cancelSequence(const U32 cmdSeq,           //!< The command sequence number
                        const char* const fileName  //!< The file name
    );

    //! Clear history and dispatch messages
    void clearAndDispatch();

    //! Connect ports
    void connectPorts();

    //! Go to auto mode
    void goToAutoMode(const U32 cmdSeq  //!< The command sequence number
    );

    //! Go to manual mode
    void goToManualMode(const U32 cmdSeq  //!< The command sequence number
    );

    //! Initialize components
    void initComponents();

    //! Load a sequence
    void loadSequence(const char* const fileName  //!< The file name
    );

    //! Run a loaded sequence
    void runLoadedSequence();

    //! Run a sequence by command
    void runSequence(const U32 cmdSeq,           //!< The command sequence number
                     const char* const fileName  //!< The file name
    );

    //! Run a sequence by port call
    void runSequenceByPortCall(const char* const fileName  //!< The file name
    );

    //! Run a sequence by the file dispatcher port call
    void runSequenceByFileDispatcherPortCall(const char* const fileName  //!< The file name
    );

    //! Send a step command
    void stepSequence(const U32 cmdSeq  //!< The command sequence number
    );

    //! Set the component sequence format
    void setComponentSequenceFormat();

    //! Set the base name of a sequence file so that its full name has the given length
    void setFileNameLength(SequenceFiles::File& file,  //!< The file
                           const FwSizeType length     //!< The length of the full name
    );

    //! Start a new sequence while checking command buffers
    void startNewSequence(const char* const fileName  //!< The file name
    );

    //! Start a sequence in manual mode
    void startSequence(const U32 cmdSeq,           //!< The command sequence number
                       const char* const fileName  //!< The file name
    );

    //! Validate a sequence file
    void validateFile(const U32 cmdSeq,           //!< The command sequence number
                      const char* const fileName  //!< The file name
    );

  protected:
    // ----------------------------------------------------------------------
    // Variables
    // ----------------------------------------------------------------------

    //! The component under test
    CmdSequencerComponentImpl component;

    //! The file format to use
    const SequenceFiles::File::Format::t format;

    //! Sequences encoding binary formats
    Sequences sequences;

    //! The allocator
    Fw::MallocAllocator mallocator;

    //! Open/Read interceptor
    Interceptor interceptor;

    void textLogIn(FwEventIdType id,                //!< The event ID
                   const Fw::Time& timeTag,         //!< The time
                   const Fw::LogSeverity severity,  //!< The severity
                   const Fw::TextLogString& text    //!< The event string
                   ) override;

    // ----------------------------------------------------------------------
    // Rules-based tests: rules, helpers and shadow state
    // ----------------------------------------------------------------------

  public:
    //! Prepare the state that the rules use
    void rulesSetUp();

    //! Release the state that the rules use
    void rulesTearDown();

    // ----------------------------------------------------------------------
    // Rules (group: Sequencer)
    // ----------------------------------------------------------------------

    //! Run a sequence by command: a good file or a missing one, waiting for its end or not
    FW_RBT_DEFINE_RULE(CmdSequencerTester, Sequencer, RunCommand);

    //! Run a sequence by port: a good file, a missing one, or the sequence already loaded
    FW_RBT_DEFINE_RULE(CmdSequencerTester, Sequencer, RunPort);

    //! Report the end of a command: good or failed, expected or not
    FW_RBT_DEFINE_RULE(CmdSequencerTester, Sequencer, CommandResponse);

    //! Cancel the sequence, by command or by port
    FW_RBT_DEFINE_RULE(CmdSequencerTester, Sequencer, Cancel);

    //! Wait for the end of the sequence
    FW_RBT_DEFINE_RULE(CmdSequencerTester, Sequencer, JoinWait);

    //! Validate a file
    FW_RBT_DEFINE_RULE(CmdSequencerTester, Sequencer, Validate);

    //! Start the sequence already loaded
    FW_RBT_DEFINE_RULE(CmdSequencerTester, Sequencer, Start);

    //! Ask for a step, which the automatic mode refuses
    FW_RBT_DEFINE_RULE(CmdSequencerTester, Sequencer, Step);

    //! Ask for the automatic mode
    FW_RBT_DEFINE_RULE(CmdSequencerTester, Sequencer, Auto);

    //! Run the schedule port: no command waits for its time
    FW_RBT_DEFINE_RULE(CmdSequencerTester, Sequencer, Sched);

    //! Ping the component
    FW_RBT_DEFINE_RULE(CmdSequencerTester, Sequencer, Ping);

  public:
    //! Apply the Sequencer rules in a random order
    void runRandomScenario(U32 steps);

    // ----------------------------------------------------------------------
    // Helpers, public for the tests of a single path
    // ----------------------------------------------------------------------

    //! Run the component task once
    void dispatch();

    //! The name of the file with a number of commands
    Fw::String fileName(U32 commands) const;

    //! Check that the last command or port call gave one command response
    void checkResponse(FwOpcodeType opcode, U32 seq, Fw::CmdResponse response);

    //! Send a command with no argument, and run it
    void sendSimple(FwOpcodeType opcode, U32 seq);

    //! Send the command that runs a file, and run it
    void sendRun(U32 seq, const Fw::String& name, bool block);

    //! Ask by port for a file to be run
    void sendRunPort(const Fw::String& name);

    //! Report the end of a command
    void sendResponse(FwOpcodeType opcode, Fw::CmdResponse response);

    //! Load a file with the call that the component offers for use at startup
    void loadSequence(const Fw::String& name);

    // Check the number of events, and of port calls, since the last command or port call
    //! Send the command that validates a file, and run it
    void sendValidate(U32 seq, const Fw::StringBase& name);

    void assertRecordInvalid(U32 size);
    void assertSequenceValid(U32 size);

    // The bodies of the rules
    void runCommand();
    void runPort();
    void commandResponse();
    void cancelSequence();
    void joinWait();
    void validate();
    void startLoaded();
    void step();
    void autoMode();
    void sched();
    void ping();

    void assertInvalidMode(U32 size);
    void assertNoSequenceActive(U32 size);
    void assertCmdStarted(U32 size);
    void assertCmdStepped(U32 size);
    void assertCommandComplete(U32 size);
    void assertSequenceComplete(U32 size);
    void assertSequenceLoaded(U32 size);
    void assertFileNotFound(U32 size);
    void assertPortSequenceStarted(U32 size);
    void assertModeSwitched(U32 size);
    void assertCommandsOut(U32 size);
    void assertSeqStart(U32 size);
    void assertSeqDone(Fw::CmdResponse response);

  private:
    //! A command response that the component owes
    struct Response {
        FwOpcodeType opcode;
        U32 seq;
        Fw::CmdResponse response;
    };

    // ----------------------------------------------------------------------
    // The model
    // ----------------------------------------------------------------------

    //! Forget what the component sent, and what the model expects it to send
    void begin();

    //! Check what the component sent against what the model expects
    void check();

    void expectResponse(FwOpcodeType opcode, U32 seq, Fw::CmdResponse response);

    //! The sequence with a number of commands is loaded
    void load(U32 commands);

    //! The sequence loaded starts: its first command goes out
    void start();

    //! The sequence ends, with all its commands done or not, and the command that waits has its answer
    void end(Fw::CmdResponse response);

    //! The sequence is canceled. It stays loaded.
    void cancel();

    //! Pick a file: one of the good ones, or sometimes the missing one
    //! \return The number of commands, or zero for the missing file
    U32 pickFile() const;

    Fw::String pickedName(U32 commands) const;

  private:
    std::vector<std::string> m_fileNames;  //!< The names of the sequence files

    // The model
    bool m_running = false;         //!< Whether a sequence runs
    U32 m_loaded = 0;               //!< The number of commands of the sequence loaded, or zero
    U32 m_remaining = 0;            //!< The commands of the sequence that are not done
    bool m_block = false;           //!< Whether the command that ran the sequence waits for its end
    bool m_join = false;            //!< Whether a join command waits for the end of the sequence
    FwOpcodeType m_waitOpcode = 0;  //!< The opcode of the command that waits
    U32 m_waitSeq = 0;              //!< The sequence number of the command that waits
    U32 m_seq = 0;                  //!< The sequence number of the last command

    // What the model expects since the start of the step
    std::vector<Response> m_expectResponses;    //!< Command responses, in order
    std::vector<Fw::CmdResponse> m_expectDone;  //!< Calls of the port that tells the end of a sequence
    U32 m_expectCommands = 0;                   //!< Commands of the sequence sent out
    U32 m_expectStarts = 0;                     //!< Calls of the port that tells the start of a sequence

  public:
    //! Body of the test CmdSequencerRules.Random
    void rulesTestRandom();

  public:
    //! Body of the test CmdSequencerRules.ManualMode
    void rulesTestManualMode();

  public:
    //! Body of the test CmdSequencerRules.LoadSequence
    void rulesTestLoadSequence();

  public:
    //! Body of the test CmdSequencerRules.BadRecords
    void rulesTestBadRecords();

  public:
    //! Body of the test CmdSequencerRules.BadRecordsAMPCS
    void rulesTestBadRecordsAMPCS();

  private:
    //! Calls rulesTearDown when a tester that ran rulesSetUp is destroyed
    struct RulesGuard {
        ~RulesGuard() {
            if (this->m_tester != nullptr) {
                this->m_tester->rulesTearDown();
            }
        }
        CmdSequencerTester* m_tester = nullptr;
    };
    RulesGuard m_rulesGuard;
};

}  // namespace Svc

#endif
