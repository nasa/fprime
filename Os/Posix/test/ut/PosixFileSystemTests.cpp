// ======================================================================
// \title Os/Posix/test/ut/PosixFileSystemTests.cpp
// \brief tests for posix implementation for Os::FileSystem
// ======================================================================
#include <fcntl.h>
#include <gtest/gtest.h>
#include "Fw/Types/String.hpp"
#include "Os/Posix/Task.hpp"
#include "Os/test/ut/filesystem/CommonTests.hpp"
#include "Os/test/ut/filesystem/RulesHeaders.hpp"
#include "STest/Pick/Pick.hpp"
#include "STest/Scenario/Scenario.hpp"

// ----------------------------------------------------------------------
// Posix Test Cases
// ----------------------------------------------------------------------

// POSIX-specific test class
class PosixFileSystemTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // Create a test directory
        m_test_dir = "posix_test_dir";
        Os::FileSystem::createDirectory(m_test_dir.c_str());
    }

    void TearDown() override {
        // Clean up test directory, including the files a failed test left behind
        Os::FileSystem::removeFile((m_test_dir + "/test_link.txt").c_str());
        Os::FileSystem::removeFile((m_test_dir + "/test_dir_link").c_str());
        Os::FileSystem::removeFile((m_test_dir + "/test_fifo").c_str());
        Os::FileSystem::removeFile((m_test_dir + "/test_file.txt").c_str());
        Os::FileSystem::removeDirectory(m_test_dir.c_str());
    }

    std::string m_test_dir;
};

// Test POSIX-specific path types (FIFO, symlinks, etc.)
TEST_F(PosixFileSystemTest, DetectSpecialPathTypes) {
    // Test directory detection
    Os::FileSystem::PathType dirType = Os::FileSystem::getSingleton().getPathType(m_test_dir.c_str());
    ASSERT_EQ(dirType, Os::FileSystem::PathType::DIRECTORY) << "Failed to detect directory: " << m_test_dir;

    // Create a test file
    std::string testFile = m_test_dir + "/test_file.txt";
    ASSERT_EQ(Os::FileSystem::touch(testFile.c_str()), Os::FileSystem::Status::OP_OK) << "Failed to create test file";

    // Test file detection
    Os::FileSystem::PathType fileType = Os::FileSystem::getSingleton().getPathType(testFile.c_str());
    ASSERT_EQ(fileType, Os::FileSystem::PathType::FILE) << "Failed to detect file: " << testFile;

    // Test nonexistent path
    std::string nonExistentPath = "non_existent_path";
    Os::FileSystem::PathType nonExistentType = Os::FileSystem::getSingleton().getPathType(nonExistentPath.c_str());
    ASSERT_EQ(nonExistentType, Os::FileSystem::PathType::NOT_EXIST) << "Failed to detect nonexistent path";

    // Clean up test file
    ASSERT_EQ(Os::FileSystem::removeFile(testFile.c_str()), Os::FileSystem::Status::OP_OK)
        << "Failed to remove test file";

    // Test FIFO (named pipe)
    std::string fifoPath = m_test_dir + "/test_fifo";
    ASSERT_EQ(mkfifo(fifoPath.c_str(), 0666), 0) << "Failed to create FIFO";

    Os::FileSystem::PathType fifoType = Os::FileSystem::getPathType(fifoPath.c_str());
    ASSERT_EQ(fifoType, Os::FileSystem::PathType::OTHER) << "Failed to detect FIFO as OTHER type";

    // Clean up FIFO
    ASSERT_EQ(unlink(fifoPath.c_str()), 0) << "Failed to remove FIFO";

    // Test directory vs file with similar names
    std::string subdirPath = m_test_dir + "/test_subdir";
    ASSERT_EQ(Os::FileSystem::createDirectory(subdirPath.c_str()), Os::FileSystem::Status::OP_OK)
        << "Failed to create test subdirectory";

    // Create a file with the same name as the directory plus extension
    ASSERT_EQ(Os::FileSystem::touch((subdirPath + ".txt").c_str()), Os::FileSystem::Status::OP_OK)
        << "Failed to create test file";

    // Verify directory detection
    ASSERT_EQ(Os::FileSystem::getPathType(subdirPath.c_str()), Os::FileSystem::PathType::DIRECTORY)
        << "Failed to detect directory with file in same path";

    // Verify file detection
    ASSERT_EQ(Os::FileSystem::getPathType((subdirPath + ".txt").c_str()), Os::FileSystem::PathType::FILE)
        << "Failed to detect file with directory in same path";

    // Clean up subdirectory
    ASSERT_EQ(Os::FileSystem::removeDirectory(subdirPath.c_str()), Os::FileSystem::Status::OP_OK)
        << "Failed to remove test directory";
}

// Copying a file onto a hard link to itself leaves the file unchanged
TEST_F(PosixFileSystemTest, CopyFileOntoHardLink) {
    const std::string filePath = m_test_dir + "/test_file.txt";
    const std::string linkPath = m_test_dir + "/test_link.txt";
    const U8 contents[] = {'A', 'B', 'C'};

    Os::File file;
    ASSERT_EQ(file.open(filePath.c_str(), Os::File::OPEN_CREATE), Os::File::OP_OK);
    FwSizeType size = sizeof(contents);
    ASSERT_EQ(file.write(contents, size), Os::File::OP_OK);
    file.close();
    ASSERT_EQ(link(filePath.c_str(), linkPath.c_str()), 0) << "Failed to create hard link";

    ASSERT_EQ(Os::FileSystem::copyFile(filePath.c_str(), linkPath.c_str()), Os::FileSystem::Status::OP_OK);

    U8 readBack[sizeof(contents)] = {};
    size = sizeof(readBack);
    ASSERT_EQ(file.open(filePath.c_str(), Os::File::OPEN_READ), Os::File::OP_OK);
    ASSERT_EQ(file.read(readBack, size), Os::File::OP_OK);
    file.close();
    ASSERT_EQ(size, sizeof(contents));
    ASSERT_EQ(memcmp(readBack, contents, sizeof(contents)), 0);
}

// Copying a file onto a symbolic link to itself leaves the file unchanged
TEST_F(PosixFileSystemTest, CopyFileOntoSymbolicLink) {
    const std::string filePath = m_test_dir + "/test_file.txt";
    const std::string linkPath = m_test_dir + "/test_link.txt";
    const U8 contents[] = {'A', 'B', 'C'};

    Os::File file;
    ASSERT_EQ(file.open(filePath.c_str(), Os::File::OPEN_CREATE), Os::File::OP_OK);
    FwSizeType size = sizeof(contents);
    ASSERT_EQ(file.write(contents, size), Os::File::OP_OK);
    file.close();
    ASSERT_EQ(symlink("test_file.txt", linkPath.c_str()), 0) << "Failed to create symbolic link";

    ASSERT_EQ(Os::FileSystem::copyFile(filePath.c_str(), linkPath.c_str()), Os::FileSystem::Status::OP_OK);

    U8 readBack[sizeof(contents)] = {};
    size = sizeof(readBack);
    ASSERT_EQ(file.open(filePath.c_str(), Os::File::OPEN_READ), Os::File::OP_OK);
    ASSERT_EQ(file.read(readBack, size), Os::File::OP_OK);
    file.close();
    ASSERT_EQ(size, sizeof(contents));
    ASSERT_EQ(memcmp(readBack, contents, sizeof(contents)), 0);
}

// A symbolic link to a directory has no file size, and copying it leaves the destination file unchanged
TEST_F(PosixFileSystemTest, SymbolicLinkToDirectory) {
    const std::string filePath = m_test_dir + "/test_file.txt";
    const std::string linkPath = m_test_dir + "/test_dir_link";
    const U8 contents[] = {'A', 'B', 'C'};

    Os::File file;
    ASSERT_EQ(file.open(filePath.c_str(), Os::File::OPEN_CREATE), Os::File::OP_OK);
    FwSizeType size = sizeof(contents);
    ASSERT_EQ(file.write(contents, size), Os::File::OP_OK);
    file.close();
    ASSERT_EQ(symlink(".", linkPath.c_str()), 0) << "Failed to create symbolic link";

    size = 0;
    ASSERT_EQ(Os::FileSystem::getFileSize(linkPath.c_str(), size), Os::FileSystem::Status::IS_DIR);
    ASSERT_EQ(Os::FileSystem::copyFile(linkPath.c_str(), filePath.c_str()), Os::FileSystem::Status::IS_DIR);

    ASSERT_EQ(Os::FileSystem::getFileSize(filePath.c_str(), size), Os::FileSystem::Status::OP_OK);
    ASSERT_EQ(size, sizeof(contents));
}

// Copying a file onto a named pipe that has a reader does not block and writes the file to the pipe
TEST_F(PosixFileSystemTest, CopyFileOntoFifo) {
    const std::string filePath = m_test_dir + "/test_file.txt";
    const std::string fifoPath = m_test_dir + "/test_fifo";
    const U8 contents[] = {'A', 'B', 'C'};

    Os::File file;
    ASSERT_EQ(file.open(filePath.c_str(), Os::File::OPEN_CREATE), Os::File::OP_OK);
    FwSizeType size = sizeof(contents);
    ASSERT_EQ(file.write(contents, size), Os::File::OP_OK);
    file.close();
    ASSERT_EQ(mkfifo(fifoPath.c_str(), 0666), 0) << "Failed to create FIFO";
    const int reader = ::open(fifoPath.c_str(), O_RDONLY | O_NONBLOCK);
    ASSERT_GE(reader, 0) << "Failed to open FIFO";

    // The status is not checked: a pipe cannot be synchronized, so the write reports an error after the data is sent
    (void)Os::FileSystem::copyFile(filePath.c_str(), fifoPath.c_str());

    U8 readBack[sizeof(contents)] = {};
    const ssize_t readSize = ::read(reader, readBack, sizeof(readBack));
    ::close(reader);
    ASSERT_EQ(readSize, static_cast<ssize_t>(sizeof(contents)));
    ASSERT_EQ(memcmp(readBack, contents, sizeof(contents)), 0);
}

int main(int argc, char** argv) {
    STest::Random::seed();
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
