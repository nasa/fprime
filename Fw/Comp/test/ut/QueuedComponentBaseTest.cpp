// ======================================================================
// \title  QueuedComponentBaseTest.cpp
// \brief  Unit tests for the memory allocation identifier of QueuedComponentBase queues
// ======================================================================

#include <gtest/gtest.h>
#include <Fw/Comp/QueuedComponentBase.hpp>
#include <Fw/FPrimeBasicTypes.hpp>
#include <Fw/Types/Assert.hpp>
#include <Fw/Types/MallocAllocator.hpp>
#include <Fw/Types/MemAllocator.hpp>
#include <Os/Os.hpp>

namespace {

constexpr FwEnumStoreType INSTANCE = 0x100;
constexpr FwEnumStoreType CUSTOM_IDENTIFIER = 42;
constexpr FwSizeType QUEUE_DEPTH = 4;
constexpr FwSizeType MESSAGE_SIZE = 8;

//! Allocator that records the identifiers it is called with and delegates to malloc
class RecordingAllocator : public Fw::MemAllocator {
  public:
    RecordingAllocator()
        : Fw::MemAllocator(),
          m_expected(0),
          m_allocations(0),
          m_deallocations(0),
          m_allocateMismatch(false),
          m_deallocateMismatch(false) {}

    void* allocate(const FwEnumStoreType identifier,
                   FwSizeType& size,
                   bool& recoverable,
                   FwSizeType alignment) override {
        this->m_allocations++;
        this->m_allocateMismatch = this->m_allocateMismatch || (identifier != this->m_expected);
        return this->m_delegate.allocate(identifier, size, recoverable, alignment);
    }

    void deallocate(const FwEnumStoreType identifier, void* ptr) override {
        this->m_deallocations++;
        this->m_deallocateMismatch = this->m_deallocateMismatch || (identifier != this->m_expected);
        this->m_delegate.deallocate(identifier, ptr);
    }

    void reset(FwEnumStoreType expected) {
        this->m_expected = expected;
        this->m_allocations = 0;
        this->m_deallocations = 0;
        this->m_allocateMismatch = false;
        this->m_deallocateMismatch = false;
    }

    FwEnumStoreType m_expected;  //!< identifier every call is expected to use
    FwSizeType m_allocations;    //!< number of allocate() calls
    FwSizeType m_deallocations;  //!< number of deallocate() calls
    bool m_allocateMismatch;     //!< true if an allocate() call used another identifier
    bool m_deallocateMismatch;   //!< true if a deallocate() call used another identifier

  private:
    Fw::MallocAllocator m_delegate;
};

//! Minimal queued component exposing the protected queue creation
class TestQueuedComponent : public Fw::QueuedComponentBase {
  public:
    TestQueuedComponent() : Fw::QueuedComponentBase("TestQueuedComponent") {}

    Os::Queue::Status initAndCreateQueue() {
        this->init(INSTANCE);
        return this->createQueue(QUEUE_DEPTH, MESSAGE_SIZE);
    }

  protected:
    MsgDispatchStatus doDispatch() override { return MSG_DISPATCH_EMPTY; }
};

RecordingAllocator s_allocator;

void createAndTeardown(TestQueuedComponent& component, FwEnumStoreType expected) {
    s_allocator.reset(expected);
    ASSERT_EQ(component.initAndCreateQueue(), Os::Queue::Status::OP_OK);
    component.deinit();
    ASSERT_GT(s_allocator.m_allocations, 0);
    ASSERT_EQ(s_allocator.m_allocations, s_allocator.m_deallocations);
    ASSERT_FALSE(s_allocator.m_allocateMismatch);
    ASSERT_FALSE(s_allocator.m_deallocateMismatch);
}

}  // namespace

TEST(QueuedComponentBase, QueueUsesInstanceIdentifierByDefault) {
    TestQueuedComponent component;
    createAndTeardown(component, INSTANCE);
}

TEST(QueuedComponentBase, QueueUsesCustomIdentifierWhenSet) {
    TestQueuedComponent component;
    component.setMemAllocIdentifier(CUSTOM_IDENTIFIER);
    createAndTeardown(component, CUSTOM_IDENTIFIER);
}

TEST(QueuedComponentBase, SetMemAllocIdentifierAfterQueueCreationAsserts) {
#if FW_ASSERT_LEVEL == FW_NO_ASSERT
    GTEST_SKIP() << "Assertions are compiled out";
#endif
    TestQueuedComponent component;
    s_allocator.reset(INSTANCE);
    ASSERT_EQ(component.initAndCreateQueue(), Os::Queue::Status::OP_OK);
    EXPECT_DEATH(component.setMemAllocIdentifier(CUSTOM_IDENTIFIER), ".*");
    component.deinit();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    Os::init();
    Fw::MemAllocatorRegistry::getInstance().registerAllocator(
        Fw::MemoryAllocation::MemoryAllocatorType::OS_GENERIC_PRIORITY_QUEUE, s_allocator);
    return RUN_ALL_TESTS();
}
