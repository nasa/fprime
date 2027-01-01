// ======================================================================
// \title  Random.hpp
// \author Rob Bocchino
// \brief  Random scenario
//
// \copyright
// Copyright (C) 2024 California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government sponsorship
// acknowledged.
// ======================================================================

#include "Svc/DpWriter/test/ut/Scenarios/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/DpWriter/test/ut/Rules/Rules.hpp"

namespace Svc {

namespace Scenarios {

namespace Random {

// ----------------------------------------------------------------------
// Rule definitions
// ----------------------------------------------------------------------

Rules::BufferSendIn::BufferTooSmallForData bufferSendInBufferTooSmallForData;
Rules::BufferSendIn::BufferTooSmallForPacket bufferSendInBufferTooSmallForPacket;
Rules::BufferSendIn::FileOpenError bufferSendInFileOpenError;
Rules::BufferSendIn::FileShortWriteError bufferSendInFileShortWriteError;
Rules::BufferSendIn::FileWriteError bufferSendInFileWriteError;
Rules::BufferSendIn::InvalidBuffer bufferSendInInvalidBuffer;
Rules::BufferSendIn::InvalidHeader bufferSendInInvalidHeader;
Rules::BufferSendIn::InvalidHeaderHash bufferSendInInvalidHeaderHash;
Rules::BufferSendIn::OK bufferSendInOK;
Rules::BufferSendIn::OKProcShrink bufferSendInOKProcShrink;
Rules::CLEAR_EVENT_THROTTLE::OK clearEventThrottleOK;
Rules::FileOpenStatus::Error fileOpenStatusError;
Rules::FileOpenStatus::OK fileOpenStatusOK;
Rules::FileWriteStatus::Error fileWriteStatusError;
Rules::FileWriteStatus::OK fileWriteStatusOK;
Rules::ProcOverride::State procOverrideState;
Rules::ProcOverride::MaskOK procOverrideMaskOK;
Rules::ProcOverride::MaskInvalid procOverrideMaskInvalid;
Rules::ProcOverride::Add procOverrideAdd;
Rules::ProcOverride::Remove procOverrideRemove;
Rules::SchedIn::OK schedInOK;

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void Tester ::run(U32 maxNumSteps) {
    STest::Rule<TestState>* rules[] = {&bufferSendInBufferTooSmallForData,
                                       &bufferSendInBufferTooSmallForPacket,
                                       &bufferSendInFileOpenError,
                                       &bufferSendInFileShortWriteError,
                                       &bufferSendInFileWriteError,
                                       &bufferSendInInvalidBuffer,
                                       &bufferSendInInvalidHeader,
                                       &bufferSendInInvalidHeaderHash,
                                       &bufferSendInOK,
                                       &bufferSendInOKProcShrink,
                                       &clearEventThrottleOK,
                                       &fileOpenStatusError,
                                       &fileOpenStatusOK,
                                       &fileWriteStatusError,
                                       &fileWriteStatusOK,
                                       &procOverrideState,
                                       &procOverrideMaskOK,
                                       &procOverrideMaskInvalid,
                                       &procOverrideAdd,
                                       &procOverrideRemove,
                                       &schedInOK};
    STest::RandomScenario<TestState> scenario("RandomScenario", rules,
                                              sizeof(rules) / sizeof(STest::RandomScenario<TestState>*));
    STest::BoundedScenario<TestState> boundedScenario("BoundedRandomScenario", scenario, maxNumSteps);
    const U32 numSteps = boundedScenario.run(this->testState);
    printf("Ran %u steps.\n", numSteps);
}

}  // namespace Random

}  // namespace Scenarios

}  // namespace Svc
