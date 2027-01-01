// ======================================================================
// \title  FileHandlingCfdpTestMain.cpp
// \brief  Builds and brings up a topology that imports FileHandlingCfdp.Subtopology
// ======================================================================
#include <gtest/gtest.h>

#include "Fw/Types/String.hpp"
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

    // The fileIn request queue holds exactly the configured number of requests
    Svc::InputSendFileRequestPort* const fileIn = FileHandlingCfdp::cfdpManager.get_fileIn_InputPort(0);
    const Fw::String source("source.bin");
    const Fw::String destination("destination.bin");
    for (FwSizeType i = 0; i < FileHandlingCfdpConfig::CfdpConfig::fileQueueDepth; i++) {
        ASSERT_EQ(fileIn->invoke(source, destination, 0, 0).get_status(), Svc::SendFileStatus::STATUS_OK);
    }
    ASSERT_EQ(fileIn->invoke(source, destination, 0, 0).get_status(), Svc::SendFileStatus::STATUS_BUSY);

    // Teardown must leave nothing for static destruction that needs the allocator registry
    FileHandlingCfdpTest::tearDownComponents(state);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    Os::init();
    return RUN_ALL_TESTS();
}
