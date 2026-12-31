#include "PrmDataProductsSubtopologyConfig.hpp"

namespace PrmDataProducts {
namespace Allocation {
// This instance can be changed to use a different allocator in the PrmDataProducts Subtopology
Fw::MallocAllocator mallocatorInstance;
Fw::MemAllocator& memAllocator = mallocatorInstance;
}  // namespace Allocation
}  // namespace PrmDataProducts
