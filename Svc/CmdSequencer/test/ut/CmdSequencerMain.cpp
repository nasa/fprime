// \copyright
// Copyright (C) 2009-2018 California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.

// ----------------------------------------------------------------------
// Main.cpp
// ----------------------------------------------------------------------

#include <Os/FileSystem.hpp>
#include "CmdSequencerTester.hpp"
#include "STest/Random/Random.hpp"
#include "Svc/CmdSequencer/test/ut/AMPCS.hpp"
#include "Svc/CmdSequencer/test/ut/Health.hpp"
#include "Svc/CmdSequencer/test/ut/Immediate.hpp"
#include "Svc/CmdSequencer/test/ut/ImmediateEOS.hpp"
#include "Svc/CmdSequencer/test/ut/InvalidFiles.hpp"
#include "Svc/CmdSequencer/test/ut/JoinWait.hpp"
#include "Svc/CmdSequencer/test/ut/Mixed.hpp"
#include "Svc/CmdSequencer/test/ut/NoFiles.hpp"
#include "Svc/CmdSequencer/test/ut/NoRecords.hpp"
#include "Svc/CmdSequencer/test/ut/Relative.hpp"
#include "Svc/CmdSequencer/test/ut/SequenceFiles/SequenceFiles.hpp"
#include "Svc/CmdSequencer/test/ut/UnitTest.hpp"

TEST(AMPCS, MissingCRC) {
    REQUIREMENT("ISF-CMDS-002");
    Svc::AMPCS::CmdSequencerTester tester;
    tester.MissingCRC();
}

TEST(AMPCS, MissingFile) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::AMPCS::CmdSequencerTester tester;
    tester.MissingFile();
}

TEST(AMPCS, CRCFileNameLimit) {
    REQUIREMENT("ISF-CMDS-002");
    Svc::AMPCS::CmdSequencerTester tester;
    tester.CRCFileNameLimit();
}

TEST(Health, Ping) {
    TEST_CASE(103.1.9, "Nominal ping test");
    Svc::Health::CmdSequencerTester tester;
    tester.Ping();
}

TEST(Immediate, AutoByCommand) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::Immediate::CmdSequencerTester tester;
    tester.AutoByCommand();
}

TEST(Immediate, AutoByCommandAMPCS) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::Immediate::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.AutoByCommand();
}

TEST(Immediate, AutoByCommandMaxFileNameAMPCS) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::Immediate::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.AutoByCommandMaxFileName();
}

TEST(Immediate, AutoByPort) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::Immediate::CmdSequencerTester tester;
    tester.AutoByPort();
}

TEST(Immediate, AutoByFileDispatcherPort) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::Immediate::CmdSequencerTester tester;
    tester.AutoByFileDispatcherPort();
}

TEST(Immediate, AutoByFileDispatcherPortMaxFileName) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::Immediate::CmdSequencerTester tester;
    tester.AutoByFileDispatcherPortMaxFileName();
}

TEST(Immediate, AutoByPortAMPCS) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::Immediate::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.AutoByPort();
}

TEST(Immediate, AutoByPortLongFileName) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::Immediate::CmdSequencerTester tester;
    tester.AutoByPortLongFileName();
}

TEST(Immediate, AutoByPortLongFileNameAMPCS) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::Immediate::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.AutoByPortLongFileName();
}

TEST(Immediate, Cancel) {
    REQUIREMENT("ISF-CMDS-005");
    Svc::Immediate::CmdSequencerTester tester;
    tester.Cancel();
}

TEST(Immediate, CancelAMPCS) {
    REQUIREMENT("ISF-CMDS-005");
    Svc::Immediate::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.Cancel();
}

TEST(Immediate, FailedCommands) {
    REQUIREMENT("ISF-CMDS-004");
    TEST_CASE(103.2.6, "Off-Nominal failed command");
    Svc::Immediate::CmdSequencerTester tester;
    tester.FailedCommands();
}

TEST(Immediate, FailedCommandsAMPCS) {
    REQUIREMENT("ISF-CMDS-004");
    Svc::Immediate::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.FailedCommands();
}

TEST(Immediate, FileErrors) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::Immediate::CmdSequencerTester tester;
    tester.FileErrors();
}

TEST(Immediate, FileErrorsAMPCS) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::Immediate::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.FileErrors();
}

TEST(Immediate, InvalidManualCommands) {
    Svc::Immediate::CmdSequencerTester tester;
    tester.InvalidManualCommands();
}

TEST(Immediate, InvalidManualCommandsAMPCS) {
    Svc::Immediate::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.InvalidManualCommands();
}

TEST(Immediate, LoadOnInit) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::Immediate::CmdSequencerTester tester;
    tester.LoadOnInit();
}

TEST(Immediate, LoadRunRun) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::Immediate::CmdSequencerTester tester;
    tester.LoadRunRun();
}

TEST(Immediate, LoadOnInitAMPCS) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::Immediate::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.LoadOnInit();
}

TEST(Immediate, Manual) {
    REQUIREMENT("ISF-CMDS-001");
    TEST_CASE(103.1.8, "Nominal Manual Sequence Stepping - No end of sequence marker");
    Svc::Immediate::CmdSequencerTester tester;
    tester.Manual();
}

TEST(Immediate, ManualAMPCS) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::Immediate::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.Manual();
}

TEST(Immediate, NeverLoaded) {
    Svc::Immediate::CmdSequencerTester tester;
    tester.NeverLoaded();
}

TEST(Immediate, NewSequence) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::Immediate::CmdSequencerTester tester;
    tester.NewSequence();
}

TEST(Immediate, NewSequenceAMPCS) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::Immediate::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.NewSequence();
}

TEST(Immediate, SequenceTimeout) {
    REQUIREMENT("ISF-CMDS-006");
    Svc::Immediate::CmdSequencerTester tester;
    tester.SequenceTimeout();
}

TEST(Immediate, SequenceTimeoutAMPCS) {
    REQUIREMENT("ISF-CMDS-006");
    Svc::Immediate::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.SequenceTimeout();
}

TEST(Immediate, UnexpectedCommandResponse) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::Immediate::CmdSequencerTester tester;
    tester.UnexpectedCommandResponse();
}

TEST(Immediate, UnexpectedCommandResponseAMPCS) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::Immediate::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.UnexpectedCommandResponse();
}

TEST(Immediate, Validate) {
    REQUIREMENT("ISF-CMDS-002");
    REQUIREMENT("ISF-CMDS-003");
    Svc::Immediate::CmdSequencerTester tester;
    tester.Validate();
}

TEST(Immediate, ValidateAMPCS) {
    REQUIREMENT("ISF-CMDS-002");
    REQUIREMENT("ISF-CMDS-003");
    Svc::Immediate::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.Validate();
}

TEST(Immediate, Sandbox) {
    Svc::Immediate::CmdSequencerTester tester;
    tester.Sandbox();
}

TEST(Immediate, SandboxAMPCS) {
    Svc::Immediate::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.Sandbox();
}

TEST(ImmediateEOS, AutoByCommand) {
    REQUIREMENT("ISF-CMDS-001");
    TEST_CASE(103.1.2, "Nominal Immediate Commands");
    Svc::ImmediateEOS::CmdSequencerTester tester;
    tester.AutoByCommand();
}

TEST(ImmediateEOS, AutoByPort) {
    REQUIREMENT("ISF-CMDS-001");
    TEST_CASE(103.1.5, "Nominal Immediate Port Sequence");
    Svc::ImmediateEOS::CmdSequencerTester tester;
    tester.AutoByPort();
}

TEST(ImmediateEOS, Cancel) {
    REQUIREMENT("ISF-CMDS-005");
    TEST_CASE(103.1.6, "Nominal Sequence Cancel");
    Svc::ImmediateEOS::CmdSequencerTester tester;
    tester.Cancel();
}

TEST(ImmediateEOS, FileErrors) {
    REQUIREMENT("ISF-CMDS-001");
    TEST_CASE(103.2.14, "File Load errors");
    Svc::ImmediateEOS::CmdSequencerTester tester;
    tester.FileErrors();
}

TEST(ImmediateEOS, InvalidManualCommands) {
    TEST_CASE(103.2.13, "Invalid Manual Commands");
    Svc::ImmediateEOS::CmdSequencerTester tester;
    tester.InvalidManualCommands();
}

TEST(ImmediateEOS, Manual) {
    REQUIREMENT("ISF-CMDS-001");
    TEST_CASE(103.1.7, "Nominal Manual Sequence Stepping");
    Svc::ImmediateEOS::CmdSequencerTester tester;
    tester.Manual();
}

TEST(ImmediateEOS, NewSequence) {
    REQUIREMENT("ISF-CMDS-001");
    TEST_CASE(103.2.7, "Off-Nominal invalid modes");
    Svc::ImmediateEOS::CmdSequencerTester tester;
    tester.NewSequence();
}

TEST(ImmediateEOS, SequenceTimeout) {
    REQUIREMENT("ISF-CMDS-006");
    TEST_CASE(103.2.12, "Sequence timeout");
    Svc::ImmediateEOS::CmdSequencerTester tester;
    tester.SequenceTimeout();
}

TEST(ImmediateEOS, UnexpectedCommandResponse) {
    REQUIREMENT("ISF-CMDS-001");
    TEST_CASE(103.2.11, "Unexpected completion after completed sequence");
    Svc::ImmediateEOS::CmdSequencerTester tester;
    tester.UnexpectedCommandResponse();
}

TEST(ImmediateEOS, Validate) {
    REQUIREMENT("ISF-CMDS-002");
    REQUIREMENT("ISF-CMDS-003");
    Svc::ImmediateEOS::CmdSequencerTester tester;
    tester.Validate();
}

TEST(InvalidFiles, BadCRC) {
    TEST_CASE(103.2.2, "Off-Nominal Bad File CRC");
    Svc::InvalidFiles::CmdSequencerTester tester;
    tester.BadCRC();
}

TEST(InvalidFiles, BadCRCAMPCS) {
    Svc::InvalidFiles::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.BadCRC();
}

TEST(InvalidFiles, BadRecordDescriptor) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::InvalidFiles::CmdSequencerTester tester;
    tester.BadRecordDescriptor();
}

TEST(InvalidFiles, BadRecordDescriptorAMPCS) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::InvalidFiles::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.BadRecordDescriptor();
}

TEST(InvalidFiles, BadTimeBase) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::InvalidFiles::CmdSequencerTester tester;
    tester.BadTimeBase();
}

TEST(InvalidFiles, BadTimeContext) {
    REQUIREMENT("ISF-CMDS-001");
    TEST_CASE(103.2.10, "Bad time context");
    Svc::InvalidFiles::CmdSequencerTester tester;
    tester.BadTimeContext();
}

TEST(InvalidFiles, DataAfterRecords) {
    TEST_CASE(103.2.15, "Extra Data after records");
    Svc::InvalidFiles::CmdSequencerTester tester;
    tester.DataAfterRecords();
}

TEST(InvalidFiles, EmptyFile) {
    REQUIREMENT("ISF-CMDS-001");
    TEST_CASE(103.2.3, "Off-Nominal Empty Sequence File");
    Svc::InvalidFiles::CmdSequencerTester tester;
    tester.EmptyFile();
}

TEST(InvalidFiles, EmptyFileAMPCS) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::InvalidFiles::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.EmptyFile();
}

TEST(InvalidFiles, FileTooLarge) {
    REQUIREMENT("ISF-CMDS-001");
    TEST_CASE(103.2.5, "Off-Nominal File Too Large");
    Svc::InvalidFiles::CmdSequencerTester tester;
    tester.FileTooLarge();
}

TEST(InvalidFiles, FileTooLargeAMPCS) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::InvalidFiles::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.FileTooLarge();
}

TEST(InvalidFiles, MissingCRC) {
    REQUIREMENT("ISF-CMDS-002");
    TEST_CASE(103.2.4, "Off-Nominal Missing CRC");
    Svc::InvalidFiles::CmdSequencerTester tester;
    tester.MissingCRC();
}

TEST(InvalidFiles, MissingFile) {
    REQUIREMENT("ISF-CMDS-001");
    TEST_CASE(103.2.1, "Off-Nominal Missing File");
    Svc::InvalidFiles::CmdSequencerTester tester;
    tester.MissingFile();
}

TEST(InvalidFiles, SizeFieldTooLarge) {
    REQUIREMENT("ISF-CMDS-001");
    TEST_CASE(103.2.9, "Size field too large");
    Svc::InvalidFiles::CmdSequencerTester tester;
    tester.SizeFieldTooLarge();
}

TEST(InvalidFiles, SizeFieldTooSmall) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::InvalidFiles::CmdSequencerTester tester;
    tester.SizeFieldTooSmall();
}

TEST(InvalidFiles, USecFieldTooShort) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::InvalidFiles::CmdSequencerTester tester;
    tester.USecFieldTooShort();
}

TEST(InvalidFiles, BadUSec) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::InvalidFiles::CmdSequencerTester tester;
    tester.BadUSec();
}

TEST(Mixed, AutoByCommand) {
    REQUIREMENT("ISF-CMDS-001");
    TEST_CASE(103.1.4, "Nominal Timed Relative Commands");
    Svc::Mixed::CmdSequencerTester tester;
    tester.AutoByCommand();
}

TEST(Mixed, AutoByCommandAMPCS) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::Mixed::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.AutoByCommand();
}

TEST(Mixed, Validate) {
    REQUIREMENT("ISF-CMDS-002");
    REQUIREMENT("ISF-CMDS-003");
    Svc::Mixed::CmdSequencerTester tester;
    tester.Validate();
}

TEST(Mixed, ValidateAMPCS) {
    REQUIREMENT("ISF-CMDS-002");
    REQUIREMENT("ISF-CMDS-003");
    Svc::Mixed::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.Validate();
}
TEST(NoFiles, Init) {
    TEST_CASE(103.1.1, "Nominal Initialization");
    Svc::NoFiles::CmdSequencerTester tester;
    tester.Init();
}

TEST(NoFiles, InitAMPCS) {
    Svc::NoFiles::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.Init();
}

TEST(NoFiles, NoSequenceActive) {
    REQUIREMENT("ISF-CMDS-005");
    TEST_CASE(103.2.8, "Off-Nominal no active sequence");
    Svc::NoFiles::CmdSequencerTester tester;
    tester.NoSequenceActive();
}

TEST(NoFiles, NoSequenceActiveAMPCS) {
    REQUIREMENT("ISF-CMDS-005");
    Svc::NoFiles::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.NoSequenceActive();
}

TEST(NoFiles, RunWithoutSeqDone) {
    Svc::NoFiles::CmdSequencerTester tester;
    tester.RunWithoutSeqDone();
}

TEST(Relative, AutoByCommand) {
    REQUIREMENT("ISF-CMDS-001");
    TEST_CASE(103.1.3, "Nominal Relative Commands");
    Svc::Relative::CmdSequencerTester tester;
    tester.AutoByCommand();
}

TEST(Relative, AutoByCommandAMPCS) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::Relative::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.AutoByCommand();
}

TEST(Relative, StepWhileRecordPending) {
    Svc::Relative::CmdSequencerTester tester;
    tester.StepWhileRecordPending();
}

TEST(Relative, StaleCommandResponse) {
    Svc::Relative::CmdSequencerTester tester;
    tester.StaleCommandResponse();
}

TEST(Relative, StaleCommandResponseAMPCS) {
    Svc::Relative::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.StaleCommandResponse();
}

TEST(Relative, MalformedCommandResponseWrongPacketType) {
    Svc::Relative::CmdSequencerTester tester;
    tester.MalformedCommandResponse(false);
}

TEST(Relative, MalformedCommandResponseTruncated) {
    Svc::Relative::CmdSequencerTester tester;
    tester.MalformedCommandResponse(true);
}

TEST(Relative, TimeBaseChangeWhileRecordPending) {
    Svc::Relative::CmdSequencerTester tester;
    tester.TimeBaseChangeWhileRecordPending();
}

TEST(Relative, TimeBaseChangeWhileRecordPendingAMPCS) {
    Svc::Relative::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.TimeBaseChangeWhileRecordPending();
}

TEST(Relative, TimeBaseChangeWhileCommandRunning) {
    Svc::Relative::CmdSequencerTester tester;
    tester.TimeBaseChangeWhileCommandRunning();
}

TEST(Relative, TimeBaseChangeBetweenCommands) {
    Svc::Relative::CmdSequencerTester tester;
    tester.TimeBaseChangeBetweenCommands();
}

TEST(Relative, TimeBaseChangeWhileBlocking) {
    Svc::Relative::CmdSequencerTester tester;
    tester.TimeBaseChangeWhileBlocking();
}

TEST(Relative, DuplicateResponseInManualMode) {
    Svc::Relative::CmdSequencerTester tester;
    tester.DuplicateResponseInManualMode();
}

TEST(Relative, ResponseWhileSteppedRecordPending) {
    Svc::Relative::CmdSequencerTester tester;
    tester.ResponseWhileSteppedRecordPending();
}

TEST(Relative, Validate) {
    REQUIREMENT("ISF-CMDS-002");
    REQUIREMENT("ISF-CMDS-003");
    Svc::Relative::CmdSequencerTester tester;
    tester.Validate();
}

TEST(Relative, ValidateAMPCS) {
    REQUIREMENT("ISF-CMDS-002");
    REQUIREMENT("ISF-CMDS-003");
    Svc::Relative::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.Validate();
}

TEST(JoinWait, JoinWaitNoActiveSeq) {
    Svc::JoinWait::CmdSequencerTester tester;
    tester.test_join_wait_without_active_seq();
}

TEST(JoinWait, JoinWaitWithActiveSeq) {
    Svc::JoinWait::CmdSequencerTester tester;
    tester.test_join_wait_with_active_seq();
}

TEST(JoinWait, JoinWaitWithBlockingSeq) {
    Svc::JoinWait::CmdSequencerTester tester;
    tester.test_join_wait_with_blocking_seq();
}

TEST(JoinWait, JoinWaitWithSecondJoinWait) {
    Svc::JoinWait::CmdSequencerTester tester;
    tester.test_join_wait_with_second_join_wait();
}

TEST(InvalidFiles, RunNoRecords) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::NoRecords::CmdSequencerTester tester;
    tester.RunNoRecords();
}

TEST(InvalidFiles, RunNoRecordsAMPCS) {
    REQUIREMENT("ISF-CMDS-001");
    Svc::NoRecords::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.RunNoRecords();
}

TEST(InvalidFiles, ValidateNoRecords) {
    REQUIREMENT("ISF-CMDS-003");
    Svc::NoRecords::CmdSequencerTester tester;
    tester.ValidateNoRecords();
}

TEST(InvalidFiles, ValidateNoRecordsAMPCS) {
    REQUIREMENT("ISF-CMDS-003");
    Svc::NoRecords::CmdSequencerTester tester(Svc::SequenceFiles::File::Format::AMPCS);
    tester.ValidateNoRecords();
}

// ======================================================================
// Hardcoded CRC32 value tests
//
// CmdSequencer::FPrimeSequence::CRC uses CRC32 with init 0xFFFFFFFF and
// ones' complement finalization (standard CRC32). These tests verify the
// CRC class produces known expected values for known inputs.
// ======================================================================

TEST(CmdSequencerCrcTest, HardcodedValue_123456789) {
    REQUIREMENT("ISF-CMDS-002");
    Svc::CmdSequencerComponentImpl::FPrimeSequence::CRC crc;
    crc.init();
    const BYTE data[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    crc.update(data, sizeof(data));
    // Standard CRC32 of "123456789" = 0xCBF43926
    ASSERT_EQ(crc.finalize(), static_cast<U32>(0xCBF43926))
        << "CmdSequencer CRC of \"123456789\" must equal 0xCBF43926 (standard CRC32)";
}

TEST(CmdSequencerCrcTest, HardcodedValue_DEADBEEF) {
    REQUIREMENT("ISF-CMDS-002");
    Svc::CmdSequencerComponentImpl::FPrimeSequence::CRC crc;
    crc.init();
    const BYTE data[] = {0xDE, 0xAD, 0xBE, 0xEF};
    crc.update(data, sizeof(data));
    // Standard CRC32 of {0xDE,0xAD,0xBE,0xEF} = 0x7C9CA35A
    ASSERT_EQ(crc.finalize(), static_cast<U32>(0x7C9CA35A))
        << "CmdSequencer CRC of {0xDE,0xAD,0xBE,0xEF} must equal 0x7C9CA35A";
}

TEST(CmdSequencerCrcTest, HardcodedValue_SingleByte) {
    REQUIREMENT("ISF-CMDS-002");
    Svc::CmdSequencerComponentImpl::FPrimeSequence::CRC crc;
    crc.init();
    const BYTE data[] = {0x00};
    crc.update(data, sizeof(data));
    // Standard CRC32 of {0x00} = 0xD202EF8D
    ASSERT_EQ(crc.finalize(), static_cast<U32>(0xD202EF8D)) << "CmdSequencer CRC of {0x00} must equal 0xD202EF8D";
}

TEST(CmdSequencerCrcTest, HardcodedValue_Incremental) {
    REQUIREMENT("ISF-CMDS-002");
    // Verify incremental update produces same result as single-pass
    Svc::CmdSequencerComponentImpl::FPrimeSequence::CRC crc;
    crc.init();
    const BYTE data[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    crc.update(data, 4);      // "1234"
    crc.update(data + 4, 5);  // "56789"
    ASSERT_EQ(crc.finalize(), static_cast<U32>(0xCBF43926))
        << "Incremental CmdSequencer CRC of \"123456789\" must equal 0xCBF43926";
}

TEST(CmdSequencerCrcTest, HardcodedValue_Hello) {
    REQUIREMENT("ISF-CMDS-002");
    Svc::CmdSequencerComponentImpl::FPrimeSequence::CRC crc;
    crc.init();
    const BYTE data[] = {'H', 'e', 'l', 'l', 'o'};
    crc.update(data, sizeof(data));
    // Standard CRC32 of "Hello" = 0xF7D18982
    ASSERT_EQ(crc.finalize(), static_cast<U32>(0xF7D18982)) << "CmdSequencer CRC of \"Hello\" must equal 0xF7D18982";
}

namespace Svc {

TEST(CmdSequencerRules, Random) {
    REQUIREMENT("ISF-CMDS-001");
    REQUIREMENT("ISF-CMDS-003");
    REQUIREMENT("ISF-CMDS-004");
    REQUIREMENT("ISF-CMDS-005");
    STest::Random::seed();
    CmdSequencerTester tester;
    tester.rulesSetUp();
    tester.rulesTestRandom();
}

// The manual mode: the commands of the sequence go out one by one, each on a command
TEST(CmdSequencerRules, ManualMode) {
    REQUIREMENT("ISF-CMDS-001");
    CmdSequencerTester tester;
    tester.rulesSetUp();
    tester.rulesTestManualMode();
}

// A sequence loaded at startup runs when the port asks for it with no file name
TEST(CmdSequencerRules, LoadSequence) {
    REQUIREMENT("ISF-CMDS-001");
    CmdSequencerTester tester;
    tester.rulesSetUp();
    tester.rulesTestLoadSequence();
}

// Files whose records are wrong, with a good checksum
TEST(CmdSequencerRules, BadRecords) {
    REQUIREMENT("ISF-CMDS-003");
    CmdSequencerTester tester;
    tester.rulesSetUp();
    tester.rulesTestBadRecords();
}

TEST(CmdSequencerRules, BadRecordsAMPCS) {
    REQUIREMENT("ISF-CMDS-003");
    CmdSequencerTester tester(SequenceFiles::File::Format::AMPCS);
    tester.rulesSetUp();
    tester.rulesTestBadRecordsAMPCS();
}

}  // namespace Svc

int main(int argc, char** argv) {
    // Create ./bin directory for test files
    Os::FileSystem::createDirectory("./bin");
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
