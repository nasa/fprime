// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.

#ifndef TESTER_HPP
#define TESTER_HPP

#include <Fw/Logger/Logger.hpp>
#include <deque>
#include <set>
#include <string>
#include <vector>
#include "ActiveTextLoggerGTestBase.hpp"
#include "Svc/ActiveTextLogger/ActiveTextLogger.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

namespace Svc {

class ActiveTextLoggerTester : public ActiveTextLoggerGTestBase {
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

  public:
    //! Construct object ActiveTextLoggerTester
    //!
    ActiveTextLoggerTester();

    //! Destroy object ActiveTextLoggerTester
    //!
    ~ActiveTextLoggerTester();

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    void runNominalTest();
    void runOffNominalTest();
    void testWorkstationTimestamp();
    void testSeverityFilter();
    void testSeverityFilterDiagnosticDisabled();

  private:
    // ----------------------------------------------------------------------
    // Helper methods
    // ----------------------------------------------------------------------

    //! Connect ports
    //!
    void connectPorts();

    //! Initialize components
    //!
    void initComponents();

  private:
    // ----------------------------------------------------------------------
    // Variables
    // ----------------------------------------------------------------------

    //! The component under test
    //!
    ActiveTextLogger component;

    // ----------------------------------------------------------------------
    // Rules-based tests: rules, helpers and shadow state
    // ----------------------------------------------------------------------

  public:
    //! Prepare the state that the rules use
    void rulesSetUp();

    //! Release the state that the rules use
    void rulesTearDown();

    // ----------------------------------------------------------------------
    // Rules (group: Log)
    // ----------------------------------------------------------------------

    //! Enable or disable logging of a severity
    FW_RBT_DEFINE_RULE(ActiveTextLoggerTester, Log, SetSeverityFilter);

    //! Replace the list of event IDs that are not logged
    FW_RBT_DEFINE_RULE(ActiveTextLoggerTester, Log, ConfigureIds);

    //! Send an event: it is queued unless a filter removes it
    FW_RBT_DEFINE_RULE(ActiveTextLoggerTester, Log, SendEvent);

    //! Run the component task once: the oldest queued event is logged
    FW_RBT_DEFINE_RULE(ActiveTextLoggerTester, Log, Dispatch);

  public:
    //! Apply the Log rules in a random order
    void runRandomScenario(U32 steps);

  public:
    //! Number of event severities
    static constexpr U32 NUM_SEVERITIES = 7;

  private:
    //! Logger that keeps every message
    class CapturingLogger : public Fw::Logger {
      public:
        void writeMessage(const Fw::ConstStringBase& message) override;
        std::vector<std::string> m_messages;
    };

  private:
    CapturingLogger m_logger;          //!< Receives the logged text
    bool m_enabled[NUM_SEVERITIES];    //!< Model: whether each severity is logged
    std::set<FwEventIdType> m_ids;     //!< Model: event IDs that are not logged
    std::deque<std::string> m_queued;  //!< Model: text queued but not yet logged

  private:
    //! Calls rulesTearDown when a tester that ran rulesSetUp is destroyed
    struct RulesGuard {
        ~RulesGuard() {
            if (this->m_tester != nullptr) {
                this->m_tester->rulesTearDown();
            }
        }
        ActiveTextLoggerTester* m_tester = nullptr;
    };
    RulesGuard m_rulesGuard;
};

}  // end namespace Svc

#endif
