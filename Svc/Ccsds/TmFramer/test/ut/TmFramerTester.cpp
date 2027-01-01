// ======================================================================
// \title  TmFramerTester.cpp
// \author thomas-bc
// \brief  cpp file for TmFramer component test harness implementation class
// ======================================================================

#include "TmFramerTester.hpp"
#include "Fw/Test/UnitTestAssert.hpp"
#include "STest/Random/Random.hpp"
#include "Svc/Ccsds/Types/TMHeaderSerializableAc.hpp"
#include "Svc/Ccsds/Types/TMTrailerSerializableAc.hpp"
#include "Svc/Ccsds/Utils/IdlePacket.hpp"

namespace Svc {

namespace Ccsds {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

TmFramerTester ::TmFramerTester()
    : TmFramerGTestBase("TmFramerTester", TmFramerTester::MAX_HISTORY_SIZE), component("TmFramer") {
    this->initComponents();
    this->connectPorts();
}

TmFramerTester ::~TmFramerTester() {}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void TmFramerTester ::testComStatusPassthrough() {
    // Send a status message to the component
    Fw::Success inputStatus = Fw::Success::SUCCESS;
    this->invoke_to_comStatusIn(0, inputStatus);
    ASSERT_from_comStatusOut_SIZE(1);
    ASSERT_from_comStatusOut(0, inputStatus);  // at index 0, received SUCCESS
    inputStatus = Fw::Success::FAILURE;
    this->invoke_to_comStatusIn(0, inputStatus);
    ASSERT_from_comStatusOut_SIZE(2);
    ASSERT_from_comStatusOut(1, inputStatus);  // at index 1, received FAILURE
}

void TmFramerTester ::fillDataField(Fw::Buffer& buffer) {
    ASSERT_EQ(buffer.getSize(), static_cast<FwSizeType>(TmFramer::TmPayloadCapacity));
    U8* const bufferData = buffer.getData();
    for (FwSizeType i = 0; i < buffer.getSize(); ++i) {
        bufferData[i] = static_cast<U8>(i & 0xFF);
    }
}

void TmFramerTester ::testNominalFraming() {
    U8 bufferData[TmFramer::TmPayloadCapacity];
    Fw::Buffer buffer(bufferData, sizeof(bufferData));
    ComCfg::FrameContext defaultContext;
    this->fillDataField(buffer);

    // Invoke the dataIn handler
    this->invoke_to_dataIn(0, buffer, defaultContext);

    // Check that the dataOut handler was called with the correct data
    ASSERT_from_dataOut_SIZE(1);
    Fw::Buffer outBuffer = this->fromPortHistory_dataOut->at(0).data;
    ComCfg::FrameContext outContext = this->fromPortHistory_dataOut->at(0).context;
    const FwSizeType expectedFrameSize = ComCfg::TmFrameFixedSize;
    ASSERT_EQ(outBuffer.getSize(), expectedFrameSize);
    ASSERT_EQ(this->fromPortHistory_dataOut->at(0).context.get_vcId(), defaultContext.get_vcId());

    U16 outScId = this->getFrameScId(outBuffer.getData());
    U8 outVcId = this->getFrameVcId(outBuffer.getData());
    U8 outMcCount = this->getFrameMcCount(outBuffer.getData());
    U8 outVcCount = this->getFrameVcCount(outBuffer.getData());

    const U16 expectedScId = ComCfg::SpacecraftId;
    ASSERT_EQ(outScId, expectedScId);
    ASSERT_EQ(outVcId, defaultContext.get_vcId());
    ASSERT_EQ(outMcCount, 0);
    ASSERT_EQ(outVcCount, 0);
    ASSERT_EQ(this->component.m_masterFrameCount, outMcCount + 1);
    ASSERT_EQ(this->component.m_virtualFrameCount, outVcCount + 1);

    // The data field is carried exactly as delivered
    for (FwSizeType i = 0; i < sizeof(bufferData); ++i) {
        ASSERT_EQ(outBuffer.getData()[TMHeader::SERIALIZED_SIZE + i], bufferData[i]) << "Data mismatch at index " << i;
    }
}

void TmFramerTester ::testSeqCountWrapAround() {
    U8 bufferData[TmFramer::TmPayloadCapacity];
    Fw::Buffer buffer(bufferData, sizeof(bufferData));
    ComCfg::FrameContext defaultContext;
    this->fillDataField(buffer);

    // Intentionally set the sequence count to 250 and iterate 10 times
    // to test the wrap around of the sequence counts
    this->component.m_masterFrameCount = 250;
    this->component.m_virtualFrameCount = 250;
    U8 countWrapAround = 250;  // will wrap around to 0 after 255
    for (U32 iter = 0; iter < 10; iter++) {
        this->component.m_bufferState = TmFramer::BufferOwnershipState::OWNED;  // reset state to OWNED
        this->invoke_to_dataIn(0, buffer, defaultContext);
        ASSERT_from_dataOut_SIZE(iter + 1);
        Fw::Buffer outBuffer = this->fromPortHistory_dataOut->at(iter).data;
        U8 outMcCount = this->getFrameMcCount(outBuffer.getData());
        U8 outVcCount = this->getFrameVcCount(outBuffer.getData());
        ASSERT_EQ(outMcCount, countWrapAround);
        ASSERT_EQ(outVcCount, countWrapAround);
        countWrapAround++;
    }
}

void TmFramerTester ::testInputBufferTooLarge() {
    const FwSizeType tooLargeSize =
        ComCfg::TmFrameFixedSize;  // This is too large since we need room for header+trailer as well
    U8 bufferData[tooLargeSize];
    Fw::Buffer buffer(bufferData, tooLargeSize);
    ComCfg::FrameContext defaultContext;
    // Send a buffer larger than the
    ASSERT_DEATH_IF_SUPPORTED(this->invoke_to_dataIn(0, buffer, defaultContext), "TmFramer.cpp");
}

void TmFramerTester ::testDataReturn() {
    U8 bufferData[10];
    Fw::Buffer buffer(bufferData, sizeof(bufferData));
    ComCfg::FrameContext defaultContext;
    // Send a buffer that is not the internal buffer of the component, and expect an assertion
    ASSERT_DEATH_IF_SUPPORTED(this->invoke_to_dataReturnIn(0, buffer, defaultContext), "TmFramer.cpp");

    // Now send the expected buffer and expect state to go back to OWNED
    this->component.m_bufferState = TmFramer::BufferOwnershipState::NOT_OWNED;
    Fw::Buffer internalBuffer(this->component.m_frameBuffer, sizeof(this->component.m_frameBuffer));
    this->invoke_to_dataReturnIn(0, internalBuffer, defaultContext);
    ASSERT_EQ(this->component.m_bufferState, TmFramer::BufferOwnershipState::OWNED);
}

void TmFramerTester ::testBufferOwnershipState() {
    U8 bufferData[TmFramer::TmPayloadCapacity];
    Fw::Buffer buffer(bufferData, sizeof(bufferData));
    ComCfg::FrameContext context;
    // force state to be NOT_OWNED and test that assertion is triggered
    this->component.m_bufferState = TmFramer::BufferOwnershipState::NOT_OWNED;
    ASSERT_DEATH_IF_SUPPORTED(this->invoke_to_dataIn(0, buffer, context), "TmFramer.cpp");
    this->component.m_bufferState = TmFramer::BufferOwnershipState::OWNED;
    this->invoke_to_dataIn(0, buffer, context);  // this should work now
    ASSERT_EQ(this->component.m_bufferState, TmFramer::BufferOwnershipState::NOT_OWNED);
}

void TmFramerTester ::testFirstHeaderPointerFromContext() {
    U8 bufferData[TmFramer::TmPayloadCapacity];
    Fw::Buffer buffer(bufferData, sizeof(bufferData));
    ComCfg::FrameContext context;

    // Default context: FHP of 0 (packet header at offset 0 of the data field)
    this->invoke_to_dataIn(0, buffer, context);
    ASSERT_from_dataOut_SIZE(1);
    ASSERT_EQ(this->getFrameFhp(this->fromPortHistory_dataOut->at(0).data.getData()), 0);

    // Context-provided FHP (spanning aggregator: first packet header at a non-zero offset)
    this->component.m_bufferState = TmFramer::BufferOwnershipState::OWNED;
    context.set_firstHeaderPointer(42);
    this->invoke_to_dataIn(0, buffer, context);
    ASSERT_from_dataOut_SIZE(2);
    ASSERT_EQ(this->getFrameFhp(this->fromPortHistory_dataOut->at(1).data.getData()), 42);

    // Continuation-only frame: no packet starts in this frame
    this->component.m_bufferState = TmFramer::BufferOwnershipState::OWNED;
    context.set_firstHeaderPointer(TMSubfields::FHP_NO_PACKET_START);
    this->invoke_to_dataIn(0, buffer, context);
    ASSERT_from_dataOut_SIZE(3);
    ASSERT_EQ(this->getFrameFhp(this->fromPortHistory_dataOut->at(2).data.getData()),
              static_cast<U16>(TMSubfields::FHP_NO_PACKET_START));

    // An FHP outside the 11-bit field is a caller error
    this->component.m_bufferState = TmFramer::BufferOwnershipState::OWNED;
    context.set_firstHeaderPointer(static_cast<U16>(TMSubfields::fhpMask + 1));
    ASSERT_DEATH_IF_SUPPORTED(this->invoke_to_dataIn(0, buffer, context), "TmFramer.cpp");
}

void TmFramerTester ::testPartialDataFieldAsserts() {
    // The framer does not idle-fill: anything but exactly a full data field is a caller error
    const FwSizeType fullSize = TmFramer::TmPayloadCapacity;
    U8 bufferData[fullSize + 1];
    ComCfg::FrameContext context;
    const FwSizeType wrongSizes[] = {0, 1, 100, fullSize - Utils::IdlePacket::MIN_SIZE, fullSize - 1, fullSize + 1};
    for (FwSizeType wrongSize : wrongSizes) {
        Fw::Buffer buffer(bufferData, wrongSize);
        this->component.m_bufferState = TmFramer::BufferOwnershipState::OWNED;
        ASSERT_DEATH_IF_SUPPORTED(this->invoke_to_dataIn(0, buffer, context), "TmFramer.cpp");
    }
}

void TmFramerTester ::testVirtualChannelIdFromContext() {
    U8 bufferData[TmFramer::TmPayloadCapacity] = {};
    Fw::Buffer buffer(bufferData, sizeof(bufferData));
    ComCfg::FrameContext context;

    // The largest VCID the 3-bit field holds is written unchanged, beside the configured SCID
    context.set_vcId(TMSubfields::vcIdMask);
    this->invoke_to_dataIn(0, buffer, context);
    ASSERT_from_dataOut_SIZE(1);
    U8* const frameData = this->fromPortHistory_dataOut->at(0).data.getData();
    ASSERT_EQ(this->getFrameVcId(frameData), TMSubfields::vcIdMask);
    ASSERT_EQ(this->getFrameScId(frameData), ComCfg::SpacecraftId);

    // A VCID outside the 3-bit field is a caller error
    this->component.m_bufferState = TmFramer::BufferOwnershipState::OWNED;
    context.set_vcId(static_cast<U8>(TMSubfields::vcIdMask + 1));
    ASSERT_DEATH_IF_SUPPORTED(this->invoke_to_dataIn(0, buffer, context), "TmFramer.cpp");
}

void TmFramerTester ::testSingleVirtualChannel() {
    U8 bufferData[TmFramer::TmPayloadCapacity] = {};
    Fw::Buffer buffer(bufferData, sizeof(bufferData));
    ComCfg::FrameContext context;

    // The framer keeps one Virtual Channel Frame Count: whatever VCID the context names, the
    // count goes up by one with each frame and stays equal to the Master Channel Frame Count
    const U32 numFrames = 300;  // more than one wrap of the 8-bit counts
    for (U32 iter = 0; iter < numFrames; iter++) {
        this->clearHistory();
        const U8 vcId = static_cast<U8>(STest::Random::lowerUpper(0, TMSubfields::vcIdMask));
        context.set_vcId(vcId);
        this->invoke_to_dataIn(0, buffer, context);
        ASSERT_from_dataOut_SIZE(1);
        Fw::Buffer outBuffer = this->fromPortHistory_dataOut->at(0).data;
        ASSERT_EQ(this->getFrameVcId(outBuffer.getData()), vcId);
        ASSERT_EQ(this->getFrameMcCount(outBuffer.getData()), static_cast<U8>(iter));
        ASSERT_EQ(this->getFrameVcCount(outBuffer.getData()), static_cast<U8>(iter));
        // Give the frame back so that the framer can build the next one
        this->invoke_to_dataReturnIn(0, outBuffer, context);
    }
}

void TmFramerTester ::testVirtualChannelIdMaskedWithoutAssert() {
    U8 bufferData[TmFramer::TmPayloadCapacity] = {};
    Fw::Buffer buffer(bufferData, sizeof(bufferData));
    ComCfg::FrameContext context;

    // With a non-aborting assert hook (as when FW_ASSERT does not halt), an oversized VCID is still
    // reported, and the mask keeps it out of the Spacecraft ID bits of the Primary Header
    ::Test::UnitTestAssert assertHook;
    const U8 oversizedVcId = 0xFF;  // unmasked, bits 3-7 would land in Spacecraft ID bits 0-4
    context.set_vcId(oversizedVcId);
    this->invoke_to_dataIn(0, buffer, context);

    // The VCID assert fired and reported the offending value (SVC-Ccsds-TM-FRAMER-016)
    ASSERT_TRUE(assertHook.assertFailed());
    ::Test::UnitTestAssert::File assertFile = ::Test::UnitTestAssert::fileInit;
    FwSizeType assertLine = 0;
    FwSizeType assertNumArgs = 0;
    FwAssertArgType arg1 = 0, arg2 = 0, arg3 = 0, arg4 = 0, arg5 = 0, arg6 = 0;
    assertHook.retrieveAssert(assertFile, assertLine, assertNumArgs, arg1, arg2, arg3, arg4, arg5, arg6);
    ASSERT_EQ(arg1, static_cast<FwAssertArgType>(oversizedVcId));

    // The mask kept the oversized VCID out of the Spacecraft ID bits: VC is vcId & 0x7, SCID unchanged
    ASSERT_from_dataOut_SIZE(1);
    U8* const frameData = this->fromPortHistory_dataOut->at(0).data.getData();
    ASSERT_EQ(this->getFrameVcId(frameData), oversizedVcId & TMSubfields::vcIdMask);
    ASSERT_EQ(this->getFrameScId(frameData), ComCfg::SpacecraftId);
}

void TmFramerTester ::testConfiguredSpacecraftId() {
    U8 bufferData[TmFramer::TmPayloadCapacity] = {};
    Fw::Buffer buffer(bufferData, sizeof(bufferData));
    ComCfg::FrameContext context;

    // Any value of the 10-bit field, including both bounds, is written in place of the ComCfg value
    const U16 otherScId = static_cast<U16>((ComCfg::SpacecraftId + 1) & TMSubfields::spacecraftIdMask);
    const U16 scIds[] = {otherScId, 0, TMSubfields::spacecraftIdMask};
    for (U16 scId : scIds) {
        this->clearHistory();
        this->component.configure(scId);
        this->invoke_to_dataIn(0, buffer, context);
        ASSERT_from_dataOut_SIZE(1);
        Fw::Buffer outBuffer = this->fromPortHistory_dataOut->at(0).data;
        ASSERT_EQ(this->getFrameScId(outBuffer.getData()), scId);
        ASSERT_EQ(this->getFrameVcId(outBuffer.getData()), context.get_vcId());
        this->invoke_to_dataReturnIn(0, outBuffer, context);
    }

    // A spacecraft ID outside the 10-bit field is a caller error
    ASSERT_DEATH_IF_SUPPORTED(this->component.configure(static_cast<U16>(TMSubfields::spacecraftIdMask + 1)),
                              "TmFramer.cpp");
}

// ----------------------------------------------------------------------
// Helper functions
// ----------------------------------------------------------------------

U16 TmFramerTester::getFrameScId(U8* frameData) {
    return static_cast<U16>((frameData[0] & 0x3F) << 4 | (frameData[1] >> 4));
}
U8 TmFramerTester::getFrameVcId(U8* frameData) {
    return static_cast<U8>((frameData[1] & 0x0E) >> 1);
}
U8 TmFramerTester::getFrameMcCount(U8* frameData) {
    return frameData[2];
}
U8 TmFramerTester::getFrameVcCount(U8* frameData) {
    return frameData[3];
}
U16 TmFramerTester::getFrameFhp(U8* frameData) {
    return static_cast<U16>(((frameData[4] << 8) | frameData[5]) & TMSubfields::fhpMask);
}

}  // namespace Ccsds

}  // namespace Svc
