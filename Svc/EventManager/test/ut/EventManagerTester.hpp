/*
 * EventManagerTester.hpp
 *
 *  Created on: Mar 18, 2015
 *      Author: tcanham
 */

#ifndef EventManager_TEST_UT_EventManager_TESTER_HPP_
#define EventManager_TEST_UT_EventManager_TESTER_HPP_

#include <EventManagerGTestBase.hpp>
#include <Os/File.hpp>
#include <Svc/EventManager/EventManager.hpp>
#include <set>
#include <vector>
#include "TestUtils/RuleBasedTesting.hpp"

namespace Svc {

class EventManagerTester : public Svc::EventManagerGTestBase {
  public:
    explicit EventManagerTester(Svc::EventManager& inst);
    virtual ~EventManagerTester();

    void runEventNominal();
    void runFilterEventNominal();
    void runFilterIdNominal();
    void runFilterDump();
    void runFilterInvalidCommands();
    void runInvalidSeverity();
    void runEventFatal(bool withArgs);
    void runDroppedTelemetry();
    void runFileDump();
    void runFileDumpErrors();

    // ----------------------------------------------------------------------
    // Rules (group: Events)
    // ----------------------------------------------------------------------

    //! Receive an event with a random severity and ID
    FW_RBT_DEFINE_RULE(EventManagerTester, Events, Log);

    //! Receive an event whose arguments are too large to packetize
    FW_RBT_DEFINE_RULE(EventManagerTester, Events, LogOversize);

    //! SET_EVENT_FILTER command
    FW_RBT_DEFINE_RULE(EventManagerTester, Events, SetSeverityFilter);

    //! SET_ID_FILTER command enabling an ID
    FW_RBT_DEFINE_RULE(EventManagerTester, Events, AddIdFilter);

    //! SET_ID_FILTER command removing an ID
    FW_RBT_DEFINE_RULE(EventManagerTester, Events, RemoveIdFilter);

    //! Fill the ID filter to capacity
    FW_RBT_DEFINE_RULE(EventManagerTester, Events, FillIdFilter);

    //! DUMP_FILTER_STATE command
    FW_RBT_DEFINE_RULE(EventManagerTester, Events, DumpFilterState);

    //! Scheduler tick that reports the dropped-message count
    FW_RBT_DEFINE_RULE(EventManagerTester, Events, Run);

    //! Ping
    FW_RBT_DEFINE_RULE(EventManagerTester, Events, Ping);

    //! Overflow the message queue, then drain it
    FW_RBT_DEFINE_RULE(EventManagerTester, Events, QueueOverflow);

    //! Queue depth the rules expect the m_impl to be initialized with
    static constexpr FwSizeType RULES_QUEUE_DEPTH = 10;

    //! Apply the Events rules in a random order
    //! \param steps: number of rules to apply
    //! \param connectOutputs: whether the test connected PktSend and FatalAnnounce
    void runRandomRules(U32 steps, bool connectOutputs);

  private:
    void from_PktSend_handler(const FwIndexType portNum,  //!< The port number
                              Fw::ComBuffer& data,        //!< Buffer containing packet data
                              U32 context                 //!< context (not used)
                              ) override;
    void from_FatalAnnounce_handler(const FwIndexType portNum,  //!< The port number
                                    FwEventIdType Id            //!< The ID of the FATAL event
                                    ) override;
    void from_FatalAnnounceWithArgs_handler(const FwIndexType portNum,  //!< The port number
                                            FwEventIdType Id,           //!< The ID of the FATAL event
                                            const Fw::LogBuffer& args   //!< Serialized arguments of the FATAL event
                                            ) override;

    Svc::EventManager& m_impl;

    bool m_receivedPacket;
    Fw::ComBuffer m_sentPacket;

    bool m_receivedFatalEvent;
    bool m_receivedFatalEventWithArgs;
    FwEventIdType m_fatalID;
    Fw::LogBuffer m_fatalArgs;

    void runWithFilters(Fw::LogSeverity filter);

    void writeEvent(FwEventIdType id, Fw::LogSeverity severity, U32 value);
    void readEvent(FwEventIdType id, Fw::LogSeverity severity, U32 value, Os::File& file);

    // enumeration to tell what kind of error to inject
    typedef enum {
        FILE_WRITE_WRITE_ERROR,  // return a bad read status
        FILE_WRITE_SIZE_ERROR,   // return a bad size
    } FileWriteTestType;
    FileWriteTestType m_writeTestType;
    FwSizeType m_writeSize;

    void textLogIn(const FwEventIdType id,          //!< The event ID
                   const Fw::Time& timeTag,         //!< The time
                   const Fw::LogSeverity severity,  //!< The severity
                   const Fw::TextLogString& text    //!< The event string
                   ) override;

    //! Handler for from_pingOut
    //!
    void from_pingOut_handler(const FwIndexType portNum, /*!< The port number*/
                              U32 key                    /*!< Value to return to pinger*/
                              ) override;

    // ----------------------------------------------------------------------
    // Rules helpers and shadow model. The rules check only what leaves the
    // m_impl: packets, FATAL announcements, events, telemetry, command
    // responses and ping responses.
    // ----------------------------------------------------------------------

    //! Number of severities that can be filtered
    static constexpr U32 RULES_NUM_FILTERABLE = 6;

    //! Position of a filterable severity in the shadow filter (RULES_NUM_FILTERABLE for FATAL)
    static U32 rulesFilterIndex(Fw::LogSeverity severity);

    //! Whether the shadow model expects the event to be forwarded
    bool rulesExpectForwarded(FwEventIdType id, Fw::LogSeverity severity) const;

    //! Dispatch one queued message, which must exist
    void rulesDispatch();

    //! Assert that the queue is empty (adds one entry to the pingOut history)
    void rulesAssertQueueEmpty();

    //! Send SET_ID_FILTER and check the response against the model
    void rulesSetIdFilter(FwEventIdType id, bool enable);

    //! Send run, rulesDispatch it and check the dropped-message telemetry
    void rulesRunAndCheckDropped();

    //! Check the packet captured at the given position
    void rulesCheckPacket(U32 index, FwEventIdType id, const Fw::Time& timeTag, const Fw::LogBuffer& args);

    bool m_rulesConnectOutputs = true;          //!< Whether PktSend and FatalAnnounce are connected
                                                //!< Whether PktSend and FatalAnnounce are connected
    bool m_rulesEnabled[RULES_NUM_FILTERABLE];  //!< Shadow severity filter
    std::set<FwEventIdType> m_rulesIdFilter;    //!< Shadow ID filter
    FwSizeType m_rulesDropped = 0;              //!< Expected number of dropped messages
    bool m_rulesDroppedReported = false;        //!< Whether the dropped count has been written to telemetry
    FwSizeType m_rulesDroppedLastReported = 0;  //!< Last dropped count written to telemetry
    U32 m_rulesNextCmdSeq = 0;                  //!< Command sequence number generator
    std::vector<Fw::ComBuffer> m_rulesPackets;  //!< Packets captured on PktSend
};

} /* namespace Svc */

#endif /* EventManager_TEST_UT_EventManager_TESTER_HPP_ */
