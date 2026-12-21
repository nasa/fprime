// ======================================================================
// \title  TlmChan.hpp
// \author tcanham
// \brief  cpp file for TlmChan test harness implementation class
// ======================================================================

#include "TlmChanTester.hpp"

#include <Fw/Test/UnitTest.hpp>
#include <Fw/Time/TimeInterval.hpp>
#include <Os/Task.hpp>
#include <config/TlmChanImplCfg.hpp>

#define INSTANCE 0
#define QUEUE_DEPTH 10

// MAX_HISTORY_SIZE must cover the worst-case number of PktSend port calls in
// a single doRun invocation.  In ProcGuardTest, Run_handler sends up to
// ceil(TLMCHAN_MAX_ENTRIES_PER_RUN / CHANS_PER_COMBUFFER) app packets in one
// call.  TLMCHAN_HASH_BUCKETS is a safe upper bound since
// TLMCHAN_MAX_ENTRIES_PER_RUN < TLMCHAN_HASH_BUCKETS.
#define MAX_HISTORY_SIZE (TLMCHAN_HASH_BUCKETS + 1)

static const FwChanIdType TEST_CHAN_SIZE = sizeof(FwChanIdType) + Fw::Time::SERIALIZED_SIZE + sizeof(U32);
static const FwChanIdType CHANS_PER_COMBUFFER =
    (FW_COM_BUFFER_MAX_SIZE - sizeof(FwPacketDescriptorType)) / TEST_CHAN_SIZE;
static constexpr FwSizeType INTEGER_DIVISION_ROUNDED_UP(FwSizeType a, FwSizeType b) {
    return ((a % b) == 0) ? (a / b) : (a / b) + 1;
}

namespace Svc {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

TlmChanTester ::TlmChanTester(bool connectPktSend)
    : TlmChanGTestBase("Tester", MAX_HISTORY_SIZE),
      component("TlmChan"),
      m_numBuffs(0),
      m_bufferRecv(false),
      m_packetSendGateArmed(0),
      m_packetSendEntered(0),
      m_packetSendReleased(0),
      m_runComplete(0),
      m_pktSendConnected(connectPktSend) {
    this->initComponents();
    this->connectPorts();
}

TlmChanTester ::~TlmChanTester() {
    this->component.deinit();
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void TlmChanTester::runNominalChannel() {
    this->clearBuffs();
    // send first buffer
    this->sendBuff(27, 10);
    this->doRun(true);
    this->checkBuff(0, 1, 27, 10);

    this->clearBuffs();
    // send again to other buffer
    this->sendBuff(27, 10);

    static bool tlc003 = false;

    if (not tlc003) {
        REQUIREMENT("TLC-003");
        tlc003 = true;
    }

    this->doRun(true);
    this->checkBuff(0, 1, 27, 10);

    // do an update to make sure it gets updated and returned correctly
    this->clearBuffs();
    this->sendBuff(27, 20);
}

void TlmChanTester::runMultiChannel() {
    FwChanIdType ID_0[] = {// Test channel IDs
                           0x1000, 0x1001, 0x1002, 0x1003, 0x1004, 0x1005, 0x1100, 0x1101, 0x1102, 0x1103, 0x300,
                           0x301,  0x400,  0x401,  0x402,  0x100,  0x101,  0x102,  0x103,  0x104,  0x105};

    this->clearBuffs();
    // send all updates
    for (FwChanIdType n = 0; n < FW_NUM_ARRAY_ELEMENTS(ID_0); n++) {
        this->sendBuff(ID_0[n], static_cast<U32>(n));
    }

    ASSERT_EQ(TlmChan::ActiveBuffer::Buffer_0, this->component.m_activeBuffer);

    // do a run, and all the packets should be sent
    this->doRun(true);
    ASSERT_TRUE(this->m_bufferRecv);
    ASSERT_EQ(INTEGER_DIVISION_ROUNDED_UP(FW_NUM_ARRAY_ELEMENTS(ID_0), CHANS_PER_COMBUFFER), this->m_numBuffs);
    ASSERT_EQ(TlmChan::ActiveBuffer::Buffer_1, this->component.m_activeBuffer);

    // verify packets
    for (FwChanIdType n = 0; n < FW_NUM_ARRAY_ELEMENTS(ID_0); n++) {
        this->checkBuff(n, FW_NUM_ARRAY_ELEMENTS(ID_0), ID_0[n], static_cast<U32>(n));
    }

    // send another set

    FwChanIdType ID_1[] = {// Test channel IDs
                           0x5000, 0x5001, 0x5002, 0x5003, 0x5004, 0x5005, 0x5100, 0x5101, 0x5102,
                           0x5103, 0x6300, 0x6301, 0x6400, 0x6401, 0x6402, 0x6100, 0x6101, 0x6102,
                           0x6103, 0x6104, 0x6105, 0x8101, 0x8102, 0x8103, 0x8104, 0x8105};

    this->clearBuffs();
    // send all updates
    for (FwChanIdType n = 0; n < FW_NUM_ARRAY_ELEMENTS(ID_1); n++) {
        this->sendBuff(ID_1[n], static_cast<U32>(n));
    }

    ASSERT_EQ(TlmChan::ActiveBuffer::Buffer_1, this->component.m_activeBuffer);

    // do a run, and all the packets should be sent
    this->doRun(true);
    ASSERT_TRUE(this->m_bufferRecv);
    ASSERT_EQ(INTEGER_DIVISION_ROUNDED_UP(FW_NUM_ARRAY_ELEMENTS(ID_1), CHANS_PER_COMBUFFER), this->m_numBuffs);
    ASSERT_EQ(TlmChan::ActiveBuffer::Buffer_0, this->component.m_activeBuffer);

    // verify packets
    for (FwChanIdType n = 0; n < FW_NUM_ARRAY_ELEMENTS(ID_1); n++) {
        this->checkBuff(n, FW_NUM_ARRAY_ELEMENTS(ID_1), ID_1[n], static_cast<U32>(n));
    }
}

void TlmChanTester::runOffNominal() {
    // Ask for a packet that isn't written yet
    Fw::TlmBuffer buff;
    Fw::SerializeStatus stat;
    Fw::Time timeTag;
    U32 val = 10;

    // create Telemetry item and put dummy data in to make sure it gets erased
    buff.resetSer();
    stat = buff.serializeFrom(val);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);

    // Read back value
    Fw::TlmValid valid = this->invoke_to_TlmGet(0, 10, timeTag, buff);
    ASSERT_EQ(0u, buff.getSize());
    ASSERT_EQ(valid, Fw::TlmValid::INVALID);
}

void TlmChanTester::runUpdatedFlagClearGuarded() {
    const Fw::TimeInterval testTimeout(2, 0);
    const Fw::TimeInterval guardHeldTimeout(1, 0);
    const U32 numEntries = static_cast<U32>(CHANS_PER_COMBUFFER) + 1U;
    if ((CHANS_PER_COMBUFFER == 0) || (numEntries > TLMCHAN_HASH_BUCKETS) ||
        (numEntries > TLMCHAN_MAX_ENTRIES_PER_RUN)) {
        printf("SKIP: packet-gate test requires at least %u entries per Run invocation\n",
               static_cast<unsigned>(numEntries));
        return;
    }

    this->clearBuffs();
    for (U32 entry = 0; entry < numEntries; entry++) {
        this->sendBuff(static_cast<FwChanIdType>(0x7000U + entry), entry);
    }

    const Os::CountingSemaphore::Status armStatus = this->m_packetSendGateArmed.post();
    Os::Task runTask;
    Os::Task::Arguments arguments(Fw::String("TlmChanRun"), TlmChanTester::runTask, this,
                                  Os::Task::TASK_PRIORITY_DEFAULT, Os::Task::TASK_DEFAULT);
    const Os::Task::Status startStatus = runTask.start(arguments);
    const Os::CountingSemaphore::Status packetEnteredStatus = this->m_packetSendEntered.waitTimeout(testTimeout);

    Os::CountingSemaphore::Status completedWhileGuardHeldStatus = Os::CountingSemaphore::Status::ERROR_OTHER;
    Os::CountingSemaphore::Status releaseStatus = Os::CountingSemaphore::Status::ERROR_OTHER;
    if (packetEnteredStatus == Os::CountingSemaphore::Status::OP_OK) {
        this->component.lock();
        releaseStatus = this->m_packetSendReleased.post();
        completedWhileGuardHeldStatus = this->m_runComplete.waitTimeout(guardHeldTimeout);
        this->component.unLock();
    } else {
        // Let the task leave its bounded PktSend wait before joining it.
        releaseStatus = this->m_packetSendReleased.post();
    }

    const Os::Task::Status joinStatus = runTask.join();

    const Os::CountingSemaphore::Status completedAfterGuardReleasedStatus =
        this->m_runComplete.waitTimeout(testTimeout);

    ASSERT_EQ(Os::Task::Status::OP_OK, startStatus);
    ASSERT_EQ(Os::Task::Status::OP_OK, joinStatus);
    ASSERT_EQ(Os::CountingSemaphore::Status::OP_OK, armStatus);
    ASSERT_EQ(Os::CountingSemaphore::Status::OP_OK, packetEnteredStatus);
    ASSERT_EQ(Os::CountingSemaphore::Status::OP_OK, releaseStatus);
    ASSERT_EQ(Os::CountingSemaphore::Status::ERROR_TIMEOUT, completedWhileGuardHeldStatus);
    ASSERT_EQ(Os::CountingSemaphore::Status::OP_OK, completedAfterGuardReleasedStatus);
}

void TlmChanTester::runProcGuard() {
    // This test only has meaning when the per-run cap is set below the total
    // bucket count.  If TLMCHAN_MAX_ENTRIES_PER_RUN equals TLMCHAN_HASH_BUCKETS
    // the guard can never fire.
    if (TLMCHAN_MAX_ENTRIES_PER_RUN >= TLMCHAN_HASH_BUCKETS) {
        GTEST_SKIP() << "TLMCHAN_MAX_ENTRIES_PER_RUN (" << TLMCHAN_MAX_ENTRIES_PER_RUN << ") >= TLMCHAN_HASH_BUCKETS ("
                     << TLMCHAN_HASH_BUCKETS << "); guard cannot fire with current config";
    }

    // Fill every bucket to guarantee the cap is exceeded regardless of its
    // exact value.  Channel IDs start at 0x3000 to avoid collisions with
    // other tests.
    const U32 numToSend = TLMCHAN_HASH_BUCKETS;
    const U32 expectedDeferred = TLMCHAN_HASH_BUCKETS - TLMCHAN_MAX_ENTRIES_PER_RUN;

    printf("ProcGuard config: TLMCHAN_HASH_BUCKETS=%u  TLMCHAN_MAX_ENTRIES_PER_RUN=%u  expectedDeferred=%u\n",
           static_cast<unsigned>(TLMCHAN_HASH_BUCKETS), static_cast<unsigned>(TLMCHAN_MAX_ENTRIES_PER_RUN),
           static_cast<unsigned>(expectedDeferred));

    // Expected app packets: only the processed (non-deferred) entries are serialized.
    // With events replacing the guard packet, m_numBuffs must equal exactly this
    // value — no extra guard packet is injected into the downlink stream.
    const FwChanIdType appPackets =
        static_cast<FwChanIdType>(INTEGER_DIVISION_ROUNDED_UP(TLMCHAN_MAX_ENTRIES_PER_RUN, CHANS_PER_COMBUFFER));

    // -----------------------------------------------------------------------
    // First run: fill all buckets — guard must fire for the first time
    // -----------------------------------------------------------------------
    this->clearBuffs();

    for (U32 n = 0; n < numToSend; n++) {
        this->sendBuff(static_cast<FwChanIdType>(0x3000u + n), n);
    }

    this->clearHistory();
    this->doRun(true);

    // Internal cap counter must have incremented
    ASSERT_EQ(1u, this->component.m_procCapCount);

    // Only app packets in downlink — no extra guard packet
    ASSERT_EQ(appPackets, this->m_numBuffs);

    // Exactly one ProcCapReached event with correct parameters
    this->checkGuardEvent(expectedDeferred, 1u);

    // -----------------------------------------------------------------------
    // Second run: no channels updated (buffer swap cleared them all).
    // Guard must NOT fire and m_procCapCount must remain at 1.
    // -----------------------------------------------------------------------
    this->clearBuffs();
    this->clearHistory();
    this->doRun(false);

    ASSERT_EQ(1u, this->component.m_procCapCount);
    ASSERT_EVENTS_SIZE(0);

    // -----------------------------------------------------------------------
    // Third run: update same channels again to verify cumulative count.
    // TlmRecv finds existing buckets by ID so no new allocation occurs.
    // -----------------------------------------------------------------------
    this->clearBuffs();

    for (U32 n = 0; n < numToSend; n++) {
        this->sendBuff(static_cast<FwChanIdType>(0x3000u + n), n + 100u);
    }

    this->clearHistory();
    this->doRun(true);

    // m_procCapCount must be 2 — cumulative across both capped invocations
    ASSERT_EQ(2u, this->component.m_procCapCount);

    ASSERT_EQ(appPackets, this->m_numBuffs);

    // deferred count same each cycle; cumulative count is now 2
    this->checkGuardEvent(expectedDeferred, 2u);

    // -----------------------------------------------------------------------
    // Further capped runs: the event stops at its throttle, the count does not
    // -----------------------------------------------------------------------
    const U32 throttle = TlmChanComponentBase::EVENTID_TLMCHANEPOCHPROCESSINGCAPREACHED_THROTTLE;
    U32 capCount = 2;
    while (capCount < throttle + 2) {
        this->clearBuffs();
        for (U32 n = 0; n < numToSend; n++) {
            this->sendBuff(static_cast<FwChanIdType>(0x3000u + n), n + capCount);
        }
        this->clearHistory();
        this->doRun(true);
        capCount++;
        ASSERT_EQ(capCount, this->component.m_procCapCount);
        if (capCount <= throttle) {
            this->checkGuardEvent(expectedDeferred, capCount);
        } else {
            ASSERT_EVENTS_SIZE(0);
        }
    }

    // -----------------------------------------------------------------------
    // CLEAR_EVENT_THROTTLE lets the event be emitted again
    // -----------------------------------------------------------------------
    // The existing port connections leave the command ports out: connect them for this test
    this->connect_to_cmdIn(0, this->component.get_cmdIn_InputPort(0));
    this->component.set_cmdResponseOut_OutputPort(0, this->get_from_cmdResponseOut(0));
    this->clearHistory();
    this->sendCmd_CLEAR_EVENT_THROTTLE(0, 0);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->component.doDispatch());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, TlmChanComponentBase::OPCODE_CLEAR_EVENT_THROTTLE, 0, Fw::CmdResponse::OK);

    this->clearBuffs();
    for (U32 n = 0; n < numToSend; n++) {
        this->sendBuff(static_cast<FwChanIdType>(0x3000u + n), n + capCount);
    }
    this->clearHistory();
    this->doRun(true);
    capCount++;
    this->checkGuardEvent(expectedDeferred, capCount);
}

// ----------------------------------------------------------------------
// Handlers for typed from ports
// ----------------------------------------------------------------------

void TlmChanTester::runProcCapLimits() {
    // Like runProcGuard, this needs a per-run cap below the bucket count: the capped test executable
    if (TLMCHAN_MAX_ENTRIES_PER_RUN >= TLMCHAN_HASH_BUCKETS) {
        GTEST_SKIP() << "TLMCHAN_MAX_ENTRIES_PER_RUN (" << TLMCHAN_MAX_ENTRIES_PER_RUN << ") >= TLMCHAN_HASH_BUCKETS ("
                     << TLMCHAN_HASH_BUCKETS << "); run by the capped test";
    }
    const U32 cap = TLMCHAN_MAX_ENTRIES_PER_RUN;
    const FwChanIdType appPackets = static_cast<FwChanIdType>(INTEGER_DIVISION_ROUNDED_UP(cap, CHANS_PER_COMBUFFER));

    // Exactly the cap: every entry is sent and the guard does not fire
    this->clearBuffs();
    for (U32 n = 0; n < cap; n++) {
        this->sendBuff(static_cast<FwChanIdType>(0x3000u + n), n);
    }
    this->clearHistory();
    this->doRun(true);
    ASSERT_EQ(0u, this->component.m_procCapCount);
    ASSERT_EQ(appPackets, this->m_numBuffs);
    ASSERT_EVENTS_SIZE(0);

    // One past the cap: one entry is deferred and the guard fires once
    this->clearBuffs();
    for (U32 n = 0; n < cap + 1; n++) {
        this->sendBuff(static_cast<FwChanIdType>(0x3000u + n), n + 1);
    }
    this->clearHistory();
    this->doRun(true);
    ASSERT_EQ(1u, this->component.m_procCapCount);
    ASSERT_EQ(appPackets, this->m_numBuffs);
    this->checkGuardEvent(1u, 1u);
}

void TlmChanTester::runBucketPoolExhaustion() {
    Fw::TlmBuffer buff;
    Fw::Time timeTag;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.serializeFrom(static_cast<U32>(0xABCD)));

    // Fill every bucket in the active buffer with unique channel IDs
    for (U32 n = 0; n < TLMCHAN_HASH_BUCKETS; n++) {
        this->invoke_to_TlmRecv(0, static_cast<FwChanIdType>(0x5000u + n), timeTag, buff);
    }
    ASSERT_EVENTS_TlmChanBucketPoolExhausted_SIZE(0);

    // One more unique ID must be dropped with a warning event, not an assert
    const FwChanIdType overflowId = static_cast<FwChanIdType>(0x5000u + TLMCHAN_HASH_BUCKETS);
    this->invoke_to_TlmRecv(0, overflowId, timeTag, buff);
    ASSERT_EVENTS_TlmChanBucketPoolExhausted_SIZE(1);
    ASSERT_EVENTS_TlmChanBucketPoolExhausted(0, overflowId);

    // The dropped channel must not be readable
    Fw::TlmBuffer readBack;
    Fw::TlmValid valid = this->invoke_to_TlmGet(0, overflowId, timeTag, readBack);
    ASSERT_EQ(valid, Fw::TlmValid::INVALID);

    // Existing channels must still update normally
    this->clearEvents();
    this->invoke_to_TlmRecv(0, static_cast<FwChanIdType>(0x5000u), timeTag, buff);
    ASSERT_EVENTS_TlmChanBucketPoolExhausted_SIZE(0);
}

void TlmChanTester::runBucketPoolExhaustionThrottleClear() {
    const U32 throttle = TlmChanComponentBase::EVENTID_TLMCHANBUCKETPOOLEXHAUSTED_THROTTLE;
    const U32 cmdSeq = 12;
    Fw::TlmBuffer buff;
    Fw::Time timeTag;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.serializeFrom(static_cast<U32>(0xABCD)));

    // The existing port connections leave the command ports out: connect them for this test
    this->connect_to_cmdIn(0, this->component.get_cmdIn_InputPort(0));
    this->component.set_cmdResponseOut_OutputPort(0, this->get_from_cmdResponseOut(0));

    // Fill every bucket, then keep sending new channels: the warning stops at the throttle
    for (U32 n = 0; n < TLMCHAN_HASH_BUCKETS; n++) {
        this->invoke_to_TlmRecv(0, static_cast<FwChanIdType>(0x5000u + n), timeTag, buff);
    }
    ASSERT_EVENTS_TlmChanBucketPoolExhausted_SIZE(0);
    FwChanIdType overflowId = static_cast<FwChanIdType>(0x5000u + TLMCHAN_HASH_BUCKETS);
    for (U32 n = 0; n < throttle + 5; n++) {
        this->invoke_to_TlmRecv(0, overflowId++, timeTag, buff);
    }
    ASSERT_EVENTS_TlmChanBucketPoolExhausted_SIZE(throttle);

    // The command clears the throttle and reports it
    this->clearHistory();
    this->sendCmd_CLEAR_EVENT_THROTTLE(0, cmdSeq);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->component.doDispatch());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, TlmChanComponentBase::OPCODE_CLEAR_EVENT_THROTTLE, cmdSeq, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TlmChanEventThrottleCleared_SIZE(1);

    // The warning is emitted again, up to the throttle
    this->clearHistory();
    for (U32 n = 0; n < throttle + 5; n++) {
        this->invoke_to_TlmRecv(0, overflowId, timeTag, buff);
        ASSERT_EVENTS_TlmChanBucketPoolExhausted_SIZE(((n < throttle) ? n + 1 : throttle));
        if (n < throttle) {
            ASSERT_EVENTS_TlmChanBucketPoolExhausted(n, overflowId);
        }
        overflowId++;
    }
}

void TlmChanTester::runValueTooLarge() {
    // Largest value that fits in an empty packet with its channel ID and time tag
    const FwSizeType maxSize =
        FW_COM_BUFFER_MAX_SIZE - sizeof(FwPacketDescriptorType) - sizeof(FwChanIdType) - Fw::Time::SERIALIZED_SIZE;
    ASSERT_LT(maxSize, static_cast<FwSizeType>(FW_TLM_BUFFER_MAX_SIZE));
    const U32 throttle = TlmChanComponentBase::EVENTID_TLMCHANVALUETOOLARGE_THROTTLE;
    const U32 cmdSeq = 21;
    const FwChanIdType smallId = 0x10;
    const FwChanIdType largeId = 0x20;
    const FwChanIdType otherId = 0x30;
    const U32 smallVal = 0xABCD;
    const U32 otherVal = 0x1234;
    const U8 data[FW_TLM_BUFFER_MAX_SIZE] = {};
    Fw::Time timeTag;
    Fw::TlmBuffer buff;
    Fw::TlmBuffer readBack;

    // One byte too large, between two other channels: the value is dropped and the other two are
    // downlinked together, so the drop does not send the packet being filled
    this->clearBuffs();
    this->sendBuff(smallId, smallVal);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.serializeFrom(data, maxSize + 1, Fw::Serialization::OMIT_LENGTH));
    this->invoke_to_TlmRecv(0, largeId, timeTag, buff);
    this->sendBuff(otherId, otherVal);
    this->doRun(true);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TlmChanValueTooLarge_SIZE(1);
    ASSERT_EVENTS_TlmChanValueTooLarge(0, largeId, maxSize + 1);
    ASSERT_from_PktSend_SIZE(1);
    ASSERT_EQ(1u, this->m_numBuffs);
    this->checkBuff(0, 2, smallId, smallVal);
    this->checkBuff(1, 2, otherId, otherVal);

    // The dropped value stays readable
    ASSERT_EQ(Fw::TlmValid::VALID, this->invoke_to_TlmGet(0, largeId, timeTag, readBack));
    ASSERT_EQ(maxSize + 1, static_cast<FwSizeType>(readBack.getSize()));

    // Alone in a cycle: the value is dropped again and no empty packet is sent
    this->clearHistory();
    this->clearBuffs();
    this->invoke_to_TlmRecv(0, largeId, timeTag, buff);
    this->doRun(false);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TlmChanValueTooLarge(0, largeId, maxSize + 1);
    ASSERT_from_PktSend_SIZE(0);
    ASSERT_EQ(0u, this->m_numBuffs);

    // The warning stops at its throttle: two were emitted above
    ASSERT_GT(throttle, 2u);
    this->clearHistory();
    for (U32 n = 0; n < throttle + 5; n++) {
        this->invoke_to_TlmRecv(0, largeId, timeTag, buff);
        this->doRun(false);
    }
    ASSERT_EVENTS_SIZE(throttle - 2);
    ASSERT_EVENTS_TlmChanValueTooLarge_SIZE(throttle - 2);
    ASSERT_from_PktSend_SIZE(0);

    // CLEAR_EVENT_THROTTLE lets the warning be emitted again, up to the throttle
    this->connect_to_cmdIn(0, this->component.get_cmdIn_InputPort(0));
    this->component.set_cmdResponseOut_OutputPort(0, this->get_from_cmdResponseOut(0));
    this->clearHistory();
    this->sendCmd_CLEAR_EVENT_THROTTLE(0, cmdSeq);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->component.doDispatch());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, TlmChanComponentBase::OPCODE_CLEAR_EVENT_THROTTLE, cmdSeq, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TlmChanEventThrottleCleared_SIZE(1);
    this->clearHistory();
    for (U32 n = 0; n < throttle + 5; n++) {
        this->invoke_to_TlmRecv(0, largeId, timeTag, buff);
        this->doRun(false);
    }
    ASSERT_EVENTS_SIZE(throttle);
    ASSERT_EVENTS_TlmChanValueTooLarge_SIZE(throttle);
    ASSERT_EVENTS_TlmChanValueTooLarge(0, largeId, maxSize + 1);

    // The largest value that fits is downlinked in a packet of its own
    this->clearHistory();
    this->clearBuffs();
    buff.resetSer();
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.serializeFrom(data, maxSize, Fw::Serialization::OMIT_LENGTH));
    this->invoke_to_TlmRecv(0, largeId, timeTag, buff);
    this->doRun(true);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_EQ(1u, this->m_numBuffs);
    ASSERT_EQ(static_cast<FwSizeType>(FW_COM_BUFFER_MAX_SIZE), this->m_rcvdBuffer[0].getSize());
}

void TlmChanTester::runValueTooLargeWithCap() {
    // Like runProcGuard, this needs a per-run cap below the bucket count: the capped test executable
    if (TLMCHAN_MAX_ENTRIES_PER_RUN >= TLMCHAN_HASH_BUCKETS) {
        GTEST_SKIP() << "TLMCHAN_MAX_ENTRIES_PER_RUN (" << TLMCHAN_MAX_ENTRIES_PER_RUN << ") >= TLMCHAN_HASH_BUCKETS ("
                     << TLMCHAN_HASH_BUCKETS << "); run by the capped test";
    }
    const U32 cap = TLMCHAN_MAX_ENTRIES_PER_RUN;
    ASSERT_GT(cap, 1u);
    // One byte more than the largest value that fits in an empty packet
    const FwSizeType largeSize =
        FW_COM_BUFFER_MAX_SIZE - sizeof(FwPacketDescriptorType) - sizeof(FwChanIdType) - Fw::Time::SERIALIZED_SIZE + 1;
    ASSERT_LE(largeSize, static_cast<FwSizeType>(FW_TLM_BUFFER_MAX_SIZE));
    const FwChanIdType largeId = 0x20;
    const U8 data[FW_TLM_BUFFER_MAX_SIZE] = {};
    Fw::Time timeTag;
    Fw::TlmBuffer buff;

    // One oversized channel, processed first, and as many other channels as the cap: one update more
    // than the cap. The dropped value takes one place under the cap, so one other channel is deferred.
    this->clearBuffs();
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.serializeFrom(data, largeSize, Fw::Serialization::OMIT_LENGTH));
    this->invoke_to_TlmRecv(0, largeId, timeTag, buff);
    for (U32 n = 0; n < cap; n++) {
        this->sendBuff(static_cast<FwChanIdType>(0x3000u + n), n);
    }
    this->clearHistory();
    this->doRun(true);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_TlmChanValueTooLarge_SIZE(1);
    ASSERT_EVENTS_TlmChanValueTooLarge(0, largeId, largeSize);
    ASSERT_EVENTS_TlmChanEpochProcessingCapReached_SIZE(1);
    ASSERT_EVENTS_TlmChanEpochProcessingCapReached(0, 1u, 1u);
    ASSERT_EQ(1u, this->component.m_procCapCount);
    ASSERT_EQ(static_cast<FwChanIdType>(INTEGER_DIVISION_ROUNDED_UP(cap - 1, CHANS_PER_COMBUFFER)), this->m_numBuffs);
}

void TlmChanTester ::from_PktSend_handler(const FwIndexType portNum, Fw::ComBuffer& data, U32 context) {
    if (this->m_packetSendGateArmed.tryWait() == Os::CountingSemaphore::Status::OP_OK) {
        (void)this->m_packetSendEntered.post();
        (void)this->m_packetSendReleased.waitTimeout(Fw::TimeInterval(2, 0));
    }

    this->pushFromPortEntry_PktSend(data, context);
    this->m_bufferRecv = true;
    this->m_rcvdBuffer[this->m_numBuffs] = data;
    this->m_numBuffs++;
}

void TlmChanTester::runTask(void* argument) {
    TlmChanTester* tester = static_cast<TlmChanTester*>(argument);
    tester->doRun(false);
    (void)tester->m_runComplete.post();
}

void TlmChanTester ::from_pingOut_handler(const FwIndexType portNum, U32 key) {
    this->pushFromPortEntry_pingOut(key);
}

// ----------------------------------------------------------------------
// Helper methods
// ----------------------------------------------------------------------

bool TlmChanTester::doRun(bool check) {
    // execute run port to send packet
    this->invoke_to_Run(0, 0);
    // dispatch run message
    this->m_bufferRecv = false;
    this->component.doDispatch();
    if (check) {
        EXPECT_TRUE(this->m_bufferRecv);
    }
    return this->m_bufferRecv;
}

void TlmChanTester::checkBuff(FwChanIdType chanNum, FwChanIdType totalChan, FwChanIdType id, U32 val) {
    Fw::Time timeTag;
    Fw::SerializeStatus stat;

    static bool tlc004 = false;

    if (not tlc004) {
        REQUIREMENT("TLC-004");
        tlc004 = true;
    }

    FwChanIdType currentChan = 0;

    for (FwChanIdType packet = 0; packet < this->m_numBuffs; packet++) {
        this->m_rcvdBuffer[packet].resetDeser();
        FwPacketDescriptorType desc;
        stat = this->m_rcvdBuffer[packet].deserializeTo(desc);
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
        ASSERT_EQ(desc, static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_TELEM));

        for (FwChanIdType chan = 0; chan < CHANS_PER_COMBUFFER; chan++) {
            FwEventIdType sentId;
            stat = this->m_rcvdBuffer[packet].deserializeTo(sentId);
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);

            Fw::Time recTimeTag(TimeBase::TB_NONE, 0, 0);
            stat = this->m_rcvdBuffer[packet].deserializeTo(recTimeTag);
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
            ASSERT_TRUE(timeTag == recTimeTag);

            U32 readVal;
            stat = this->m_rcvdBuffer[packet].deserializeTo(readVal);
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);

            if (chanNum == currentChan) {
                ASSERT_EQ(id, sentId);
                ASSERT_EQ(val, readVal);
            }

            if (currentChan == (totalChan - 1)) {
                break;
            }

            currentChan++;
        }

        ASSERT_EQ(0, this->m_rcvdBuffer[packet].getDeserializeSizeLeft());
    }
}

void TlmChanTester::checkGuardEvent(U32 expectedDeferred, U32 expectedCapCount) {
    // Exactly one ProcCapReached event must have been emitted this run
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TlmChanEpochProcessingCapReached_SIZE(1);

    // Verify both event parameters
    ASSERT_EVENTS_TlmChanEpochProcessingCapReached(0, expectedDeferred, expectedCapCount);
}

void TlmChanTester::sendBuff(FwChanIdType id, U32 val) {
    Fw::TlmBuffer buff;
    Fw::TlmBuffer readBack;
    Fw::SerializeStatus stat;
    Fw::Time timeTag;
    U32 retestVal;

    buff.resetSer();
    stat = buff.serializeFrom(val);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);

    static bool tlc001 = false;

    if (not tlc001) {
        REQUIREMENT("TLC-001");
        tlc001 = true;
    }

    this->invoke_to_TlmRecv(0, id, timeTag, buff);

    static bool tlc002 = false;

    if (not tlc002) {
        REQUIREMENT("TLC-002");
        tlc002 = true;
    }

    Fw::TlmValid valid = this->invoke_to_TlmGet(0, id, timeTag, readBack);
    retestVal = 0;
    readBack.deserializeTo(retestVal);
    ASSERT_EQ(retestVal, val);
    ASSERT_EQ(valid, Fw::TlmValid::VALID);
}

void TlmChanTester::clearBuffs() {
    this->m_numBuffs = 0;
    for (FwChanIdType n = 0; n < TLMCHAN_HASH_BUCKETS; n++) {
        this->m_rcvdBuffer[n].resetSer();
    }
}

void TlmChanTester::dumpTlmEntry(TlmChan::TlmEntry* entry) {
    printf(
        "Entry "
        " Ptr: %p"
        " id: 0x%" PRI_FwChanIdType " bucket: %" PRI_FwChanIdType " next: %p\n",
        static_cast<void*>(entry), entry->id, entry->bucketNo, static_cast<void*>(entry->next));
}

void TlmChanTester::dumpHash() {
    for (FwChanIdType slot = 0; slot < TLMCHAN_NUM_TLM_HASH_SLOTS; slot++) {
        printf("Slot: %" PRI_FwChanIdType "\n", slot);
        if (this->component.m_tlmEntries[0].slots[slot]) {
            TlmChan::TlmEntry* entry = component.m_tlmEntries[0].slots[slot];
            for (FwChanIdType bucket = 0; bucket < TLMCHAN_HASH_BUCKETS; bucket++) {
                dumpTlmEntry(entry);
                if (entry->next == nullptr) {
                    break;
                } else {
                    entry = entry->next;
                }
            }
        } else {
            printf("EMPTY\n");
        }
    }
    printf("\n");
}

void TlmChanTester ::connectPorts() {
    // Run
    this->connect_to_Run(0, this->component.get_Run_InputPort(0));

    // TlmGet
    this->connect_to_TlmGet(0, this->component.get_TlmGet_InputPort(0));

    // TlmRecv
    this->connect_to_TlmRecv(0, this->component.get_TlmRecv_InputPort(0));

    // pingIn
    this->connect_to_pingIn(0, this->component.get_pingIn_InputPort(0));

    // PktSend
    if (this->m_pktSendConnected) {
        this->component.set_PktSend_OutputPort(0, this->get_from_PktSend(0));
    }

    // pingOut
    this->component.set_pingOut_OutputPort(0, this->get_from_pingOut(0));

    // Event infrastructure: wire time, event, and text event ports so that
    // log_WARNING_HI_ProcCapReached() is captured in the test event history.
    // Without these connections the event fires into unconnected ports and
    // ASSERT_EVENTS_ProcCapReached will always see an empty history.
    this->component.set_timeCaller_OutputPort(0, this->get_from_timeCaller(0));
    this->component.set_eventOut_OutputPort(0, this->get_from_eventOut(0));
}

void TlmChanTester ::initComponents() {
    this->init();
    this->component.init(QUEUE_DEPTH, INSTANCE);
}

}  // end namespace Svc
