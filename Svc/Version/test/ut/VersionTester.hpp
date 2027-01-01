// ======================================================================
// \title  VersionTester.hpp
// \author sreddy
// \brief  hpp file for Version component test harness implementation class
// ======================================================================

#ifndef Svc_VersionTester_HPP
#define Svc_VersionTester_HPP

#include <string>
#include "Svc/Version/Version.hpp"
#include "Svc/Version/VersionGTestBase.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

namespace Svc {

class VersionTester : public VersionGTestBase {
  public:
    // ----------------------------------------------------------------------
    // Constants
    // ----------------------------------------------------------------------

    // Maximum size of histories storing events, telemetry, and port outputs
    static const FwSizeType MAX_HISTORY_SIZE = 100;

    // Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;

  public:
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

    //! Construct object VersionTester
    VersionTester();

    //! Destroy object VersionTester
    ~VersionTester();

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    //! test startup EVR
    void test_startup();

    //! test enable command
    void test_enable();

    //! test version command
    void test_versions();
    //! test VERSION CUSTOM/ALL emit events while verbosity is disabled
    void test_customEventsDisabled();
    //! test rewriting a populated slot does not grow the custom element count
    void test_setVerRewrite();
    //! test all commands
    void test_commands();

    //! Test the VERSION command handler with a version type outside the enumeration
    void test_invalidVersionType();

    //! test get version
    void test_getVer();
    //! test set version
    void test_setVer(bool is_enabled);
    //! test all ports
    void test_ports();
    //! test the scheduled re-emit (schedIn) port
    void test_schedIn();
    //! test the sendEvent function argument per telemetry method on the periodic (sendEvent=false) path
    void test_sendEventParam();
    // clear history
    void clear_all();

  private:
    // ----------------------------------------------------------------------
    // Helper functions
    // ----------------------------------------------------------------------

    //! Connect ports
    void connectPorts();

    //! Initialize components
    void initComponents();

  private:
    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    //! The component under test
    Version component;

    // ----------------------------------------------------------------------
    // Rules-based tests: rules, helpers and shadow state
    // ----------------------------------------------------------------------

  public:
    //! Construct the tester
    //! \param enable: start-up verbosity passed to Version::config
    void rulesSetUp(bool enable);

  public:
    // ----------------------------------------------------------------------
    // Rules (group: Versions)
    // ----------------------------------------------------------------------

    //! Emit the start-up versions
    FW_RBT_DEFINE_RULE(VersionTester, Versions, Start);

    //! Set a custom version through the setVersion port
    FW_RBT_DEFINE_RULE(VersionTester, Versions, SetCustom);

    //! Read a custom version through the getVersion port
    FW_RBT_DEFINE_RULE(VersionTester, Versions, GetCustom);

    //! ENABLE command
    FW_RBT_DEFINE_RULE(VersionTester, Versions, EnableCmd);

    //! VERSION command with a random version type
    FW_RBT_DEFINE_RULE(VersionTester, Versions, VersionCmd);

    //! Periodic re-emission through schedIn
    FW_RBT_DEFINE_RULE(VersionTester, Versions, Sched);

  public:
    //! Apply the Versions rules in a random order
    void runRandomScenario(U32 steps);

    //! Set every custom slot, then request every version type
    void runAllSlots();

    //! Set and get the last custom slot, then the slot one past it
    void runSlotLimit();

  private:
    // Command opcodes as declared in Version.fpp (the component's own constants are not public)
    static constexpr FwOpcodeType OPCODE_ENABLE = 0;
    static constexpr FwOpcodeType OPCODE_VERSION = 1;

    //! Number of custom version slots in the configured VersionEnum
    static constexpr U32 NUM_SLOTS = Svc::VersionCfg::VersionEnum::NUM_CONSTANTS;

    //! Number of library version telemetry channels
    static constexpr U32 NUM_LIBRARY_CHANNELS = 10;

    //! Expected content of one custom version slot
    struct Slot {
        bool set = false;
        std::string value;
        Svc::VersionStatus status = Svc::VersionStatus::FAILURE;
    };

    //! Running expectation for one checked response
    struct Expect {
        U32 events = 0;
        U32 tlm = 0;
        U32 libraryEvents = 0;
    };

    // ----------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------

    //! Set one custom slot through the port and check the outputs
    void setCustom(U32 slot);

    //! Send VERSION and check the outputs
    void requestVersion(Svc::VersionType type);

    //! Check framework version outputs
    void expectFramework(Expect& expect, bool event);

    //! Check project version outputs
    void expectProject(Expect& expect, bool event);

    //! Check library version outputs
    void expectLibrary(Expect& expect, bool event);

    //! Check outputs for every populated custom slot
    void expectCustomAll(Expect& expect, bool event);

    //! Check the telemetry written for one custom slot (first entry on its channel)
    void checkCustomTlm(U32 slot);

    //! Check the telemetry written for one library version (first entry on its channel)
    void checkLibraryTlm(U32 index);

  private:
    bool m_enabled;           //!< Expected verbosity
    Slot m_slots[NUM_SLOTS];  //!< Shadow custom version table
    U32 m_nextCmdSeq;         //!< Command sequence number generator
    U32 m_nextValue;          //!< Generator for distinct version strings
};

}  // namespace Svc

#endif
