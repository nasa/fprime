/*
 * PrmDbTester.hpp
 *
 *  Created on: Mar 18, 2015
 *      Author: tcanham
 */

#ifndef PRMDB_TEST_UT_PRMDBTESTER_HPP_
#define PRMDB_TEST_UT_PRMDBTESTER_HPP_

#include <Os/test/ut/interceptors/FileSystemTestInterceptor.hpp>
#include <Os/test/ut/interceptors/FileTestInterceptor.hpp>
#include <PrmDbGTestBase.hpp>
#include <Svc/PrmDb/PrmDbImpl.hpp>
#include <config/PrmDbImplTesterCfg.hpp>
#include <map>
#include <string>
#include <vector>
#include "TestUtils/RuleBasedTesting.hpp"

namespace Svc {

class PrmDbTester : public PrmDbGTestBase {
  public:
    PrmDbTester(Svc::PrmDbImpl& inst);
    virtual ~PrmDbTester();

    void runNominalPopulate();
    void runNominalSaveFile();
    void runNominalLoadFile();
    void runMissingExtraParams();
    void runFileReadError();
    void runFileWriteError();
    void runDbEqualTest();
    void runDbCopyTest();
    void runDbCommitTest();
    void runPrmFileLoadNominal();
    void runPrmFileLoadWithErrors();
    void runPrmFileLoadIllegal();
    void runPrmFileLoadEmptyFileName();
    void runPrmFileLoadSandboxViolation();
    void runShorterSaveDoesNotCorrupt();
    void runSaveReplacesFile();
    void runPrmFileLoadTooManyRecords();
    void runPrmIdNotFoundThrottleClear();

    void runRefPrmFile();

  private:
    bool dbEqual();

    //! Handler for from_pingOut
    //!
    void from_pingOut_handler(const FwIndexType portNum, /*!< The port number*/
                              U32 key                    /*!< Value to return to pinger*/
    );
    Svc::PrmDbImpl& m_impl;
    void resetEvents();

    // enumeration to tell what kind of error to inject
    enum ErrorType {
        FILE_STATUS_ERROR,   // return a bad read status
        FILE_SIZE_ERROR,     // return a bad size
        FILE_DATA_ERROR,     // return unexpected data
        FILE_READ_NO_ERROR,  // No error
    };
    Os::File::Status m_status;
    FwSizeType m_waits = 0;
    ErrorType m_errorType = FILE_READ_NO_ERROR;

    BYTE m_io_data[PRMDB_IMPL_TESTER_MAX_READ_BUFFER];

    // write call modifiers

    Os::File::Status WriteInterceptor();
    Os::File::Status m_testWriteStatus;

  public:
    //! Replaces every Os::File call with an in-memory file over the buffers set below; never calls `real`
    class PrmDbTestFile : public Os::Test::FileTestInterceptor {
      public:
        Status open(Os::FileInterface& real, const char* path, Mode mode, OverwriteType overwrite) override;
        void close(Os::FileInterface& real) override;
        Status size(Os::FileInterface& real, FwSizeType& size_result) override;
        Status position(Os::FileInterface& real, FwSizeType& position_result) override;
        Status preallocate(Os::FileInterface& real, FwSizeType offset, FwSizeType length) override;
        Status seek(Os::FileInterface& real, FwSignedSizeType offset, SeekType seekType) override;
        Status flush(Os::FileInterface& real) override;
        Status read(Os::FileInterface& real, U8* buffer, FwSizeType& size, WaitType wait) override;
        Status write(Os::FileInterface& real, const U8* buffer, FwSizeType& size, WaitType wait) override;

        //! Set the status returned by every following call
        void setNextStatus(Os::File::Status status);
        //! Set the data returned by following read calls
        void setReadResult(U8* buffer, FwSizeType size);
        //! Set the buffer filled by following write calls
        void setWriteResult(U8* buffer, FwSizeType size);

        // Tracks the current tester
        static void setTester(PrmDbTester* tester);
        static PrmDbTester* s_tester;

        //! File pointer
        FwSizeType pointer = 0;
        //! Path, mode and overwrite type of the last open
        std::string openPath;
        Mode openMode = OPEN_NO_MODE;
        OverwriteType openOverwrite = NO_OVERWRITE;

      private:
        Status fakeRead(U8* buffer, FwSizeType& size);
        Status fakeWrite(const U8* buffer, FwSizeType& size);

        Os::File::Status m_nextStatus = Os::File::OP_OK;
        U8* m_readResult = nullptr;
        FwSizeType m_readResultSize = 0;
        U8* m_writeResult = nullptr;
        FwSizeType m_writeResultSize = 0;
    };

    //! Replaces Os::FileSystem::rename: on the in-memory files of the rules when they are in use,
    //! otherwise it records the call and returns the status set; never calls `real`
    class PrmDbTestFileSystem : public Os::Test::FileSystemTestInterceptor {
      public:
        Status _rename(Os::FileSystemInterface& real, const char* sourcePath, const char* destPath) override;

        //! Status returned by following renames
        Status renameStatus = OP_OK;
        //! Number of renames, and the paths of the last one
        U32 renameCount = 0;
        std::string renameSource;
        std::string renameDest;
    };

  private:
    //! Intercepts every Os::File call while this tester exists
    PrmDbTestFile m_fileInterceptor;

    //! Intercepts every Os::FileSystem call while this tester exists
    PrmDbTestFileSystem m_fileSystemInterceptor;

    //! Expose PrmDbImpl::computeCrc for hardcoded CRC value testing

  public:
    // ----------------------------------------------------------------------
    // Rules (group: Prm)
    // ----------------------------------------------------------------------

    //! Set a parameter: added, updated, refused when full or when a file load is staged
    FW_RBT_DEFINE_RULE(PrmDbTester, Prm, Set);

    //! Get a parameter that is or is not in the database
    FW_RBT_DEFINE_RULE(PrmDbTester, Prm, Get);

    //! Ping the m_impl
    FW_RBT_DEFINE_RULE(PrmDbTester, Prm, Ping);

    //! Save the database to the file; one of the file operations may fail
    FW_RBT_DEFINE_RULE(PrmDbTester, Prm, Save);

    //! Damage the saved file
    FW_RBT_DEFINE_RULE(PrmDbTester, Prm, CorruptFile);

    //! Write a parameter file from outside the m_impl: sound, or with a record that cannot be read
    FW_RBT_DEFINE_RULE(PrmDbTester, Prm, WriteFile);

    //! Load a file into the staged database; one of the file operations may fail
    FW_RBT_DEFINE_RULE(PrmDbTester, Prm, Load);

    //! Ask for a load without naming a file
    FW_RBT_DEFINE_RULE(PrmDbTester, Prm, LoadNoName);

    //! Commit the staged database
    FW_RBT_DEFINE_RULE(PrmDbTester, Prm, Commit);

    //! Read the parameter file as at start-up
    FW_RBT_DEFINE_RULE(PrmDbTester, Prm, ReadAtStartup);

  public:
    //! Apply the Prm rules in a random order
    void runRandomRules(U32 steps);

  private:
    // ----------------------------------------------------------------------
    // Rules helpers and shadow model. The rules check only what leaves the
    // m_impl: parameter values, events, command responses and the file.
    // ----------------------------------------------------------------------

    using RulesDatabase = std::map<FwPrmIdType, std::vector<U8>>;

    enum class RulesFileState { NONE, VALID, CORRUPT, NO_CHECKSUM };

    //! Run the m_impl task once
    void rulesDispatch();

    //! Check the response to the command just sent
    void rulesCheckResponse(FwOpcodeType opcode, Fw::CmdResponse response);

    //! Check the refusal of an action while a file load is in a given state
    void rulesCheckInvalidAction(PrmDb_PrmDbFileLoadState state, PrmDb_PrmLoadAction action);

    //! Pick a file operation to fail, by its status or by its size: none half of the time
    static void rulesArmRandomFault(U32 maxOperation);

    //! Model the reading of the file into a database.
    //! Return whether it succeeds, how many records were new, updated and dropped,
    //! and whether a record that cannot be read was met.
    bool rulesModelRead(RulesDatabase& database, U32& added, U32& updated, U32& dropped, bool& broken) const;

    //! Append a record of the parameter file
    static void rulesAppendRecord(std::vector<U8>& contents, FwPrmIdType id, const std::vector<U8>& value);

    //! Write the parameter file: its checksum, then the records given
    static void rulesWriteFile(const std::vector<U8>& records);

  private:
    // Model
    bool m_rulesFileInUse = false;   //!< Whether the file interceptor forwards to the files of the rules
    RulesDatabase m_rulesActive;     //!< The parameters in use
    RulesDatabase m_rulesStaged;     //!< The parameters loaded from a file, not yet in use
    bool m_rulesIsStaged = false;    //!< Whether a file load awaits its commit
    RulesDatabase m_rulesFile;       //!< The parameters in the saved file that can be read
    bool m_rulesFileBroken = false;  //!< Whether the saved file has a record that cannot be read
    U32 m_rulesNotFoundCount = 0;    //!< Throttle count of PrmIdNotFound
    RulesFileState m_rulesFileState = RulesFileState::NONE;  //!< The condition of the saved file
};

}  // namespace Svc

#endif /* PRMDB_TEST_UT_PRMDBTESTER_HPP_ */
