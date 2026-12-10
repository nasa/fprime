// ======================================================================
// \title  DpCatalogTestMain.cpp
// \author tcanham
// \brief  cpp file for DpCatalog component test main function
// ======================================================================

#include <Svc/DpCatalog/DpCatalog.hpp>
#include <cstdio>
#include <list>
#include "DpCatalogTester.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "STest/Random/Random.hpp"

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
    Svc::DpCatalogTester tester;
    tester.test_SetPriorityStateFileOpenError();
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

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    STest::Random::seed();
    return RUN_ALL_TESTS();
}
