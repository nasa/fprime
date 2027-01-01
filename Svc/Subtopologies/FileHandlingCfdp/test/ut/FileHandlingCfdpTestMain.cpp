// ======================================================================
// \title  FileHandlingCfdpTestMain.cpp
// \brief  Builds and brings up a topology that imports FileHandlingCfdp.Subtopology
// ======================================================================
#include <gtest/gtest.h>

#include "Os/Os.hpp"
#include "Svc/Subtopologies/FileHandlingCfdp/FileHandlingCfdpConfig/FppConstantsAc.hpp"
#include "Svc/Subtopologies/FileHandlingCfdp/test/ut/FileHandlingCfdpTestTopologyAc.hpp"

// The topology phase code is compiled only into an importing topology: this test fails to build
// if a phase no longer matches the component API or an interface port is missing.
TEST(FileHandlingCfdp, ImportingTopologyInitializes) {
    FileHandlingCfdpTest::TopologyState state;
    FileHandlingCfdpTest::initComponents(state);
    FileHandlingCfdpTest::setBaseIds();
    FileHandlingCfdpTest::connectComponents();
    FileHandlingCfdpTest::configComponents(state);
    ASSERT_EQ(FileHandlingCfdp::cfdpManager.getIdBase(), FileHandlingCfdpConfig::BASE_ID);
    FileHandlingCfdpTest::tearDownComponents(state);
    // Release the fileIn queue while the allocator registry is still alive
    FileHandlingCfdp::cfdpManager.deinit();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    Os::init();
    return RUN_ALL_TESTS();
}
