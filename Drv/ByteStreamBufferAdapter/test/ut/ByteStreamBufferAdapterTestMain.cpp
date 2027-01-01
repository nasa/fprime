// ======================================================================
// \title  ByteStreamBufferAdapterTestMain.cpp
// \author shahab
// \brief  cpp file for ByteStreamBufferAdapter component test main function
// ======================================================================

#include "ByteStreamBufferAdapterTester.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "STest/Random/Random.hpp"

TEST(Nominal, Test_Stream_out) {
    REQUIREMENT("DRV-BSB-ADAPTER-001");
    REQUIREMENT("DRV-BSB-ADAPTER-002");
    REQUIREMENT("DRV-BSB-ADAPTER-004");
    Drv::ByteStreamBufferAdapterTester tester;
    tester.test_byte_stream_out();
}

TEST(Nominal, Test_Stream_in) {
    REQUIREMENT("DRV-BSB-ADAPTER-001");
    REQUIREMENT("DRV-BSB-ADAPTER-002");
    REQUIREMENT("DRV-BSB-ADAPTER-004");
    Drv::ByteStreamBufferAdapterTester tester;
    tester.test_byte_stream_in();
}

TEST(Nominal, Test_Stream_Return) {
    REQUIREMENT("DRV-BSB-ADAPTER-002");
    Drv::ByteStreamBufferAdapterTester tester;
    tester.test_byte_stream_return();
}

TEST(Nominal, Test_Driver_Ready_State) {
    REQUIREMENT("DRV-BSB-ADAPTER-003");
    REQUIREMENT("DRV-BSB-ADAPTER-004");
    Drv::ByteStreamBufferAdapterTester tester;
    tester.test_driver_ready_state();
}

int main(int argc, char** argv) {
    STest::Random::seed();
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
