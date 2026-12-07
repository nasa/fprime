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

//! Inputs and expected output of a baseName or joinPath call
struct PathCase {
    const char* first;     //!< path (baseName) or directory (joinPath)
    const char* second;    //!< unused (baseName) or name (joinPath)
    const char* expected;  //!< expected output on success
};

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
        Fw::FileNameString name("previous");
        ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::baseName(Fw::FileNameString(testCase.first), name))
            << "path: " << testCase.first;
        ASSERT_STREQ(testCase.expected, name.toChar()) << "path: " << testCase.first;
        ASSERT_EQ(std::strlen(testCase.expected), name.length()) << "path: " << testCase.first;
    }
}

TEST_F(FilePathUtilsBaseNameTest, PathsWithoutBaseName) {
    const char* const paths[] = {"", "/", "//", "///"};
    for (const char* path : paths) {
        Fw::FileNameString name("previous");
        ASSERT_EQ(Os::FilePathUtils::INVALID_PATH, Os::FilePathUtils::baseName(Fw::FileNameString(path), name))
            << "path: \"" << path << "\"";
        ASSERT_STREQ("previous", name.toChar()) << "output must be untouched on failure";
    }
}

TEST_F(FilePathUtilsBaseNameTest, OutputCapacityBoundary) {
    const Fw::FileNameString path("/data/file.bin//");
    // "file.bin" is 8 characters: StringTemplate<8> holds it exactly
    Fw::StringTemplate<8> exact("old");
    ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::baseName(path, exact));
    ASSERT_STREQ("file.bin", exact.toChar());

    Fw::StringTemplate<7> small("old");
    ASSERT_EQ(Os::FilePathUtils::TOO_LONG, Os::FilePathUtils::baseName(path, small));
    ASSERT_STREQ("old", small.toChar()) << "output must be untouched on failure";

    // Smallest output: one character fits, two do not
    Fw::StringTemplate<1> one("o");
    ASSERT_EQ(Os::FilePathUtils::TOO_LONG, Os::FilePathUtils::baseName(Fw::FileNameString("/ab"), one));
    ASSERT_STREQ("o", one.toChar());
    ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::baseName(Fw::FileNameString("/a"), one));
    ASSERT_STREQ("a", one.toChar());
}

TEST_F(FilePathUtilsBaseNameTest, LongestInput) {
    // Path that fills its string: '/' followed by the longest name that fits
    Fw::FileNameString path;
    char longest[Fw::FileNameString::STRING_SIZE + 1];
    (void)std::memset(longest, 'a', sizeof(longest));
    longest[0] = '/';
    longest[sizeof(longest) - 1] = '\0';
    path = longest;
    ASSERT_EQ(sizeof(longest) - 1, path.length());

    Fw::FileNameString name;
    ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::baseName(path, name));
    ASSERT_STREQ(&longest[1], name.toChar());

    // A path made only of separators up to its full length has no base name
    (void)std::memset(longest, '/', sizeof(longest) - 1);
    path = longest;
    name = "previous";
    ASSERT_EQ(Os::FilePathUtils::INVALID_PATH, Os::FilePathUtils::baseName(path, name));
    ASSERT_STREQ("previous", name.toChar());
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
        Fw::FileNameString joined("previous");
        ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::joinPath(Fw::FileNameString(testCase.first),
                                                                        Fw::FileNameString(testCase.second), joined))
            << "directory: " << testCase.first << " name: " << testCase.second;
        ASSERT_STREQ(testCase.expected, joined.toChar())
            << "directory: " << testCase.first << " name: " << testCase.second;
        ASSERT_EQ(std::strlen(testCase.expected), joined.length());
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
        Fw::FileNameString joined("previous");
        ASSERT_EQ(Os::FilePathUtils::INVALID_PATH,
                  Os::FilePathUtils::joinPath(Fw::FileNameString(testCase.first), Fw::FileNameString(testCase.second),
                                              joined))
            << "directory: \"" << testCase.first << "\" name: \"" << testCase.second << "\"";
        ASSERT_STREQ("previous", joined.toChar()) << "output must be untouched on failure";
    }
}

TEST_F(FilePathUtilsJoinPathTest, OutputCapacityBoundary) {
    const Fw::FileNameString directory("/data//");
    const Fw::FileNameString name("file.bin");
    // "/data/file.bin" is 14 characters: StringTemplate<14> holds it exactly
    Fw::StringTemplate<14> exact("old");
    ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::joinPath(directory, name, exact));
    ASSERT_STREQ("/data/file.bin", exact.toChar());

    Fw::StringTemplate<13> small("old");
    ASSERT_EQ(Os::FilePathUtils::TOO_LONG, Os::FilePathUtils::joinPath(directory, name, small));
    ASSERT_STREQ("old", small.toChar()) << "output must be untouched on failure";

    // Root directory: "/f" is 2 characters
    const Fw::FileNameString root("/");
    const Fw::FileNameString shortName("f");
    Fw::StringTemplate<2> rootExact("o");
    ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::joinPath(root, shortName, rootExact));
    ASSERT_STREQ("/f", rootExact.toChar());
    Fw::StringTemplate<1> rootSmall("o");
    ASSERT_EQ(Os::FilePathUtils::TOO_LONG, Os::FilePathUtils::joinPath(root, shortName, rootSmall));
    ASSERT_STREQ("o", rootSmall.toChar());

    // The directory alone fills the output
    Fw::StringTemplate<5> dirOnly("old");
    ASSERT_EQ(Os::FilePathUtils::TOO_LONG, Os::FilePathUtils::joinPath(directory, shortName, dirOnly));
    ASSERT_STREQ("old", dirOnly.toChar());
}

TEST_F(FilePathUtilsJoinPathTest, LongestInputs) {
    // Directory and name that each fill their string
    char longest[Fw::FileNameString::STRING_SIZE + 1];
    (void)std::memset(longest, 'a', sizeof(longest));
    longest[sizeof(longest) - 1] = '\0';
    const Fw::FileNameString full(longest);
    ASSERT_EQ(sizeof(longest) - 1, full.length());

    // The joined path does not fit in a string of the same size ...
    Fw::FileNameString joined("previous");
    ASSERT_EQ(Os::FilePathUtils::TOO_LONG, Os::FilePathUtils::joinPath(full, full, joined));
    ASSERT_STREQ("previous", joined.toChar()) << "output must be untouched on failure";
    ASSERT_EQ(Os::FilePathUtils::TOO_LONG, Os::FilePathUtils::joinPath(full, Fw::FileNameString("f"), joined));
    ASSERT_STREQ("previous", joined.toChar()) << "output must be untouched on failure";

    // ... it fits exactly in 2 * size + 1 characters, and not in one fewer
    Fw::StringTemplate<2 * Fw::FileNameString::STRING_SIZE + 1> large;
    ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::joinPath(full, full, large));
    ASSERT_EQ(2 * full.length() + 1, large.length());
    ASSERT_EQ('/', large.toChar()[full.length()]);
    Fw::StringTemplate<2 * Fw::FileNameString::STRING_SIZE> oneShort("old");
    ASSERT_EQ(Os::FilePathUtils::TOO_LONG, Os::FilePathUtils::joinPath(full, full, oneShort));
    ASSERT_STREQ("old", oneShort.toChar());

    // Trailing separators of the directory do not count against the output
    (void)std::memset(longest, '/', sizeof(longest) - 1);
    longest[0] = 'd';
    Fw::StringTemplate<3> tiny;
    ASSERT_EQ(Os::FilePathUtils::VALID,
              Os::FilePathUtils::joinPath(Fw::FileNameString(longest), Fw::FileNameString("f"), tiny));
    ASSERT_STREQ("d/f", tiny.toChar());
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
