// ======================================================================
// \title  SdlsSaRouterTester.cpp
// \author lestarch-autobot
// \brief  cpp file for SdlsSaRouter component test harness implementation class
// ======================================================================

#include "Svc/Ccsds/SdlsSaRouter/test/ut/SdlsSaRouterTester.hpp"
#include "STest/Pick/Pick.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"

namespace Svc {

namespace Ccsds {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

SdlsSaRouterTester ::SdlsSaRouterTester()
    : SdlsSaRouterGTestBase("SdlsSaRouterTester", SdlsSaRouterTester::MAX_HISTORY_SIZE), component("SdlsSaRouter") {
    this->initComponents();
    this->connectPortsCustom();

    // Mirror the compile-time map for computing expected routing
    const SdlsCfg::SaMap saMap;
    for (SdlsCfg::SaMap::SizeType i = 0; i < SdlsCfg::SaMap::SIZE; i++) {
        this->m_mapSas[i] = saMap[i].get_securityAssociationIndex();
        this->m_mapPorts[i] = saMap[i].get_portIndex();
    }
}

SdlsSaRouterTester ::~SdlsSaRouterTester() {
    this->component.deinit();
}

// ----------------------------------------------------------------------
// Handler overrides for typed from ports
// ----------------------------------------------------------------------

void SdlsSaRouterTester ::from_saDataOut_handler(FwIndexType portNum,
                                                 U16 securityAssociationIndex,
                                                 Fw::Buffer& data,
                                                 const ComCfg::FrameContext& context) {
    this->m_lastSaDataOutPort = portNum;
    this->pushFromPortEntry_saDataOut(securityAssociationIndex, data, context);
    if (this->m_synchronousLoopback) {
        // Mirror a passive crypto component: call back into the router on this thread
        this->invoke_to_saDataIn(portNum, Svc::Ccsds::SdlsStatus::SUCCESS, data, context);
    }
}

void SdlsSaRouterTester ::from_saDataReturnOut_handler(FwIndexType portNum,
                                                       Fw::Buffer& data,
                                                       const ComCfg::FrameContext& context) {
    this->m_lastSaDataReturnOutPort = portNum;
    this->pushFromPortEntry_saDataReturnOut(data, context);
    if (this->m_synchronousLoopback) {
        // Mirror a passive crypto component: return the buffer on this thread
        this->invoke_to_saBufferReturnIn(portNum, data, context);
    }
}

// ----------------------------------------------------------------------
// Helper functions
// ----------------------------------------------------------------------

void SdlsSaRouterTester ::connectPortsCustom() {
    // Connect typed input ports
    this->connect_to_dataIn(0, this->component.get_dataIn_InputPort(0));
    this->connect_to_dataReturnIn(0, this->component.get_dataReturnIn_InputPort(0));
    for (FwIndexType i = 0; i < SdlsCfg::SaRouterPortCount; i++) {
        this->connect_to_saBufferReturnIn(i, this->component.get_saBufferReturnIn_InputPort(i));
        this->connect_to_saDataIn(i, this->component.get_saDataIn_InputPort(i));
    }

    // Connect special ports
    this->component.set_logOut_OutputPort(0, this->get_from_logOut(0));
    this->component.set_logTextOut_OutputPort(0, this->get_from_logTextOut(0));
    this->component.set_timeCaller_OutputPort(0, this->get_from_timeCaller(0));

    // Connect typed output ports, leaving saDataOut[UNCONNECTED_PORT] unconnected
    this->component.set_bufferReturnOut_OutputPort(0, this->get_from_bufferReturnOut(0));
    this->component.set_dataOut_OutputPort(0, this->get_from_dataOut(0));
    for (FwIndexType i = 0; i < SdlsCfg::SaRouterPortCount; i++) {
        if (i != UNCONNECTED_PORT) {
            this->component.set_saDataOut_OutputPort(i, this->get_from_saDataOut(i));
        }
        this->component.set_saDataReturnOut_OutputPort(i, this->get_from_saDataReturnOut(i));
    }
}

Fw::Buffer SdlsSaRouterTester ::makePoolBuffer(U8* storage) {
    // Buffers carry a unique allocation context (as assigned by a buffer manager); the
    // router tracks outstanding buffers by this context
    const U32 poolIndex = static_cast<U32>(static_cast<FwSizeType>(storage - &this->m_pool[0][0]) / TEST_BUFFER_SIZE);
    Fw::Buffer buffer(storage, TEST_BUFFER_SIZE);
    buffer.setContext(poolIndex);
    return buffer;
}

bool SdlsSaRouterTester ::isMappedSa(U16 sa) const {
    for (FwSizeType i = 0; i < SdlsCfg::SaRouterMapEntryCount; i++) {
        if (this->m_mapSas[i] == sa) {
            return true;
        }
    }
    return false;
}

FwSizeType SdlsSaRouterTester ::pickConnectedEntry() const {
    FwSizeType candidates[SdlsCfg::SaRouterMapEntryCount];
    FwSizeType count = 0;
    for (FwSizeType i = 0; i < SdlsCfg::SaRouterMapEntryCount; i++) {
        if (this->m_mapPorts[i] != UNCONNECTED_PORT) {
            candidates[count] = i;
            count++;
        }
    }
    FW_ASSERT(count > 0);
    return candidates[STest::Pick::lowerUpper(0, static_cast<U32>(count - 1))];
}

U8* SdlsSaRouterTester ::getFreePoolBuffer() {
    for (FwSizeType i = 0; i < SdlsCfg::SaRouterMaxOutstandingBuffers; i++) {
        if (this->shadow.shadow_outstanding.count(this->m_pool[i]) == 0) {
            return this->m_pool[i];
        }
    }
    return nullptr;
}

// ----------------------------------------------------------------------
// Directed test scenarios
// ----------------------------------------------------------------------

void SdlsSaRouterTester ::fillOutstandingTable() {
    for (FwSizeType i = 0; i < SdlsCfg::SaRouterMaxOutstandingBuffers; i++) {
        U8* const storage = this->getFreePoolBuffer();
        ASSERT_NE(storage, nullptr);
        Fw::Buffer buffer = this->makePoolBuffer(storage);
        ComCfg::FrameContext context;
        this->invoke_to_saDataIn(0, Svc::Ccsds::SdlsStatus::SUCCESS, buffer, context);
        this->shadow.shadow_outstanding[storage] = 0;
    }
}

void SdlsSaRouterTester ::testTableFullDataIn() {
    this->fillOutstandingTable();
    this->clearHistory();

    // Pick an SA outside the configured map so routing fails and tracking is attempted
    U16 unmappedSa = 100;
    while (this->isMappedSa(unmappedSa)) {
        unmappedSa++;
    }
    U8 storage[TEST_BUFFER_SIZE] = {};
    Fw::Buffer buffer(storage, sizeof storage);
    buffer.setContext(static_cast<U32>(SdlsCfg::SaRouterMaxOutstandingBuffers) + 1);
    ComCfg::FrameContext context;

    this->invoke_to_dataIn(0, unmappedSa, buffer, context);

    ASSERT_from_dataOut_SIZE(0);
    ASSERT_from_bufferReturnOut_SIZE(1);
    ASSERT_from_bufferReturnOut(0, buffer, context);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TrackingTableFull_SIZE(1);
}

void SdlsSaRouterTester ::testUntrackedDataReturn() {
    this->clearHistory();

    U8 storage[TEST_BUFFER_SIZE] = {};
    Fw::Buffer buffer(storage, sizeof storage);
    buffer.setContext(static_cast<U32>(SdlsCfg::SaRouterMaxOutstandingBuffers) + 1);
    ComCfg::FrameContext context;

    this->invoke_to_dataReturnIn(0, buffer, context);

    ASSERT_from_saDataReturnOut_SIZE(0);
    ASSERT_from_bufferReturnOut_SIZE(1);
    ASSERT_from_bufferReturnOut(0, buffer, context);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_UntrackedBufferReturned_SIZE(1);
}

void SdlsSaRouterTester ::testTableFullSaDataIn() {
    this->fillOutstandingTable();
    this->clearHistory();

    const FwIndexType portNum = static_cast<FwIndexType>(STest::Pick::lowerUpper(0, SdlsCfg::SaRouterPortCount - 1));
    U8 storage[TEST_BUFFER_SIZE] = {};
    Fw::Buffer buffer(storage, sizeof storage);
    buffer.setContext(static_cast<U32>(SdlsCfg::SaRouterMaxOutstandingBuffers) + 1);
    ComCfg::FrameContext context;

    this->invoke_to_saDataIn(portNum, Svc::Ccsds::SdlsStatus::SUCCESS, buffer, context);

    ASSERT_from_dataOut_SIZE(0);
    ASSERT_from_saDataReturnOut_SIZE(1);
    ASSERT_from_saDataReturnOut(0, buffer, context);
    ASSERT_EQ(this->m_lastSaDataReturnOutPort, portNum);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TrackingTableFull_SIZE(1);
}

void SdlsSaRouterTester ::testSynchronousCryptoLoopback() {
    this->m_synchronousLoopback = true;

    // Route a mapped SA: the loopback re-enters saDataIn while dataIn holds the guard
    const FwSizeType entry = this->pickConnectedEntry();
    U8* const storage = this->getFreePoolBuffer();
    ASSERT_NE(storage, nullptr);
    Fw::Buffer buffer = this->makePoolBuffer(storage);
    ComCfg::FrameContext context;

    this->invoke_to_dataIn(0, this->m_mapSas[entry], buffer, context);

    ASSERT_from_saDataOut_SIZE(1);
    ASSERT_from_dataOut_SIZE(1);
    ASSERT_from_dataOut(0, Svc::Ccsds::SdlsStatus::SUCCESS, buffer, context);

    // Return the processed buffer: the loopback re-enters saBufferReturnIn while
    // dataReturnIn holds the guard
    this->clearHistory();
    this->invoke_to_dataReturnIn(0, buffer, context);

    ASSERT_from_saDataReturnOut_SIZE(1);
    ASSERT_EQ(this->m_lastSaDataReturnOutPort, this->m_mapPorts[entry]);
    ASSERT_from_bufferReturnOut_SIZE(1);
    ASSERT_from_bufferReturnOut(0, buffer, context);

    this->m_synchronousLoopback = false;
}

void SdlsSaRouterTester ::testReplacementMap() {
    // The compile-time map routes its first SA to a connected port
    const U16 oldSa = this->m_mapSas[this->pickConnectedEntry()];
    {
        Route__KnownSa knownSa;
        knownSa.apply(*this);
        ASSERT_FALSE(::testing::Test::HasFatalFailure());
    }

    // Build a replacement map: the SA that had no connected port now has one, and a new
    // SA takes the unconnected port. The SA that was routed before is in no entry.
    U16 unconnectedSa = 0;
    for (FwSizeType i = 0; i < SdlsCfg::SaRouterMapEntryCount; i++) {
        if (this->m_mapPorts[i] == UNCONNECTED_PORT) {
            unconnectedSa = this->m_mapSas[i];
        }
    }
    U16 newSa = static_cast<U16>(STest::Pick::lowerUpper(0, 0xFFFF));
    while (this->isMappedSa(newSa)) {
        newSa++;
    }
    SdlsCfg::SaMap replacement;
    for (SdlsCfg::SaMap::SizeType i = 0; i < SdlsCfg::SaMap::SIZE; i++) {
        // Swap the ports of the two SAs; any further entries repeat the first two
        const bool first = ((i % 2) == 0);
        replacement[i].set(first ? unconnectedSa : newSa,
                           first ? static_cast<FwIndexType>(SdlsCfg::SaRouterPorts::PLAINTEXT) : UNCONNECTED_PORT);
    }
    this->component.configure(replacement);
    for (SdlsCfg::SaMap::SizeType i = 0; i < SdlsCfg::SaMap::SIZE; i++) {
        this->m_mapSas[i] = replacement[i].get_securityAssociationIndex();
        this->m_mapPorts[i] = replacement[i].get_portIndex();
    }

    // The SA of the compile-time map is unknown now
    this->clearHistory();
    ASSERT_FALSE(this->isMappedSa(oldSa));
    U8* const storage = this->getFreePoolBuffer();
    ASSERT_NE(storage, nullptr);
    Fw::Buffer buffer = this->makePoolBuffer(storage);
    ComCfg::FrameContext context;
    this->invoke_to_dataIn(0, oldSa, buffer, context);
    ASSERT_from_saDataOut_SIZE(0);
    ASSERT_from_dataOut_SIZE(1);
    ASSERT_from_dataOut(0, Svc::Ccsds::SdlsStatus::UNKNOWN_SA, buffer, context);
    this->shadow.shadow_outstanding[storage] = ROUTER_ERROR_PORT;

    // The SA that had no connected port is routed to the port of the replacement map
    this->clearHistory();
    U8 routed[TEST_BUFFER_SIZE];
    Fw::Buffer routedBuffer(routed, sizeof routed);
    this->invoke_to_dataIn(0, unconnectedSa, routedBuffer, context);
    ASSERT_from_saDataOut_SIZE(1);
    ASSERT_from_saDataOut(0, unconnectedSa, routedBuffer, context);
    ASSERT_EQ(this->m_lastSaDataOutPort, static_cast<FwIndexType>(SdlsCfg::SaRouterPorts::PLAINTEXT));
    ASSERT_from_dataOut_SIZE(0);

    // The rules, which read the mirror of the map, hold for the replacement map
    Route__KnownSa knownSa;
    Route__UnknownSa unknownSa;
    Route__UnknownPort unknownPort;
    DataFlow__ProcessedData processedData;
    DataFlow__ProcessedDataReturn processedDataReturn;
    DataFlow__BufferReturn bufferReturn;
    STest::Rule<SdlsSaRouterTester>* rules[] = {
        &knownSa, &unknownSa, &unknownPort, &processedData, &processedDataReturn, &bufferReturn,
    };
    const U32 numRulesToApply = 2000;
    STest::RandomScenario<SdlsSaRouterTester> random("Random Rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<SdlsSaRouterTester> bounded("Replacement Map Scenario", random, numRulesToApply);
    ASSERT_EQ(bounded.run(*this), numRulesToApply);
}

}  // namespace Ccsds

}  // namespace Svc
