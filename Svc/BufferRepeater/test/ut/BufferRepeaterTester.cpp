// ======================================================================
// \title  BufferRepeater.hpp
// \author lestarch
// \brief  cpp file for BufferRepeater test harness implementation class
// ======================================================================

#include "BufferRepeaterTester.hpp"
#include <algorithm>

#define INSTANCE 0
#define MAX_HISTORY_SIZE 20

namespace Svc {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

BufferRepeaterTester ::BufferRepeaterTester()
    : BufferRepeaterGTestBase("Tester", MAX_HISTORY_SIZE),
      component("BufferRepeater"),
      m_port_index_history(MAX_HISTORY_SIZE),
      m_initial_buffer(),
      m_failure(false),
      m_allocation_shortfall(0) {
    this->initComponents();
    this->connectPorts();
}

BufferRepeaterTester ::~BufferRepeaterTester() {}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void BufferRepeaterTester ::testRepeater() {
    this->component.configure(BufferRepeater::FATAL_ON_OUT_OF_MEMORY);
    m_initial_buffer.set(new U8[1024], 1024);
    for (U32 i = 0; i < m_initial_buffer.getSize(); i++) {
        m_initial_buffer.getData()[i] = static_cast<U8>(i);
    }

    invoke_to_portIn(0, m_initial_buffer);
    ASSERT_EVENTS_AllocationHardFailure_SIZE(0);
    ASSERT_EVENTS_AllocationSoftFailure_SIZE(0);
    ASSERT_from_portOut_SIZE(this->component.getNum_portOut_OutputPorts());
    // The allocator returns exactly the requested size: the smallest allocation that is accepted
    ASSERT_from_allocate_SIZE(this->component.getNum_portOut_OutputPorts());
    for (FwIndexType i = 0; i < this->component.getNum_portOut_OutputPorts(); i++) {
        ASSERT_from_allocate(i, m_initial_buffer.getSize());
    }
    ASSERT_EQ(fromPortHistory_portOut->size(), this->m_port_index_history.size());
    for (FwIndexType i = 0; i < this->component.getNum_portOut_OutputPorts(); i++) {
        FwIndexType port_index = this->m_port_index_history.at(i);
        ASSERT_EQ(i, port_index);
        Fw::Buffer buffer_under_test = this->fromPortHistory_portOut->at(i).fwBuffer;
        ASSERT_EQ(buffer_under_test.getSize(), m_initial_buffer.getSize());
        for (U32 j = 0; j < std::min(buffer_under_test.getSize(), m_initial_buffer.getSize()); j++) {
            ASSERT_EQ(buffer_under_test.getData()[j], m_initial_buffer.getData()[j])
                << "Data not copied correctly at offset: " << j;
        }
        // Deallocate allocated data
        if (buffer_under_test.getData() != nullptr) {
            delete[] buffer_under_test.getData();
        }
    }
    // Check proper deallocation
    ASSERT_from_deallocate_SIZE(1);
    ASSERT_EQ(m_initial_buffer.getData(), fromPortHistory_deallocate->at(0).fwBuffer.getData());
    ASSERT_EQ(m_initial_buffer.getSize(), fromPortHistory_deallocate->at(0).fwBuffer.getSize());
    delete[] m_initial_buffer.getData();
    m_initial_buffer.set(nullptr, 0);
}

void BufferRepeaterTester ::testFailure(BufferRepeater::BufferRepeaterFailureOption failure_option) {
    this->m_failure = true;
    this->component.configure(failure_option);
    m_initial_buffer.set(new U8[1024], 1024);

    invoke_to_portIn(0, m_initial_buffer);
    switch (failure_option) {
        case BufferRepeater::WARNING_ON_OUT_OF_MEMORY:
            ASSERT_EVENTS_AllocationHardFailure_SIZE(0);
            ASSERT_EVENTS_AllocationSoftFailure_SIZE(this->component.getNum_portOut_OutputPorts());
            break;
        case BufferRepeater::FATAL_ON_OUT_OF_MEMORY:
            ASSERT_EVENTS_AllocationHardFailure_SIZE(this->component.getNum_portOut_OutputPorts());
            ASSERT_EVENTS_AllocationSoftFailure_SIZE(0);
            break;
        // Cascade intended
        case BufferRepeater::NO_RESPONSE_ON_OUT_OF_MEMORY:
        case BufferRepeater::NUM_BUFFER_REPEATER_FAILURE_OPTIONS:
            ASSERT_EVENTS_AllocationHardFailure_SIZE(0);
            ASSERT_EVENTS_AllocationSoftFailure_SIZE(0);
            break;
    }

    ASSERT_from_portOut_SIZE(0);

    // Check proper deallocation
    ASSERT_from_deallocate_SIZE(1);
    ASSERT_EQ(m_initial_buffer.getData(), fromPortHistory_deallocate->at(0).fwBuffer.getData());
    ASSERT_EQ(m_initial_buffer.getSize(), fromPortHistory_deallocate->at(0).fwBuffer.getSize());
    delete[] m_initial_buffer.getData();
    m_initial_buffer.set(nullptr, 0);
}

void BufferRepeaterTester ::testUndersizedAllocation() {
    const FwIndexType numPorts = this->component.getNum_portOut_OutputPorts();
    const FwSizeType size = 1024;
    // Every allocation is one byte short of the incoming buffer
    this->m_allocation_shortfall = 1;
    this->component.configure(BufferRepeater::WARNING_ON_OUT_OF_MEMORY);
    m_initial_buffer.set(new U8[size], size);

    invoke_to_portIn(0, m_initial_buffer);

    ASSERT_from_portOut_SIZE(0);
    ASSERT_EVENTS_AllocationHardFailure_SIZE(0);
    ASSERT_EVENTS_AllocationSoftFailure_SIZE(numPorts);
    // Each undersized allocation is reported and returned, then the incoming buffer is returned
    ASSERT_from_allocate_SIZE(numPorts);
    ASSERT_from_deallocate_SIZE(numPorts + 1);
    for (FwIndexType i = 0; i < numPorts; i++) {
        ASSERT_from_allocate(i, size);
        ASSERT_EVENTS_AllocationSoftFailure(i, i, size);
        ASSERT_NE(fromPortHistory_deallocate->at(i).fwBuffer.getData(), m_initial_buffer.getData());
        ASSERT_EQ(fromPortHistory_deallocate->at(i).fwBuffer.getSize(), size - 1);
    }
    ASSERT_EQ(m_initial_buffer.getData(), fromPortHistory_deallocate->at(numPorts).fwBuffer.getData());
    ASSERT_EQ(m_initial_buffer.getSize(), fromPortHistory_deallocate->at(numPorts).fwBuffer.getSize());
    delete[] m_initial_buffer.getData();
    m_initial_buffer.set(nullptr, 0);
}

void BufferRepeaterTester ::testResponsePastLimit() {
    // One past the last valid response: the configuration is rejected when the first buffer arrives
    this->component.configure(BufferRepeater::NUM_BUFFER_REPEATER_FAILURE_OPTIONS);
    U8 data[1] = {0};
    m_initial_buffer.set(data, sizeof(data));

    // The response check asserts without arguments; the port index check reports the index
    ASSERT_DEATH_IF_SUPPORTED(invoke_to_portIn(0, m_initial_buffer), "BufferRepeater\\.cpp:[0-9]+\"\n");
}

void BufferRepeaterTester ::testEmptyBuffer(BufferRepeater::BufferRepeaterFailureOption failure_option,
                                            bool null_data) {
    // Any allocation request would fail and be reported per the configured response
    this->m_failure = true;
    this->component.configure(failure_option);
    if (!null_data) {
        // A valid buffer of the smallest size
        m_initial_buffer.set(new U8[1], 0);
    }

    invoke_to_portIn(0, m_initial_buffer);

    ASSERT_from_allocate_SIZE(0);
    ASSERT_from_portOut_SIZE(0);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ZeroSizeBufferDropped_SIZE(1);
    ASSERT_from_deallocate_SIZE(1);
    ASSERT_EQ(m_initial_buffer.getData(), fromPortHistory_deallocate->at(0).fwBuffer.getData());
    ASSERT_EQ(m_initial_buffer.getSize(), fromPortHistory_deallocate->at(0).fwBuffer.getSize());
    delete[] m_initial_buffer.getData();
    m_initial_buffer.set(nullptr, 0);
}

void BufferRepeaterTester ::testEmptyBufferThrottle() {
    const U32 throttle = BufferRepeaterComponentBase::EVENTID_ZEROSIZEBUFFERDROPPED_THROTTLE;
    // Any allocation request would fail and be reported
    this->m_failure = true;
    this->component.configure(BufferRepeater::WARNING_ON_OUT_OF_MEMORY);
    m_initial_buffer.set(new U8[1], 0);

    // One buffer past the throttle limit, all within the throttle interval
    for (U32 i = 0; i < throttle + 1; i++) {
        invoke_to_portIn(0, m_initial_buffer);
    }

    ASSERT_from_allocate_SIZE(0);
    ASSERT_from_portOut_SIZE(0);
    ASSERT_EVENTS_SIZE(throttle);
    ASSERT_EVENTS_ZeroSizeBufferDropped_SIZE(throttle);
    ASSERT_from_deallocate_SIZE(throttle + 1);

    // Still throttled just before the interval ends, emitted again once it has passed
    this->setTestTime(Fw::Time(59, 999999));
    invoke_to_portIn(0, m_initial_buffer);
    ASSERT_EVENTS_ZeroSizeBufferDropped_SIZE(throttle);
    this->setTestTime(Fw::Time(60, 0));
    invoke_to_portIn(0, m_initial_buffer);
    ASSERT_EVENTS_ZeroSizeBufferDropped_SIZE(throttle + 1);
    ASSERT_from_allocate_SIZE(0);
    ASSERT_from_portOut_SIZE(0);
    ASSERT_from_deallocate_SIZE(throttle + 3);
    delete[] m_initial_buffer.getData();
    m_initial_buffer.set(nullptr, 0);
}

// ----------------------------------------------------------------------
// Handlers for typed from ports
// ----------------------------------------------------------------------

Fw::Buffer BufferRepeaterTester ::from_allocate_handler(const FwIndexType portNum, FwSizeType size) {
    this->pushFromPortEntry_allocate(size);
    Fw::Buffer new_buffer;

    if (!m_failure) {
        new_buffer.set(new U8[size], size - m_allocation_shortfall);
    }
    return new_buffer;
}

void BufferRepeaterTester ::from_deallocate_handler(const FwIndexType portNum, Fw::Buffer& fwBuffer) {
    this->pushFromPortEntry_deallocate(fwBuffer);
    if (fwBuffer.getData() == m_initial_buffer.getData()) {
        return;
    }
    // Only an undersized allocation may come back besides the initial buffer
    EXPECT_GT(m_allocation_shortfall, 0U) << "Deallocated non-initial buffer";
    delete[] fwBuffer.getData();
}

void BufferRepeaterTester ::from_portOut_handler(const FwIndexType portNum, Fw::Buffer& fwBuffer) {
    this->m_port_index_history.push_back(portNum);
    this->pushFromPortEntry_portOut(fwBuffer);
    EXPECT_NE(fwBuffer.getData(), nullptr) << "Passed invalid buffer out port";
}

// ----------------------------------------------------------------------
// Helper methods
// ----------------------------------------------------------------------

void BufferRepeaterTester ::connectPorts() {
    // portIn
    this->connect_to_portIn(0, this->component.get_portIn_InputPort(0));

    // Log
    this->component.set_Log_OutputPort(0, this->get_from_Log(0));

    // LogText
    this->component.set_LogText_OutputPort(0, this->get_from_LogText(0));

    // Time
    this->component.set_Time_OutputPort(0, this->get_from_Time(0));

    // allocate
    this->component.set_allocate_OutputPort(0, this->get_from_allocate(0));

    // deallocate
    this->component.set_deallocate_OutputPort(0, this->get_from_deallocate(0));

    // portOut
    for (FwIndexType i = 0; i < this->component.getNum_portOut_OutputPorts(); ++i) {
        this->component.set_portOut_OutputPort(i, this->get_from_portOut(i));
    }
}

void BufferRepeaterTester ::initComponents() {
    this->init();
    this->component.init(INSTANCE);
}

}  // end namespace Svc
