// ======================================================================
// \title Os/test/ut/SandboxedFileTest.cpp
// \brief Unit tests for Os::SandboxedFile
// ======================================================================
#include <gtest/gtest.h>
#include <Os/FileSystem.hpp>
#include <Os/SandboxedFile.hpp>
#include <cstdio>
#include <cstring>
#include <limits>

// ======================================================================
// SandboxedFile tests
// ======================================================================

class SandboxedFileTest : public ::testing::Test {
  protected:
    void SetUp() override { Os::FileSystem::createDirectory("/tmp/sandbox_test/"); }
    void TearDown() override {
        Os::FileSystem::removeFile("/tmp/sandbox_test/test_file.bin");
        Os::FileSystem::removeDirectory("/tmp/sandbox_test/");
    }
};

TEST_F(SandboxedFileTest, ConfigureValid) {
    Os::SandboxedFile file;
    ASSERT_FALSE(file.isConfigured());  // fail-closed: unconfigured by default
    file.configure("/tmp/sandbox_test/");
    ASSERT_TRUE(file.isConfigured());
    ASSERT_STREQ("/tmp/sandbox_test/", file.getSandboxDirectory());
}

TEST_F(SandboxedFileTest, OpenWithinSandbox) {
    Os::SandboxedFile file;
    file.configure("/tmp/sandbox_test/");
    auto status = file.open("/tmp/sandbox_test/test_file.bin", Os::File::OPEN_CREATE);
    ASSERT_EQ(Os::File::OP_OK, status);
    ASSERT_TRUE(file.isOpen());
    file.close();
}

TEST_F(SandboxedFileTest, OpenOutsideSandboxRejected) {
    Os::SandboxedFile file;
    file.configure("/tmp/sandbox_test/");
    auto status = file.open("/tmp/outside_sandbox.bin", Os::File::OPEN_CREATE);
    ASSERT_EQ(Os::File::OUTSIDE_SANDBOX, status);
    ASSERT_FALSE(file.isOpen());
}

TEST_F(SandboxedFileTest, TraversalAttackRejected) {
    Os::SandboxedFile file;
    file.configure("/tmp/sandbox_test/");
    auto status = file.open("/tmp/sandbox_test/../../etc/passwd", Os::File::OPEN_READ);
    ASSERT_EQ(Os::File::OUTSIDE_SANDBOX, status);
    ASSERT_FALSE(file.isOpen());
}

// GHSA-g8xv-rf85-4pjp regression: an unconfigured sandbox must deny every open
// (fail-closed). Previously it defaulted to "/", permitting arbitrary absolute paths.
TEST_F(SandboxedFileTest, DefaultConfigDeniesAbsolutePath) {
    Os::SandboxedFile file;
    auto status = file.open("/tmp/sandbox_test/test_file.bin", Os::File::OPEN_CREATE);
    ASSERT_EQ(Os::File::OUTSIDE_SANDBOX, status);
    ASSERT_FALSE(file.isOpen());
}

// GHSA-g8xv-rf85-4pjp regression: unconfigured sandbox also denies relative paths.
TEST_F(SandboxedFileTest, DefaultConfigDeniesRelativePath) {
    Os::SandboxedFile file;
    auto status = file.open("test_file.bin", Os::File::OPEN_CREATE);
    ASSERT_EQ(Os::File::OUTSIDE_SANDBOX, status);
    ASSERT_FALSE(file.isOpen());
}

// GHSA-g8xv-rf85-4pjp regression: an absolute traversal target outside the configured
// sandbox (e.g. the classic ../../etc/passwd read) is rejected.
TEST_F(SandboxedFileTest, ConfiguredSandboxRejectsAbsoluteEscape) {
    Os::SandboxedFile file;
    file.configure("/tmp/sandbox_test/");
    auto status = file.open("/etc/passwd", Os::File::OPEN_READ);
    ASSERT_EQ(Os::File::OUTSIDE_SANDBOX, status);
    ASSERT_FALSE(file.isOpen());
}

TEST_F(SandboxedFileTest, WriteAndRead) {
    Os::SandboxedFile file;
    file.configure("/tmp/sandbox_test/");

    // Write data
    auto status = file.open("/tmp/sandbox_test/test_file.bin", Os::File::OPEN_CREATE);
    ASSERT_EQ(Os::File::OP_OK, status);
    const U8 writeData[] = {0x01, 0x02, 0x03, 0x04};
    FwSizeType writeSize = sizeof(writeData);
    status = file.write(writeData, writeSize, Os::File::WAIT);
    ASSERT_EQ(Os::File::OP_OK, status);
    ASSERT_EQ(sizeof(writeData), writeSize);
    file.close();

    // Read data back
    status = file.open("/tmp/sandbox_test/test_file.bin", Os::File::OPEN_READ);
    ASSERT_EQ(Os::File::OP_OK, status);
    U8 readData[sizeof(writeData)];
    FwSizeType readSize = sizeof(readData);
    status = file.read(readData, readSize, Os::File::WAIT);
    ASSERT_EQ(Os::File::OP_OK, status);
    ASSERT_EQ(sizeof(writeData), readSize);
    ASSERT_EQ(0, std::memcmp(writeData, readData, sizeof(writeData)));
    file.close();
}

TEST_F(SandboxedFileTest, GetSandboxDirectoryDefault) {
    Os::SandboxedFile file;
    ASSERT_STREQ("", file.getSandboxDirectory());  // fail-closed: no directory until configure()
}

TEST_F(SandboxedFileTest, OpenEmptyPathRejected) {
    Os::SandboxedFile file;
    file.configure("/tmp/sandbox_test/");
    auto status = file.open("", Os::File::OPEN_READ);
    ASSERT_EQ(Os::File::OUTSIDE_SANDBOX, status);
    ASSERT_FALSE(file.isOpen());
}

TEST_F(SandboxedFileTest, OpenOverlongPathRejected) {
    Os::SandboxedFile file;
    file.configure("/tmp/sandbox_test/");
    // Create a path that exceeds MAX_PATH_LENGTH
    char longPath[Os::FilePathUtils::MAX_PATH_LENGTH + 100];
    std::memset(longPath, 'a', sizeof(longPath) - 1);
    longPath[0] = '/';
    longPath[sizeof(longPath) - 1] = '\0';
    auto status = file.open(longPath, Os::File::OPEN_READ);
    ASSERT_EQ(Os::File::OUTSIDE_SANDBOX, status);
    ASSERT_FALSE(file.isOpen());
}

// An absolute seek above the range of FwSignedSizeType must not be narrowed into a negative
// absolute offset. Os::File::seek() asserts on a negative absolute offset, so a wrapper that
// forwards the narrowed value would abort instead of reporting a status. The contract here is
// that the call returns a normal status: OP_OK when the full range seek reaches the offset, or
// an error status when the underlying file system cannot represent the position.
TEST_F(SandboxedFileTest, SeekAbsoluteBeyondSignedRange) {
    constexpr FwSizeType signedMax = static_cast<FwSizeType>(std::numeric_limits<FwSignedSizeType>::max());
    // Only meaningful when the unsigned type can represent a value above the signed maximum
    if (signedMax >= std::numeric_limits<FwSizeType>::max()) {
        GTEST_SKIP() << "FwSizeType cannot represent an offset above the FwSignedSizeType maximum";
    }
    const FwSizeType offset = signedMax + 1U;

    Os::SandboxedFile file;
    file.configure("/tmp/sandbox_test/");
    auto status = file.open("/tmp/sandbox_test/test_file.bin", Os::File::OPEN_CREATE);
    ASSERT_EQ(Os::File::OP_OK, status);

    // Reaching this point at all proves the call did not assert. A successful seek must also
    // report the requested position; an error status is an acceptable outcome when the file
    // system cannot represent an offset that large.
    status = file.seek_absolute(offset);
    ASSERT_NE(Os::File::Status::MAX_STATUS, status);
    if (status == Os::File::OP_OK) {
        FwSizeType position = 0;
        const auto positionStatus = file.position(position);
        ASSERT_EQ(Os::File::OP_OK, positionStatus);
        ASSERT_EQ(offset, position);
    }

    file.close();
}

// The exact offset from the FileUplink report: 0x80000000 is one past the largest value a
// signed 32-bit type can hold. A deployment with FwSizeType = U32 and FwSignedSizeType = I32
// narrows that offset to a negative absolute seek argument, which Os::File::seek() rejects with
// an assertion. seek_absolute() must reach the offset instead. This test runs on every 64-bit
// host, where the position is representable and can be read back.
TEST_F(SandboxedFileTest, SeekAbsoluteAtReportedOffset) {
    constexpr FwSizeType offset = 0x80000000ULL;

    Os::SandboxedFile file;
    file.configure("/tmp/sandbox_test/");
    auto status = file.open("/tmp/sandbox_test/test_file.bin", Os::File::OPEN_CREATE);
    ASSERT_EQ(Os::File::OP_OK, status);

    status = file.seek_absolute(offset);

    // On a host that can represent the position the seek must succeed and report it back; on
    // one that cannot, the failure must arrive as a status rather than as an assertion.
    if (status == Os::File::OP_OK) {
        FwSizeType position = 0;
        const auto positionStatus = file.position(position);
        ASSERT_EQ(Os::File::OP_OK, positionStatus);
        ASSERT_EQ(offset, position);
    }

    file.close();
}

// A seek to a large absolute offset must keep working for the normal in-range case
TEST_F(SandboxedFileTest, SeekAbsoluteInRange) {
    Os::SandboxedFile file;
    file.configure("/tmp/sandbox_test/");
    auto status = file.open("/tmp/sandbox_test/test_file.bin", Os::File::OPEN_CREATE);
    ASSERT_EQ(Os::File::OP_OK, status);

    status = file.seek_absolute(4);
    ASSERT_EQ(Os::File::OP_OK, status);
    FwSizeType position = 0;
    status = file.position(position);
    ASSERT_EQ(Os::File::OP_OK, status);
    ASSERT_EQ(4U, position);

    file.close();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
