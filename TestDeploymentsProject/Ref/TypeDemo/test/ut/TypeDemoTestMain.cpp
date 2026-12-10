// ======================================================================
// \title  TypeDemoTestMain.cpp
// \brief  cpp file for TypeDemo component test main function
// ======================================================================

#include "Fw/Test/UnitTest.hpp"
#include "STest/Random/Random.hpp"
#include "TypeDemoTester.hpp"

TEST(Nominal, ChoiceCommands) {
    COMMENT("Each single-argument command echoes its argument on its channel and event");
    Ref::TypeDemoTester tester;
    tester.testChoiceCommands();
}

TEST(Limits, RepeatCount) {
    COMMENT("Repeat commands write telemetry min(repeat, repeat_max) times, at 0, 254 and 255");
    Ref::TypeDemoTester tester;
    tester.testRepeatLimits();
}

TEST(Nominal, DumpLoadedParameters) {
    COMMENT("DUMP_TYPED_PARAMETERS reports loaded parameter values as valid");
    Ref::TypeDemoTester tester;
    tester.testDumpLoadedParameters();
}

TEST(OffNominal, DumpUnloadedParameters) {
    COMMENT("DUMP_TYPED_PARAMETERS reports parameters that were never loaded as not valid");
    Ref::TypeDemoTester tester;
    tester.testDumpUnloadedParameters();
}

TEST(Nominal, DumpFloats) {
    COMMENT("DUMP_FLOATS emits positive infinity, negative infinity and NaN");
    Ref::TypeDemoTester tester;
    tester.testDumpFloats();
}

TEST(Limits, ScalarMinimum) {
    COMMENT("SEND_SCALARS echoes each scalar at the minimum of its type");
    Ref::TypeDemoTester tester;
    tester.testSendScalars(false);
}

TEST(Limits, ScalarMaximum) {
    COMMENT("SEND_SCALARS echoes each scalar at the maximum of its type");
    Ref::TypeDemoTester tester;
    tester.testSendScalars(true);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    STest::Random::seed();
    return RUN_ALL_TESTS();
}
