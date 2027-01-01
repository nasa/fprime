// ======================================================================
// \title  DpCatalogTestMain.cpp
// \author tcanham
// \brief  cpp file for DpCatalog component test main function
// ======================================================================

#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>
#include <Svc/DpCatalog/DpCatalog.hpp>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <list>
#include <string>
#include <vector>
#include "DpCatalogTester.hpp"
#include "Fw/Dp/DpContainer.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "Fw/Types/MallocAllocator.hpp"
#include "STest/Random/Random.hpp"
#include "config/DpCfg.hpp"

TEST(NominalManual, initTest) {
    Svc::DpCatalogTester tester;
    tester.doInit();
}

TEST(NominalManual, TreeTestManual1) {
    REQUIREMENT("SVC-DPCAT-002");
    REQUIREMENT("SVC-DPCAT-003");
    REQUIREMENT("SVC-DPCAT-004");
    Svc::DpCatalogTester tester;
    tester.test_TreeTestManual1();
}

TEST(NominalManual, TreeTestManual2) {
    REQUIREMENT("SVC-DPCAT-002");
    REQUIREMENT("SVC-DPCAT-003");
    REQUIREMENT("SVC-DPCAT-004");
    Svc::DpCatalogTester tester;
    tester.test_TreeTestManual2();
}

TEST(NominalManual, TreeTestManual3) {
    REQUIREMENT("SVC-DPCAT-002");
    REQUIREMENT("SVC-DPCAT-003");
    REQUIREMENT("SVC-DPCAT-004");
    Svc::DpCatalogTester tester;
    tester.test_TreeTestManual3();
}

TEST(NominalManual, TreeTestManual5) {
    REQUIREMENT("SVC-DPCAT-002");
    REQUIREMENT("SVC-DPCAT-003");
    REQUIREMENT("SVC-DPCAT-004");
    Svc::DpCatalogTester tester;
    tester.test_TreeTestManual5();
}

TEST(NominalManual, TreeTestRandom) {
    REQUIREMENT("SVC-DPCAT-002");
    REQUIREMENT("SVC-DPCAT-003");
    REQUIREMENT("SVC-DPCAT-004");
    Svc::DpCatalogTester tester;
    tester.test_TreeTestRandomPriority();
    tester.test_TreeTestRandomTime();
    tester.test_TreeTestRandomId();
    tester.test_TreeTestRandomPrioIdTime();
}

TEST(NominalManual, TreeTestRandomTransmitted) {
    REQUIREMENT("SVC-DPCAT-002");
    REQUIREMENT("SVC-DPCAT-003");
    REQUIREMENT("SVC-DPCAT-004");
    Svc::DpCatalogTester tester;
    tester.test_TreeTestRandomTransmitted();
}

TEST(NominalManual, OneDp) {
    REQUIREMENT("SVC-DPCAT-001");
    REQUIREMENT("SVC-DPCAT-005");
    REQUIREMENT("SVC-DPCAT-006");
    REQUIREMENT("SVC-DPCAT-007");
    Svc::DpCatalogTester tester;
    Fw::FileNameString dir;
    dir = "./DpTest_OneDp";
    Fw::FileNameString stateFile("./DpTest/dpState.dat");

    Svc::DpCatalogTester::DpSet dpSet;
    dpSet.id = 0x123;
    dpSet.prio = 10;
    dpSet.state = Fw::DpState::UNTRANSMITTED;
    dpSet.time.set(1000, 100);
    dpSet.dataSize = 100;
    dpSet.dir = dir.toChar();

    tester.readDps(&dir, 1, stateFile, &dpSet, 1);
}

TEST(NominalManual, StateFileSkipsTransmitted) {
    REQUIREMENT("SVC-DPCAT-001");
    REQUIREMENT("SVC-DPCAT-005");
    Svc::DpCatalogTester tester;
    tester.stateFileSkipsTransmitted();
}

TEST(NominalManual, FiveDp) {
    REQUIREMENT("SVC-DPCAT-001");
    REQUIREMENT("SVC-DPCAT-005");
    REQUIREMENT("SVC-DPCAT-006");
    REQUIREMENT("SVC-DPCAT-007");
    Svc::DpCatalogTester tester;
    Fw::FileNameString dirs[2];
    dirs[0] = "./DpTest_FiveDp_1";
    dirs[1] = "./DpTest_FiveDp_2";
    Fw::FileNameString stateFile("./DpTest/dpState.dat");

    Svc::DpCatalogTester::DpSet dpSet[5];

    dpSet[0].id = 123;
    dpSet[0].prio = 10;
    dpSet[0].state = Fw::DpState::UNTRANSMITTED;
    dpSet[0].time.set(1000, 100);
    dpSet[0].dataSize = 100;
    dpSet[0].dir = dirs[0].toChar();

    dpSet[1].id = 234;
    dpSet[1].prio = 12;
    dpSet[1].state = Fw::DpState::UNTRANSMITTED;
    dpSet[1].time.set(2000, 200);
    dpSet[1].dataSize = 50;
    dpSet[1].dir = dirs[1].toChar();

    dpSet[2].id = 1000000;
    dpSet[2].prio = 3;
    dpSet[2].state = Fw::DpState::UNTRANSMITTED;
    dpSet[2].time.set(3000, 300);
    dpSet[2].dataSize = 200;
    dpSet[2].dir = dirs[0].toChar();

    dpSet[3].id = 2;
    dpSet[3].prio = 255;
    dpSet[3].state = Fw::DpState::UNTRANSMITTED;
    dpSet[3].time.set(1, 500);
    dpSet[3].dataSize = 300;
    dpSet[3].dir = dirs[1].toChar();

    dpSet[4].id = 0x98765432;
    dpSet[4].prio = 17;
    dpSet[4].state = Fw::DpState::UNTRANSMITTED;
    dpSet[4].time.set(1000, 100);
    dpSet[4].dataSize = 2;
    dpSet[4].dir = dirs[0].toChar();

    tester.readDps(dirs, 2, stateFile, dpSet, 5);
}

TEST(NominalManual, TwoDp_OneNotify) {
    REQUIREMENT("SVC-DPCAT-009");
    REQUIREMENT("SVC-DPCAT-001");
    REQUIREMENT("SVC-DPCAT-007");
    Svc::DpCatalogTester tester;
    Fw::FileNameString dir;
    dir = "./DpTest_TwoDp";
    Fw::FileNameString stateFile("./DpTest/dpState.dat");

    Svc::DpCatalogTester::DpSet dpSet[2];

    dpSet[0].id = 123;
    dpSet[0].prio = 10;
    dpSet[0].state = Fw::DpState::UNTRANSMITTED;
    dpSet[0].time.set(1000, 100);
    dpSet[0].dataSize = 100;
    dpSet[0].dir = dir.toChar();

    dpSet[1].id = 234;
    dpSet[1].prio = 12;
    dpSet[1].state = Fw::DpState::UNTRANSMITTED;
    dpSet[1].time.set(2000, 200);
    dpSet[1].dataSize = 50;
    dpSet[1].dir = dir.toChar();

    tester.readDps(&dir, 1, stateFile, dpSet, 2, 1);
}

TEST(NominalManual, SixDp_ThreeNotify) {
    REQUIREMENT("SVC-DPCAT-009");
    REQUIREMENT("SVC-DPCAT-001");
    REQUIREMENT("SVC-DPCAT-007");
    Svc::DpCatalogTester tester;
    Fw::FileNameString dirs[2];
    dirs[0] = "./DpTest_SixDp_1";
    dirs[1] = "./DpTest_SixDp_2";
    Fw::FileNameString stateFile("./DpTest/DpTest/dpState.dat");

    Svc::DpCatalogTester::DpSet dpSet[6];

    dpSet[0].id = 123;
    dpSet[0].prio = 10;
    dpSet[0].state = Fw::DpState::UNTRANSMITTED;
    dpSet[0].time.set(1000, 100);
    dpSet[0].dataSize = 100;
    dpSet[0].dir = dirs[0].toChar();

    dpSet[1].id = 234;
    dpSet[1].prio = 12;
    dpSet[1].state = Fw::DpState::UNTRANSMITTED;
    dpSet[1].time.set(2000, 200);
    dpSet[1].dataSize = 50;
    dpSet[1].dir = dirs[1].toChar();

    dpSet[2].id = 1000000;
    dpSet[2].prio = 3;
    dpSet[2].state = Fw::DpState::UNTRANSMITTED;
    dpSet[2].time.set(3000, 300);
    dpSet[2].dataSize = 200;
    dpSet[2].dir = dirs[0].toChar();

    dpSet[3].id = 2;
    dpSet[3].prio = 255;
    dpSet[3].state = Fw::DpState::UNTRANSMITTED;
    dpSet[3].time.set(1, 500);
    dpSet[3].dataSize = 300;
    dpSet[3].dir = dirs[1].toChar();

    dpSet[4].id = 0x98765432;
    dpSet[4].prio = 17;
    dpSet[4].state = Fw::DpState::UNTRANSMITTED;
    dpSet[4].time.set(1000, 100);
    dpSet[4].dataSize = 2;
    dpSet[4].dir = dirs[0].toChar();

    dpSet[5].id = 17278;
    dpSet[5].prio = 55;
    dpSet[5].state = Fw::DpState::UNTRANSMITTED;
    dpSet[5].time.set(50, 50);
    dpSet[5].dataSize = 300;
    dpSet[5].dir = dirs[1].toChar();

    tester.readDps(dirs, 2, stateFile, dpSet, 6, 3);
}

TEST(NominalManual, SixDp_ThreeStop) {
    REQUIREMENT("SVC-DPCAT-007");
    Svc::DpCatalogTester tester;
    Fw::FileNameString dirs[2];
    dirs[0] = "./DpTest_SixDp_1";
    dirs[1] = "./DpTest_SixDp_2";
    Fw::FileNameString stateFile("./DpTest/dpState.dat");

    Svc::DpCatalogTester::DpSet dpSet[6];

    dpSet[0].id = 123;
    dpSet[0].prio = 10;
    dpSet[0].state = Fw::DpState::UNTRANSMITTED;
    dpSet[0].time.set(1000, 100);
    dpSet[0].dataSize = 100;
    dpSet[0].dir = dirs[0].toChar();

    dpSet[1].id = 234;
    dpSet[1].prio = 12;
    dpSet[1].state = Fw::DpState::UNTRANSMITTED;
    dpSet[1].time.set(2000, 200);
    dpSet[1].dataSize = 50;
    dpSet[1].dir = dirs[1].toChar();

    dpSet[2].id = 1000000;
    dpSet[2].prio = 3;
    dpSet[2].state = Fw::DpState::UNTRANSMITTED;
    dpSet[2].time.set(3000, 300);
    dpSet[2].dataSize = 200;
    dpSet[2].dir = dirs[0].toChar();

    dpSet[3].id = 2;
    dpSet[3].prio = 255;
    dpSet[3].state = Fw::DpState::UNTRANSMITTED;
    dpSet[3].time.set(1, 500);
    dpSet[3].dataSize = 300;
    dpSet[3].dir = dirs[1].toChar();

    dpSet[4].id = 0x98765432;
    dpSet[4].prio = 17;
    dpSet[4].state = Fw::DpState::UNTRANSMITTED;
    dpSet[4].time.set(1000, 100);
    dpSet[4].dataSize = 2;
    dpSet[4].dir = dirs[0].toChar();

    dpSet[5].id = 17278;
    dpSet[5].prio = 55;
    dpSet[5].state = Fw::DpState::UNTRANSMITTED;
    dpSet[5].time.set(50, 50);
    dpSet[5].dataSize = 300;
    dpSet[5].dir = dirs[1].toChar();

    tester.readDps(dirs, 2, stateFile, dpSet, 6, 0, 3);
}

TEST(NominalManual, TwoDp_OneStop) {
    REQUIREMENT("SVC-DPCAT-007");
    Svc::DpCatalogTester tester;
    Fw::FileNameString dir;
    dir = "./DpTest_TwoDp";
    Fw::FileNameString stateFile("./DpTest/dpState.dat");

    Svc::DpCatalogTester::DpSet dpSet[2];

    dpSet[0].id = 123;
    dpSet[0].prio = 10;
    dpSet[0].state = Fw::DpState::UNTRANSMITTED;
    dpSet[0].time.set(1000, 100);
    dpSet[0].dataSize = 100;
    dpSet[0].dir = dir.toChar();

    dpSet[1].id = 234;
    dpSet[1].prio = 12;
    dpSet[1].state = Fw::DpState::UNTRANSMITTED;
    dpSet[1].time.set(2000, 200);
    dpSet[1].dataSize = 50;
    dpSet[1].dir = dir.toChar();

    tester.readDps(&dir, 1, stateFile, dpSet, 2, 0, 1);
}

TEST(NominalManual, RandomDp) {
    REQUIREMENT("SVC-DPCAT-001");
    REQUIREMENT("SVC-DPCAT-002");
    REQUIREMENT("SVC-DPCAT-003");
    REQUIREMENT("SVC-DPCAT-004");
    REQUIREMENT("SVC-DPCAT-006");
    REQUIREMENT("SVC-DPCAT-007");
    Svc::DpCatalogTester tester;
    tester.test_RandomDp();
}

TEST(NominalManual, XmitBeforeInit) {
    REQUIREMENT("SVC-DPCAT-007");
    Svc::DpCatalogTester tester;
    tester.test_XmitBeforeInit();
}

TEST(NominalManual, StopWarn) {
    REQUIREMENT("SVC-DPCAT-007");
    Svc::DpCatalogTester tester;
    tester.test_StopWarn();
}

TEST(NominalManual, CompareEntries) {
    REQUIREMENT("SVC-DPCAT-002");
    REQUIREMENT("SVC-DPCAT-003");
    REQUIREMENT("SVC-DPCAT-004");
    Svc::DpCatalogTester tester;
    tester.test_CompareEntries();
}

TEST(NominalManual, PingIn) {
    Svc::DpCatalogTester tester;
    tester.test_PingIn();
}

TEST(NominalManual, BadFileDone) {
    REQUIREMENT("SVC-DPCAT-005");
    Svc::DpCatalogTester tester;
    tester.test_BadFileDone();
}

TEST(NominalManual, StaleFileDoneAfterStopBuild) {
    REQUIREMENT("SVC-DPCAT-005");
    Svc::DpCatalogTester tester;
    tester.test_StaleFileDoneAfterStopBuild();
}

TEST(NominalManual, StaleFileDoneAfterClear) {
    REQUIREMENT("SVC-DPCAT-005");
    Svc::DpCatalogTester tester;
    tester.test_StaleFileDoneAfterClear();
}

TEST(NominalManual, LateFileDoneNotAppliedToNewSend) {
    REQUIREMENT("SVC-DPCAT-005");
    Svc::DpCatalogTester tester;
    tester.test_LateFileDoneNotAppliedToNewSend();
}

TEST(NominalManual, StopRecordsInFlightCompletion) {
    REQUIREMENT("SVC-DPCAT-005");
    Svc::DpCatalogTester tester;
    tester.test_StopRecordsInFlightCompletion();
}

TEST(NominalManual, StartAfterStopResumesInFlight) {
    REQUIREMENT("SVC-DPCAT-005");
    REQUIREMENT("SVC-DPCAT-007");
    Svc::DpCatalogTester tester;
    tester.test_StartAfterStopResumesInFlight();
}

TEST(NominalManual, StopThenErrorCompletion) {
    REQUIREMENT("SVC-DPCAT-005");
    Svc::DpCatalogTester tester;
    tester.test_StopThenErrorCompletion();
}

TEST(OffNominal, ProcessFileInvalidDir) {
    REQUIREMENT("SVC-DPCAT-001");
    Svc::DpCatalogTester tester;
    tester.test_ProcessFileInvalidDir();
}

TEST(OffNominal, TruncatedDpRejected) {
    REQUIREMENT("SVC-DPCAT-001");
    Svc::DpCatalogTester tester;
    tester.test_TruncatedDpRejected();
}

TEST(OffNominal, NonCanonicalDpRejected) {
    REQUIREMENT("SVC-DPCAT-001");
    Svc::DpCatalogTester tester;
    tester.test_NonCanonicalDpRejected();
}

TEST(OffNominal, BadHeaderHashRejected) {
    REQUIREMENT("SVC-DPCAT-001");
    Svc::DpCatalogTester tester;
    tester.test_BadHeaderHashRejected();
}

TEST(NominalManual, NonDpFilesDoNotConsumeSlots) {
    REQUIREMENT("SVC-DPCAT-001");
    Svc::DpCatalogTester tester;
    tester.test_NonDpFilesDoNotConsumeSlots();
}

TEST(NominalManual, XmitPriorityRangeAll) {
    REQUIREMENT("SVC-DPCAT-014");
    REQUIREMENT("SVC-DPCAT-016");
    Svc::DpCatalogTester tester;
    tester.test_XmitPriorityRangeAll();
}

TEST(NominalManual, XmitPriorityRangeSubset) {
    REQUIREMENT("SVC-DPCAT-014");
    REQUIREMENT("SVC-DPCAT-016");
    Svc::DpCatalogTester tester;
    tester.test_XmitPriorityRangeSubset();
}

TEST(NominalManual, XmitPriorityRangeBoundary) {
    REQUIREMENT("SVC-DPCAT-014");
    REQUIREMENT("SVC-DPCAT-016");
    Svc::DpCatalogTester tester;
    tester.test_XmitPriorityRangeBoundary();
}

TEST(OffNominal, XmitPriorityRangeInverted) {
    REQUIREMENT("SVC-DPCAT-015");
    Svc::DpCatalogTester tester;
    tester.test_XmitPriorityRangeInverted();
}

TEST(NominalManual, XmitPriorityRangeRuntimeAdd) {
    REQUIREMENT("SVC-DPCAT-009");
    REQUIREMENT("SVC-DPCAT-014");
    Svc::DpCatalogTester tester;
    tester.test_XmitPriorityRangeRuntimeAdd();
}

TEST(NominalManual, XmitPriorityRangeStopThenRuntimeAdd) {
    REQUIREMENT("SVC-DPCAT-009");
    REQUIREMENT("SVC-DPCAT-014");
    Svc::DpCatalogTester tester;
    tester.test_XmitPriorityRangeStopThenRuntimeAdd();
}

TEST(NominalManual, XmitPriorityRangeStartAfterStopAppliesRangeToNextFile) {
    REQUIREMENT("SVC-DPCAT-014");
    Svc::DpCatalogTester tester;
    tester.test_XmitPriorityRangeStartAfterStopAppliesRangeToNextFile();
}

TEST(NominalManual, XmitLegacyCommandSendsFullRange) {
    REQUIREMENT("SVC-DPCAT-007");
    Svc::DpCatalogTester tester;
    tester.test_XmitLegacyCommandSendsFullRange();
}

TEST(OffNominal, MalformedFile) {
    REQUIREMENT("SVC-DPCAT-001");
    Svc::DpCatalogTester tester;
    tester.test_MalformedFile();
}

TEST(NominalManual, InsertIntoEmptyBuiltCatalog) {
    REQUIREMENT("SVC-DPCAT-009");
    Svc::DpCatalogTester tester;
    tester.test_InsertIntoEmptyBuiltCatalog();
}

TEST(NominalManual, InsertDuringTransmitInPriorityOrder) {
    REQUIREMENT("SVC-DPCAT-009");
    Svc::DpCatalogTester tester;
    tester.test_InsertDuringTransmitInPriorityOrder();
}

TEST(OffNominal, InsertWhenFull) {
    REQUIREMENT("SVC-DPCAT-009");
    Svc::DpCatalogTester tester;
    tester.test_InsertWhenFull();
}

TEST(OffNominal, InsertBeforeBuild) {
    REQUIREMENT("SVC-DPCAT-009");
    Svc::DpCatalogTester tester;
    tester.test_InsertBeforeBuild();
}

TEST(OffNominal, InsertDuplicate) {
    REQUIREMENT("SVC-DPCAT-009");
    Svc::DpCatalogTester tester;
    tester.test_InsertDuplicate();
}

TEST(NominalManual, InsertPreservesTransmittedState) {
    REQUIREMENT("SVC-DPCAT-009");
    Svc::DpCatalogTester tester;
    tester.test_InsertPreservesTransmittedState();
}

TEST(NominalManual, InsertAlreadyTransmitted) {
    REQUIREMENT("SVC-DPCAT-009");
    Svc::DpCatalogTester tester;
    tester.test_InsertAlreadyTransmitted();
}

TEST(SetPriority, Raise) {
    REQUIREMENT("SVC-DPCAT-010");
    REQUIREMENT("SVC-DPCAT-017");
    Svc::DpCatalogTester tester;
    tester.test_SetPriorityRaise();
}

TEST(SetPriority, Lower) {
    REQUIREMENT("SVC-DPCAT-010");
    REQUIREMENT("SVC-DPCAT-017");
    Svc::DpCatalogTester tester;
    tester.test_SetPriorityLower();
}

TEST(SetPriority, NotFound) {
    REQUIREMENT("SVC-DPCAT-018");
    Svc::DpCatalogTester tester;
    tester.test_SetPriorityNotFound();
}

TEST(SetPriority, SameNoOp) {
    REQUIREMENT("SVC-DPCAT-020");
    Svc::DpCatalogTester tester;
    tester.test_SetPrioritySameNoOp();
}

TEST(SetPriority, DuringXmit) {
    REQUIREMENT("SVC-DPCAT-019");
    Svc::DpCatalogTester tester;
    tester.test_SetPriorityDuringXmit();
}

TEST(SetPriority, Persisted) {
    REQUIREMENT("SVC-DPCAT-021");
    Svc::DpCatalogTester tester;
    tester.test_SetPriorityPersisted();
}

TEST(SetPriority, RuntimeAdd) {
    REQUIREMENT("SVC-DPCAT-010");
    REQUIREMENT("SVC-DPCAT-017");
    Svc::DpCatalogTester tester;
    tester.test_SetPriorityRuntimeAdd();
}

TEST(SetPriority, StateFileOpenError) {
    REQUIREMENT("SVC-DPCAT-022");
    REQUIREMENT("SVC-DPCAT-029");
    Svc::DpCatalogTester tester;
    tester.test_SetPriorityStateFileOpenError();
}

TEST(SetPriority, StateFileRenameError) {
    REQUIREMENT("SVC-DPCAT-022");
    REQUIREMENT("SVC-DPCAT-029");
    Svc::DpCatalogTester tester;
    tester.test_SetPriorityStateFileRenameError();
}

TEST(SetPriority, StateFileFull) {
    REQUIREMENT("SVC-DPCAT-022");
    Svc::DpCatalogTester tester;
    tester.test_SetPriorityStateFileFull();
}

TEST(SetPriority, NoStateFileTableFull) {
    REQUIREMENT("SVC-DPCAT-022");
    Svc::DpCatalogTester tester;
    tester.test_SetPriorityNoStateFileTableFull();
}

TEST(SetPriority, NamesakeDirs) {
    REQUIREMENT("SVC-DPCAT-010");
    REQUIREMENT("SVC-DPCAT-017");
    Svc::DpCatalogTester tester;
    tester.test_SetPriorityNamesakeDirs();
}

TEST(SetPriority, NamesakeDirsSamePriority) {
    REQUIREMENT("SVC-DPCAT-010");
    REQUIREMENT("SVC-DPCAT-017");
    Svc::DpCatalogTester tester;
    tester.test_NamesakeDirsSamePriority();
}

TEST(StateFile, SlotExhausted) {
    Svc::DpCatalogTester tester;
    tester.test_LoadStateFileSlotExhausted();
}

TEST(StateFile, StaleTempRemoved) {
    REQUIREMENT("SVC-DPCAT-029");
    Svc::DpCatalogTester tester;
    tester.test_LoadStateFileRemovesStaleTemp();
}

TEST(StateFile, DirectoryInvalid) {
    REQUIREMENT("SVC-DPCAT-028");
    Svc::DpCatalogTester tester;
    tester.test_LoadStateFileDirectoryInvalid();
}

TEST(SetPriority, NotInit) {
    REQUIREMENT("SVC-DPCAT-018");
    Svc::DpCatalogTester tester;
    tester.test_SetPriorityNotInit();
}

TEST(SetPriority, SameIdByTime) {
    REQUIREMENT("SVC-DPCAT-010");
    REQUIREMENT("SVC-DPCAT-017");
    Svc::DpCatalogTester tester;
    tester.test_SetPrioritySameIdByTime();
}

TEST(SetPriority, WithXmitRange) {
    REQUIREMENT("SVC-DPCAT-010");
    REQUIREMENT("SVC-DPCAT-017");
    Svc::DpCatalogTester tester;
    tester.test_SetPriorityWithXmitRange();
}

TEST(DeleteDp, Nominal) {
    REQUIREMENT("SVC-DPCAT-011");
    REQUIREMENT("SVC-DPCAT-023");
    Svc::DpCatalogTester tester;
    tester.test_DeleteDp();
}

TEST(DeleteDp, NotFound) {
    REQUIREMENT("SVC-DPCAT-024");
    Svc::DpCatalogTester tester;
    tester.test_DeleteDpNotFound();
}

TEST(DeleteDp, InFlight) {
    REQUIREMENT("SVC-DPCAT-024");
    Svc::DpCatalogTester tester;
    tester.test_DeleteDpInFlight();
}

TEST(DeleteDp, StateFileReload) {
    REQUIREMENT("SVC-DPCAT-011");
    REQUIREMENT("SVC-DPCAT-023");
    Svc::DpCatalogTester tester;
    tester.test_DeleteDpStateFileReload();
}

TEST(DeleteDp, StaleDirectory) {
    REQUIREMENT("SVC-DPCAT-011");
    REQUIREMENT("SVC-DPCAT-023");
    Svc::DpCatalogTester tester;
    tester.test_DeleteDpStaleDirectory();
}

TEST(DeleteDp, PendingWithStateFile) {
    REQUIREMENT("SVC-DPCAT-011");
    REQUIREMENT("SVC-DPCAT-023");
    Svc::DpCatalogTester tester;
    tester.test_DeleteDpPendingWithStateFile();
}

TEST(DeleteDp, NamesakeDirs) {
    REQUIREMENT("SVC-DPCAT-011");
    REQUIREMENT("SVC-DPCAT-023");
    Svc::DpCatalogTester tester;
    tester.test_DeleteDpNamesakeDirs();
}

TEST(DeleteDp, RemoveError) {
    REQUIREMENT("SVC-DPCAT-011");
    REQUIREMENT("SVC-DPCAT-023");
    Svc::DpCatalogTester tester;
    tester.test_DeleteDpRemoveError();
}

TEST(DeleteDp, StateFileWriteError) {
    REQUIREMENT("SVC-DPCAT-011");
    REQUIREMENT("SVC-DPCAT-023");
    Svc::DpCatalogTester tester;
    tester.test_DeleteDpStateFileWriteError();
}

TEST(NominalManual, RetransmitAfterRebuild) {
    REQUIREMENT("SVC-DPCAT-025");
    Svc::DpCatalogTester tester;
    tester.test_RetransmitAfterRebuild();
}

TEST(NominalManual, RetransmitPersistsAcrossRebuild) {
    REQUIREMENT("SVC-DPCAT-025");
    Svc::DpCatalogTester tester;
    tester.test_RetransmitPersistsAcrossRebuild();
}

TEST(NominalManual, RetransmitSameSession) {
    REQUIREMENT("SVC-DPCAT-025");
    REQUIREMENT("SVC-DPCAT-027");
    Svc::DpCatalogTester tester;
    tester.test_RetransmitSameSession();
}

TEST(NominalManual, RetransmitDuringTransmit) {
    REQUIREMENT("SVC-DPCAT-025");
    REQUIREMENT("SVC-DPCAT-027");
    Svc::DpCatalogTester tester;
    tester.test_RetransmitDuringTransmit();
}

TEST(NominalManual, RetransmitRemainActiveResumes) {
    REQUIREMENT("SVC-DPCAT-025");
    REQUIREMENT("SVC-DPCAT-027");
    Svc::DpCatalogTester tester;
    tester.test_RetransmitRemainActiveResumes();
}

TEST(OffNominal, RetransmitRejected) {
    REQUIREMENT("SVC-DPCAT-026");
    Svc::DpCatalogTester tester;
    tester.test_RetransmitRejected();
}

TEST(OffNominal, RetransmitFileError) {
    REQUIREMENT("SVC-DPCAT-026");
    Svc::DpCatalogTester tester;
    tester.test_RetransmitFileError();
}

TEST(OffNominal, RetransmitNameError) {
    REQUIREMENT("SVC-DPCAT-026");
    Svc::DpCatalogTester tester;
    tester.test_RetransmitNameError();
}

TEST(OffNominal, RetransmitNoStateFileDir) {
    REQUIREMENT("SVC-DPCAT-026");
    Svc::DpCatalogTester tester;
    tester.test_RetransmitNoStateFileDir();
}

TEST(NominalManual, RetransmitAfterStop) {
    REQUIREMENT("SVC-DPCAT-025");
    REQUIREMENT("SVC-DPCAT-027");
    Svc::DpCatalogTester tester;
    tester.test_RetransmitAfterStop();
}

TEST(NominalManual, RetransmitSecondDirectory) {
    REQUIREMENT("SVC-DPCAT-025");
    Svc::DpCatalogTester tester;
    tester.test_RetransmitSecondDirectory();
}

TEST(NominalManual, RetransmitFullStateFile) {
    REQUIREMENT("SVC-DPCAT-025");
    Svc::DpCatalogTester tester;
    tester.test_RetransmitFullStateFile();
}

TEST(NominalManual, RetransmitHeaderPriority) {
    REQUIREMENT("SVC-DPCAT-025");
    Svc::DpCatalogTester tester;
    tester.test_RetransmitHeaderPriority();
}

TEST(NominalManual, RetransmitWithoutRecord) {
    REQUIREMENT("SVC-DPCAT-025");
    Svc::DpCatalogTester tester;
    tester.test_RetransmitWithoutRecord();
}

TEST(NominalManual, RejectedStartKeepsWaitedResponse) {
    REQUIREMENT("SVC-DPCAT-007");
    Svc::DpCatalogTester tester;
    tester.test_RejectedStartKeepsWaitedResponse();
}

TEST(NominalManual, FilePathTooLong) {
    REQUIREMENT("SVC-DPCAT-001");
    Svc::DpCatalogTester tester;
    tester.test_FilePathTooLong();
}

TEST(NominalManual, ClearEventThrottle) {
    Svc::DpCatalogTester tester;
    tester.test_ClearEventThrottle();
}

namespace Svc {

namespace {

//! An allocator that gives room for a fixed number of records, whatever the request
class LimitedAllocator : public Fw::MemAllocator {
  public:
    explicit LimitedAllocator(FwSizeType slots) : m_slots(slots) {}
    void* allocate(const FwEnumStoreType identifier,
                   FwSizeType& size,
                   bool& recoverable,
                   FwSizeType alignment) override {
        // The component asks for DP_MAX_FILES records
        void* const memory = (this->m_slots > 0) ? ::malloc(size) : nullptr;
        size = (size / DP_MAX_FILES) * this->m_slots;
        recoverable = false;
        return memory;
    }
    void deallocate(const FwEnumStoreType identifier, void* ptr) override { ::free(ptr); }

  private:
    FwSizeType m_slots;  //!< The number of records
};

//! Write a file of the size of a data product with no data, whose bytes the caller chooses
void writeBytes(const std::string& name, const std::vector<U8>& bytes) {
    std::ofstream stream(name, std::ios::binary | std::ios::trunc);
    stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    ASSERT_TRUE(stream.good());
}

//! The size of a record of the state file
const size_t STATE_RECORD_SIZE = sizeof(FwIndexType) + DpRecord::SERIALIZED_SIZE;

//! Read the bytes of a file
std::vector<U8> readBytes(const std::string& name) {
    std::ifstream stream(name, std::ios::binary);
    EXPECT_TRUE(stream.good());
    return std::vector<U8>(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

//! Build a catalog of two products and transmit both, so that the state file holds their two records
void transmitTwoProducts(DpCatalogTester& tester) {
    tester.rulesWriteFile(0, 1, 10, false, false);
    tester.rulesWriteFile(1, 2, 10, false, false);
    tester.rulesCheckBuild(Fw::CmdResponse::OK);
    tester.rulesCheckStart(Fw::CmdResponse::OK);
    tester.rulesFinishFile();
    tester.rulesFinishFile();
}

}  // namespace

// The allocator gives no memory: the component refuses to work
TEST(DpCatalogRules, NoMemory) {
    LimitedAllocator allocator(0);
    DpCatalogTester tester;
    tester.rulesSetUp();
    tester.rulesConfigure(allocator);
    tester.rulesCheckBuild(Fw::CmdResponse::EXECUTION_ERROR);
    tester.rulesAssertNoMemory(1);
    tester.rulesCheckStart(Fw::CmdResponse::EXECUTION_ERROR);
    tester.rulesAssertNoMemory(1);
    tester.rulesAddFile(tester.rulesProductName(0));
    tester.rulesAssertNoMemory(1);
}

// The older form of the configuration call gives a component that works
TEST(DpCatalogRules, PlainArrayConfiguration) {
    REQUIREMENT("SVC-DPCAT-001");
    Fw::MallocAllocator allocator;
    DpCatalogTester tester;
    tester.rulesSetUp();
    tester.rulesConfigureWithPlainArray(allocator);
    tester.rulesWriteFile(0, 1, 10, false, false);
    tester.rulesWriteFile(1, 1, 10, false, false);
    tester.rulesCheckBuild(Fw::CmdResponse::OK);
    tester.rulesAssertAdded(2);
}

// The allocator gives room for two records: the catalog holds two products
TEST(DpCatalogRules, LimitedMemory) {
    LimitedAllocator allocator(2);
    DpCatalogTester tester;
    tester.rulesSetUp();
    tester.rulesConfigure(allocator);
    // Products 0, 2 and 4 are in the first directory
    tester.rulesWriteFile(0, 1, 10, false, false);
    tester.rulesWriteFile(2, 1, 10, false, false);
    tester.rulesWriteFile(4, 1, 10, false, false);
    tester.rulesCheckBuild(Fw::CmdResponse::OK);
    tester.rulesAssertAdded(2);
    tester.rulesAssertCatalogFull(1);
    // There is no room for one more
    tester.rulesWriteFile(1, 1, 10, false, false);
    tester.rulesAddFile(tester.rulesProductName(1));
    tester.rulesAssertAdded(0);
    tester.rulesAssertDpCatalogFull(1);
}

// The record of a product whose file is gone gives its place to another product
TEST(DpCatalogRules, StateFileSlotReuse) {
    REQUIREMENT("SVC-DPCAT-005");
    Fw::MallocAllocator allocator;
    DpCatalogTester tester;
    tester.rulesSetUp();
    tester.rulesConfigure(allocator);
    tester.rulesWriteFile(0, 1, 10, false, false);
    tester.rulesCheckBuild(Fw::CmdResponse::OK);
    tester.rulesCheckStart(Fw::CmdResponse::OK);
    tester.rulesFinishFile();
    // The file of the product goes away, and the file of another product comes
    ASSERT_EQ(0, unlink(tester.rulesProductName(0).c_str()));
    tester.rulesCheckBuild(Fw::CmdResponse::OK);
    tester.rulesWriteFile(1, 1, 10, false, false);
    tester.rulesAddFile(tester.rulesProductName(1));
    tester.rulesAssertAdded(1);
    tester.rulesCheckStart(Fw::CmdResponse::OK);
    tester.rulesFinishFile();
    tester.rulesAssertCompleted(1);
    // The new record is in the state file: the product is not sent again
    tester.rulesCheckBuild(Fw::CmdResponse::OK);
    tester.rulesAssertAdded(0);
    tester.rulesAssertSkipped(1);
}

// The state file cannot be opened: the build fails
TEST(DpCatalogRules, StateFileOpenError) {
    if (geteuid() == 0) {
        GTEST_SKIP() << "File permissions do not stop the root user\n";
    }
    Fw::MallocAllocator allocator;
    DpCatalogTester tester;
    tester.rulesSetUp();
    tester.rulesConfigure(allocator);
    writeBytes(tester.rulesStateFile(), std::vector<U8>(4));
    ASSERT_EQ(0, chmod(tester.rulesStateFile().c_str(), 0));
    tester.rulesCheckBuild(Fw::CmdResponse::EXECUTION_ERROR);
    tester.rulesAssertStateFileOpenError(1);
    // The catalog is not built
    tester.rulesCheckStart(Fw::CmdResponse::EXECUTION_ERROR);
}

// The state file is a directory, which cannot be read: the build fails
TEST(DpCatalogRules, StateFileReadError) {
    Fw::MallocAllocator allocator;
    DpCatalogTester tester;
    tester.rulesSetUp();
    tester.rulesConfigure(allocator);
    ASSERT_EQ(0, mkdir(tester.rulesStateFile().c_str(), 0777));
    tester.rulesCheckBuild(Fw::CmdResponse::EXECUTION_ERROR);
    tester.rulesAssertStateFileReadError(1);
}

// The state file holds a record that is not one: the build fails
TEST(DpCatalogRules, StateFileCorrupted) {
    Fw::MallocAllocator allocator;
    DpCatalogTester tester;
    tester.rulesSetUp();
    tester.rulesConfigure(allocator);
    // A record for the first directory, whose fields all hold the largest value: the state of the product is not
    // one of the states
    std::vector<U8> record(sizeof(FwIndexType) + DpRecord::SERIALIZED_SIZE, 0xFF);
    memset(record.data(), 0, sizeof(FwIndexType));
    writeBytes(tester.rulesStateFile(), record);
    tester.rulesCheckBuild(Fw::CmdResponse::EXECUTION_ERROR);
    tester.rulesAssertFileCorruptedDataError(1);
}

// The state file cannot be written: the component says so, and goes on
TEST(DpCatalogRules, StateFileWriteError) {
    REQUIREMENT("SVC-DPCAT-029");
    // Only some platforms have a device that is always full
    if (access("/dev/full", W_OK) != 0) {
        GTEST_SKIP() << "/dev/full not available on this platform";
    }
    Fw::MallocAllocator allocator;
    DpCatalogTester tester;
    tester.rulesSetUp();
    tester.rulesConfigure(allocator);
    tester.rulesWriteFile(0, 1, 10, false, false);
    tester.rulesWriteFile(1, 2, 10, false, false);
    tester.rulesCheckBuild(Fw::CmdResponse::OK);
    // From now on the state file is a device that is always full, and so is the temporary file of a rewrite
    (void)unlink(tester.rulesStateFile().c_str());
    ASSERT_EQ(0, symlink("/dev/full", tester.rulesStateFile().c_str()));
    const std::string tempFile = tester.rulesStateFile() + ".tmp";
    ASSERT_EQ(0, symlink("/dev/full", tempFile.c_str()));
    // The record of a transmitted product is not written
    tester.rulesCheckStart(Fw::CmdResponse::OK);
    tester.rulesFinishFile();
    tester.rulesAssertCompleted(1);
    tester.rulesAssertStateFileWriteError(1);
    // The record of a new priority is not written
    tester.rulesCheckSetPriority(1, 3, Fw::CmdResponse::EXECUTION_ERROR);
    tester.rulesAssertStateFileWriteError(1);
    // The temporary file is removed
    ASSERT_NE(0, access(tempFile.c_str(), F_OK));
}

// A rewrite of the state file fails after its first record: the state file is as it was
TEST(DpCatalogRules, StateFileRewriteWriteError) {
    REQUIREMENT("SVC-DPCAT-029");
    Fw::MallocAllocator allocator;
    DpCatalogTester tester;
    tester.rulesSetUp();
    tester.rulesConfigure(allocator);
    transmitTwoProducts(tester);
    const std::vector<U8> before = readBytes(tester.rulesStateFile());
    ASSERT_EQ(2 * STATE_RECORD_SIZE, before.size());
    // From now on no file may grow past one record
    struct rlimit limit;
    ASSERT_EQ(0, getrlimit(RLIMIT_FSIZE, &limit));
    const struct rlimit unlimited = limit;
    limit.rlim_cur = STATE_RECORD_SIZE;
    void (*const handler)(int) = signal(SIGXFSZ, SIG_IGN);
    ASSERT_EQ(0, setrlimit(RLIMIT_FSIZE, &limit));
    // The build goes on without the rewrite
    tester.rulesCheckBuild(Fw::CmdResponse::OK);
    ASSERT_EQ(0, setrlimit(RLIMIT_FSIZE, &unlimited));
    (void)signal(SIGXFSZ, handler);
    tester.rulesAssertStateFileWriteError(1);
    tester.rulesAssertSkipped(2);
    ASSERT_EQ(before, readBytes(tester.rulesStateFile()));
    ASSERT_NE(0, access((tester.rulesStateFile() + ".tmp").c_str(), F_OK));
    // The records are still there for the next build
    tester.rulesCheckBuild(Fw::CmdResponse::OK);
    tester.rulesAssertSkipped(2);
    tester.rulesAssertAdded(0);
}

// The temporary file of a rewrite cannot be opened: the state file is as it was
TEST(DpCatalogRules, StateFileRewriteOpenError) {
    REQUIREMENT("SVC-DPCAT-029");
    Fw::MallocAllocator allocator;
    DpCatalogTester tester;
    tester.rulesSetUp();
    tester.rulesConfigure(allocator);
    transmitTwoProducts(tester);
    const std::vector<U8> before = readBytes(tester.rulesStateFile());
    ASSERT_EQ(2 * STATE_RECORD_SIZE, before.size());
    // A directory in place of the temporary file cannot be opened for writing, even by root
    const std::string tempFile = tester.rulesStateFile() + ".tmp";
    ASSERT_EQ(0, mkdir(tempFile.c_str(), 0777));
    // The build goes on without the rewrite
    tester.rulesCheckBuild(Fw::CmdResponse::OK);
    tester.rulesAssertStateFileOpenError(1);
    tester.rulesAssertSkipped(2);
    ASSERT_EQ(before, readBytes(tester.rulesStateFile()));
    ASSERT_EQ(0, rmdir(tempFile.c_str()));
    // The next rewrite replaces the state file, and leaves no temporary file
    tester.rulesCheckBuild(Fw::CmdResponse::OK);
    tester.rulesAssertStateFileOpenError(0);
    tester.rulesAssertStateFileRenameError(0);
    tester.rulesAssertSkipped(2);
    ASSERT_EQ(2 * STATE_RECORD_SIZE, readBytes(tester.rulesStateFile()).size());
    ASSERT_NE(0, access(tempFile.c_str(), F_OK));
}

// A directory of data products is gone: the build fails
TEST(DpCatalogRules, DirectoryOpenError) {
    Fw::MallocAllocator allocator;
    DpCatalogTester tester;
    tester.rulesSetUp();
    tester.rulesConfigure(allocator);
    tester.rulesWriteFile(0, 1, 10, false, false);
    ASSERT_EQ(0, rmdir(tester.rulesDir(1).c_str()));
    tester.rulesCheckBuild(Fw::CmdResponse::EXECUTION_ERROR);
    tester.rulesAssertDirectoryOpenError(1);
    // The catalog is not built
    tester.rulesCheckStart(Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EQ(0, mkdir(tester.rulesDir(1).c_str(), 0777));
}

// The names of the files in a directory with a long name do not fit
TEST(DpCatalogRules, LongNames) {
    Fw::MallocAllocator allocator;
    DpCatalogTester tester;
    tester.rulesSetUp();
    // The directory name fits, by ten characters. The paths of the files are kept away from the lengths between
    // the size of a file name and the size of a string, which the file system layer refuses with an assertion
    const std::string start = tester.rulesRoot() + "/";
    const std::string directory = start + std::string(Fw::FileNameString::STRING_SIZE - 10 - start.size(), 'd');
    ASSERT_EQ(0, mkdir(directory.c_str(), 0777));
    tester.rulesConfigureWithDirectory(directory, allocator);
    // With a short file name, the name that the component expects for the product does not fit
    tester.rulesWriteFile(0, 1, 10, false, false, directory + "/s" DP_EXT);
    // With a long file name, the path does not fit
    tester.rulesWriteFile(1, 1, 10, false, false, directory + "/" + std::string(40, 'f') + DP_EXT);
    tester.rulesCheckBuild(Fw::CmdResponse::OK);
    tester.rulesAssertAdded(0);
    tester.rulesAssertFileNameFormatError(2);
}

// Files that the component is told of, and that are not good data products
TEST(DpCatalogRules, BadFiles) {
    if (geteuid() == 0) {
        GTEST_SKIP() << "File permissions do not stop the root user\n";
    }
    REQUIREMENT("SVC-DPCAT-009");
    Fw::MallocAllocator allocator;
    DpCatalogTester tester;
    tester.rulesSetUp();
    tester.rulesConfigure(allocator);
    tester.rulesCheckBuild(Fw::CmdResponse::OK);

    // A name with no directory
    tester.rulesAddFile("product" DP_EXT);
    tester.rulesAssertDirectoryNotManaged(1);
    // A directory that the component does not manage
    tester.rulesAddFile(tester.rulesRoot() + "/product" DP_EXT);
    tester.rulesAssertDirectoryNotManaged(1);
    // A file that does not exist
    tester.rulesAddFile(tester.rulesProductName(0));
    tester.rulesAssertFileSizeError(1);
    // A file that cannot be opened. The component finds this when it asks for the size of the file,
    // so the check that comes after, when it opens the file, never fails on a real file system
    tester.rulesWriteFile(0, 1, 10, false, false);
    ASSERT_EQ(0, chmod(tester.rulesProductName(0).c_str(), 0));
    tester.rulesAddFile(tester.rulesProductName(0));
    tester.rulesAssertFileSizeError(1);
    tester.rulesAssertFileOpenError(0);
    // A directory, which cannot be read
    ASSERT_EQ(0, mkdir(tester.rulesProductName(1).c_str(), 0777));
    tester.rulesAddFile(tester.rulesProductName(1));
    tester.rulesAssertFileReadError(1);
    // A file with more data than its header says
    tester.rulesWriteFile(2, 1, 10, false, false, "", 3);
    tester.rulesAddFile(tester.rulesProductName(2));
    tester.rulesAssertFileReadError(1);
    // A header with a good checksum, that is not the header of a data product
    {
        std::vector<U8> packet(Fw::DpContainer::MIN_PACKET_SIZE);
        Fw::Buffer buffer(packet.data(), static_cast<Fw::Buffer::SizeType>(packet.size()));
        Fw::DpContainer container(1, buffer);
        container.setDataSize(0);
        container.serializeHeader();
        packet[Fw::DpContainer::Header::PACKET_DESCRIPTOR_OFFSET] ^= 0xFF;
        container.updateHeaderHash();
        container.updateDataHash();
        writeBytes(tester.rulesProductName(3), packet);
    }
    tester.rulesAddFile(tester.rulesProductName(3));
    tester.rulesAssertFileHdrDesError(1);
    tester.rulesAssertAdded(0);
}

TEST(DpCatalogRules, Random) {
    COMMENT("Random dispatch of the Catalog rules against a shadow model of the products, state file and catalog");
    REQUIREMENT("SVC-DPCAT-001");
    REQUIREMENT("SVC-DPCAT-002");
    REQUIREMENT("SVC-DPCAT-003");
    REQUIREMENT("SVC-DPCAT-004");
    REQUIREMENT("SVC-DPCAT-005");
    REQUIREMENT("SVC-DPCAT-006");
    REQUIREMENT("SVC-DPCAT-007");
    REQUIREMENT("SVC-DPCAT-009");
    REQUIREMENT("SVC-DPCAT-010");
    REQUIREMENT("SVC-DPCAT-011");
    STest::Random::seed();
    // The allocator outlives the tester, which gives the memory back
    Fw::MallocAllocator allocator;
    DpCatalogTester tester;
    tester.rulesSetUp();
    tester.rulesConfigure(allocator);
    tester.runRandomRules(20000);
}

}  // namespace Svc

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    STest::Random::seed();
    return RUN_ALL_TESTS();
}
