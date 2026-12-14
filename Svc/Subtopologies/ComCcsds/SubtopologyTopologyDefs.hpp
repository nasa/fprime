#ifndef COMCCSDSSUBTOPOLOGY_DEFS_HPP
#define COMCCSDSSUBTOPOLOGY_DEFS_HPP

#include <Fw/Types/MallocAllocator.hpp>
#include <Svc/BufferManager/BufferManager.hpp>
#include <Svc/FrameAccumulator/FrameDetector/CcsdsTcFrameDetector.hpp>
#include "ComCcsdsConfig/ComCcsdsSubtopologyConfig.hpp"
#include "Svc/Subtopologies/ComCcsds/ComCcsdsConfig/FppConstantsAc.hpp"
#include "Svc/Subtopologies/ComCcsds/Ports_ComBufferQueueEnumAc.hpp"
#include "Svc/Subtopologies/ComCcsds/Ports_ComPacketQueueEnumAc.hpp"
#include "config/FppConstantsAc.hpp"

namespace ComCcsds {
struct SubtopologyState {
    //! Spacecraft ID used by frameAccumulator, tcDeframer and framer. Must fit the 10 bit CCSDS field.
    //! Set it before configComponents() is called. Defaults to the value in config/ComCfg.fpp.
    U16 spacecraftId = ComCfg::SpacecraftId;
};

struct TopologyState {
    SubtopologyState comCcsds;
};
}  // namespace ComCcsds

#endif
