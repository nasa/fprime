// ======================================================================
// \title  AsyncByteStreamBufferAdapterTestMain.cpp
// \author shahab
// \brief  cpp file for AsyncByteStreamBufferAdapter component test main function
// ======================================================================

#include "AsyncByteStreamBufferAdapterTester.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "STest/Random/Random.hpp"

TEST(Nominal, Test_Stream_out) {
    REQUIREMENT("DRV-ASYNC-BSB-ADAPTER-003");
    REQUIREMENT("DRV-ASYNC-BSB-ADAPTER-001");
    REQUIREMENT("DRV-ASYNC-BSB-ADAPTER-002");
    REQUIREMENT("DRV-ASYNC-BSB-ADAPTER-004");
    Drv::AsyncByteStreamBufferAdapterTester tester;
    tester.test_byte_stream_out();
}

TEST(Nominal, Test_Stream_in) {
    REQUIREMENT("DRV-ASYNC-BSB-ADAPTER-001");
    REQUIREMENT("DRV-ASYNC-BSB-ADAPTER-002");
    REQUIREMENT("DRV-ASYNC-BSB-ADAPTER-004");
    Drv::AsyncByteStreamBufferAdapterTester tester;
    tester.test_byte_stream_in();
}
TEST(Nominal, Test_Stream_Return) {
    REQUIREMENT("DRV-ASYNC-BSB-ADAPTER-002");
    Drv::AsyncByteStreamBufferAdapterTester tester;
    tester.test_byte_stream_return();
}

int main(int argc, char** argv) {
    STest::Random::seed();
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
