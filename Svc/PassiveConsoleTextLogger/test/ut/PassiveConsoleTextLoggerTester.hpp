#ifndef PASSIVE_CONSOLE_TEXT_LOGGER_TESTER_HPP
#define PASSIVE_CONSOLE_TEXT_LOGGER_TESTER_HPP

#include <Fw/Logger/Logger.hpp>
#include <string>
#include <vector>
#include "PassiveTextLoggerGTestBase.hpp"
#include "Svc/PassiveConsoleTextLogger/ConsoleTextLoggerImpl.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

namespace Svc {

class PassiveConsoleTextLoggerTester : public PassiveTextLoggerGTestBase {
  public:
    PassiveConsoleTextLoggerTester();
    ~PassiveConsoleTextLoggerTester();

    // Tests
    void testSeverityFilter();
    void testSeverityFilterFatalNeverFiltered();
    void testSeverityFilterDisableAll();
    void testIdFilterLimits();
    void testInvalidSeverity();

  private:
    void connectPorts();
    void initComponents();

    ConsoleTextLoggerImpl component;

    // ----------------------------------------------------------------------
    // Rules-based tests: rules, helpers and shadow state
    // ----------------------------------------------------------------------

  public:
  public:
    void rulesSetUp();

    void rulesTearDown();

  public:
    // ----------------------------------------------------------------------
    // Rules (group: Log)
    // ----------------------------------------------------------------------

    //! Send a text event with a random severity and ID
    FW_RBT_DEFINE_RULE(PassiveConsoleTextLoggerTester, Log, Event);

    //! Send a text event whose ID is in the ID filter
    FW_RBT_DEFINE_RULE(PassiveConsoleTextLoggerTester, Log, FilteredIdEvent);

    //! Enable or disable a severity
    FW_RBT_DEFINE_RULE(PassiveConsoleTextLoggerTester, Log, SetSeverityFilter);

    //! Replace the event ID filter
    FW_RBT_DEFINE_RULE(PassiveConsoleTextLoggerTester, Log, ConfigureIds);

  public:
    //! Apply the Log rules in a random order
    void runRandomScenario(U32 steps);

    //! Log texts that fill the formatted line exactly, exceed it by one character, and fill the text argument
    void runLineLimit();

  private:
    //! Logger that captures the text written by the component
    class CaptureLogger : public Fw::Logger {
      public:
        void writeMessage(const Fw::ConstStringBase& message) override;
        std::vector<std::string> m_messages;
    };

    //! Number of severities that can be filtered
    static constexpr U32 NUM_FILTERABLE = 6;

    //! Position of a filterable severity in the shadow filter
    static U32 filterIndex(Fw::LogSeverity severity);

    //! Whether the shadow model expects the event to be dropped
    bool expectDropped(FwEventIdType id, Fw::LogSeverity severity) const;

    //! Send an event and check whether and how it was written
    void sendAndCheck(FwEventIdType id, Fw::LogSeverity severity, const char* severityName);

    //! Send a FATAL event carrying textLength characters and check the line written against the line capacity
    void sendTextAndCheckLine(FwSizeType textLength, FwSizeType lineLength);

  private:
    CaptureLogger m_logger;                    //!< Captures the component's output
    bool m_enabled[NUM_FILTERABLE];            //!< Shadow severity filter
    std::vector<FwEventIdType> m_filteredIds;  //!< Shadow event ID filter

  private:
    //! Calls rulesTearDown when a tester that ran rulesSetUp is destroyed
    struct RulesGuard {
        ~RulesGuard() {
            if (this->m_tester != nullptr) {
                this->m_tester->rulesTearDown();
            }
        }
        PassiveConsoleTextLoggerTester* m_tester = nullptr;
    };
    RulesGuard m_rulesGuard;
};

}  // namespace Svc

#endif
