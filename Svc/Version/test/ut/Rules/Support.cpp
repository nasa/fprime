// ======================================================================
// \title  Support.cpp
// \brief  Set-up, helpers and scenario of the black-box, rules-based tests of Svc::Version
// ======================================================================

#include "Svc/Version/test/ut/VersionTester.hpp"

#include <Fw/Test/UnitTest.hpp>
#include <algorithm>
#include <string>
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "versions/version.hpp"

namespace Svc {

constexpr FwOpcodeType VersionTester::OPCODE_ENABLE;
constexpr FwOpcodeType VersionTester::OPCODE_VERSION;
constexpr U32 VersionTester::NUM_SLOTS;
constexpr U32 VersionTester::NUM_LIBRARY_CHANNELS;

// ----------------------------------------------------------------------
// Set-up
// ----------------------------------------------------------------------

void VersionTester::rulesSetUp(bool enable) {
    this->m_enabled = enable;
    this->m_nextCmdSeq = 0;
    this->m_nextValue = 0;
    this->component.config(enable);
}

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

void VersionTester::setCustom(U32 slot) {
    ASSERT_LT(slot, NUM_SLOTS);
    this->clearHistory();
    const Svc::VersionCfg::VersionEnum id(static_cast<Svc::VersionCfg::VersionEnum::T>(slot));
    Fw::String value;
    value.format("ver-%" PRIu32 "-%" PRIu32, slot, this->m_nextValue++);
    Svc::VersionStatus status = ((this->m_nextValue % 2) == 0) ? Svc::VersionStatus::OK : Svc::VersionStatus::FAILURE;
    this->m_slots[slot].set = true;
    this->m_slots[slot].value = value.toChar();
    this->m_slots[slot].status = status;

    this->invoke_to_setVersion(0, id, value, status);

    // A set always produces the event; the channel is written only when verbosity is enabled
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CustomVersions_SIZE(1);
    ASSERT_EVENTS_CustomVersions(0, id, value.toChar());
    if (this->m_enabled) {
        ASSERT_TLM_SIZE(1);
        this->checkCustomTlm(slot);
    } else {
        ASSERT_TLM_SIZE(0);
    }
    ASSERT_CMD_RESPONSE_SIZE(0);
}

void VersionTester::requestVersion(Svc::VersionType type) {
    this->clearHistory();
    const U32 cmdSeq = this->m_nextCmdSeq++;
    this->sendCmd_VERSION(0, cmdSeq, type);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_VERSION, cmdSeq, Fw::CmdResponse::OK);

    Expect expect;
    switch (type.e) {
        case Svc::VersionType::PROJECT:
            this->expectProject(expect, true);
            break;
        case Svc::VersionType::FRAMEWORK:
            this->expectFramework(expect, true);
            break;
        case Svc::VersionType::LIBRARY:
            this->expectLibrary(expect, true);
            break;
        case Svc::VersionType::CUSTOM:
            this->expectCustomAll(expect, true);
            break;
        case Svc::VersionType::ALL:
            this->expectProject(expect, true);
            this->expectFramework(expect, true);
            this->expectLibrary(expect, true);
            this->expectCustomAll(expect, true);
            break;
        default:
            FAIL() << "Unexpected version type " << type.e;
    }
    ASSERT_EVENTS_SIZE(expect.events);
    ASSERT_TLM_SIZE(expect.tlm);
}

void VersionTester::expectFramework(Expect& expect, bool event) {
    ASSERT_EVENTS_FrameworkVersion_SIZE(event ? 1 : 0);
    if (event) {
        ASSERT_EVENTS_FrameworkVersion(0, Project::Version::FRAMEWORK_VERSION);
        expect.events++;
    }
    ASSERT_TLM_FrameworkVersion_SIZE(1);
    ASSERT_TLM_FrameworkVersion(0, Project::Version::FRAMEWORK_VERSION);
    expect.tlm++;
}

void VersionTester::expectProject(Expect& expect, bool event) {
    ASSERT_EVENTS_ProjectVersion_SIZE(event ? 1 : 0);
    if (event) {
        ASSERT_EVENTS_ProjectVersion(0, Project::Version::PROJECT_VERSION);
        expect.events++;
    }
    ASSERT_TLM_ProjectVersion_SIZE(1);
    ASSERT_TLM_ProjectVersion(0, Project::Version::PROJECT_VERSION);
    expect.tlm++;
}

void VersionTester::expectLibrary(Expect& expect, bool event) {
    const U32 count = static_cast<U32>(Project::Version::LIBRARY_VERSIONS_COUNT);
    // Every library version gets an event, but only the first ten have a channel
    ASSERT_EVENTS_LibraryVersions_SIZE(event ? count : 0);
    for (U32 i = 0; i < count; i++) {
        if (event) {
            ASSERT_EVENTS_LibraryVersions(i, Project::Version::LIBRARY_VERSIONS[i]);
            expect.events++;
        }
        if (i < NUM_LIBRARY_CHANNELS) {
            this->checkLibraryTlm(i);
            expect.tlm++;
        }
    }
}

void VersionTester::expectCustomAll(Expect& expect, bool event) {
    U32 populated = 0;
    for (U32 slot = 0; slot < NUM_SLOTS; slot++) {
        if (!this->m_slots[slot].set) {
            continue;
        }
        if (event) {
            const Svc::VersionCfg::VersionEnum id(static_cast<Svc::VersionCfg::VersionEnum::T>(slot));
            ASSERT_EVENTS_CustomVersions(populated, id, this->m_slots[slot].value.c_str());
            expect.events++;
        }
        if (this->m_enabled) {
            this->checkCustomTlm(slot);
            expect.tlm++;
        }
        populated++;
    }
    ASSERT_EVENTS_CustomVersions_SIZE(event ? populated : 0);
}

// Expands to the check of one numbered telemetry channel
#define VERSION_RULES_TLM_CASE(PREFIX, SLOT, CHANNEL, VALUE) \
    case SLOT:                                               \
        ASSERT_TLM_##PREFIX##CHANNEL##_SIZE(1);              \
        ASSERT_TLM_##PREFIX##CHANNEL(0, VALUE);              \
        break;

void VersionTester::checkCustomTlm(U32 slot) {
    ASSERT_LT(slot, NUM_SLOTS);
    const Svc::CustomVersionDb expected(
        Svc::VersionCfg::VersionEnum(static_cast<Svc::VersionCfg::VersionEnum::T>(slot)),
        Fw::String(this->m_slots[slot].value.c_str()), this->m_slots[slot].status);
    // Enumerator N is reported on channel CustomVersion(N+1)
    switch (slot) {
        VERSION_RULES_TLM_CASE(CustomVersion, 0, 01, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 1, 02, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 2, 03, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 3, 04, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 4, 05, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 5, 06, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 6, 07, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 7, 08, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 8, 09, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 9, 10, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 10, 11, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 11, 12, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 12, 13, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 13, 14, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 14, 15, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 15, 16, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 16, 17, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 17, 18, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 18, 19, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 19, 20, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 20, 21, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 21, 22, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 22, 23, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 23, 24, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 24, 25, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 25, 26, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 26, 27, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 27, 28, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 28, 29, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 29, 30, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 30, 31, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 31, 32, expected)
        default:
            FAIL() << "No telemetry channel for custom slot " << slot;
    }
}

void VersionTester::checkLibraryTlm(U32 index) {
    const char* const expected = Project::Version::LIBRARY_VERSIONS[index];
    switch (index) {
        VERSION_RULES_TLM_CASE(LibraryVersion, 0, 01, expected)
        VERSION_RULES_TLM_CASE(LibraryVersion, 1, 02, expected)
        VERSION_RULES_TLM_CASE(LibraryVersion, 2, 03, expected)
        VERSION_RULES_TLM_CASE(LibraryVersion, 3, 04, expected)
        VERSION_RULES_TLM_CASE(LibraryVersion, 4, 05, expected)
        VERSION_RULES_TLM_CASE(LibraryVersion, 5, 06, expected)
        VERSION_RULES_TLM_CASE(LibraryVersion, 6, 07, expected)
        VERSION_RULES_TLM_CASE(LibraryVersion, 7, 08, expected)
        VERSION_RULES_TLM_CASE(LibraryVersion, 8, 09, expected)
        VERSION_RULES_TLM_CASE(LibraryVersion, 9, 10, expected)
        default:
            FAIL() << "No telemetry channel for library version " << index;
    }
}

void VersionTester::runRandomScenario(U32 steps) {
    Versions__Start start;
    Versions__SetCustom setCustomRule;
    Versions__GetCustom getCustom;
    Versions__EnableCmd enableCmd;
    Versions__VersionCmd versionCmd;
    Versions__Sched sched;
    STest::Rule<VersionTester>* rules[] = {&start, &setCustomRule, &getCustom, &enableCmd, &versionCmd, &sched};
    STest::RandomScenario<VersionTester> random("Random Versions rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<VersionTester> bounded("Bounded random Versions rules", random, steps);
    const U32 applied = bounded.run(*this);
    ASSERT_EQ(steps, applied);
}

void VersionTester::runAllSlots() {
    for (U32 slot = 0; slot < NUM_SLOTS; slot++) {
        this->setCustom(slot);
    }
    this->requestVersion(Svc::VersionType::CUSTOM);
    this->requestVersion(Svc::VersionType::ALL);
    this->requestVersion(Svc::VersionType::LIBRARY);
    this->requestVersion(Svc::VersionType::FRAMEWORK);
    this->requestVersion(Svc::VersionType::PROJECT);
}

void VersionTester::runSlotLimit() {
    // At the limit: the last configured slot is stored, reported and read back
    const U32 last = NUM_SLOTS - 1;
    this->setCustom(last);
    const Svc::VersionCfg::VersionEnum lastId(static_cast<Svc::VersionCfg::VersionEnum::T>(last));
    Fw::String value;
    Svc::VersionStatus status;
    this->invoke_to_getVersion(0, lastId, value, status);
    ASSERT_STREQ(this->m_slots[last].value.c_str(), value.toChar());
    ASSERT_EQ(this->m_slots[last].status, status);
    this->requestVersion(Svc::VersionType::CUSTOM);

    // One past the limit: there is no such slot to set or get
    // The enumeration type rejects the value itself, so it is stored directly to reach the component.
    // When the slot count is a power of two the enumeration cannot hold the value at all, and there
    // is nothing to test.
    U32 onePastSlot = NUM_SLOTS;
    if ((onePastSlot & (onePastSlot - 1)) == 0) {
        return;
    }
    Svc::VersionCfg::VersionEnum onePast;
    onePast.e = static_cast<Svc::VersionCfg::VersionEnum::T>(onePastSlot);
    // The component guards the slot with a validity assert followed by a range assert. Both report the
    // rejected identifier, and the validity assert fires first: the test covers the pair, not each one.
    const std::string slotAssert = "Version\\.cpp:[0-9]+\" " + std::to_string(NUM_SLOTS) + "\n";
    ASSERT_DEATH_IF_SUPPORTED(this->invoke_to_setVersion(0, onePast, value, status), slotAssert);
    ASSERT_DEATH_IF_SUPPORTED(this->invoke_to_getVersion(0, onePast, value, status), slotAssert);
}

}  // namespace Svc
