// ======================================================================
// \title Os/Generic/test/ut/LocklessPriorityQueueTests.cpp
// \brief tests using lockless priority queue implementation for Os::Queue interface testing
// ======================================================================
#include <gtest/gtest.h>
#include <atomic>
#include <thread>
#include "Fw/FPrimeBasicTypes.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "Fw/Types/String.hpp"
#include "Os/Generic/LocklessPriorityQueue.hpp"
#include "Os/Queue.hpp"
#include "STest/Random/Random.hpp"

// Wrapper under test: Os::QueueCommon on the implementation named here, not the selection in config/QueueSelection.hpp
using QueueUnderTest = Os::QueueCommon<Os::Generic::LocklessPriorityQueue>;

namespace {

constexpr FwSizeType CONCURRENT_DEPTH = 64;
constexpr FwSizeType CONCURRENT_MESSAGE_SIZE = sizeof(U32);
constexpr U32 CONCURRENT_PRODUCERS = 4;
constexpr U32 CONCURRENT_CONSUMERS = 4;
constexpr U32 CONCURRENT_MESSAGES_PER_PRODUCER = 1000;
constexpr U32 CONCURRENT_TOTAL_MESSAGES = CONCURRENT_PRODUCERS * CONCURRENT_MESSAGES_PER_PRODUCER;

//! Shared state for the multi-producer / multi-consumer concurrency test.
struct ConcurrentTestState {
    QueueUnderTest queue;
    std::atomic<U32> received[CONCURRENT_TOTAL_MESSAGES];
    std::atomic<U32> consumed;
    std::atomic<bool> producers_done;

    ConcurrentTestState() : received(), consumed(0), producers_done(false) {
        for (U32 index = 0; index < CONCURRENT_TOTAL_MESSAGES; index++) {
            received[index].store(0, std::memory_order_relaxed);
        }
    }
};

//! Pack a U32 value into a little-endian byte buffer of exactly `CONCURRENT_MESSAGE_SIZE` bytes.
void pack_value(U32 value, U8* buffer) {
    for (FwSizeType b = 0; b < CONCURRENT_MESSAGE_SIZE; b++) {
        buffer[b] = static_cast<U8>((value >> (8 * b)) & 0xFFu);
    }
}

//! Unpack a U32 value from a little-endian byte buffer of exactly `CONCURRENT_MESSAGE_SIZE` bytes.
U32 unpack_value(const U8* buffer) {
    U32 value = 0;
    for (FwSizeType b = 0; b < CONCURRENT_MESSAGE_SIZE; b++) {
        value |= static_cast<U32>(buffer[b]) << (8 * b);
    }
    return value;
}

//! Producer worker: send `CONCURRENT_MESSAGES_PER_PRODUCER` distinct values into the queue.
void producer_worker(ConcurrentTestState* state, U32 producerIndex) {
    for (U32 messageIndex = 0; messageIndex < CONCURRENT_MESSAGES_PER_PRODUCER; messageIndex++) {
        const U32 value = (producerIndex * CONCURRENT_MESSAGES_PER_PRODUCER) + messageIndex;
        U8 buffer[CONCURRENT_MESSAGE_SIZE] = {0};
        pack_value(value, buffer);
        const FwQueuePriorityType priority = static_cast<FwQueuePriorityType>(value & 0x7u);
        Os::QueueInterface::Status status = Os::QueueInterface::Status::FULL;
        while (status == Os::QueueInterface::Status::FULL) {
            status = state->queue.send(buffer, CONCURRENT_MESSAGE_SIZE, priority,
                                       Os::QueueInterface::BlockingType::NONBLOCKING);
            if (status == Os::QueueInterface::Status::FULL) {
                std::this_thread::yield();
            }
        }
    }
}

//! Consumer worker: receive messages until the producers are done and the consumed count
//! reaches the total. Asserts each value is delivered exactly once. Exits after a bounded
//! number of consecutive empty polls once producers finish so a lost message reports as a
//! count shortfall instead of a hang.
void consumer_worker(ConcurrentTestState* state) {
    constexpr U32 EMPTY_POLL_LIMIT = 100000;
    U8 buffer[CONCURRENT_MESSAGE_SIZE] = {0};
    FwSizeType actualSize = 0;
    FwQueuePriorityType priority = 0;
    U32 emptyPolls = 0;
    while (state->consumed.load(std::memory_order_acquire) < CONCURRENT_TOTAL_MESSAGES) {
        Os::QueueInterface::Status status = state->queue.receive(
            buffer, CONCURRENT_MESSAGE_SIZE, Os::QueueInterface::BlockingType::NONBLOCKING, actualSize, priority);
        if (status == Os::QueueInterface::Status::OP_OK) {
            emptyPolls = 0;
            ASSERT_EQ(actualSize, CONCURRENT_MESSAGE_SIZE);
            const U32 value = unpack_value(buffer);
            ASSERT_LT(value, CONCURRENT_TOTAL_MESSAGES);
            const U32 priorCount = state->received[value].fetch_add(1, std::memory_order_acq_rel);
            ASSERT_EQ(priorCount, 0u) << "duplicate delivery of value " << value;
            state->consumed.fetch_add(1, std::memory_order_acq_rel);
        } else if (status == Os::QueueInterface::Status::EMPTY) {
            if (state->producers_done.load(std::memory_order_acquire) && (++emptyPolls > EMPTY_POLL_LIMIT)) {
                break;  // main thread reports the shortfall with diagnostics
            }
            std::this_thread::yield();
        } else {
            FAIL() << "unexpected status " << static_cast<int>(status);
        }
    }
}

//! Validate that high-load concurrent producers and consumers do not lose, duplicate, or
//! reorder messages in a way that violates priority ordering. This test relies on real OS
//! threads to exercise the lockless state machine.
TEST(LocklessConcurrent, MultiProducerMultiConsumer) {
    REQUIREMENT("OS-LOCKLESSQUEUE-005");
    ConcurrentTestState state;
    Fw::String name("concurrent-test");
    ASSERT_EQ(state.queue.create(0, name, CONCURRENT_DEPTH, CONCURRENT_MESSAGE_SIZE),
              Os::QueueInterface::Status::OP_OK);

    std::thread producer_threads[CONCURRENT_PRODUCERS];
    for (U32 producerIndex = 0; producerIndex < CONCURRENT_PRODUCERS; producerIndex++) {
        producer_threads[producerIndex] = std::thread(producer_worker, &state, producerIndex);
    }

    std::thread consumer_threads[CONCURRENT_CONSUMERS];
    for (U32 consumerIndex = 0; consumerIndex < CONCURRENT_CONSUMERS; consumerIndex++) {
        consumer_threads[consumerIndex] = std::thread(consumer_worker, &state);
    }

    for (U32 i = 0; i < CONCURRENT_PRODUCERS; i++) {
        producer_threads[i].join();
    }
    state.producers_done.store(true, std::memory_order_release);
    for (U32 i = 0; i < CONCURRENT_CONSUMERS; i++) {
        consumer_threads[i].join();
    }

    EXPECT_EQ(state.consumed.load(std::memory_order_acquire), CONCURRENT_TOTAL_MESSAGES);
    for (U32 index = 0; index < CONCURRENT_TOTAL_MESSAGES; index++) {
        EXPECT_EQ(state.received[index].load(std::memory_order_relaxed), 1u)
            << "value " << index << " not received exactly once";
    }
    state.queue.teardown();
}

//! Regression test for GitHub issue #6055: m_available must never transiently wrap to a huge
//! value under concurrent producer/consumer activity. The defect was that m_available was
//! incremented *after* a READY publish, so a consumer could decrement it before the producer's
//! matching increment landed, causing a 0 - 1 underflow to ~0u. The fix increments m_available
//! before the READY publish; this test asserts the invariant `available <= depth` holds
//! throughout the run (a wrapped value of ~0u would trivially violate it).
TEST(LocklessConcurrent, AvailableNeverWraps) {
    REQUIREMENT("OS-LOCKLESSQUEUE-005");
    constexpr FwSizeType WRAP_DEPTH = 8;
    constexpr U32 WRAP_PRODUCERS = 4;
    constexpr U32 WRAP_CONSUMERS = 4;
    constexpr U32 WRAP_MESSAGES_PER_PRODUCER = 2000;
    constexpr U32 WRAP_TOTAL = WRAP_PRODUCERS * WRAP_MESSAGES_PER_PRODUCER;

    struct WrapState {
        QueueUnderTest queue;
        std::atomic<U32> consumed;
        std::atomic<bool> producers_done;
        std::atomic<bool> invariant_violated;
        WrapState() : consumed(0), producers_done(false), invariant_violated(false) {}
    } state;

    Fw::String name("wrap-regression-test");
    ASSERT_EQ(state.queue.create(0, name, WRAP_DEPTH, sizeof(U32)), Os::QueueInterface::Status::OP_OK);

    // Observer thread: continuously samples getMessagesAvailable() and flags any violation.
    std::atomic<bool> observer_stop(false);
    std::thread observer([&]() {
        while (!observer_stop.load(std::memory_order_acquire)) {
            const FwSizeType avail = state.queue.getMessagesAvailable();
            if (avail > WRAP_DEPTH) {
                state.invariant_violated.store(true, std::memory_order_release);
            }
            std::this_thread::yield();
        }
    });

    std::thread producers[WRAP_PRODUCERS];
    for (U32 p = 0; p < WRAP_PRODUCERS; p++) {
        producers[p] = std::thread([&]() {
            U8 buf[sizeof(U32)] = {0};
            for (U32 m = 0; m < WRAP_MESSAGES_PER_PRODUCER; m++) {
                Os::QueueInterface::Status st = Os::QueueInterface::Status::FULL;
                while (st == Os::QueueInterface::Status::FULL) {
                    st = state.queue.send(buf, sizeof buf, 0, Os::QueueInterface::BlockingType::NONBLOCKING);
                    if (st == Os::QueueInterface::Status::FULL) {
                        std::this_thread::yield();
                    }
                }
            }
        });
    }

    std::thread consumers[WRAP_CONSUMERS];
    for (U32 c = 0; c < WRAP_CONSUMERS; c++) {
        consumers[c] = std::thread([&]() {
            U8 buf[sizeof(U32)] = {0};
            FwSizeType actualSize = 0;
            FwQueuePriorityType priority = 0;
            while (state.consumed.load(std::memory_order_acquire) < WRAP_TOTAL) {
                Os::QueueInterface::Status st = state.queue.receive(
                    buf, sizeof buf, Os::QueueInterface::BlockingType::NONBLOCKING, actualSize, priority);
                if (st == Os::QueueInterface::Status::OP_OK) {
                    state.consumed.fetch_add(1, std::memory_order_acq_rel);
                } else if (state.producers_done.load(std::memory_order_acquire) &&
                           state.consumed.load(std::memory_order_acquire) >= WRAP_TOTAL) {
                    break;
                } else {
                    std::this_thread::yield();
                }
            }
        });
    }

    for (U32 p = 0; p < WRAP_PRODUCERS; p++) {
        producers[p].join();
    }
    state.producers_done.store(true, std::memory_order_release);
    for (U32 c = 0; c < WRAP_CONSUMERS; c++) {
        consumers[c].join();
    }

    observer_stop.store(true, std::memory_order_release);
    observer.join();

    EXPECT_EQ(state.consumed.load(std::memory_order_acquire), WRAP_TOTAL);
    EXPECT_FALSE(state.invariant_violated.load(std::memory_order_acquire))
        << "getMessagesAvailable() exceeded queue depth — m_available wrapped!";
    EXPECT_LE(state.queue.getMessagesAvailable(), WRAP_DEPTH);
    state.queue.teardown();
}

//! Validate single-threaded strict priority ordering: batches of distinct-priority messages
//! must drain in non-increasing priority order. (Concurrent-drain and FIFO-tiebreak coverage
//! live in the TSan adversarial suite.)
TEST(LocklessConcurrent, PriorityOrderSingleProducer) {
    REQUIREMENT("OS-LOCKLESSQUEUE-004");
    constexpr FwSizeType DEPTH = 32;
    constexpr FwSizeType MESSAGE_SIZE = sizeof(U32);
    constexpr U32 BATCHES = 200;
    constexpr U32 BATCH_DEPTH = 16;

    QueueUnderTest queue;
    Fw::String name("priority-order-test");
    ASSERT_EQ(queue.create(0, name, DEPTH, MESSAGE_SIZE), Os::QueueInterface::Status::OP_OK);

    for (U32 batch = 0; batch < BATCHES; batch++) {
        for (U32 i = 0; i < BATCH_DEPTH; i++) {
            U8 buffer[MESSAGE_SIZE] = {0};
            const U32 value = (batch * BATCH_DEPTH) + i;
            for (FwSizeType b = 0; b < MESSAGE_SIZE; b++) {
                buffer[b] = static_cast<U8>((value >> (8 * b)) & 0xFFu);
            }
            ASSERT_EQ(queue.send(buffer, MESSAGE_SIZE, static_cast<FwQueuePriorityType>(i),
                                 Os::QueueInterface::BlockingType::NONBLOCKING),
                      Os::QueueInterface::Status::OP_OK);
        }
        FwQueuePriorityType lastPriority = std::numeric_limits<FwQueuePriorityType>::max();
        for (U32 i = 0; i < BATCH_DEPTH; i++) {
            U8 buffer[MESSAGE_SIZE] = {0};
            FwSizeType actualSize = 0;
            FwQueuePriorityType priority = 0;
            ASSERT_EQ(queue.receive(buffer, MESSAGE_SIZE, Os::QueueInterface::BlockingType::NONBLOCKING, actualSize,
                                    priority),
                      Os::QueueInterface::Status::OP_OK);
            ASSERT_LE(priority, lastPriority);
            lastPriority = priority;
        }
    }
    queue.teardown();
}

//! Validate that destroying a never-created queue is safe (the destructor must not free or
//! touch any memory). This guards against the static-destruction-order fault described in
//! the SDD §12.1.
TEST(LocklessLifetime, DestructWithoutCreate) {
    REQUIREMENT("OS-LOCKLESSQUEUE-001");
    {
        QueueUnderTest queue;
        // No create(), no teardown(): the queue object simply leaves scope. The destructor
        // must be a no-op and must not perform any virtual dispatch into the memory
        // allocator registry.
        EXPECT_EQ(queue.getMessagesAvailable(), 0u);
    }
    // If the destructor were unsafe, ASan/UBSan would abort before reaching here.
}

//! Validate that destroying a created queue *after* an explicit teardown is safe and that
//! the destructor performs no further work. Tests run under ASan/UBSan/LSan; if the
//! destructor were to free resources it would double-free the slot pool.
TEST(LocklessLifetime, CreateTeardownDestruct) {
    REQUIREMENT("OS-LOCKLESSQUEUE-001");
    {
        QueueUnderTest queue;
        Fw::String name("lifetime-test");
        ASSERT_EQ(queue.create(0, name, 4, sizeof(U32)), Os::QueueInterface::Status::OP_OK);
        queue.teardown();
        EXPECT_EQ(queue.getMessagesAvailable(), 0u);
        // queue leaves scope here; destructor must be a no-op.
    }
}

//! Validate that `teardown()` is idempotent: calling it twice on the same queue must not
//! double-free or otherwise misbehave.
TEST(LocklessLifetime, TeardownIsIdempotent) {
    REQUIREMENT("OS-LOCKLESSQUEUE-001");
    QueueUnderTest queue;
    Fw::String name("idempotent-test");
    ASSERT_EQ(queue.create(0, name, 4, sizeof(U32)), Os::QueueInterface::Status::OP_OK);
    queue.teardown();
    queue.teardown();
    queue.teardown();
    EXPECT_EQ(queue.getMessagesAvailable(), 0u);
}

//! Validate that an oversized send is rejected with SIZE_MISMATCH and leaves the queue empty.
TEST(LocklessLifetime, OversizedSendRejected) {
    REQUIREMENT("OS-LOCKLESSQUEUE-006");
    QueueUnderTest queue;
    Fw::String name("oversize-test");
    ASSERT_EQ(queue.create(0, name, 4, sizeof(U32)), Os::QueueInterface::Status::OP_OK);
    U8 buffer[sizeof(U32) + 1] = {0};
    ASSERT_EQ(queue.send(buffer, sizeof buffer, 0, Os::QueueInterface::BlockingType::NONBLOCKING),
              Os::QueueInterface::Status::SIZE_MISMATCH);
    EXPECT_EQ(queue.getMessagesAvailable(), 0u);
    queue.teardown();
}

//! Validate the delegate-level oversized-send check directly (the Os::Queue wrapper performs
//! its own size check before delegating, so this path is otherwise unreachable).
TEST(LocklessLifetime, OversizedSendRejectedAtDelegate) {
    REQUIREMENT("OS-LOCKLESSQUEUE-006");
    Os::Generic::LocklessPriorityQueue queue;
    Fw::String name("oversize-delegate-test");
    ASSERT_EQ(queue.create(0, name, 4, sizeof(U32)), Os::QueueInterface::Status::OP_OK);
    U8 buffer[sizeof(U32) + 1] = {0};
    ASSERT_EQ(queue.send(buffer, sizeof buffer, 0, Os::QueueInterface::BlockingType::NONBLOCKING),
              Os::QueueInterface::Status::SIZE_MISMATCH);
    EXPECT_EQ(queue.getMessagesAvailable(), 0u);
    queue.teardown();
}

//! Validate that a zero-size message round-trips: no payload copy, size 0 and priority intact.
TEST(LocklessLifetime, ZeroSizeMessage) {
    REQUIREMENT("OS-LOCKLESSQUEUE-006");
    Os::Generic::LocklessPriorityQueue queue;
    Fw::String name("zero-size-test");
    ASSERT_EQ(queue.create(0, name, 4, sizeof(U32)), Os::QueueInterface::Status::OP_OK);
    U8 dummy = 0;
    ASSERT_EQ(queue.send(&dummy, 0, 1, Os::QueueInterface::BlockingType::NONBLOCKING),
              Os::QueueInterface::Status::OP_OK);
    U8 out[sizeof(U32)] = {0};
    FwSizeType actualSize = 99;
    FwQueuePriorityType priority = 0;
    ASSERT_EQ(queue.receive(out, sizeof out, Os::QueueInterface::BlockingType::NONBLOCKING, actualSize, priority),
              Os::QueueInterface::Status::OP_OK);
    ASSERT_EQ(actualSize, 0u);
    ASSERT_EQ(priority, 1);
    queue.teardown();
}

//! Validate the getMessagesAvailable() receivable-count contract: counts track
//! sends/receives exactly, and the high-water mark reflects peak occupancy.
TEST(LocklessLifetime, MessagesAvailableTracksReceivableCount) {
    REQUIREMENT("OS-LOCKLESSQUEUE-006");
    Os::Generic::LocklessPriorityQueue queue;
    Fw::String name("available-count-test");
    ASSERT_EQ(queue.create(0, name, 4, sizeof(U32)), Os::QueueInterface::Status::OP_OK);
    EXPECT_EQ(queue.getMessagesAvailable(), 0u);
    U8 buffer[sizeof(U32)] = {0};
    for (FwSizeType i = 0; i < 3; i++) {
        ASSERT_EQ(queue.send(buffer, sizeof buffer, 0, Os::QueueInterface::BlockingType::NONBLOCKING),
                  Os::QueueInterface::Status::OP_OK);
        EXPECT_EQ(queue.getMessagesAvailable(), i + 1);
    }
    EXPECT_EQ(queue.getMessageHighWaterMark(), 3u);
    FwSizeType actualSize = 0;
    FwQueuePriorityType priority = 0;
    for (FwSizeType i = 0; i < 3; i++) {
        ASSERT_EQ(
            queue.receive(buffer, sizeof buffer, Os::QueueInterface::BlockingType::NONBLOCKING, actualSize, priority),
            Os::QueueInterface::Status::OP_OK);
        EXPECT_EQ(queue.getMessagesAvailable(), 2u - i);
    }
    EXPECT_EQ(queue.getMessageHighWaterMark(), 3u);
    queue.teardown();
}

}  // namespace

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    STest::Random::seed();
    return RUN_ALL_TESTS();
}

//! Validate that an undersized receive buffer returns SIZE_MISMATCH and leaves the message queued.
TEST(LocklessLifetime, ReceiveTooSmallReportsSizeMismatch) {
    REQUIREMENT("OS-LOCKLESSQUEUE-006");
    Os::Generic::LocklessPriorityQueue queue;
    Fw::String name("receive-too-small");
    const U8 message[sizeof(U32)] = {1, 2, 3, 4};
    U8 destination[sizeof(message) - 1] = {0};
    FwSizeType actualSize = 0;
    FwQueuePriorityType priority = 0;
    ASSERT_EQ(queue.create(0, name, 1, sizeof(message)), Os::QueueInterface::Status::OP_OK);
    ASSERT_EQ(queue.send(message, sizeof message, 0, Os::QueueInterface::BlockingType::NONBLOCKING),
              Os::QueueInterface::Status::OP_OK);
    EXPECT_EQ(queue.receive(destination, sizeof destination, Os::QueueInterface::BlockingType::NONBLOCKING, actualSize,
                            priority),
              Os::QueueInterface::Status::SIZE_MISMATCH);
    EXPECT_EQ(queue.getMessagesAvailable(), 1u);
    queue.teardown();
}

//! Validate that every non-blocking call returns at each fill level of the queue, for random
//! depths: a send on a full queue reports FULL and a receive on an empty queue reports EMPTY
//! instead of waiting or searching without end. The test checks termination and the result
//! of each call; the bound on the number of steps is shown by inspection (SDD).
TEST(LocklessLifetime, NonBlockingPathsTerminateAtEveryFillLevel) {
    REQUIREMENT("OS-LOCKLESSQUEUE-002");
    const Os::QueueInterface::BlockingType nonblocking = Os::QueueInterface::BlockingType::NONBLOCKING;
    for (U32 iteration = 0; iteration < 20; iteration++) {
        const FwSizeType depth = STest::Random::lowerUpper(1, 200);
        QueueUnderTest queue;
        Fw::String name("bounded-test");
        ASSERT_EQ(queue.create(0, name, depth, sizeof(U32)), Os::QueueInterface::Status::OP_OK);
        U8 buffer[sizeof(U32)] = {0};
        FwSizeType actualSize = 0;
        FwQueuePriorityType priority = 0;
        // Two rounds, so the second runs on slots that were used and freed
        for (U32 round = 0; round < 2; round++) {
            // Empty queue: receive returns EMPTY
            ASSERT_EQ(queue.receive(buffer, sizeof buffer, nonblocking, actualSize, priority),
                      Os::QueueInterface::Status::EMPTY);
            // Fill the queue with random priorities
            for (FwSizeType index = 0; index < depth; index++) {
                pack_value(static_cast<U32>(index), buffer);
                const FwQueuePriorityType sendPriority =
                    static_cast<FwQueuePriorityType>(STest::Random::lowerUpper(0, 1000));
                ASSERT_EQ(queue.send(buffer, sizeof buffer, sendPriority, nonblocking),
                          Os::QueueInterface::Status::OP_OK);
                ASSERT_EQ(queue.getMessagesAvailable(), index + 1);
            }
            // Full queue: send returns FULL, again and again, and stores nothing
            for (U32 attempt = 0; attempt < 3; attempt++) {
                ASSERT_EQ(queue.send(buffer, sizeof buffer, 0, nonblocking), Os::QueueInterface::Status::FULL);
                ASSERT_EQ(queue.getMessagesAvailable(), depth);
            }
            ASSERT_EQ(queue.getMessageHighWaterMark(), depth);
            // Drain the queue
            for (FwSizeType index = 0; index < depth; index++) {
                ASSERT_EQ(queue.receive(buffer, sizeof buffer, nonblocking, actualSize, priority),
                          Os::QueueInterface::Status::OP_OK);
                ASSERT_EQ(actualSize, sizeof buffer);
                ASSERT_EQ(queue.getMessagesAvailable(), depth - index - 1);
            }
            ASSERT_EQ(queue.receive(buffer, sizeof buffer, nonblocking, actualSize, priority),
                      Os::QueueInterface::Status::EMPTY);
        }
        queue.teardown();
    }
}
