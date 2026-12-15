// ======================================================================
// \title Os/Posix/test/ut/PosixErrorRulesTests.cpp
// \brief Black-box, rules-based tests for the posix error code conversions
//
// Each conversion is compared against a table of the error codes it gives
// a meaning to. Every other error code must convert to the "other" status.
// ======================================================================
#include <gtest/gtest.h>
#include <cerrno>
#include <map>
#include "Os/Posix/error.hpp"
#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

namespace {

//! One conversion: the function, the error codes it knows, and the status for all others
template <typename S>
struct Conversion {
    S (*convert)(int);
    std::map<int, S> known;
    S other;

    //! Check one error code
    void check(int code) const {
        const auto entry = this->known.find(code);
        const S expected = (entry == this->known.end()) ? this->other : entry->second;
        ASSERT_EQ(expected, this->convert(code)) << "error code " << code;
    }

    //! Check a random error code that the conversion knows
    void checkKnown() const {
        auto entry = this->known.begin();
        std::advance(entry, STest::Pick::lowerUpper(0, static_cast<U32>(this->known.size()) - 1));
        this->check(entry->first);
    }
};

const Conversion<Os::File::Status> FILE_CONVERSION = {Os::Posix::errno_to_file_status,
                                                      {{0, Os::File::Status::OP_OK},
                                                       {ENOSPC, Os::File::Status::NO_SPACE},
                                                       {EFBIG, Os::File::Status::NO_SPACE},
                                                       {ENOENT, Os::File::Status::DOESNT_EXIST},
                                                       {EPERM, Os::File::Status::NO_PERMISSION},
                                                       {EACCES, Os::File::Status::NO_PERMISSION},
                                                       {EEXIST, Os::File::Status::FILE_EXISTS},
                                                       {EBADF, Os::File::Status::NOT_OPENED},
                                                       {ENOSYS, Os::File::Status::NOT_SUPPORTED},
                                                       {EOPNOTSUPP, Os::File::Status::NOT_SUPPORTED},
                                                       {EINVAL, Os::File::Status::INVALID_ARGUMENT}},
                                                      Os::File::Status::OTHER_ERROR};

const Conversion<Os::FileSystem::Status> FILE_SYSTEM_CONVERSION = {
    Os::Posix::errno_to_filesystem_status,
    {{0, Os::FileSystem::Status::OP_OK},
     {EACCES, Os::FileSystem::Status::NO_PERMISSION},
     {EPERM, Os::FileSystem::Status::NO_PERMISSION},
     {EROFS, Os::FileSystem::Status::NO_PERMISSION},
     {EFAULT, Os::FileSystem::Status::NO_PERMISSION},
     {EEXIST, Os::FileSystem::Status::ALREADY_EXISTS},
     {ELOOP, Os::FileSystem::Status::DOESNT_EXIST},
     {ENOENT, Os::FileSystem::Status::DOESNT_EXIST},
     {ENAMETOOLONG, Os::FileSystem::Status::INVALID_PATH},
     {ENOTDIR, Os::FileSystem::Status::NOT_DIR},
     {EDQUOT, Os::FileSystem::Status::NO_SPACE},
     {EMLINK, Os::FileSystem::Status::FILE_LIMIT},
     {ENOSPC, Os::FileSystem::Status::NO_SPACE},
     {EFBIG, Os::FileSystem::Status::NO_SPACE},
     {ENOSYS, Os::FileSystem::Status::NOT_SUPPORTED},
     {EOPNOTSUPP, Os::FileSystem::Status::NOT_SUPPORTED},
     {ERANGE, Os::FileSystem::Status::BUFFER_TOO_SMALL},
     {EXDEV, Os::FileSystem::Status::EXDEV_ERROR}},
    Os::FileSystem::Status::OTHER_ERROR};

const Conversion<Os::Directory::Status> DIRECTORY_CONVERSION = {Os::Posix::errno_to_directory_status,
                                                                {{0, Os::Directory::Status::OP_OK},
                                                                 {ENOENT, Os::Directory::Status::DOESNT_EXIST},
                                                                 {EACCES, Os::Directory::Status::NO_PERMISSION},
                                                                 {ENOTDIR, Os::Directory::Status::NOT_DIR},
                                                                 {EEXIST, Os::Directory::Status::ALREADY_EXISTS}},
                                                                Os::Directory::Status::OTHER_ERROR};

const Conversion<Os::RawTime::Status> RAW_TIME_CONVERSION = {
    Os::Posix::errno_to_rawtime_status,
    {{0, Os::RawTime::Status::OP_OK}, {EINVAL, Os::RawTime::Status::INVALID_PARAMS}},
    Os::RawTime::Status::OTHER_ERROR};

const Conversion<Os::Task::Status> TASK_CONVERSION = {Os::Posix::posix_status_to_task_status,
                                                      {{0, Os::Task::Status::OP_OK},
                                                       {EINVAL, Os::Task::Status::INVALID_PARAMS},
                                                       {EPERM, Os::Task::Status::ERROR_PERMISSION},
                                                       {EAGAIN, Os::Task::Status::ERROR_RESOURCES}},
                                                      Os::Task::Status::UNKNOWN_ERROR};

const Conversion<Os::Mutex::Status> MUTEX_CONVERSION = {Os::Posix::posix_status_to_mutex_status,
                                                        {{0, Os::Mutex::Status::OP_OK},
                                                         {EBUSY, Os::Mutex::Status::ERROR_BUSY},
                                                         {EDEADLK, Os::Mutex::Status::ERROR_DEADLOCK}},
                                                        Os::Mutex::Status::ERROR_OTHER};

const Conversion<Os::ConditionVariable::Status> CONDITION_CONVERSION = {
    Os::Posix::posix_status_to_conditional_status,
    {{0, Os::ConditionVariable::Status::OP_OK}, {EPERM, Os::ConditionVariable::Status::ERROR_MUTEX_NOT_HELD}},
    Os::ConditionVariable::Status::ERROR_OTHER};

const Conversion<Os::CountingSemaphore::Status> SEMAPHORE_CONVERSION = {
    Os::Posix::posix_status_to_semaphore_status,
    {{0, Os::CountingSemaphore::Status::OP_OK},
     {ETIMEDOUT, Os::CountingSemaphore::Status::ERROR_TIMEOUT},
     {EAGAIN, Os::CountingSemaphore::Status::ERROR_TIMEOUT},
     {EINVAL, Os::CountingSemaphore::Status::ERROR_INVALID}},
    Os::CountingSemaphore::Status::ERROR_OTHER};

// Apply an operation to every conversion
#define FOR_EACH_CONVERSION(OPERATION) \
    FILE_CONVERSION.OPERATION;         \
    FILE_SYSTEM_CONVERSION.OPERATION;  \
    DIRECTORY_CONVERSION.OPERATION;    \
    RAW_TIME_CONVERSION.OPERATION;     \
    TASK_CONVERSION.OPERATION;         \
    MUTEX_CONVERSION.OPERATION;        \
    CONDITION_CONVERSION.OPERATION;    \
    SEMAPHORE_CONVERSION.OPERATION;

class PosixErrorRulesTester {
  public:
    // ----------------------------------------------------------------------
    // Rules (group: Convert)
    // ----------------------------------------------------------------------

    //! Convert an error code that each conversion gives a meaning to
    FW_RBT_DEFINE_RULE(PosixErrorRulesTester, Convert, KnownCode);

    //! Convert an error code in the range the operating system uses
    FW_RBT_DEFINE_RULE(PosixErrorRulesTester, Convert, SystemCode);

    //! Convert any integer
    FW_RBT_DEFINE_RULE(PosixErrorRulesTester, Convert, AnyCode);
};

bool PosixErrorRulesTester::Convert__KnownCode__precondition() const {
    return true;
}

void PosixErrorRulesTester::Convert__KnownCode__action() {
    FOR_EACH_CONVERSION(checkKnown())
}

bool PosixErrorRulesTester::Convert__SystemCode__precondition() const {
    return true;
}

void PosixErrorRulesTester::Convert__SystemCode__action() {
    const int code = static_cast<int>(STest::Pick::lowerUpper(0, 200));
    FOR_EACH_CONVERSION(check(code))
}

bool PosixErrorRulesTester::Convert__AnyCode__precondition() const {
    return true;
}

void PosixErrorRulesTester::Convert__AnyCode__action() {
    const int code = static_cast<int>(STest::Pick::any());
    FOR_EACH_CONVERSION(check(code))
}

}  // namespace

TEST(PosixErrorRules, Random) {
    STest::Random::seed();
    PosixErrorRulesTester tester;
    PosixErrorRulesTester::Convert__KnownCode knownCode;
    PosixErrorRulesTester::Convert__SystemCode systemCode;
    PosixErrorRulesTester::Convert__AnyCode anyCode;
    STest::Rule<PosixErrorRulesTester>* rules[] = {&knownCode, &systemCode, &anyCode};
    STest::RandomScenario<PosixErrorRulesTester> random("Random Convert rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<PosixErrorRulesTester> bounded("Bounded random Convert rules", random, 20000);
    ASSERT_EQ(20000U, bounded.run(tester));
}

TEST(PosixErrorRules, EveryKnownCode) {
    // Every table entry, so that no known code depends on the random draw
    for (int code = 0; code <= 200; code++) {
        FOR_EACH_CONVERSION(check(code))
    }
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
