// ----------------------------------------------------------------------
// Main.cpp
// ----------------------------------------------------------------------

#include "FileManagerTester.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "STest/Random/Random.hpp"

TEST(Test, createDirectorySucceed) {
    Svc::FileManagerTester tester;
    tester.createDirectorySucceed();
}

TEST(Test, createDirectoryFail) {
    Svc::FileManagerTester tester;
    tester.createDirectoryFail();
}

TEST(Test, moveFileSucceed) {
    Svc::FileManagerTester tester;
    tester.moveFileSucceed();
}

TEST(Test, moveFileFail) {
    Svc::FileManagerTester tester;
    tester.moveFileFail();
}

TEST(Test, removeDirectorySucceed) {
    Svc::FileManagerTester tester;
    tester.removeDirectorySucceed();
}

TEST(Test, removeDirectoryFail) {
    Svc::FileManagerTester tester;
    tester.removeDirectoryFail();
}

TEST(Test, removeFileSucceed) {
    Svc::FileManagerTester tester;
    tester.removeFileSucceed();
}

TEST(Test, removeFileFail) {
    Svc::FileManagerTester tester;
    tester.removeFileFail();
}

TEST(Test, appendFileSucceedNewFile) {
    Svc::FileManagerTester tester;
    tester.appendFileSucceed_newFile();
}

TEST(Test, appendFileSucceedExistingFile) {
    Svc::FileManagerTester tester;
    tester.appendFileSucceed_existingFile();
}

TEST(Test, appendFileFail) {
    Svc::FileManagerTester tester;
    tester.appendFileFail();
}

TEST(Test, fileSizeSucceed) {
    Svc::FileManagerTester tester;
    tester.fileSizeSucceed();
}

TEST(Test, fileSizeFail) {
    Svc::FileManagerTester tester;
    tester.fileSizeFail();
}

TEST(Test, calculateCrcSucceed) {
    Svc::FileManagerTester tester;
    tester.calculateCrcSucceed();
}

TEST(Test, listDirectorySucceed) {
    Svc::FileManagerTester tester;
    tester.listDirectorySucceed();
}

TEST(Test, listDirectoryFail) {
    Svc::FileManagerTester tester;
    tester.listDirectoryFail();
}

TEST(Test, listDirectoryWithSubdirs) {
    Svc::FileManagerTester tester;
    tester.listDirectoryWithSubdirs();
}

TEST(Boundary, listDirectoryLongEntryPath) {
    COMMENT("An entry path of FileNameStringSize characters is listed; one past it is reported and skipped.");
    REQUIREMENT("SVC-FILEMANAGER-005");
    Svc::FileManagerTester tester;
    tester.listDirectoryLongEntryPath();
}

TEST(Test, listDirectorySymlinkDotDot) {
    COMMENT("Entry types and sizes are read through the canonical directory path.");
    REQUIREMENT("SVC-FILEMANAGER-005");
    Svc::FileManagerTester tester;
    tester.listDirectorySymlinkDotDot();
}

TEST(Test, generateDpSucceed) {
    Svc::FileManagerTester tester;
    tester.generateDpSucceed();
}

TEST(Test, generateDpFileNotFound) {
    Svc::FileManagerTester tester;
    tester.generateDpFileNotFound();
}

TEST(Test, generateDpEmptyFile) {
    Svc::FileManagerTester tester;
    tester.generateDpEmptyFile();
}

TEST(Test, generateDpChunkSizeClamped) {
    Svc::FileManagerTester tester;
    tester.generateDpChunkSizeClamped();
}

TEST(Test, generateDpPartialRange) {
    Svc::FileManagerTester tester;
    tester.generateDpPartialRange();
}

TEST(Test, generateDpInvalidRange) {
    Svc::FileManagerTester tester;
    tester.generateDpInvalidRange();
}

TEST(Boundary, generateDpChunkSizeLimits) {
    COMMENT("A chunk size of GENERATE_DP_MAX_CHUNK_SIZE is used as given; one past it is clamped to it.");
    REQUIREMENT("SVC-FILEMANAGER-007");
    Svc::FileManagerTester tester;
    tester.generateDpChunkSizeLimits();
}

TEST(Boundary, generateDpBeginAtEnd) {
    COMMENT("A begin offset one below the end offset is accepted; a begin offset equal to it is rejected.");
    REQUIREMENT("SVC-FILEMANAGER-007");
    Svc::FileManagerTester tester;
    tester.generateDpBeginAtEnd();
}

TEST(Boundary, generateDpChunksPerTick) {
    COMMENT("Each schedIn call emits exactly CHUNKS_PER_RATE_TICK chunks.");
    REQUIREMENT("SVC-FILEMANAGER-007");
    Svc::FileManagerTester tester;
    tester.generateDpChunksPerTick();
}

TEST(Boundary, listDirectoryFilesPerTick) {
    COMMENT("Each schedIn call lists exactly FILES_PER_RATE_TICK directory entries.");
    REQUIREMENT("SVC-FILEMANAGER-005");
    Svc::FileManagerTester tester;
    tester.listDirectoryFilesPerTick();
}

TEST(Test, generateDpBufferFailure) {
    Svc::FileManagerTester tester;
    tester.generateDpBufferFailure();
}

TEST(Test, generateDpWhileBusy) {
    Svc::FileManagerTester tester;
    tester.generateDpWhileBusy();
}

TEST(Test, generateDpSerializationFailure) {
    Svc::FileManagerTester tester;
    tester.generateDpSerializationFailure();
}

TEST(Test, generateDpImmediateMode) {
    Svc::FileManagerTester tester;
    tester.generateDpImmediateMode();
}

TEST(Test, generateDpCustomPriority) {
    Svc::FileManagerTester tester;
    tester.generateDpCustomPriority();
}

TEST(Sandbox, rejectsOutsidePaths) {
    Svc::FileManagerTester tester;
    tester.sandboxRejectsOutsidePaths();
}

TEST(Sandbox, failClosed) {
    Svc::FileManagerTester tester;
    tester.sandboxFailClosed();
}

TEST(Sandbox, resolvesPaths) {
    Svc::FileManagerTester tester;
    tester.sandboxResolvesPaths();
}

TEST(Sandbox, pathLengthLimits) {
    Svc::FileManagerTester tester;
    tester.sandboxPathLengthLimits();
}

TEST(Sandbox, dirLengthLimits) {
    Svc::FileManagerTester tester;
    tester.sandboxDirLengthLimits();
}

TEST(Sandbox, openRootIsUnrestricted) {
    Svc::FileManagerTester tester;
    tester.sandboxOpenRootIsUnrestricted();
}

TEST(FileManagerRules, Random) {
    COMMENT("Random dispatch of the Files rules against a shadow model of the file system");
    STest::Random::seed();
    Svc::FileManagerTester tester;
    tester.runRandomRules(20000);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
