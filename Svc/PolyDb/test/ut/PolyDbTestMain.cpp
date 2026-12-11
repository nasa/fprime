// ======================================================================
// \title  PolyDbTestMain.cpp
// \author tcanham
// \brief  cpp file for PolyDb component test main function
// ======================================================================

#include "Fw/Test/UnitTest.hpp"
#include "PolyDbTester.hpp"

TEST(CmdDispTestNominal, NominalReadWrite) {
    TEST_CASE(104.1.1, "PolyDb Nominal Read/Write Test");

    COMMENT(
        "Read and write values to the database while varying"
        "the measurement statuses.");

    Svc::PolyDbTester tester;

    tester.runNominalReadWrite();
}

TEST(Limits, EntryIndex) {
    COMMENT("Read and write the first and last database entries, and the entry one past the last.");

    Svc::PolyDbTester tester;

    tester.runEntryIndexLimits();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
