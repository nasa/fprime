// ======================================================================
// \title  TypeDemoTester.cpp
// \brief  cpp file for TypeDemo test harness implementation class
// ======================================================================

#include "TypeDemoTester.hpp"

#include <cmath>
#include <limits>

#include "STest/Pick/Pick.hpp"

namespace Ref {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

TypeDemoTester ::TypeDemoTester() : TypeDemoGTestBase("TypeDemoTester", MAX_HISTORY_SIZE), component("TypeDemo") {
    this->initComponents();
    this->connectPorts();
}

TypeDemoTester ::~TypeDemoTester() {}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void TypeDemoTester ::testChoiceCommands() {
    const U32 cmdSeq = STest::Pick::any();

    const Choice choice = pickChoice();
    this->clearHistory();
    this->sendCmd_CHOICE(TEST_INSTANCE_ID, cmdSeq, choice);
    this->checkResponse(TypeDemo::OPCODE_CHOICE, cmdSeq);
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_ChoiceCh(0, choice);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ChoiceEv(0, choice);

    const ManyChoices choices = pickChoices();
    this->clearHistory();
    this->sendCmd_CHOICES(TEST_INSTANCE_ID, cmdSeq, choices);
    this->checkResponse(TypeDemo::OPCODE_CHOICES, cmdSeq);
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_ChoicesCh(0, choices);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ChoicesEv(0, choices);

    const TooManyChoices extraChoices = pickExtraChoices();
    this->clearHistory();
    this->sendCmd_EXTRA_CHOICES(TEST_INSTANCE_ID, cmdSeq, extraChoices);
    this->checkResponse(TypeDemo::OPCODE_EXTRA_CHOICES, cmdSeq);
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_ExtraChoicesCh(0, extraChoices);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ExtraChoicesEv(0, extraChoices);

    const ChoicePair pair(pickChoice(), pickChoice());
    this->clearHistory();
    this->sendCmd_CHOICE_PAIR(TEST_INSTANCE_ID, cmdSeq, pair);
    this->checkResponse(TypeDemo::OPCODE_CHOICE_PAIR, cmdSeq);
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_ChoicePairCh(0, pair);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ChoicePairEv(0, pair);

    const ChoiceSlurry slurry = pickSlurry();
    this->clearHistory();
    this->sendCmd_GLUTTON_OF_CHOICE(TEST_INSTANCE_ID, cmdSeq, slurry);
    this->checkResponse(TypeDemo::OPCODE_GLUTTON_OF_CHOICE, cmdSeq);
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_ChoiceSlurryCh(0, slurry);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ChoiceSlurryEv(0, slurry);
}

void TypeDemoTester ::testRepeatLimits() {
    const ManyChoices choices = pickChoices();
    this->checkRepeatLimits(
        TypeDemo::OPCODE_CHOICES_WITH_FRIENDS,
        [this, &choices](U32 cmdSeq, U8 repeat, U8 repeatMax) {
            this->sendCmd_CHOICES_WITH_FRIENDS(TEST_INSTANCE_ID, cmdSeq, repeat, choices, repeatMax);
        },
        [this]() { return this->tlmHistory_ChoicesCh->size(); },
        [this]() { return this->eventHistory_ChoicesEv->size(); });
    ASSERT_TLM_ChoicesCh(0, choices);
    ASSERT_EVENTS_ChoicesEv(0, choices);

    const TooManyChoices extraChoices = pickExtraChoices();
    this->checkRepeatLimits(
        TypeDemo::OPCODE_EXTRA_CHOICES_WITH_FRIENDS,
        [this, &extraChoices](U32 cmdSeq, U8 repeat, U8 repeatMax) {
            this->sendCmd_EXTRA_CHOICES_WITH_FRIENDS(TEST_INSTANCE_ID, cmdSeq, repeat, extraChoices, repeatMax);
        },
        [this]() { return this->tlmHistory_ExtraChoicesCh->size(); },
        [this]() { return this->eventHistory_ExtraChoicesEv->size(); });
    ASSERT_TLM_ExtraChoicesCh(0, extraChoices);
    ASSERT_EVENTS_ExtraChoicesEv(0, extraChoices);

    const ChoicePair pair(pickChoice(), pickChoice());
    this->checkRepeatLimits(
        TypeDemo::OPCODE_CHOICE_PAIR_WITH_FRIENDS,
        [this, &pair](U32 cmdSeq, U8 repeat, U8 repeatMax) {
            this->sendCmd_CHOICE_PAIR_WITH_FRIENDS(TEST_INSTANCE_ID, cmdSeq, repeat, pair, repeatMax);
        },
        [this]() { return this->tlmHistory_ChoicePairCh->size(); },
        [this]() { return this->eventHistory_ChoicePairEv->size(); });
    ASSERT_TLM_ChoicePairCh(0, pair);
    ASSERT_EVENTS_ChoicePairEv(0, pair);

    const ChoiceSlurry slurry = pickSlurry();
    this->checkRepeatLimits(
        TypeDemo::OPCODE_GLUTTON_OF_CHOICE_WITH_FRIENDS,
        [this, &slurry](U32 cmdSeq, U8 repeat, U8 repeatMax) {
            this->sendCmd_GLUTTON_OF_CHOICE_WITH_FRIENDS(TEST_INSTANCE_ID, cmdSeq, repeat, slurry, repeatMax);
        },
        [this]() { return this->tlmHistory_ChoiceSlurryCh->size(); },
        [this]() { return this->eventHistory_ChoiceSlurryEv->size(); });
    ASSERT_TLM_ChoiceSlurryCh(0, slurry);
    ASSERT_EVENTS_ChoiceSlurryEv(0, slurry);
}

void TypeDemoTester ::testDumpLoadedParameters() {
    const U32 cmdSeq = STest::Pick::any();
    const Choice choice = pickChoice();
    const ManyChoices choices = pickChoices();
    const ManyChoices extraChoices = pickChoices();
    const ChoicePair pair(pickChoice(), pickChoice());
    const ChoiceSlurry slurry = pickSlurry();
    this->paramSet_CHOICE_PRM(choice, Fw::ParamValid::VALID);
    this->paramSet_CHOICES_PRM(choices, Fw::ParamValid::VALID);
    this->paramSet_EXTRA_CHOICES_PRM(extraChoices, Fw::ParamValid::VALID);
    this->paramSet_CHOICE_PAIR_PRM(pair, Fw::ParamValid::VALID);
    this->paramSet_GLUTTON_OF_CHOICE_PRM(slurry, Fw::ParamValid::VALID);
    this->component.loadParameters();

    this->clearHistory();
    this->sendCmd_DUMP_TYPED_PARAMETERS(TEST_INSTANCE_ID, cmdSeq);
    this->checkResponse(TypeDemo::OPCODE_DUMP_TYPED_PARAMETERS, cmdSeq);
    ASSERT_EVENTS_SIZE(5);
    ASSERT_EVENTS_ChoicePrmEv(0, choice, Fw::ParamValid::VALID);
    ASSERT_EVENTS_ChoicesPrmEv(0, choices, Fw::ParamValid::VALID);
    // The one-dimensional parameter is repeated in each row of the event argument
    ASSERT_EVENTS_ExtraChoicesPrmEv(0, TooManyChoices({extraChoices, extraChoices}), Fw::ParamValid::VALID);
    ASSERT_EVENTS_ChoicePairPrmEv(0, pair, Fw::ParamValid::VALID);
    ASSERT_EVENTS_ChoiceSlurryPrmEv(0, slurry, Fw::ParamValid::VALID);
    ASSERT_TLM_SIZE(0);
}

void TypeDemoTester ::testDumpUnloadedParameters() {
    const U32 cmdSeq = STest::Pick::any();
    this->clearHistory();
    this->sendCmd_DUMP_TYPED_PARAMETERS(TEST_INSTANCE_ID, cmdSeq);
    this->checkResponse(TypeDemo::OPCODE_DUMP_TYPED_PARAMETERS, cmdSeq);
    ASSERT_EVENTS_SIZE(5);
    ASSERT_EVENTS_ChoicePrmEv_SIZE(1);
    ASSERT_EQ(this->eventHistory_ChoicePrmEv->at(0).validity, Fw::ParamValid::UNINIT);
    ASSERT_EVENTS_ChoicesPrmEv_SIZE(1);
    ASSERT_EQ(this->eventHistory_ChoicesPrmEv->at(0).validity, Fw::ParamValid::UNINIT);
    ASSERT_EVENTS_ExtraChoicesPrmEv_SIZE(1);
    ASSERT_EQ(this->eventHistory_ExtraChoicesPrmEv->at(0).validity, Fw::ParamValid::UNINIT);
    ASSERT_EVENTS_ChoicePairPrmEv_SIZE(1);
    ASSERT_EQ(this->eventHistory_ChoicePairPrmEv->at(0).validity, Fw::ParamValid::UNINIT);
    ASSERT_EVENTS_ChoiceSlurryPrmEv_SIZE(1);
    ASSERT_EQ(this->eventHistory_ChoiceSlurryPrmEv->at(0).validity, Fw::ParamValid::UNINIT);
}

void TypeDemoTester ::testDumpFloats() {
    const U32 cmdSeq = STest::Pick::any();
    const F32 infinity = std::numeric_limits<F32>::infinity();
    this->clearHistory();
    this->sendCmd_DUMP_FLOATS(TEST_INSTANCE_ID, cmdSeq);
    this->checkResponse(TypeDemo::OPCODE_DUMP_FLOATS, cmdSeq);

    ASSERT_TLM_SIZE(4);
    ASSERT_TLM_Float1Ch(0, infinity);
    ASSERT_TLM_Float2Ch(0, -infinity);
    // NaN never compares equal, so it is checked by classification
    ASSERT_TLM_Float3Ch_SIZE(1);
    ASSERT_TRUE(std::isnan(this->tlmHistory_Float3Ch->at(0).arg));
    ASSERT_TLM_FloatSet_SIZE(1);
    const FloatSet& set = this->tlmHistory_FloatSet->at(0).arg;
    ASSERT_EQ(set[0], infinity);
    ASSERT_EQ(set[1], -infinity);
    ASSERT_TRUE(std::isnan(set[2]));

    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FloatEv_SIZE(1);
    const EventEntry_FloatEv& event = this->eventHistory_FloatEv->at(0);
    ASSERT_EQ(event.float1, infinity);
    ASSERT_EQ(event.float2, -infinity);
    ASSERT_TRUE(std::isnan(event.float3));
    ASSERT_EQ(event.floats[0], infinity);
    ASSERT_EQ(event.floats[1], -infinity);
    ASSERT_TRUE(std::isnan(event.floats[2]));
}

void TypeDemoTester ::testSendScalars(bool useMaximum) {
    const U32 cmdSeq = STest::Pick::any();
    ScalarStruct scalars;
    if (useMaximum) {
        scalars.set(std::numeric_limits<I8>::max(), std::numeric_limits<I16>::max(), std::numeric_limits<I32>::max(),
                    std::numeric_limits<I64>::max(), std::numeric_limits<U8>::max(), std::numeric_limits<U16>::max(),
                    std::numeric_limits<U32>::max(), std::numeric_limits<U64>::max(), std::numeric_limits<F32>::max(),
                    std::numeric_limits<F64>::max());
    } else {
        scalars.set(std::numeric_limits<I8>::min(), std::numeric_limits<I16>::min(), std::numeric_limits<I32>::min(),
                    std::numeric_limits<I64>::min(), std::numeric_limits<U8>::min(), std::numeric_limits<U16>::min(),
                    std::numeric_limits<U32>::min(), std::numeric_limits<U64>::min(),
                    std::numeric_limits<F32>::lowest(), std::numeric_limits<F64>::lowest());
    }
    this->clearHistory();
    this->sendCmd_SEND_SCALARS(TEST_INSTANCE_ID, cmdSeq, scalars);
    this->checkResponse(TypeDemo::OPCODE_SEND_SCALARS, cmdSeq);

    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ScalarStructEv(0, scalars);
    ASSERT_TLM_SIZE(11);
    ASSERT_TLM_ScalarStructCh(0, scalars);
    ASSERT_TLM_ScalarI8Ch(0, scalars.get_i8());
    ASSERT_TLM_ScalarI16Ch(0, scalars.get_i16());
    ASSERT_TLM_ScalarI32Ch(0, scalars.get_i32());
    ASSERT_TLM_ScalarI64Ch(0, scalars.get_i64());
    ASSERT_TLM_ScalarU8Ch(0, scalars.get_u8());
    ASSERT_TLM_ScalarU16Ch(0, scalars.get_u16());
    ASSERT_TLM_ScalarU32Ch(0, scalars.get_u32());
    ASSERT_TLM_ScalarU64Ch(0, scalars.get_u64());
    ASSERT_TLM_ScalarF32Ch(0, scalars.get_f32());
    ASSERT_TLM_ScalarF64Ch(0, scalars.get_f64());
}

// ----------------------------------------------------------------------
// Helper functions
// ----------------------------------------------------------------------

void TypeDemoTester ::checkResponse(FwOpcodeType opcode, U32 cmdSeq) {
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, opcode, cmdSeq, Fw::CmdResponse::OK);
}

void TypeDemoTester ::checkRepeatLimits(FwOpcodeType opcode,
                                        const std::function<void(U32 cmdSeq, U8 repeat, U8 repeatMax)>& send,
                                        const std::function<FwSizeType()>& channelWrites,
                                        const std::function<FwSizeType()>& eventCount) {
    struct Case {
        U8 repeat;
        U8 repeatMax;
        U32 expectedWrites;
    };
    const U8 limit = std::numeric_limits<U8>::max();
    // The last case leaves one telemetry write in the history for the caller to check
    const Case cases[] = {{0, limit, 0}, {limit, 0, 0}, {limit, limit, limit},         {limit, limit - 1, limit - 1},
                          {2, 3, 2},     {3, 2, 2},     {limit - 1, limit, limit - 1}, {1, 1, 1}};
    for (const Case& testCase : cases) {
        const U32 cmdSeq = STest::Pick::any();
        this->clearHistory();
        send(cmdSeq, testCase.repeat, testCase.repeatMax);
        this->checkResponse(opcode, cmdSeq);
        ASSERT_EQ(channelWrites(), static_cast<FwSizeType>(testCase.expectedWrites))
            << "repeat " << static_cast<U32>(testCase.repeat) << " repeat_max " << static_cast<U32>(testCase.repeatMax);
        ASSERT_TLM_SIZE(testCase.expectedWrites);
        // The event is emitted once whatever the repeat count
        ASSERT_EQ(eventCount(), 1U);
        ASSERT_EVENTS_SIZE(1);
    }
}

Choice TypeDemoTester ::pickChoice() {
    return static_cast<Choice::T>(STest::Pick::startLength(0, Choice::NUM_CONSTANTS));
}

ManyChoices TypeDemoTester ::pickChoices() {
    return ManyChoices({pickChoice(), pickChoice()});
}

TooManyChoices TypeDemoTester ::pickExtraChoices() {
    return TooManyChoices({pickChoices(), pickChoices()});
}

ChoiceSlurry TypeDemoTester ::pickSlurry() {
    ChoiceSlurry slurry;
    const U8 memberArray[2] = {static_cast<U8>(STest::Pick::any()), static_cast<U8>(STest::Pick::any())};
    slurry.set(pickExtraChoices(), pickChoice(), ChoicePair(pickChoice(), pickChoice()), memberArray);
    return slurry;
}

}  // namespace Ref
