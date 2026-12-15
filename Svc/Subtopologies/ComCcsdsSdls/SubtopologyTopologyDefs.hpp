#ifndef COMCCSDSSDLSSUBTOPOLOGY_DEFS_HPP
#define COMCCSDSSDLSSUBTOPOLOGY_DEFS_HPP

#include "Svc/Ccsds/Types/FppConstantsAc.hpp"
#include "Svc/Subtopologies/ComCcsds/SubtopologyTopologyDefs.hpp"
#include "Svc/Subtopologies/ComCcsdsSdls/ComCcsdsSdlsConfig/FppConstantsAc.hpp"

namespace ComCcsdsSdls {
struct SubtopologyState {
    // Empty - no external state needed for ComCcsdsSdls subtopology
};

struct TopologyState {
    SubtopologyState comCcsdsSdls;
    ComCcsds::SubtopologyState comCcsds;  //!< Read by the reused ComCcsds instances
};
}  // namespace ComCcsdsSdls

#endif
