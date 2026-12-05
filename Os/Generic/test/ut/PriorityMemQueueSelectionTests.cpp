// ======================================================================
// \title Os/Generic/test/ut/PriorityMemQueueSelectionTests.cpp
// \brief compile-time check of the selection header of Os_Generic_PriorityMemQueue
//
// The selection header is only placed at config/QueueSelection.hpp when Os_Generic_PriorityMemQueue is chosen. It is
// included here by its source path, and before any other header, so that it is compiled in every unit test build.
// ======================================================================
#include <Os/Generic/selection/PriorityMemQueue/QueueSelection.hpp>
#include <type_traits>

static_assert(std::is_same<Os::Selected::Queue, Os::Generic::PriorityMemQueue>::value,
              "Os_Generic_PriorityMemQueue must select Os::Generic::PriorityMemQueue");
static_assert(std::is_base_of<Os::QueueInterface, Os::Selected::Queue>::value,
              "The selected queue must implement Os::QueueInterface");
