#ifndef PRMDATAPRODUCTSSUBTOPOLOGY_DEFS_HPP
#define PRMDATAPRODUCTSSUBTOPOLOGY_DEFS_HPP

#include <Fw/Types/MallocAllocator.hpp>
#include <Os/FileSystem.hpp>
#include <Svc/BufferManager/BufferManager.hpp>
#include "PrmDataProductsConfig/PrmDataProductsSubtopologyConfig.hpp"
#include "Svc/Subtopologies/PrmDataProducts/PrmDataProductsConfig/FppConstantsAc.hpp"

namespace PrmDataProducts {
// State for topology construction
struct SubtopologyState {
    // Empty - no external state needed for PrmDataProducts subtopology
};

struct TopologyState {
    SubtopologyState prmDataProducts;
};
}  // namespace PrmDataProducts

#endif
