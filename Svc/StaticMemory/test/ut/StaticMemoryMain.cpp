// ----------------------------------------------------------------------
// TestMain.cpp
// ----------------------------------------------------------------------

#include "Fw/Test/UnitTest.hpp"
#include "STest/Random/Random.hpp"
#include "StaticMemoryTester.hpp"

TEST(Nominal, BasicAllocation) {
    REQUIREMENT("STAMEM-001");
    REQUIREMENT("STAMEM-002");
    Svc::StaticMemoryTester tester;
    tester.test_allocate();
}

TEST(Limits, AllocationSize) {
    REQUIREMENT("STAMEM-001");
    COMMENT("Request exactly STATIC_MEMORY_ALLOCATION_SIZE bytes, and one byte more");
    Svc::StaticMemoryTester tester;
    tester.test_allocation_size_limit();
}

TEST(Limits, AllocationExhaustion) {
    REQUIREMENT("STAMEM-001");
    COMMENT("Hold every block, then request one more");
    Svc::StaticMemoryTester tester;
    tester.test_allocation_exhaustion();
}

int main(int argc, char** argv) {
    STest::Random::seed();
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
