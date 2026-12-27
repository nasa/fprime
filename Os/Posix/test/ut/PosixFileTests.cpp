// ======================================================================
// \title Os/Posix/test/ut/PosixFileTests.cpp
// \brief tests for posix implementation for Os::File
// ======================================================================
#include <fcntl.h>
#include <gtest/gtest.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>
#include <config/FppConstantsAc.hpp>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <list>
#include "Os/File.hpp"
#include "Os/Posix/File.hpp"
#include "Os/test/ut/file/CommonTests.hpp"
#include "STest/Pick/Pick.hpp"
namespace Os {
namespace Test {
namespace FileTest {

std::vector<std::shared_ptr<const std::string> > FILES;
//! PID that owns the test files; death-test children inherit the signal handlers and must not clean up
static pid_t OWNER_PID = 0;

static const U32 MAX_FILES = 500;
static const char BASE_PATH[] = "/tmp/fprime";
static const char TEST_FILE[] = "fprime-os-file-test";
//! Check if we can use the file. F_OK file exists, R_OK, W_OK are read and write.
//! \return true if it exists, false otherwise.
//!
bool check_permissions(const char* path, int permission) {
    return ::access(path, permission) == 0;
}

//! Get a filename, randomly if random is true, otherwise use a basic filename.
//! \param random: true if filename should be random, false if predictable
//! \return: filename to use for testing
//!
std::shared_ptr<std::string> get_test_filename(bool random) {
    const char* filename = TEST_FILE;
    // FileNameStringSize is the max string length; +1 for null terminator
    char full_buffer[FileNameStringSize + 1];
    // Cap random part so full path (BASE_PATH + '/' + random + '\0') fits within FileNameStringSize.
    // sizeof(BASE_PATH) accounts for strlen(BASE_PATH) + null terminator, which equals the prefix
    // length (strlen(BASE_PATH) + '/') by coincidence. Subtract 1 to account for the null terminator.
    static const size_t MAX_RANDOM_LEN = FileNameStringSize - sizeof(BASE_PATH) - 1;
    char buffer[MAX_RANDOM_LEN + 1];
    // When random, select random characters
    if (random) {
        filename = buffer;
        size_t i = 0;
        for (i = 0; i < STest::Pick::lowerUpper(2, MAX_RANDOM_LEN); i++) {
            char selected_character = static_cast<char>(STest::Pick::lowerUpper(48, 126));
            selected_character =
                (selected_character == '/') ? static_cast<char>(selected_character + 1) : selected_character;
            buffer[i] = selected_character;
        }
        buffer[i] = 0;  // Terminate random string
    }
    (void)snprintf(full_buffer, sizeof(full_buffer), "%s/%s", BASE_PATH, filename);
    // Create a shared pointer wrapping our filename buffer
    std::shared_ptr<std::string> pointer(new std::string(full_buffer), std::default_delete<std::string>());
    return pointer;
}

//! Clean-up the files created during this test.
//!
void cleanup(int signal) {
    // Forked death-test children share the filesystem with the parent: only the owning process may remove files
    if (::getpid() != OWNER_PID) {
        return;
    }
    // Ensure the test files are removed only when the test was run
    for (const auto& val : FILES) {
        if (check_permissions(val->c_str(), F_OK)) {
            ::unlink(val->c_str());
        }
    }
    FILES.clear();
}

//! Set up for the test ensures that the test can run at all
//!
void setUp(bool requires_io) {
    std::shared_ptr<std::string> non_random_filename = get_test_filename(false);
    int result = mkdir(BASE_PATH, 0777);
    // Check that we could make the directory for test files
    if (result != 0 && errno != EEXIST) {
        GTEST_SKIP() << "Cannot make directory for test files: " << strerror(errno);
    }
    // IO required and test file exists then skip
    else if (check_permissions(non_random_filename->c_str(), F_OK)) {
        GTEST_SKIP() << "Test file exists: " << non_random_filename->c_str();
    }
    // IO required and cannot read/write to BASE_PATH then skip
    else if (requires_io && not check_permissions(BASE_PATH, R_OK | W_OK)) {
        GTEST_SKIP() << "Cannot read/write in directory: " << BASE_PATH;
    }
    OWNER_PID = ::getpid();
    int signals[] = {SIGQUIT, SIGABRT, SIGTERM, SIGINT, SIGHUP};
    for (unsigned long i = 0; i < FW_NUM_ARRAY_ELEMENTS(signals); i++) {
        // Could not register signal handler
        if (signal(signals[i], cleanup) == SIG_ERR) {
            GTEST_SKIP() << "Cannot register signal handler for cleanup";
        }
    }
}

//! Tear down for the tests cleans up the test file used
//!
void tearDown() {
    cleanup(0);
}

class PosixTester : public Tester {
    //! Check if the test file exists.
    //! \return true if it exists, false otherwise.
    //!
    bool exists(const std::string& filename) const override {
        bool exits = check_permissions(filename.c_str(), F_OK);
        return exits;
    }

    //! Get a filename, randomly if random is true, otherwise use a basic filename.
    //! \param random: true if filename should be random, false if predictable
    //! \return: filename to use for testing
    //!
    std::shared_ptr<const std::string> get_filename(bool random) const override {
        U32 pick = STest::Pick::lowerUpper(0, MAX_FILES);
        if (random && pick < FILES.size()) {
            return FILES[pick];
        }
        std::shared_ptr<const std::string> filename = get_test_filename(random);
        FILES.push_back(filename);
        return filename;
    }

    //! Posix tester is fully functional
    //! \return true
    //!
    bool functional() const override { return true; }
};

std::unique_ptr<Os::Test::FileTest::Tester> get_tester_implementation() {
    return std::unique_ptr<Os::Test::FileTest::Tester>(new Os::Test::FileTest::PosixTester());
}

}  // namespace FileTest
}  // namespace Test
}  // namespace Os

// ======================================================================
// Regression tests for the EINTR retry-condition inversion in
// Os::Posix::PosixFile::read()/write() (Os/Posix/File.cpp).
//
// Prior to the fix, a genuine (non-EINTR) errno such as ENOSPC or EBADF
// took the loop's `continue` branch and busy-retried the identical failing
// syscall, ultimately falling out of the loop with `status` still OP_OK and
// a short/zero byte count -- a false success. Downstream, Svc::FileUplink
// trusts that OP_OK and then FW_ASSERTs on the short count, aborting the
// flight-software process. These tests drive a real (non-EINTR) I/O error
// through the public Os::File API and assert it is surfaced as a non-OP_OK
// status rather than a false success.
// ======================================================================

//! Force a non-EINTR write error (ENOSPC) using /dev/full, which always
//! fails writes with ENOSPC on Linux. This is the direct analogue of the
//! disk-full-during-uplink scenario. Skipped on platforms without /dev/full
//! (e.g. Darwin).
TEST(PosixFileErrorHandling, WriteNoSpaceSurfacesError) {
    if (::access("/dev/full", W_OK) != 0) {
        GTEST_SKIP() << "/dev/full not available on this platform";
    }
    Os::File file;
    if (file.open("/dev/full", Os::File::OPEN_WRITE) != Os::File::Status::OP_OK) {
        GTEST_SKIP() << "Could not open /dev/full for writing";
    }

    U8 buffer[64] = {0};
    FwSizeType size = sizeof(buffer);
    Os::File::Status status = file.write(buffer, size, Os::File::WaitType::NO_WAIT);

    // Before the fix: status == OP_OK with size == 0 (false success).
    EXPECT_NE(status, Os::File::Status::OP_OK);
    EXPECT_EQ(status, Os::File::Status::NO_SPACE);  // ENOSPC maps to NO_SPACE
    file.close();
}

//! Force a non-EINTR write error (EBADF) by closing the descriptor out from
//! under an open Os::File and then writing. Fully deterministic on any POSIX
//! platform, so it exercises the inverted condition on Linux and Darwin alike.
TEST(PosixFileErrorHandling, WriteBadDescriptorSurfacesError) {
    char path_template[] = "/tmp/fprime-os-file-badfd-write-XXXXXX";
    int tmp_fd = ::mkstemp(path_template);
    ASSERT_GE(tmp_fd, 0) << "Failed to create temp file: " << ::strerror(errno);
    ::close(tmp_fd);  // Os::File opens its own descriptor below

    Os::File file;
    ASSERT_EQ(file.open(path_template, Os::File::OPEN_WRITE), Os::File::Status::OP_OK);

    // Close the descriptor Os::File is holding so the next ::write() -> EBADF.
    Os::Posix::File::PosixFileHandle* handle = static_cast<Os::Posix::File::PosixFileHandle*>(file.getHandle());
    ASSERT_GE(handle->m_file_descriptor, 0);
    ::close(handle->m_file_descriptor);

    U8 buffer[16] = {0};
    FwSizeType size = sizeof(buffer);
    Os::File::Status status = file.write(buffer, size, Os::File::WaitType::NO_WAIT);

    // Before the fix: status == OP_OK with size == 0 (false success).
    EXPECT_NE(status, Os::File::Status::OP_OK);
    EXPECT_EQ(status, Os::File::Status::NOT_OPENED);  // EBADF maps to NOT_OPENED
    EXPECT_LT(size, static_cast<FwSizeType>(sizeof(buffer)));

    // Avoid double-closing a possibly-reused descriptor during teardown.
    handle->m_file_descriptor = Os::Posix::File::PosixFileHandle::INVALID_FILE_DESCRIPTOR;
    file.close();
    ::unlink(path_template);
}

//! Symmetric coverage for the read() path: force a non-EINTR read error
//! (EBADF) by closing the descriptor out from under an open Os::File.
TEST(PosixFileErrorHandling, ReadBadDescriptorSurfacesError) {
    char path_template[] = "/tmp/fprime-os-file-badfd-read-XXXXXX";
    int tmp_fd = ::mkstemp(path_template);
    ASSERT_GE(tmp_fd, 0) << "Failed to create temp file: " << ::strerror(errno);
    ::close(tmp_fd);

    Os::File file;
    ASSERT_EQ(file.open(path_template, Os::File::OPEN_READ), Os::File::Status::OP_OK);

    Os::Posix::File::PosixFileHandle* handle = static_cast<Os::Posix::File::PosixFileHandle*>(file.getHandle());
    ASSERT_GE(handle->m_file_descriptor, 0);
    ::close(handle->m_file_descriptor);

    U8 buffer[16] = {0};
    FwSizeType size = sizeof(buffer);
    Os::File::Status status = file.read(buffer, size, Os::File::WaitType::WAIT);

    // Before the fix: status == OP_OK with size == 0 (false success).
    EXPECT_NE(status, Os::File::Status::OP_OK);
    EXPECT_EQ(status, Os::File::Status::NOT_OPENED);  // EBADF maps to NOT_OPENED
    EXPECT_EQ(size, static_cast<FwSizeType>(0));

    handle->m_file_descriptor = Os::Posix::File::PosixFileHandle::INVALID_FILE_DESCRIPTOR;
    file.close();
    ::unlink(path_template);
}

// ======================================================================
// OPEN_READ of a path that is not a regular file
//
// Reading a FIFO or a device can block the caller or never reach the end of
// the file. A project can choose that PosixFile::open refuses one in
// OPEN_READ mode (PosixFile::setNonRegularRead). By default it does not.
// ======================================================================

namespace {
//! Size of the buffers that hold the path of a file in a test directory
constexpr size_t OPEN_READ_PATH_SIZE = 128;

//! Seconds after which a test of the refusal is ended. If the check is lost, the open of a FIFO with no
//! writer never returns: the alarm ends the test executable promptly, and it is reported as failed
constexpr unsigned int OPEN_READ_ALARM_SECONDS = 30;

//! Format the path of the file `name` in the directory `dir` into `path`
void open_read_path(char (&path)[OPEN_READ_PATH_SIZE], const char* dir, const char* name) {
    const int length = ::snprintf(path, sizeof(path), "%s/%s", dir, name);
    ASSERT_GT(length, 0);
    ASSERT_LT(static_cast<size_t>(length), sizeof(path));
}
}  // namespace

//! By default no check is made
TEST(PosixFileOpenReadDefault, NonRegularReadAllowed) {
    ASSERT_EQ(Os::Posix::File::PosixFile::getNonRegularRead(), Os::Posix::File::PosixFile::NON_REGULAR_READ_ALLOWED);
}

//! By default a FIFO opens for reading. The test holds the FIFO open itself, so the open does not wait for a writer
TEST(PosixFileOpenReadDefault, FifoOpens) {
    char dir_template[] = "/tmp/fprime-os-file-fifo-XXXXXX";
    ASSERT_NE(::mkdtemp(dir_template), nullptr) << "Failed to create temp directory: " << ::strerror(errno);
    char fifo_path[OPEN_READ_PATH_SIZE] = {};
    ASSERT_NO_FATAL_FAILURE(open_read_path(fifo_path, dir_template, "fifo"));
    ASSERT_EQ(::mkfifo(fifo_path, 0600), 0) << "Failed to create FIFO: " << ::strerror(errno);
    const int writer_fd = ::open(fifo_path, O_RDWR);
    ASSERT_GE(writer_fd, 0) << "Failed to open FIFO: " << ::strerror(errno);
    const U8 data[4] = {1, 2, 3, 4};
    ASSERT_EQ(::write(writer_fd, data, sizeof(data)), static_cast<ssize_t>(sizeof(data)));

    Os::File file;
    ASSERT_EQ(file.open(fifo_path, Os::File::OPEN_READ), Os::File::Status::OP_OK);
    EXPECT_TRUE(file.isOpen());
    U8 buffer[4] = {0};
    FwSizeType size = sizeof(buffer);
    EXPECT_EQ(file.read(buffer, size, Os::File::WaitType::NO_WAIT), Os::File::Status::OP_OK);
    EXPECT_EQ(size, sizeof(data));
    EXPECT_EQ(::memcmp(buffer, data, sizeof(data)), 0);
    file.close();

    (void)::close(writer_fd);
    (void)::unlink(fifo_path);
    (void)::rmdir(dir_template);
}

//! By default a character device opens for reading. /dev/null is the device every POSIX system has; a read
//! of it returns no data
TEST(PosixFileOpenReadDefault, DeviceOpens) {
    Os::File file;
    ASSERT_EQ(file.open("/dev/null", Os::File::OPEN_READ), Os::File::Status::OP_OK);
    U8 buffer[4] = {1, 1, 1, 1};
    FwSizeType size = sizeof(buffer);
    EXPECT_EQ(file.read(buffer, size, Os::File::WaitType::NO_WAIT), Os::File::Status::OP_OK);
    EXPECT_EQ(size, 0u);
    file.close();
}

//! The tests of the refusal: the project option is chosen for each test, and the default restored after it
class PosixFileOpenRead : public ::testing::Test {
  protected:
    void SetUp() override {
        Os::Posix::File::PosixFile::setNonRegularRead(Os::Posix::File::PosixFile::NON_REGULAR_READ_REFUSED);
        // An open that blocks is not left to an outer timeout: SIGALRM ends the executable
        (void)::alarm(OPEN_READ_ALARM_SECONDS);
    }
    void TearDown() override {
        (void)::alarm(0);
        Os::Posix::File::PosixFile::setNonRegularRead(Os::Posix::File::PosixFile::NON_REGULAR_READ_ALLOWED);
    }
};

//! The option is the one that was set
TEST_F(PosixFileOpenRead, OptionIsSet) {
    ASSERT_EQ(Os::Posix::File::PosixFile::getNonRegularRead(), Os::Posix::File::PosixFile::NON_REGULAR_READ_REFUSED);
}

//! A FIFO with no writer: without the check this open blocks forever
TEST_F(PosixFileOpenRead, FifoRefusedWithoutBlocking) {
    char dir_template[] = "/tmp/fprime-os-file-fifo-XXXXXX";
    ASSERT_NE(::mkdtemp(dir_template), nullptr) << "Failed to create temp directory: " << ::strerror(errno);
    char fifo_path[OPEN_READ_PATH_SIZE] = {};
    ASSERT_NO_FATAL_FAILURE(open_read_path(fifo_path, dir_template, "fifo"));
    ASSERT_EQ(::mkfifo(fifo_path, 0600), 0) << "Failed to create FIFO: " << ::strerror(errno);

    Os::File file;
    EXPECT_EQ(file.open(fifo_path, Os::File::OPEN_READ), Os::File::Status::INVALID_ARGUMENT);
    EXPECT_FALSE(file.isOpen());

    // The refusal follows a symbolic link to the FIFO
    char link_path[OPEN_READ_PATH_SIZE] = {};
    ASSERT_NO_FATAL_FAILURE(open_read_path(link_path, dir_template, "link"));
    ASSERT_EQ(::symlink(fifo_path, link_path), 0);
    EXPECT_EQ(file.open(link_path, Os::File::OPEN_READ), Os::File::Status::INVALID_ARGUMENT);
    EXPECT_FALSE(file.isOpen());

    (void)::unlink(link_path);
    (void)::unlink(fifo_path);
    (void)::rmdir(dir_template);
}

//! A character device. /dev/null is the device every POSIX system has, so the test is not skipped anywhere
TEST_F(PosixFileOpenRead, DeviceRefused) {
    Os::File file;
    EXPECT_EQ(file.open("/dev/null", Os::File::OPEN_READ), Os::File::Status::INVALID_ARGUMENT);
    EXPECT_FALSE(file.isOpen());
}

//! A character device that never reports the end of the file, where the platform has one
TEST_F(PosixFileOpenRead, EndlessDeviceRefused) {
    if (::access("/dev/zero", R_OK) != 0) {
        GTEST_SKIP() << "/dev/zero not available on this platform";
    }
    Os::File file;
    EXPECT_EQ(file.open("/dev/zero", Os::File::OPEN_READ), Os::File::Status::INVALID_ARGUMENT);
    EXPECT_FALSE(file.isOpen());
}

//! A socket: the system open fails before the file type is checked, so the status is the one
//! mapped from that error and not INVALID_ARGUMENT
TEST_F(PosixFileOpenRead, SocketNotOpened) {
    char dir_template[] = "/tmp/fprime-os-file-sock-XXXXXX";
    ASSERT_NE(::mkdtemp(dir_template), nullptr) << "Failed to create temp directory: " << ::strerror(errno);
    char socket_path[OPEN_READ_PATH_SIZE] = {};
    ASSERT_NO_FATAL_FAILURE(open_read_path(socket_path, dir_template, "sock"));
    struct sockaddr_un address = {};
    address.sun_family = AF_UNIX;
    ASSERT_LT(::strlen(socket_path), sizeof(address.sun_path));
    (void)::strncpy(address.sun_path, socket_path, sizeof(address.sun_path) - 1);
    const int socket_fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    ASSERT_GE(socket_fd, 0) << "Failed to create socket: " << ::strerror(errno);
    // bind takes the generic sockaddr pointer; sockaddr_un is the address type for AF_UNIX
    ASSERT_EQ(::bind(socket_fd, reinterpret_cast<struct sockaddr*>(&address), sizeof(address)), 0)
        << "Failed to bind socket: " << ::strerror(errno);

    Os::File file;
    const Os::File::Status status = file.open(socket_path, Os::File::OPEN_READ);
    EXPECT_NE(status, Os::File::Status::OP_OK);
    EXPECT_NE(status, Os::File::Status::INVALID_ARGUMENT);
#if defined(__linux__)
    // ENXIO from the system open
    EXPECT_EQ(status, Os::File::Status::OTHER_ERROR);
#endif
    EXPECT_FALSE(file.isOpen());

    (void)::close(socket_fd);
    (void)::unlink(socket_path);
    (void)::rmdir(dir_template);
}

//! A regular file, directly and through a symbolic link, still opens and reads to its end
TEST_F(PosixFileOpenRead, RegularFileAndLinkStillOpen) {
    char dir_template[] = "/tmp/fprime-os-file-regular-XXXXXX";
    ASSERT_NE(::mkdtemp(dir_template), nullptr) << "Failed to create temp directory: " << ::strerror(errno);
    char file_path[OPEN_READ_PATH_SIZE] = {};
    ASSERT_NO_FATAL_FAILURE(open_read_path(file_path, dir_template, "file"));
    char link_path[OPEN_READ_PATH_SIZE] = {};
    ASSERT_NO_FATAL_FAILURE(open_read_path(link_path, dir_template, "link"));
    const U8 data[4] = {1, 2, 3, 4};

    Os::File file;
    ASSERT_EQ(file.open(file_path, Os::File::OPEN_CREATE), Os::File::Status::OP_OK);
    FwSizeType size = sizeof(data);
    ASSERT_EQ(file.write(data, size), Os::File::Status::OP_OK);
    file.close();
    ASSERT_EQ(::symlink(file_path, link_path), 0);

    const char* const paths[2] = {file_path, link_path};
    for (U32 i = 0; i < 2; i++) {
        U8 buffer[8] = {0};
        ASSERT_EQ(file.open(paths[i], Os::File::OPEN_READ), Os::File::Status::OP_OK) << paths[i];
        // The file was opened without blocking for the check; the descriptor is handed back in blocking mode
        const int descriptor = static_cast<Os::Posix::File::PosixFileHandle*>(file.getHandle())->m_file_descriptor;
        EXPECT_EQ(::fcntl(descriptor, F_GETFL) & O_NONBLOCK, 0);
        size = sizeof(buffer);
        EXPECT_EQ(file.read(buffer, size, Os::File::WaitType::NO_WAIT), Os::File::Status::OP_OK);
        EXPECT_EQ(size, sizeof(data));
        // At the end of the file a read returns no data and does not report an error
        size = sizeof(buffer);
        EXPECT_EQ(file.read(buffer, size, Os::File::WaitType::NO_WAIT), Os::File::Status::OP_OK);
        EXPECT_EQ(size, 0u);
        file.close();
    }

    (void)::unlink(link_path);
    (void)::unlink(file_path);
    (void)::rmdir(dir_template);
}

//! A directory still opens for reading, as it did before the check
TEST_F(PosixFileOpenRead, DirectoryStillOpens) {
    Os::File file;
    EXPECT_EQ(file.open("/tmp", Os::File::OPEN_READ), Os::File::Status::OP_OK);
    file.close();
}

//! The write modes do not make the check: a device still opens for writing
TEST_F(PosixFileOpenRead, WriteModeNotChecked) {
    Os::File file;
    EXPECT_EQ(file.open("/dev/null", Os::File::OPEN_WRITE), Os::File::Status::OP_OK);
    file.close();
}

int main(int argc, char** argv) {
    STest::Random::seed();
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
