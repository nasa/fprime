add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/Types")
add_custom_target("${FPRIME_CURRENT_MODULE}")

#### PriorityMemQueue (AtomicQueue-based) ####
register_fprime_module(
    Os_Generic_PriorityMemQueue_Implementation
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/PriorityMemQueue.cpp"
  HEADERS
    "${CMAKE_CURRENT_LIST_DIR}/PriorityMemQueue.hpp"
  DEPENDS
    Fw_Types
    Os_Generic_Types
    Os_CountingSemaphore
)
register_fprime_implementation(
    Os_Generic_PriorityMemQueue
  IMPLEMENTS
    Os_Queue
  INTERFACE
  CONFIGURATION_HEADERS
    "${CMAKE_CURRENT_LIST_DIR}/selection/PriorityMemQueue/QueueSelection.hpp"
)
# Choosing the implementation links the module holding its code
target_link_libraries(Os_Generic_PriorityMemQueue INTERFACE
    "Os_Generic_PriorityMemQueue_Implementation")
# Deployments recurse FPRIME_DEPENDENCIES to find their modules: the generator expression above is not one
append_list_property("Os_Generic_PriorityMemQueue_Implementation" TARGET "Os_Generic_PriorityMemQueue" PROPERTY FPRIME_DEPENDENCIES)

register_fprime_ut(
    PriorityMemQueue_UnitTest
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/PriorityMemQueueTests.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/PriorityMemQueueInputValidationTests.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/PriorityMemQueueSelectionTests.cpp"
  DEPENDS
    Fw_Types
    Fw_Time
    Os
    STest
    Os_Generic_PriorityMemQueue_Implementation
)

#### Os/Generic/Queue Section ####
register_fprime_module(
    Os_Generic_PriorityQueue_Implementation
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/PriorityQueue.cpp"
  HEADERS
    "${CMAKE_CURRENT_LIST_DIR}/PriorityQueue.hpp"
  DEPENDS
    Fw_Types
    Os_Generic_Types
    Os_Mutex
)
register_fprime_implementation(
    Os_Generic_PriorityQueue
  IMPLEMENTS
    Os_Queue
  INTERFACE
  CONFIGURATION_HEADERS
    "${CMAKE_CURRENT_LIST_DIR}/selection/PriorityQueue/QueueSelection.hpp"
)
# Choosing the implementation links the module holding its code
target_link_libraries(Os_Generic_PriorityQueue INTERFACE
    "Os_Generic_PriorityQueue_Implementation")
# Deployments recurse FPRIME_DEPENDENCIES to find their modules: the generator expression above is not one
append_list_property("Os_Generic_PriorityQueue_Implementation" TARGET "Os_Generic_PriorityQueue" PROPERTY FPRIME_DEPENDENCIES)

register_fprime_ut(
    PriorityQueueTest
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/PriorityQueueTests.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../test/ut/queue/CommonTests.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../test/ut/queue/QueueRules.cpp"
  DEPENDS
    Fw_Types
    Fw_Time
    Os
    STest
)
if (TARGET PriorityQueueTest)
    target_compile_options(PriorityQueueTest PRIVATE -Wno-conversion)
    target_include_directories(PriorityQueueTest PRIVATE "${CMAKE_CURRENT_LIST_DIR}/test/ut")
endif()

#### Os/Generic/LocklessQueue Section ####
register_fprime_module(
    Os_Generic_LocklessPriorityQueue_Implementation
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/LocklessPriorityQueue.cpp"
  HEADERS
    "${CMAKE_CURRENT_LIST_DIR}/LocklessPriorityQueue.hpp"
  DEPENDS
    Fw_Types
    Fw_Time
    Os
)
register_fprime_implementation(
    Os_Generic_LocklessPriorityQueue
  IMPLEMENTS
    Os_Queue
  INTERFACE
  CONFIGURATION_HEADERS
    "${CMAKE_CURRENT_LIST_DIR}/selection/LocklessPriorityQueue/QueueSelection.hpp"
)
# Choosing the implementation links the module holding its code
target_link_libraries(Os_Generic_LocklessPriorityQueue INTERFACE
    "Os_Generic_LocklessPriorityQueue_Implementation")
# Deployments recurse FPRIME_DEPENDENCIES to find their modules: the generator expression above is not one
append_list_property("Os_Generic_LocklessPriorityQueue_Implementation" TARGET "Os_Generic_LocklessPriorityQueue" PROPERTY FPRIME_DEPENDENCIES)

register_fprime_ut(
    LocklessPriorityQueueTest
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/LocklessPriorityQueueTests.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../test/ut/queue/CommonTests.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../test/ut/queue/QueueRules.cpp"
  DEPENDS
    Fw_Types
    Fw_Time
    Os
    Os_Generic_LocklessPriorityQueue_Implementation
    STest
)
if (TARGET LocklessPriorityQueueTest)
    target_compile_definitions(LocklessPriorityQueueTest PRIVATE
        OS_TEST_QUEUE_HEADER="Os/Generic/LocklessPriorityQueue.hpp"
        OS_TEST_QUEUE_IMPLEMENTATION=Os::Generic::LocklessPriorityQueue
    )
    target_compile_options(LocklessPriorityQueueTest PRIVATE -Wno-conversion)
    target_include_directories(LocklessPriorityQueueTest PRIVATE "${CMAKE_CURRENT_LIST_DIR}/test/ut")
endif()

register_fprime_ut(
    LocklessPriorityQueueTsanTest
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/LocklessPriorityQueueTsanTests.cpp"
  DEPENDS
    Fw_Types
    Fw_Time
    Os
    Os_Generic_LocklessPriorityQueue_Implementation
)
if (TARGET LocklessPriorityQueueTsanTest)
    target_compile_options(LocklessPriorityQueueTsanTest PRIVATE -Wno-conversion)
    if (CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(LocklessPriorityQueueTsanTest PRIVATE -Wno-unused-lambda-capture)
    endif()
    target_include_directories(LocklessPriorityQueueTsanTest PRIVATE "${CMAKE_CURRENT_LIST_DIR}/test/ut")
endif()
