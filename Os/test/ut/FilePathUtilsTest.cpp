// ======================================================================
// \title Os/test/ut/FilePathUtilsTest.cpp
// \brief Unit tests for Os::FilePathUtils
// ======================================================================
#include <gtest/gtest.h>
#include <Fw/Types/FileNameString.hpp>
#include <Fw/Types/StringTemplate.hpp>
#include <Os/FilePathUtils.hpp>
#include <cstring>

// ======================================================================
// FilePathUtils::resolvePath tests
// ======================================================================

class FilePathUtilsResolveTest : public ::testing::Test {};

TEST_F(FilePathUtilsResolveTest, AbsolutePathUnchanged) {
    char resolved[Os::FilePathUtils::MAX_PATH_LENGTH];
    auto status = Os::FilePathUtils::resolvePath("/data/uplink/file.bin", nullptr, resolved, sizeof(resolved));
    ASSERT_EQ(Os::FilePathUtils::VALID, status);
    ASSERT_STREQ("/data/uplink/file.bin", resolved);
}

TEST_F(FilePathUtilsResolveTest, CollapseDotDot) {
    char resolved[Os::FilePathUtils::MAX_PATH_LENGTH];
    auto status = Os::FilePathUtils::resolvePath("/data/uplink/../other/file.bin", nullptr, resolved, sizeof(resolved));
    ASSERT_EQ(Os::FilePathUtils::VALID, status);
    ASSERT_STREQ("/data/other/file.bin", resolved);
}

TEST_F(FilePathUtilsResolveTest, CollapseDot) {
    char resolved[Os::FilePathUtils::MAX_PATH_LENGTH];
    auto status = Os::FilePathUtils::resolvePath("/data/./uplink/./file.bin", nullptr, resolved, sizeof(resolved));
    ASSERT_EQ(Os::FilePathUtils::VALID, status);
    ASSERT_STREQ("/data/uplink/file.bin", resolved);
}

TEST_F(FilePathUtilsResolveTest, DotDotAtRoot) {
    char resolved[Os::FilePathUtils::MAX_PATH_LENGTH];
    auto status = Os::FilePathUtils::resolvePath("/../../../etc/passwd", nullptr, resolved, sizeof(resolved));
    ASSERT_EQ(Os::FilePathUtils::VALID, status);
    ASSERT_STREQ("/etc/passwd", resolved);
}

TEST_F(FilePathUtilsResolveTest, RelativePathWithBaseDir) {
    char resolved[Os::FilePathUtils::MAX_PATH_LENGTH];
    auto status = Os::FilePathUtils::resolvePath("subdir/file.bin", "/data/uplink/", resolved, sizeof(resolved));
    ASSERT_EQ(Os::FilePathUtils::VALID, status);
    ASSERT_STREQ("/data/uplink/subdir/file.bin", resolved);
}

TEST_F(FilePathUtilsResolveTest, RelativePathWithDotDot) {
    char resolved[Os::FilePathUtils::MAX_PATH_LENGTH];
    auto status = Os::FilePathUtils::resolvePath("../escape/file.bin", "/data/uplink/", resolved, sizeof(resolved));
    ASSERT_EQ(Os::FilePathUtils::VALID, status);
    ASSERT_STREQ("/data/escape/file.bin", resolved);
}

TEST_F(FilePathUtilsResolveTest, DoubleSlash) {
    char resolved[Os::FilePathUtils::MAX_PATH_LENGTH];
    auto status = Os::FilePathUtils::resolvePath("/data//uplink///file.bin", nullptr, resolved, sizeof(resolved));
    ASSERT_EQ(Os::FilePathUtils::VALID, status);
    ASSERT_STREQ("/data/uplink/file.bin", resolved);
}

TEST_F(FilePathUtilsResolveTest, NullPath) {
    char resolved[Os::FilePathUtils::MAX_PATH_LENGTH];
    auto status = Os::FilePathUtils::resolvePath(nullptr, nullptr, resolved, sizeof(resolved));
    ASSERT_EQ(Os::FilePathUtils::INVALID_PATH, status);
}

TEST_F(FilePathUtilsResolveTest, EmptyPath) {
    char resolved[Os::FilePathUtils::MAX_PATH_LENGTH];
    auto status = Os::FilePathUtils::resolvePath("", nullptr, resolved, sizeof(resolved));
    ASSERT_EQ(Os::FilePathUtils::INVALID_PATH, status);
}

TEST_F(FilePathUtilsResolveTest, RootPath) {
    char resolved[Os::FilePathUtils::MAX_PATH_LENGTH];
    auto status = Os::FilePathUtils::resolvePath("/", nullptr, resolved, sizeof(resolved));
    ASSERT_EQ(Os::FilePathUtils::VALID, status);
    ASSERT_STREQ("/", resolved);
}

TEST_F(FilePathUtilsResolveTest, TrailingSlash) {
    char resolved[Os::FilePathUtils::MAX_PATH_LENGTH];
    auto status = Os::FilePathUtils::resolvePath("/data/uplink/", nullptr, resolved, sizeof(resolved));
    ASSERT_EQ(Os::FilePathUtils::VALID, status);
    ASSERT_STREQ("/data/uplink", resolved);
}

TEST_F(FilePathUtilsResolveTest, RelativeWithoutBaseDir) {
    char resolved[Os::FilePathUtils::MAX_PATH_LENGTH];
    auto status = Os::FilePathUtils::resolvePath("relative/path", nullptr, resolved, sizeof(resolved));
    ASSERT_EQ(Os::FilePathUtils::INVALID_PATH, status);
}

TEST_F(FilePathUtilsResolveTest, BufferTooSmall) {
    char resolved[5];  // Too small for "/data/uplink/file.bin"
    auto status = Os::FilePathUtils::resolvePath("/data/uplink/file.bin", nullptr, resolved, sizeof(resolved));
    ASSERT_EQ(Os::FilePathUtils::TOO_LONG, status);
}

TEST_F(FilePathUtilsResolveTest, StringBaseOverload) {
    Fw::FileNameString path("/data/./uplink/../uplink/file.bin");
    Fw::FileNameString baseDir("/");
    Fw::FileNameString resolved;
    auto status = Os::FilePathUtils::resolvePath(path, baseDir, resolved);
    ASSERT_EQ(Os::FilePathUtils::VALID, status);
    ASSERT_STREQ("/data/uplink/file.bin", resolved.toChar());
}

// ======================================================================
// FilePathUtils::checkContainment tests
// ======================================================================

class FilePathUtilsContainmentTest : public ::testing::Test {};

TEST_F(FilePathUtilsContainmentTest, PathWithinDirectory) {
    auto status = Os::FilePathUtils::checkContainment("/data/uplink/file.bin", "/data/uplink/");
    ASSERT_EQ(Os::FilePathUtils::VALID, status);
}

TEST_F(FilePathUtilsContainmentTest, PathOutsideDirectory) {
    auto status = Os::FilePathUtils::checkContainment("/data/other/file.bin", "/data/uplink/");
    ASSERT_EQ(Os::FilePathUtils::OUTSIDE_SANDBOX, status);
}

TEST_F(FilePathUtilsContainmentTest, PrefixSharingNonBoundary) {
    // "/data/uploadevil/" shares prefix with "/data/upload/" but is a different directory
    auto status = Os::FilePathUtils::checkContainment("/data/uploadevil/file.bin", "/data/upload/");
    ASSERT_EQ(Os::FilePathUtils::OUTSIDE_SANDBOX, status);
}

TEST_F(FilePathUtilsContainmentTest, PathEqualsDirectoryMinusTrailingSlash) {
    // Path IS the allowed directory itself (without trailing slash)
    auto status = Os::FilePathUtils::checkContainment("/data/uplink", "/data/uplink/");
    ASSERT_EQ(Os::FilePathUtils::VALID, status);
}

TEST_F(FilePathUtilsContainmentTest, RootSandbox) {
    auto status = Os::FilePathUtils::checkContainment("/any/path/file.bin", "/");
    ASSERT_EQ(Os::FilePathUtils::VALID, status);
}

TEST_F(FilePathUtilsContainmentTest, EmptyResolvedPath) {
    auto status = Os::FilePathUtils::checkContainment("", "/data/uplink/");
    ASSERT_EQ(Os::FilePathUtils::OUTSIDE_SANDBOX, status);
}

TEST_F(FilePathUtilsContainmentTest, EmptyAllowedDirectory) {
    auto status = Os::FilePathUtils::checkContainment("/data/file.bin", "");
    ASSERT_EQ(Os::FilePathUtils::OUTSIDE_SANDBOX, status);
}

TEST_F(FilePathUtilsContainmentTest, SubdirectoryContained) {
    auto status = Os::FilePathUtils::checkContainment("/data/uplink/sub/deep/file.bin", "/data/uplink/");
    ASSERT_EQ(Os::FilePathUtils::VALID, status);
}

// ======================================================================
// FilePathUtils::resolveFromCwd tests
// ======================================================================

class FilePathUtilsResolveFromCwdTest : public ::testing::Test {};

TEST_F(FilePathUtilsResolveFromCwdTest, AbsolutePathPassedThrough) {
    char resolved[Os::FilePathUtils::MAX_PATH_LENGTH];
    auto status = Os::FilePathUtils::resolveFromCwd("/data/file.bin", resolved, sizeof(resolved));
    ASSERT_EQ(Os::FilePathUtils::VALID, status);
    ASSERT_STREQ("/data/file.bin", resolved);
}

TEST_F(FilePathUtilsResolveFromCwdTest, RelativePathResolvesAgainstCwd) {
    char resolved[Os::FilePathUtils::MAX_PATH_LENGTH];
    auto status = Os::FilePathUtils::resolveFromCwd("subdir/file.bin", resolved, sizeof(resolved));
    ASSERT_EQ(Os::FilePathUtils::VALID, status);
    // Result should start with "/" (is absolute after resolution)
    ASSERT_EQ('/', resolved[0]);
    // Result should end with "subdir/file.bin"
    const char* suffix = std::strstr(resolved, "subdir/file.bin");
    ASSERT_NE(nullptr, suffix);
}

// ======================================================================
// resolveDirectoryFromCwd tests
// ======================================================================

class FilePathUtilsResolveDirectoryTest : public ::testing::Test {};

TEST_F(FilePathUtilsResolveDirectoryTest, AbsoluteDirectoryGetsTrailingSlash) {
    char resolved[Os::FilePathUtils::MAX_PATH_LENGTH];
    auto status = Os::FilePathUtils::resolveDirectoryFromCwd("/data/uplink", resolved, sizeof(resolved));
    ASSERT_EQ(Os::FilePathUtils::VALID, status);
    ASSERT_STREQ("/data/uplink/", resolved);
}

TEST_F(FilePathUtilsResolveDirectoryTest, TrailingSlashPreserved) {
    char resolved[Os::FilePathUtils::MAX_PATH_LENGTH];
    auto status = Os::FilePathUtils::resolveDirectoryFromCwd("/data/uplink/", resolved, sizeof(resolved));
    ASSERT_EQ(Os::FilePathUtils::VALID, status);
    ASSERT_STREQ("/data/uplink/", resolved);
}

TEST_F(FilePathUtilsResolveDirectoryTest, RootDirectory) {
    char resolved[Os::FilePathUtils::MAX_PATH_LENGTH];
    auto status = Os::FilePathUtils::resolveDirectoryFromCwd("/", resolved, sizeof(resolved));
    ASSERT_EQ(Os::FilePathUtils::VALID, status);
    ASSERT_STREQ("/", resolved);
}

TEST_F(FilePathUtilsResolveDirectoryTest, DotDotCollapsedThenSlashAppended) {
    char resolved[Os::FilePathUtils::MAX_PATH_LENGTH];
    auto status = Os::FilePathUtils::resolveDirectoryFromCwd("/data/tmp/../uplink", resolved, sizeof(resolved));
    ASSERT_EQ(Os::FilePathUtils::VALID, status);
    ASSERT_STREQ("/data/uplink/", resolved);
}

TEST_F(FilePathUtilsResolveDirectoryTest, RelativeDirectoryResolvesAgainstCwd) {
    char resolved[Os::FilePathUtils::MAX_PATH_LENGTH];
    auto status = Os::FilePathUtils::resolveDirectoryFromCwd("subdir/uplink", resolved, sizeof(resolved));
    ASSERT_EQ(Os::FilePathUtils::VALID, status);
    ASSERT_EQ('/', resolved[0]);
    const FwSizeType len = std::strlen(resolved);
    ASSERT_GT(len, 0u);
    ASSERT_EQ('/', resolved[len - 1]);
    ASSERT_NE(nullptr, std::strstr(resolved, "subdir/uplink/"));
}

TEST_F(FilePathUtilsResolveDirectoryTest, ResultIsAcceptedByCheckContainment) {
    char root[Os::FilePathUtils::MAX_PATH_LENGTH];
    ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::resolveDirectoryFromCwd("/data/uplink", root, sizeof(root)));
    ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::checkContainment("/data/uplink/file.bin", root));
    ASSERT_EQ(Os::FilePathUtils::OUTSIDE_SANDBOX, Os::FilePathUtils::checkContainment("/data/uplink2/file.bin", root));
}

TEST_F(FilePathUtilsResolveDirectoryTest, NoRoomForTrailingSlash) {
    // An absolute directory of MAX_PATH_LENGTH - 1 characters resolves (it fits with its
    // terminator), but the trailing '/' no longer fits
    char longDir[Os::FilePathUtils::MAX_PATH_LENGTH];
    (void)std::memset(longDir, 'a', sizeof(longDir));
    longDir[0] = '/';
    longDir[sizeof(longDir) - 1] = '\0';
    char resolved[Os::FilePathUtils::MAX_PATH_LENGTH];
    auto status = Os::FilePathUtils::resolveDirectoryFromCwd(longDir, resolved, sizeof(resolved));
    ASSERT_EQ(Os::FilePathUtils::TOO_LONG, status);
}

// ======================================================================
// baseName tests
// ======================================================================

namespace {

//! Expected result of a baseName or joinPath call
struct PathCase {
    const char* first;     //!< path (baseName) or directory (joinPath)
    const char* second;    //!< unused (baseName) or name (joinPath)
    const char* expected;  //!< expected output on success
};

//! Fill a buffer with a sentinel so tests can tell that it was left alone
void fillSentinel(char* buffer, FwSizeType size) {
    (void)std::memset(buffer, 'X', size - 1);
    buffer[size - 1] = '\0';
}

}  // namespace

class FilePathUtilsBaseNameTest : public ::testing::Test {};

TEST_F(FilePathUtilsBaseNameTest, ValidPaths) {
    const PathCase cases[] = {
        {"/data/downlink/file.bin", nullptr, "file.bin"},   // absolute path
        {"data/file.bin", nullptr, "file.bin"},             // relative path
        {"file.bin", nullptr, "file.bin"},                  // no separator: path is its own base name
        {"/file.bin", nullptr, "file.bin"},                 // file in the root directory
        {"/data/file.bin/", nullptr, "file.bin"},           // one trailing separator
        {"/data/file.bin//", nullptr, "file.bin"},          // two trailing separators
        {"/data/file.bin////", nullptr, "file.bin"},        // many trailing separators
        {"/data//file.bin", nullptr, "file.bin"},           // doubled separator before the name
        {"//data///sub//file.bin//", nullptr, "file.bin"},  // doubled separators everywhere
        {"dir/", nullptr, "dir"},                           // relative directory with trailing separator
        {"dir//", nullptr, "dir"},                          // relative directory with two trailing separators
        {"/a", nullptr, "a"},                               // one-character name
        {"a", nullptr, "a"},                                // one-character path
        {"/data/.hidden", nullptr, ".hidden"},              // leading dot is part of the name
        {"/data/archive.tar.gz", nullptr, "archive.tar.gz"},
        {"/data/name with space", nullptr, "name with space"},
        {"/data/.", nullptr, "."},    // "." is not interpreted
        {"/data/..", nullptr, ".."},  // ".." is not interpreted
        {"/data/../", nullptr, ".."},
        {".", nullptr, "."},
        {"..", nullptr, ".."},
    };
    for (const PathCase& testCase : cases) {
        char name[Os::FilePathUtils::MAX_PATH_LENGTH];
        fillSentinel(name, sizeof(name));
        ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::baseName(testCase.first, name, sizeof(name)))
            << "path: " << testCase.first;
        ASSERT_STREQ(testCase.expected, name) << "path: " << testCase.first;
    }
}

TEST_F(FilePathUtilsBaseNameTest, PathsWithoutBaseName) {
    const char* const paths[] = {"", "/", "//", "///"};
    for (const char* path : paths) {
        char name[16];
        fillSentinel(name, sizeof(name));
        ASSERT_EQ(Os::FilePathUtils::INVALID_PATH, Os::FilePathUtils::baseName(path, name, sizeof(name)))
            << "path: \"" << path << "\"";
        ASSERT_STREQ("XXXXXXXXXXXXXXX", name) << "output must be untouched on failure";
    }
}

TEST_F(FilePathUtilsBaseNameTest, OutputBufferBoundary) {
    // "file.bin" is 8 characters: it needs 9 bytes with its terminator
    char exact[9];
    ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::baseName("/data/file.bin//", exact, sizeof(exact)));
    ASSERT_STREQ("file.bin", exact);

    char small[8];
    fillSentinel(small, sizeof(small));
    ASSERT_EQ(Os::FilePathUtils::TOO_LONG, Os::FilePathUtils::baseName("/data/file.bin//", small, sizeof(small)));
    ASSERT_STREQ("XXXXXXX", small) << "output must be untouched on failure";

    char one[1] = {'X'};
    ASSERT_EQ(Os::FilePathUtils::TOO_LONG, Os::FilePathUtils::baseName("a", one, sizeof(one)));
    ASSERT_EQ('X', one[0]);

    // A zero-sized output buffer is rejected without being written
    char guard = 'X';
    ASSERT_EQ(Os::FilePathUtils::TOO_LONG, Os::FilePathUtils::baseName("a", &guard, 0));
    ASSERT_EQ('X', guard);
}

TEST_F(FilePathUtilsBaseNameTest, InputLengthBoundary) {
    // Longest accepted input: MAX_PATH_LENGTH - 1 characters
    char longest[Os::FilePathUtils::MAX_PATH_LENGTH];
    (void)std::memset(longest, 'a', sizeof(longest));
    longest[0] = '/';
    longest[sizeof(longest) - 1] = '\0';
    char name[Os::FilePathUtils::MAX_PATH_LENGTH];
    ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::baseName(longest, name, sizeof(name)));
    ASSERT_STREQ(&longest[1], name);

    // One character more is not terminated within MAX_PATH_LENGTH
    char overlong[Os::FilePathUtils::MAX_PATH_LENGTH + 1];
    (void)std::memset(overlong, 'a', sizeof(overlong));
    overlong[sizeof(overlong) - 1] = '\0';
    fillSentinel(name, sizeof(name));
    ASSERT_EQ(Os::FilePathUtils::INVALID_PATH, Os::FilePathUtils::baseName(overlong, name, sizeof(name)));
    ASSERT_EQ('X', name[0]) << "output must be untouched on failure";
}

TEST_F(FilePathUtilsBaseNameTest, StringBaseOverload) {
    Fw::FileNameString name;
    ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::baseName(Fw::FileNameString("/data/file.bin//"), name));
    ASSERT_STREQ("file.bin", name.toChar());
    ASSERT_EQ(8u, name.length());

    ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::baseName(Fw::FileNameString("file.bin"), name));
    ASSERT_STREQ("file.bin", name.toChar());
}

TEST_F(FilePathUtilsBaseNameTest, StringBaseOverloadFailureLeavesOutput) {
    Fw::FileNameString name("previous");
    ASSERT_EQ(Os::FilePathUtils::INVALID_PATH, Os::FilePathUtils::baseName(Fw::FileNameString(""), name));
    ASSERT_STREQ("previous", name.toChar());
    ASSERT_EQ(Os::FilePathUtils::INVALID_PATH, Os::FilePathUtils::baseName(Fw::FileNameString("//"), name));
    ASSERT_STREQ("previous", name.toChar());

    // Output string too small for the base name: capacity 8 holds 7 characters
    Fw::StringTemplate<7> small("old");
    ASSERT_EQ(Os::FilePathUtils::TOO_LONG, Os::FilePathUtils::baseName(Fw::FileNameString("/data/file.bin"), small));
    ASSERT_STREQ("old", small.toChar());
    // and exactly large enough
    Fw::StringTemplate<8> exact("old");
    ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::baseName(Fw::FileNameString("/data/file.bin"), exact));
    ASSERT_STREQ("file.bin", exact.toChar());
}

// ======================================================================
// joinPath tests
// ======================================================================

class FilePathUtilsJoinPathTest : public ::testing::Test {};

TEST_F(FilePathUtilsJoinPathTest, ValidJoins) {
    const PathCase cases[] = {
        {"/data/archive", "file.bin", "/data/archive/file.bin"},      // no trailing separator
        {"/data/archive/", "file.bin", "/data/archive/file.bin"},     // one trailing separator
        {"/data/archive//", "file.bin", "/data/archive/file.bin"},    // two trailing separators
        {"/data/archive////", "file.bin", "/data/archive/file.bin"},  // many trailing separators
        {"/", "file.bin", "/file.bin"},                               // root directory
        {"//", "file.bin", "/file.bin"},                              // root directory written twice
        {"///", "file.bin", "/file.bin"},
        {"archive", "file.bin", "archive/file.bin"},                // relative directory
        {"archive/", "file.bin", "archive/file.bin"},               // relative directory, trailing separator
        {"archive//", "file.bin", "archive/file.bin"},              // relative directory, two trailing separators
        {".", "file.bin", "./file.bin"},                            // "." is not interpreted
        {"..", "file.bin", "../file.bin"},                          // ".." is not interpreted
        {"/data//archive", "file.bin", "/data//archive/file.bin"},  // interior separators are kept
        {"/data", "/file.bin", "/data/file.bin"},                   // leading separator of the name is dropped
        {"/data/", "//file.bin", "/data/file.bin"},                 // separators on both sides collapse to one
        {"/data//", "///file.bin", "/data/file.bin"},
        {"/", "/file.bin", "/file.bin"},
        {"/data", "sub/file.bin", "/data/sub/file.bin"},  // name may contain separators
        {"/data", "file.bin/", "/data/file.bin/"},        // trailing separator of the name is kept
        {"d", "f", "d/f"},                                // shortest parts
    };
    for (const PathCase& testCase : cases) {
        char joined[Os::FilePathUtils::MAX_PATH_LENGTH];
        fillSentinel(joined, sizeof(joined));
        ASSERT_EQ(Os::FilePathUtils::VALID,
                  Os::FilePathUtils::joinPath(testCase.first, testCase.second, joined, sizeof(joined)))
            << "directory: " << testCase.first << " name: " << testCase.second;
        ASSERT_STREQ(testCase.expected, joined) << "directory: " << testCase.first << " name: " << testCase.second;
    }
}

TEST_F(FilePathUtilsJoinPathTest, InvalidParts) {
    const PathCase cases[] = {
        {"", "file.bin", nullptr},  // empty directory
        {"", "", nullptr},          // both empty
        {"/data", "", nullptr},     // empty name
        {"/data", "/", nullptr},    // name made only of separators
        {"/data", "//", nullptr},  {"/", "/", nullptr}, {"//", "//", nullptr},
    };
    for (const PathCase& testCase : cases) {
        char joined[16];
        fillSentinel(joined, sizeof(joined));
        ASSERT_EQ(Os::FilePathUtils::INVALID_PATH,
                  Os::FilePathUtils::joinPath(testCase.first, testCase.second, joined, sizeof(joined)))
            << "directory: \"" << testCase.first << "\" name: \"" << testCase.second << "\"";
        ASSERT_STREQ("XXXXXXXXXXXXXXX", joined) << "output must be untouched on failure";
    }
}

TEST_F(FilePathUtilsJoinPathTest, OutputBufferBoundary) {
    // "/data/file.bin" is 14 characters: it needs 15 bytes with its terminator
    char exact[15];
    ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::joinPath("/data//", "file.bin", exact, sizeof(exact)));
    ASSERT_STREQ("/data/file.bin", exact);

    char small[14];
    fillSentinel(small, sizeof(small));
    ASSERT_EQ(Os::FilePathUtils::TOO_LONG, Os::FilePathUtils::joinPath("/data//", "file.bin", small, sizeof(small)));
    ASSERT_STREQ("XXXXXXXXXXXXX", small) << "output must be untouched on failure";

    // Root directory: "/f" needs 3 bytes
    char rootExact[3];
    ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::joinPath("/", "f", rootExact, sizeof(rootExact)));
    ASSERT_STREQ("/f", rootExact);
    char rootSmall[2] = {'X', '\0'};
    ASSERT_EQ(Os::FilePathUtils::TOO_LONG, Os::FilePathUtils::joinPath("/", "f", rootSmall, sizeof(rootSmall)));
    ASSERT_STREQ("X", rootSmall);

    // Buffers too small for even a separator and a terminator are rejected without being written
    char guard = 'X';
    ASSERT_EQ(Os::FilePathUtils::TOO_LONG, Os::FilePathUtils::joinPath("/", "f", &guard, 1));
    ASSERT_EQ(Os::FilePathUtils::TOO_LONG, Os::FilePathUtils::joinPath("/", "f", &guard, 0));
    ASSERT_EQ('X', guard);
}

TEST_F(FilePathUtilsJoinPathTest, InputLengthBoundary) {
    // Longest accepted inputs: MAX_PATH_LENGTH - 1 characters each
    char longest[Os::FilePathUtils::MAX_PATH_LENGTH];
    (void)std::memset(longest, 'a', sizeof(longest));
    longest[sizeof(longest) - 1] = '\0';

    // Both at full length: accepted as inputs, joined result fits in a buffer of twice the size
    char large[2 * Os::FilePathUtils::MAX_PATH_LENGTH];
    ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::joinPath(longest, longest, large, sizeof(large)));
    ASSERT_EQ(2 * (sizeof(longest) - 1) + 1, std::strlen(large));
    ASSERT_EQ('/', large[sizeof(longest) - 1]);

    // ... one byte less than needed does not fit
    char joined[2 * Os::FilePathUtils::MAX_PATH_LENGTH - 1];
    fillSentinel(joined, sizeof(joined));
    ASSERT_EQ(Os::FilePathUtils::TOO_LONG, Os::FilePathUtils::joinPath(longest, longest, joined, sizeof(joined)));
    ASSERT_EQ('X', joined[0]) << "output must be untouched on failure";

    // Trailing separators of the directory do not count against the output
    char slashes[Os::FilePathUtils::MAX_PATH_LENGTH];
    (void)std::memset(slashes, '/', sizeof(slashes));
    slashes[0] = 'd';
    slashes[sizeof(slashes) - 1] = '\0';
    char tiny[4];
    ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::joinPath(slashes, "f", tiny, sizeof(tiny)));
    ASSERT_STREQ("d/f", tiny);

    // An input not terminated within MAX_PATH_LENGTH is rejected, whichever part it is
    char overlong[Os::FilePathUtils::MAX_PATH_LENGTH + 1];
    (void)std::memset(overlong, 'a', sizeof(overlong));
    overlong[sizeof(overlong) - 1] = '\0';
    fillSentinel(large, sizeof(large));
    ASSERT_EQ(Os::FilePathUtils::INVALID_PATH, Os::FilePathUtils::joinPath(overlong, "f", large, sizeof(large)));
    ASSERT_EQ(Os::FilePathUtils::INVALID_PATH, Os::FilePathUtils::joinPath("/d", overlong, large, sizeof(large)));
    ASSERT_EQ('X', large[0]) << "output must be untouched on failure";
}

TEST_F(FilePathUtilsJoinPathTest, StringBaseOverload) {
    Fw::FileNameString joined;
    ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::joinPath(Fw::FileNameString("/data/archive//"),
                                                                    Fw::FileNameString("file.bin"), joined));
    ASSERT_STREQ("/data/archive/file.bin", joined.toChar());
    ASSERT_EQ(22u, joined.length());

    ASSERT_EQ(Os::FilePathUtils::VALID,
              Os::FilePathUtils::joinPath(Fw::FileNameString("/"), Fw::FileNameString("file.bin"), joined));
    ASSERT_STREQ("/file.bin", joined.toChar());
}

TEST_F(FilePathUtilsJoinPathTest, StringBaseOverloadFailureLeavesOutput) {
    Fw::FileNameString joined("previous");
    ASSERT_EQ(Os::FilePathUtils::INVALID_PATH,
              Os::FilePathUtils::joinPath(Fw::FileNameString(""), Fw::FileNameString("file.bin"), joined));
    ASSERT_STREQ("previous", joined.toChar());
    ASSERT_EQ(Os::FilePathUtils::INVALID_PATH,
              Os::FilePathUtils::joinPath(Fw::FileNameString("/data"), Fw::FileNameString(""), joined));
    ASSERT_STREQ("previous", joined.toChar());

    // "/data/file.bin" is 14 characters: StringTemplate<13> is one too small, <14> is exact
    Fw::StringTemplate<13> small("old");
    ASSERT_EQ(Os::FilePathUtils::TOO_LONG,
              Os::FilePathUtils::joinPath(Fw::FileNameString("/data/"), Fw::FileNameString("file.bin"), small));
    ASSERT_STREQ("old", small.toChar());
    Fw::StringTemplate<14> exact("old");
    ASSERT_EQ(Os::FilePathUtils::VALID,
              Os::FilePathUtils::joinPath(Fw::FileNameString("/data/"), Fw::FileNameString("file.bin"), exact));
    ASSERT_STREQ("/data/file.bin", exact.toChar());
}

TEST_F(FilePathUtilsJoinPathTest, BaseNameThenJoin) {
    // The move-into-directory use: <directory>/<base name of source>
    Fw::FileNameString name;
    Fw::FileNameString joined;
    ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::baseName(Fw::FileNameString("/poll/in/file.bin"), name));
    ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::joinPath(Fw::FileNameString("/archive//"), name, joined));
    ASSERT_STREQ("/archive/file.bin", joined.toChar());
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
