// ======================================================================
// \title  StaticMemory.hpp
// \author mstarch
// \brief  cpp file for StaticMemory test harness implementation class
//
// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================
#include "StaticMemoryTester.hpp"

#define INSTANCE 0
#define MAX_HISTORY_SIZE 10

namespace Svc {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

StaticMemoryTester ::StaticMemoryTester()
    : StaticMemoryGTestBase("Tester", MAX_HISTORY_SIZE), component("StaticMemory") {
    this->initComponents();
    this->connectPorts();
}

StaticMemoryTester ::~StaticMemoryTester() {}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void StaticMemoryTester ::test_allocate() {
    Fw::Buffer allocations[StaticMemoryComponentBase::NUM_BUFFERALLOCATE_INPUT_PORTS];
    for (U32 i = 0; i < StaticMemoryComponentBase::NUM_BUFFERALLOCATE_INPUT_PORTS; i++) {
        U32 random_size = STest::Pick::lowerUpper(1, StaticMemoryConfig::STATIC_MEMORY_ALLOCATION_SIZE);
        allocations[i] = invoke_to_bufferAllocate(i, random_size);
        // Test allocated, correct pointer
        ASSERT_TRUE(component.m_allocated[i]) << "Did not mark buffer as allocated";
        ASSERT_EQ(allocations[i].getData(), component.m_static_memory[i]) << "Sent incorrect buffer";
        ASSERT_GE(allocations[i].getSize(), random_size) << "Did not allocate enough";
    }
    for (U32 i = 0; i < StaticMemoryComponentBase::NUM_BUFFERALLOCATE_INPUT_PORTS; i++) {
        // Advance the data pointer and set size to zero to ensure user can modify these values
        allocations[i].advance(1);
        allocations[i].setSize(0);
        invoke_to_bufferDeallocate(i, allocations[i]);
        // Test allocated, correct pointer
        ASSERT_FALSE(component.m_allocated[i]) << "Did not mark buffer as allocated";
    }
}

void StaticMemoryTester ::test_allocation_size_limit() {
    const FwSizeType limit = StaticMemoryConfig::STATIC_MEMORY_ALLOCATION_SIZE;
    const FwIndexType port = static_cast<FwIndexType>(
        STest::Pick::startLength(0, StaticMemoryComponentBase::NUM_BUFFERALLOCATE_INPUT_PORTS));

    // One past the limit: a block cannot hold the request and must not be handed out
    ASSERT_DEATH_IF_SUPPORTED(invoke_to_bufferAllocate(port, limit + 1), "StaticMemoryComponentImpl.cpp");
    ASSERT_FALSE(component.m_allocated[port]);

    // At the limit: the whole block is returned
    Fw::Buffer buffer = invoke_to_bufferAllocate(port, limit);
    ASSERT_TRUE(component.m_allocated[port]);
    ASSERT_EQ(buffer.getData(), component.m_static_memory[port]);
    ASSERT_EQ(buffer.getSize(), limit);

    // Returning one byte more than the block holds is rejected, the whole block is accepted
    Fw::Buffer oversized(buffer.getData(), limit + 1);
    ASSERT_DEATH_IF_SUPPORTED(invoke_to_bufferDeallocate(port, oversized), "StaticMemoryComponentImpl.cpp");
    invoke_to_bufferDeallocate(port, buffer);
    ASSERT_FALSE(component.m_allocated[port]);
}

void StaticMemoryTester ::test_allocation_exhaustion() {
    const FwSizeType size = STest::Pick::lowerUpper(1, StaticMemoryConfig::STATIC_MEMORY_ALLOCATION_SIZE);
    Fw::Buffer allocations[StaticMemoryComponentBase::NUM_BUFFERALLOCATE_INPUT_PORTS];

    // At the limit: every block can be held at the same time, each with its own memory
    for (FwIndexType i = 0; i < StaticMemoryComponentBase::NUM_BUFFERALLOCATE_INPUT_PORTS; i++) {
        allocations[i] = invoke_to_bufferAllocate(i, size);
        ASSERT_TRUE(component.m_allocated[i]);
        ASSERT_EQ(allocations[i].getData(), component.m_static_memory[i]);
        ASSERT_EQ(allocations[i].getSize(), static_cast<FwSizeType>(StaticMemoryConfig::STATIC_MEMORY_ALLOCATION_SIZE));
    }

    // One past the limit: no block is left, so a further request on any port is rejected
    for (FwIndexType i = 0; i < StaticMemoryComponentBase::NUM_BUFFERALLOCATE_INPUT_PORTS; i++) {
        ASSERT_DEATH_IF_SUPPORTED(invoke_to_bufferAllocate(i, size), "StaticMemoryComponentImpl.cpp");
        ASSERT_TRUE(component.m_allocated[i]);
    }

    // A returned block can be allocated again while the others stay held
    const FwIndexType reused = static_cast<FwIndexType>(
        STest::Pick::startLength(0, StaticMemoryComponentBase::NUM_BUFFERALLOCATE_INPUT_PORTS));
    invoke_to_bufferDeallocate(reused, allocations[reused]);
    ASSERT_FALSE(component.m_allocated[reused]);
    allocations[reused] = invoke_to_bufferAllocate(reused, size);
    ASSERT_EQ(allocations[reused].getData(), component.m_static_memory[reused]);
    for (FwIndexType i = 0; i < StaticMemoryComponentBase::NUM_BUFFERALLOCATE_INPUT_PORTS; i++) {
        ASSERT_TRUE(component.m_allocated[i]);
    }
}

// ----------------------------------------------------------------------
// Helper methods
// ----------------------------------------------------------------------

void StaticMemoryTester ::connectPorts() {
    // bufferDeallocate
    for (FwIndexType i = 0; i < StaticMemoryComponentBase::NUM_BUFFERALLOCATE_INPUT_PORTS; ++i) {
        this->connect_to_bufferDeallocate(i, this->component.get_bufferDeallocate_InputPort(i));
    }

    // bufferAllocate
    for (FwIndexType i = 0; i < StaticMemoryComponentBase::NUM_BUFFERALLOCATE_INPUT_PORTS; ++i) {
        this->connect_to_bufferAllocate(i, this->component.get_bufferAllocate_InputPort(i));
    }
}

void StaticMemoryTester ::initComponents() {
    this->init();
    this->component.init(INSTANCE);
}

}  // end namespace Svc
