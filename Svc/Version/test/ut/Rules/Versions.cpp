// ======================================================================
// \title  Versions.cpp
// \brief  Rule implementations for the Versions rule group (black-box)
// ======================================================================

#include <Fw/Test/UnitTest.hpp>
#include "STest/Pick/Pick.hpp"
#include "Svc/Version/test/ut/VersionTester.hpp"

namespace Svc {

// ----------------------------------------------------------------------
// Start: start-up emits framework, project and library versions
// ----------------------------------------------------------------------

bool VersionTester::Versions__Start__precondition() const {
    return true;
}

void VersionTester::Versions__Start__action() {
    this->clearHistory();
    this->component.start();
    Expect expect;
    this->expectFramework(expect, true);
    this->expectProject(expect, true);
    this->expectLibrary(expect, true);
    // Custom versions are not part of the start-up report
    ASSERT_EVENTS_SIZE(expect.events);
    ASSERT_TLM_SIZE(expect.tlm);
    ASSERT_CMD_RESPONSE_SIZE(0);
}

// ----------------------------------------------------------------------
// SetCustom: set a random custom slot
// ----------------------------------------------------------------------

bool VersionTester::Versions__SetCustom__precondition() const {
    return true;
}

void VersionTester::Versions__SetCustom__action() {
    this->setCustom(STest::Pick::startLength(0, NUM_SLOTS));
}

// ----------------------------------------------------------------------
// GetCustom: read back a random custom slot
// ----------------------------------------------------------------------

bool VersionTester::Versions__GetCustom__precondition() const {
    return true;
}

void VersionTester::Versions__GetCustom__action() {
    this->clearHistory();
    const U32 slot = STest::Pick::startLength(0, NUM_SLOTS);
    const Svc::VersionCfg::VersionEnum id(static_cast<Svc::VersionCfg::VersionEnum::T>(slot));
    Fw::String value("unwritten");
    Svc::VersionStatus status = Svc::VersionStatus::OK;
    this->invoke_to_getVersion(0, id, value, status);
    if (this->m_slots[slot].set) {
        ASSERT_STREQ(this->m_slots[slot].value.c_str(), value.toChar());
        ASSERT_EQ(this->m_slots[slot].status, status);
    } else {
        // A slot that was never set reports a failure status
        ASSERT_EQ(Svc::VersionStatus::FAILURE, status);
    }
    // A read has no side effects
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
    ASSERT_CMD_RESPONSE_SIZE(0);
}

// ----------------------------------------------------------------------
// EnableCmd: change custom version verbosity
// ----------------------------------------------------------------------

bool VersionTester::Versions__EnableCmd__precondition() const {
    return true;
}

void VersionTester::Versions__EnableCmd__action() {
    this->clearHistory();
    const bool enable = (STest::Pick::lowerUpper(0, 1) == 1);
    const U32 cmdSeq = this->m_nextCmdSeq++;
    this->sendCmd_ENABLE(0, cmdSeq, enable ? Svc::VersionEnabled::ENABLED : Svc::VersionEnabled::DISABLED);
    this->m_enabled = enable;
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_ENABLE, cmdSeq, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
}

// ----------------------------------------------------------------------
// VersionCmd: request a random version type
// ----------------------------------------------------------------------

bool VersionTester::Versions__VersionCmd__precondition() const {
    return true;
}

void VersionTester::Versions__VersionCmd__action() {
    static const Svc::VersionType::T types[] = {Svc::VersionType::PROJECT, Svc::VersionType::FRAMEWORK,
                                                Svc::VersionType::LIBRARY, Svc::VersionType::CUSTOM,
                                                Svc::VersionType::ALL};
    this->requestVersion(types[STest::Pick::startLength(0, FW_NUM_ARRAY_ELEMENTS(types))]);
}

// ----------------------------------------------------------------------
// Sched: periodic re-emission writes telemetry without events
// ----------------------------------------------------------------------

bool VersionTester::Versions__Sched__precondition() const {
    return true;
}

void VersionTester::Versions__Sched__action() {
    this->clearHistory();
    this->invoke_to_schedIn(0, STest::Pick::any());
    Expect expect;
    this->expectProject(expect, false);
    this->expectFramework(expect, false);
    this->expectLibrary(expect, false);
    this->expectCustomAll(expect, false);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(expect.tlm);
    ASSERT_CMD_RESPONSE_SIZE(0);
}

}  // namespace Svc
