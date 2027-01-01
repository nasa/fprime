#include <gtest/gtest.h>
#include <Fw/FPrimeBasicTypes.hpp>
#include <Fw/Types/Assert.hpp>
#include <Fw/Types/assert_hook.hpp>
#include <cstring>
#include <string>

// Built with CHOOSES_IMPLEMENTATIONS Fw_AssertHook_fputs: checks the formatted text for
// every argument count and that printing goes to stderr.

namespace {
#if FW_ASSERT_LEVEL == FW_FILEID_ASSERT
FILE_NAME_ARG TEST_FILE = 0x1234;
const char* const EXPECTED_PREFIX = "Assert: 0x00001234:42";
#else
FILE_NAME_ARG TEST_FILE = "FputsAssertHookTest.cpp";
const char* const EXPECTED_PREFIX = "Assert: \"FputsAssertHookTest.cpp:42\"";
#endif

const char* const EXPECTED_TAILS[] = {"", " 1", " 1 2", " 1 2 3", " 1 2 3 4", " 1 2 3 4 5", " 1 2 3 4 5 6"};
}  // namespace

TEST(FputsAssertHook, FormatsEveryArgumentCount) {
    for (FwSizeType numArgs = 0; numArgs <= 6; numArgs++) {
        CHAR buffer[FW_ASSERT_TEXT_SIZE] = {0};
        Fw::formatAssertMessage(TEST_FILE, 42, numArgs, 1, 2, 3, 4, 5, 6, buffer,
                                static_cast<FwSizeType>(sizeof(buffer)));
        std::string expected(EXPECTED_PREFIX);
        expected += EXPECTED_TAILS[numArgs];
        EXPECT_STREQ(buffer, expected.c_str()) << "numArgs=" << numArgs;
    }
}

TEST(FputsAssertHook, FormatYieldsEmptyMessageOnBadArgumentCount) {
    CHAR buffer[FW_ASSERT_TEXT_SIZE] = {'x', 0};
    Fw::formatAssertMessage(TEST_FILE, 42, 7, 1, 2, 3, 4, 5, 6, buffer, static_cast<FwSizeType>(sizeof(buffer)));
    EXPECT_STREQ(buffer, "");
}

TEST(FputsAssertHook, PrintWritesLineToStderr) {
    ::testing::internal::CaptureStderr();
    Fw::printAssertMessage("hello assert");
    EXPECT_EQ(::testing::internal::GetCapturedStderr(), "hello assert\n");
}

TEST(FputsAssertHook, PrintReadsAtMostAssertTextSize) {
    // No terminator within FW_ASSERT_TEXT_SIZE characters; the one at the end keeps an unbounded read defined
    CHAR message[FW_ASSERT_TEXT_SIZE + 8];
    (void)memset(message, 'a', sizeof(message) - 1);
    message[sizeof(message) - 1] = '\0';
    ::testing::internal::CaptureStderr();
    Fw::printAssertMessage(message);
    EXPECT_EQ(::testing::internal::GetCapturedStderr(), std::string(FW_ASSERT_TEXT_SIZE, 'a') + "\n");
}

TEST(FputsAssertHook, DefaultHookPrintStaysInsideUnterminatedBuffer) {
    // No terminator at all: the address sanitizer of the unit test build reports any read past the buffer
    CHAR message[FW_ASSERT_TEXT_SIZE];
    (void)memset(message, 'b', sizeof(message));
    Fw::AssertHook hook;
    ::testing::internal::CaptureStderr();
    hook.printAssert(message);
    EXPECT_EQ(::testing::internal::GetCapturedStderr(), std::string(FW_ASSERT_TEXT_SIZE, 'b') + "\n");
}

TEST(FputsAssertHook, PrintToleratesNullMessage) {
    ::testing::internal::CaptureStderr();
    Fw::printAssertMessage(nullptr);
    EXPECT_EQ(::testing::internal::GetCapturedStderr(), "\n");
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
