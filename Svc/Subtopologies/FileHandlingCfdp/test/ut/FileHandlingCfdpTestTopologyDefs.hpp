// ======================================================================
// \title  FileHandlingCfdpTestTopologyDefs.hpp
// \brief  Definitions required by the topology autocoder for the FileHandlingCfdp test topology
// ======================================================================
#ifndef FILEHANDLINGCFDPTEST_TOPOLOGYDEFS_HPP
#define FILEHANDLINGCFDPTEST_TOPOLOGYDEFS_HPP

#include "Svc/Subtopologies/ComCcsds/SubtopologyTopologyDefs.hpp"
#include "Svc/Subtopologies/FileHandlingCfdp/SubtopologyTopologyDefs.hpp"

namespace FileHandlingCfdpTest {
struct TopologyState {
    ComCcsds::SubtopologyState comCcsds;
    FileHandlingCfdp::SubtopologyState fileHandlingCfdp;
};
}  // namespace FileHandlingCfdpTest

#endif
