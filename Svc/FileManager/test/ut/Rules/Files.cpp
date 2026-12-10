// ======================================================================
// \title  Files.cpp
// \brief  Rule implementations for the Files rule group
//
// The component is driven only through its ports and commands, and
// observed only through its events, telemetry, command responses, data
// products and the file system. Expected behavior comes from a shadow
// model of the files and directories and of the operations under way.
// ======================================================================

#include <sys/stat.h>
#include <unistd.h>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "STest/Pick/Pick.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/FileManager/test/ut/FileManagerTester.hpp"
#include "config/FileManagerConfig.hpp"

namespace Svc {

namespace {

//! The queue depth that the FileManagerTester constructor gives to the component
constexpr FwSizeType RULES_QUEUE_DEPTH = 10;

constexpr U32 RULES_NUM_FILES = 6;  //!< File names in use
constexpr U32 RULES_NUM_DIRS = 3;   //!< Directory names in use
constexpr U32 RULES_MAX_FILE_SIZE = 3000;

//! A path outside of the directory that the component may use
const char* const RULES_OUTSIDE_PATH = "/etc/hostname";

}  // namespace

//! Restrict the component to a directory of this process, with the entries that the listings need
void FileManagerTester::rulesSetUp() {
    this->m_rulesActive = true;
    // The component may use one directory of this process, and what is below it.
    // The names fit in a command argument.
    this->m_rulesRoot = "fm_rules_" + std::to_string(getpid());
    ASSERT_EQ(0, mkdir(this->m_rulesRoot.c_str(), 0777));
    this->component.configure(this->m_rulesRoot.c_str());

    // Two entries stay there for the listings: a link to nothing, which is neither a file nor a
    // directory, and a file whose name is too long to be joined to the name of the directory
    this->m_rulesLinkName = "link";
    ASSERT_EQ(0, symlink("nothing", this->rulesPath(this->m_rulesLinkName).c_str()));
    this->m_rulesLongName = std::string(250, 'n');
    std::ofstream stream(this->rulesPath(this->m_rulesLongName));
    ASSERT_TRUE(stream.good());
}

//! Remove what the rules left in the file system
void FileManagerTester::rulesTearDown() {
    for (U32 i = 0; i < RULES_NUM_FILES; i++) {
        (void)remove(this->rulesFilePath(i).c_str());
    }
    for (U32 i = 0; i < RULES_NUM_DIRS; i++) {
        (void)rmdir(this->rulesDirPath(i).c_str());
    }
    (void)remove(this->rulesPath(this->m_rulesLinkName).c_str());
    (void)remove(this->rulesPath(this->m_rulesLongName).c_str());
    (void)rmdir(this->m_rulesRoot.c_str());
}

//! Apply the Files rules in a random order
void FileManagerTester::runRandomRules(U32 steps) {
    Files__WriteFile writeFile;
    Files__CreateDirectory createDirectory;
    Files__RemoveDirectory removeDirectory;
    Files__RemoveFile removeFile;
    Files__MoveFile moveFile;
    Files__AppendFile appendFile;
    Files__FileSize fileSize;
    Files__CalculateCrc calculateCrc;
    Files__ListDirectory listDirectory;
    Files__GenerateDp generateDp;
    Files__TruncateDpFile truncateDpFile;
    Files__OutsideSandbox outsideSandbox;
    Files__Sched sched;
    Files__SchedQueueFull schedQueueFull;
    Files__Ping ping;
    // Cycles come often, so that listings and generations finish
    STest::Rule<FileManagerTester>* rules[] = {
        &writeFile,  &writeFile,     &createDirectory, &removeDirectory, &removeFile,     &moveFile,
        &appendFile, &fileSize,      &calculateCrc,    &listDirectory,   &generateDp,     &generateDp,
        &sched,      &sched,         &sched,           &sched,           &sched,          &sched,
        &sched,      &sched,         &sched,           &sched,           &truncateDpFile, &outsideSandbox,
        &ping,       &schedQueueFull};
    STest::RandomScenario<FileManagerTester> random("Random Files rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<FileManagerTester> bounded("Bounded random Files rules", random, steps);
    this->rulesSetUp();
    const U32 applied = bounded.run(*this);
    ASSERT_EQ(steps, applied);
}

//! Run the component task once
void FileManagerTester::rulesDispatch() {
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->component.doDispatch());
}

//! Forget what the component sent so far
void FileManagerTester::rulesClear() {
    this->clearHistory();
    this->m_rulesProductsSent = 0;
}

std::string FileManagerTester::rulesPath(const std::string& name) const {
    return this->m_rulesRoot + "/" + name;
}

std::string FileManagerTester::rulesFileName(U32 index) const {
    return "f" + std::to_string(index);
}

std::string FileManagerTester::rulesDirName(U32 index) const {
    return "d" + std::to_string(index);
}

std::string FileManagerTester::rulesFilePath(U32 index) const {
    return this->rulesPath(this->rulesFileName(index));
}

std::string FileManagerTester::rulesDirPath(U32 index) const {
    return this->rulesPath(this->rulesDirName(index));
}

//! Whether a file exists, in the model
bool FileManagerTester::rulesHasFile(U32 index) const {
    return this->m_rulesFiles.count(index) > 0;
}

//! Whether the files and directories may change: not during a listing or a generation
bool FileManagerTester::rulesQuiet() const {
    return (!this->m_rulesListing) && (!this->m_rulesDpActive);
}

//! Write a file of a given size
void FileManagerTester::rulesWriteFile(U32 index, U32 size) {
    std::vector<char> data(size);
    for (char& byte : data) {
        byte = static_cast<char>(STest::Pick::any());
    }
    std::ofstream stream(this->rulesFilePath(index), std::ios::binary | std::ios::trunc);
    stream.write(data.data(), static_cast<std::streamsize>(size));
    ASSERT_TRUE(stream.good());
    this->m_rulesFiles[index] = size;
}

//! Check the size of a file on disk against the model
void FileManagerTester::rulesCheckFileOnDisk(U32 index) {
    struct stat info;
    const int status = stat(this->rulesFilePath(index).c_str(), &info);
    if (this->rulesHasFile(index)) {
        ASSERT_EQ(0, status);
        ASSERT_EQ(this->m_rulesFiles[index], static_cast<U32>(info.st_size));
    } else {
        ASSERT_NE(0, status);
    }
}

//! Check the telemetry and the response that end a file system command
void FileManagerTester::rulesCheckOutcome(FwOpcodeType opcode, U32 cmdSeq, bool success) {
    ASSERT_TLM_SIZE(1);
    if (success) {
        this->m_rulesCommandsExecuted++;
        ASSERT_TLM_CommandsExecuted_SIZE(1);
        ASSERT_TLM_CommandsExecuted(0, this->m_rulesCommandsExecuted);
    } else {
        this->m_rulesErrors++;
        ASSERT_TLM_Errors_SIZE(1);
        ASSERT_TLM_Errors(0, this->m_rulesErrors);
    }
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, opcode, cmdSeq, success ? Fw::CmdResponse::OK : Fw::CmdResponse::EXECUTION_ERROR);
}

//! Check the end of a data product generation
void FileManagerTester::rulesCheckDpDone() {
    // The response comes first in a cycle that also ends a listing
    ASSERT_GE(this->cmdResponseHistory->size(), 1U);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_GENERATEDP, this->m_rulesDpCmdSeq, Fw::CmdResponse::OK);
    this->m_rulesDpActive = false;
    if (this->m_rulesDpTruncated) {
        // Put the file back, with the size that the model knows
        this->rulesWriteFile(this->m_rulesDpFile, this->m_rulesFiles[this->m_rulesDpFile]);
        this->m_rulesDpTruncated = false;
    }
}

//! Check the cycle of a paced generation: one data product, or the failure to read
void FileManagerTester::rulesCheckDpCycle() {
    const std::string name = this->rulesFilePath(this->m_rulesDpFile);
    if (this->m_rulesDpTruncated) {
        ASSERT_EVENTS_GenerateDpFailed_SIZE(1);
        ASSERT_EVENTS_GenerateDpFailed(0, name.c_str(), FileManager_GenerateDpStage::READ,
                                       static_cast<U32>(Os::File::OP_OK));
        ASSERT_EQ(0U, this->m_rulesProductsSent);
        this->rulesCheckDpDone();
        return;
    }
    ASSERT_EQ(1U, this->m_rulesProductsSent);
    this->m_rulesDpChunks++;
    const U64 remaining = this->m_rulesDpEnd - this->m_rulesDpOffset;
    this->m_rulesDpOffset += FW_MIN(remaining, static_cast<U64>(this->m_rulesDpChunkSize));
    if (this->m_rulesDpOffset >= this->m_rulesDpEnd) {
        ASSERT_EVENTS_GenerateDpComplete_SIZE(1);
        ASSERT_EVENTS_GenerateDpComplete(0, name.c_str(), this->m_rulesDpChunks);
        this->rulesCheckDpDone();
    }
}

//! Check the cycle of a listing: one entry, or the end.
//! The order of the entries is up to the file system.
void FileManagerTester::rulesCheckListCycle() {
    const char* const dir = this->m_rulesRoot.c_str();
    if (this->eventHistory_ListDirectorySucceeded->size() == 1) {
        // The end, after all the entries
        ASSERT_TRUE(this->m_rulesListRemaining.empty());
        ASSERT_EVENTS_ListDirectorySucceeded(0, dir, this->m_rulesListTotal);
        this->m_rulesCommandsExecuted++;
        ASSERT_TLM_SIZE(1);
        ASSERT_TLM_CommandsExecuted(0, this->m_rulesCommandsExecuted);
        ASSERT_CMD_RESPONSE(this->cmdResponseHistory->size() - 1, FileManager::OPCODE_LISTDIRECTORY,
                            this->m_rulesListCmdSeq, Fw::CmdResponse::OK);
        this->m_rulesListing = false;
        return;
    }
    ASSERT_TLM_SIZE(0);
    std::string name;
    if (this->eventHistory_DirectoryListing->size() == 1) {
        // A file with its size, or what is neither a file nor a directory
        const EventEntry_DirectoryListing& entry = this->eventHistory_DirectoryListing->at(0);
        ASSERT_STREQ(dir, entry.dirName.toChar());
        name = entry.fileName.toChar();
        FwSizeType size = 0;
        if (name != this->m_rulesLinkName) {
            ASSERT_EQ('f', name[0]);
            const U32 index = static_cast<U32>(name[1] - '0');
            ASSERT_EQ(this->rulesFileName(index), name);
            ASSERT_TRUE(this->rulesHasFile(index));
            size = this->m_rulesFiles[index];
        }
        ASSERT_EQ(size, entry.fileSize);
    } else if (this->eventHistory_DirectoryListingSubdir->size() == 1) {
        const EventEntry_DirectoryListingSubdir& entry = this->eventHistory_DirectoryListingSubdir->at(0);
        ASSERT_STREQ(dir, entry.dirName.toChar());
        name = entry.dirName.toChar();
        name = entry.subdirName.toChar();
    } else {
        // The name that cannot be joined to the name of the directory
        ASSERT_EVENTS_FileNameFormatError_SIZE(1);
        name = this->m_rulesLongName;
    }
    // Each entry shows once
    ASSERT_EQ(1U, this->m_rulesListRemaining.erase(name)) << name;
    this->m_rulesListTotal++;
}

// ----------------------------------------------------------------------
// Files and directories
// ----------------------------------------------------------------------

bool FileManagerTester::Files__WriteFile__precondition() const {
    return this->rulesQuiet();
}

void FileManagerTester::Files__WriteFile__action() {
    const U32 size = (STest::Pick::lowerUpper(0, 4) == 0) ? 0 : STest::Pick::lowerUpper(1, RULES_MAX_FILE_SIZE);
    this->rulesWriteFile(STest::Pick::lowerUpper(0, RULES_NUM_FILES - 1), size);
}

bool FileManagerTester::Files__CreateDirectory__precondition() const {
    return this->rulesQuiet();
}

void FileManagerTester::Files__CreateDirectory__action() {
    this->rulesClear();
    const U32 index = STest::Pick::lowerUpper(0, RULES_NUM_DIRS - 1);
    const std::string name = this->rulesDirPath(index);
    const U32 cmdSeq = STest::Pick::any();
    this->sendCmd_CreateDirectory(0, cmdSeq, Fw::CmdStringArg(name.c_str()));
    this->rulesDispatch();
    // A directory that exists is not created again
    const bool success = this->m_rulesDirs.count(index) == 0;
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_CreateDirectoryStarted(0, name.c_str());
    if (success) {
        ASSERT_EVENTS_CreateDirectorySucceeded(0, name.c_str());
        this->m_rulesDirs.insert(index);
    } else {
        ASSERT_EVENTS_DirectoryCreateError(0, name.c_str(), Os::FileSystem::ALREADY_EXISTS);
    }
    this->rulesCheckOutcome(FileManager::OPCODE_CREATEDIRECTORY, cmdSeq, success);
    struct stat info;
    ASSERT_EQ(0, stat(name.c_str(), &info));
    ASSERT_TRUE(S_ISDIR(info.st_mode));
}

bool FileManagerTester::Files__RemoveDirectory__precondition() const {
    return this->rulesQuiet();
}

void FileManagerTester::Files__RemoveDirectory__action() {
    this->rulesClear();
    const U32 index = STest::Pick::lowerUpper(0, RULES_NUM_DIRS - 1);
    const std::string name = this->rulesDirPath(index);
    const U32 cmdSeq = STest::Pick::any();
    this->sendCmd_RemoveDirectory(0, cmdSeq, Fw::CmdStringArg(name.c_str()));
    this->rulesDispatch();
    const bool success = this->m_rulesDirs.count(index) > 0;
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_RemoveDirectoryStarted(0, name.c_str());
    if (success) {
        ASSERT_EVENTS_RemoveDirectorySucceeded(0, name.c_str());
        this->m_rulesDirs.erase(index);
    } else {
        ASSERT_EVENTS_DirectoryRemoveError(0, name.c_str(), Os::FileSystem::DOESNT_EXIST);
    }
    this->rulesCheckOutcome(FileManager::OPCODE_REMOVEDIRECTORY, cmdSeq, success);
    struct stat info;
    ASSERT_NE(0, stat(name.c_str(), &info));
}

bool FileManagerTester::Files__RemoveFile__precondition() const {
    return this->rulesQuiet();
}

void FileManagerTester::Files__RemoveFile__action() {
    this->rulesClear();
    const U32 index = STest::Pick::lowerUpper(0, RULES_NUM_FILES - 1);
    const std::string name = this->rulesFilePath(index);
    const U32 cmdSeq = STest::Pick::any();
    const bool ignoreErrors = STest::Pick::lowerUpper(0, 1) == 1;
    this->sendCmd_RemoveFile(0, cmdSeq, Fw::CmdStringArg(name.c_str()), ignoreErrors);
    this->rulesDispatch();
    const bool success = this->rulesHasFile(index);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_RemoveFileStarted(0, name.c_str());
    if (success) {
        ASSERT_EVENTS_RemoveFileSucceeded(0, name.c_str());
        this->m_rulesFiles.erase(index);
        this->rulesCheckOutcome(FileManager::OPCODE_REMOVEFILE, cmdSeq, true);
    } else {
        ASSERT_EVENTS_FileRemoveError(0, name.c_str(), Os::FileSystem::DOESNT_EXIST);
        if (ignoreErrors) {
            // The error is counted, and the command succeeds
            this->m_rulesErrors++;
            ASSERT_TLM_SIZE(1);
            ASSERT_TLM_Errors(0, this->m_rulesErrors);
            ASSERT_CMD_RESPONSE_SIZE(1);
            ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_REMOVEFILE, cmdSeq, Fw::CmdResponse::OK);
        } else {
            this->rulesCheckOutcome(FileManager::OPCODE_REMOVEFILE, cmdSeq, false);
        }
    }
    this->rulesCheckFileOnDisk(index);
}

bool FileManagerTester::Files__MoveFile__precondition() const {
    return this->rulesQuiet();
}

void FileManagerTester::Files__MoveFile__action() {
    this->rulesClear();
    const U32 source = STest::Pick::lowerUpper(0, RULES_NUM_FILES - 1);
    const U32 dest = (source + STest::Pick::lowerUpper(1, RULES_NUM_FILES - 1)) % RULES_NUM_FILES;
    const std::string sourceName = this->rulesFilePath(source);
    const std::string destName = this->rulesFilePath(dest);
    const U32 cmdSeq = STest::Pick::any();
    this->sendCmd_MoveFile(0, cmdSeq, Fw::CmdStringArg(sourceName.c_str()), Fw::CmdStringArg(destName.c_str()));
    this->rulesDispatch();
    const bool success = this->rulesHasFile(source);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_MoveFileStarted(0, sourceName.c_str(), destName.c_str());
    if (success) {
        // The move replaces the destination
        ASSERT_EVENTS_MoveFileSucceeded(0, sourceName.c_str(), destName.c_str());
        this->m_rulesFiles[dest] = this->m_rulesFiles[source];
        this->m_rulesFiles.erase(source);
    } else {
        ASSERT_EVENTS_FileMoveError(0, sourceName.c_str(), destName.c_str(), Os::FileSystem::DOESNT_EXIST);
    }
    this->rulesCheckOutcome(FileManager::OPCODE_MOVEFILE, cmdSeq, success);
    this->rulesCheckFileOnDisk(source);
    this->rulesCheckFileOnDisk(dest);
}

bool FileManagerTester::Files__AppendFile__precondition() const {
    return this->rulesQuiet();
}

void FileManagerTester::Files__AppendFile__action() {
    this->rulesClear();
    const U32 source = STest::Pick::lowerUpper(0, RULES_NUM_FILES - 1);
    const U32 target = (source + STest::Pick::lowerUpper(1, RULES_NUM_FILES - 1)) % RULES_NUM_FILES;
    const std::string sourceName = this->rulesFilePath(source);
    const std::string targetName = this->rulesFilePath(target);
    const U32 cmdSeq = STest::Pick::any();
    this->sendCmd_AppendFile(0, cmdSeq, Fw::CmdStringArg(sourceName.c_str()), Fw::CmdStringArg(targetName.c_str()));
    this->rulesDispatch();
    const bool success = this->rulesHasFile(source);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_AppendFileStarted(0, sourceName.c_str(), targetName.c_str());
    if (success) {
        // A target that does not exist is created
        ASSERT_EVENTS_AppendFileSucceeded(0, sourceName.c_str(), targetName.c_str());
        this->m_rulesFiles[target] =
            (this->rulesHasFile(target) ? this->m_rulesFiles[target] : 0) + this->m_rulesFiles[source];
    } else {
        ASSERT_EVENTS_AppendFileFailed(0, sourceName.c_str(), targetName.c_str(), Os::FileSystem::DOESNT_EXIST);
    }
    this->rulesCheckOutcome(FileManager::OPCODE_APPENDFILE, cmdSeq, success);
    this->rulesCheckFileOnDisk(source);
    this->rulesCheckFileOnDisk(target);
}

bool FileManagerTester::Files__FileSize__precondition() const {
    return true;
}

void FileManagerTester::Files__FileSize__action() {
    this->rulesClear();
    const U32 index = STest::Pick::lowerUpper(0, RULES_NUM_FILES - 1);
    const std::string name = this->rulesFilePath(index);
    const U32 cmdSeq = STest::Pick::any();
    this->sendCmd_FileSize(0, cmdSeq, Fw::CmdStringArg(name.c_str()));
    this->rulesDispatch();
    const bool success = this->rulesHasFile(index);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_FileSizeStarted(0, name.c_str());
    if (success) {
        // During a generation the file may be shortened
        const U32 size = (this->m_rulesDpTruncated && (index == this->m_rulesDpFile)) ? 0 : this->m_rulesFiles[index];
        ASSERT_EVENTS_FileSizeSucceeded(0, name.c_str(), size);
    } else {
        ASSERT_EVENTS_FileSizeError(0, name.c_str(), Os::FileSystem::DOESNT_EXIST);
    }
    this->rulesCheckOutcome(FileManager::OPCODE_FILESIZE, cmdSeq, success);
}

bool FileManagerTester::Files__CalculateCrc__precondition() const {
    return true;
}

void FileManagerTester::Files__CalculateCrc__action() {
    this->rulesClear();
    const U32 index = STest::Pick::lowerUpper(0, RULES_NUM_FILES - 1);
    const std::string name = this->rulesFilePath(index);
    const U32 cmdSeq = STest::Pick::any();
    this->sendCmd_CalculateCrc(0, cmdSeq, Fw::CmdStringArg(name.c_str()));
    this->rulesDispatch();
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_CalculateCrcStarted(0, name.c_str());
    ASSERT_CMD_RESPONSE_SIZE(1);
    if (this->rulesHasFile(index)) {
        ASSERT_EVENTS_CalculateCrcSucceeded_SIZE(1);
        ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_CALCULATECRC, cmdSeq, Fw::CmdResponse::OK);
    } else {
        ASSERT_EVENTS_CalculateCrcFailed(0, name.c_str(), Os::File::DOESNT_EXIST);
        ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_CALCULATECRC, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
    }
    // This command does not count in the telemetry
    ASSERT_TLM_SIZE(0);
}

// ----------------------------------------------------------------------
// Listing
// ----------------------------------------------------------------------

bool FileManagerTester::Files__ListDirectory__precondition() const {
    // Not while a file is shortened: a listing reports the sizes of the files
    return !this->m_rulesDpTruncated;
}

void FileManagerTester::Files__ListDirectory__action() {
    this->rulesClear();
    const U32 cmdSeq = STest::Pick::any();
    // The directory with all the entries, or one that may not exist
    const U32 index = STest::Pick::lowerUpper(0, RULES_NUM_DIRS);
    const bool missing = (index < RULES_NUM_DIRS) && (this->m_rulesDirs.count(index) == 0);
    const std::string name =
        (missing || this->m_rulesListing) ? this->rulesDirPath(index % RULES_NUM_DIRS) : this->m_rulesRoot;
    this->sendCmd_ListDirectory(0, cmdSeq, Fw::CmdStringArg(name.c_str()));
    this->rulesDispatch();
    if (this->m_rulesListing) {
        // One listing at a time
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_ListDirectoryError(0, name.c_str(), static_cast<U32>(Os::Directory::OTHER_ERROR));
        this->rulesCheckOutcome(FileManager::OPCODE_LISTDIRECTORY, cmdSeq, false);
    } else if (missing) {
        ASSERT_EVENTS_SIZE(2);
        ASSERT_EVENTS_ListDirectoryStarted(0, name.c_str());
        ASSERT_EVENTS_ListDirectoryError_SIZE(1);
        this->rulesCheckOutcome(FileManager::OPCODE_LISTDIRECTORY, cmdSeq, false);
    } else {
        // The entries come with the cycles, and the response after them
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_ListDirectoryStarted(0, name.c_str());
        ASSERT_TLM_SIZE(0);
        ASSERT_CMD_RESPONSE_SIZE(0);
        this->m_rulesListing = true;
        this->m_rulesListCmdSeq = cmdSeq;
        this->m_rulesListTotal = 0;
        this->m_rulesListRemaining.clear();
        this->m_rulesListRemaining.insert(this->m_rulesLinkName);
        this->m_rulesListRemaining.insert(this->m_rulesLongName);
        for (const auto& file : this->m_rulesFiles) {
            this->m_rulesListRemaining.insert(this->rulesFileName(file.first));
        }
        for (const U32 dir : this->m_rulesDirs) {
            this->m_rulesListRemaining.insert(this->rulesDirName(dir));
        }
    }
}

// ----------------------------------------------------------------------
// Data products
// ----------------------------------------------------------------------

bool FileManagerTester::Files__GenerateDp__precondition() const {
    return true;
}

void FileManagerTester::Files__GenerateDp__action() {
    this->rulesClear();
    const U32 index = STest::Pick::lowerUpper(0, RULES_NUM_FILES - 1);
    const std::string name = this->rulesFilePath(index);
    const U32 cmdSeq = STest::Pick::any();
    const U64 size = this->rulesHasFile(index) ? this->m_rulesFiles[index] : 0;
    // A size of 0, or one above the limit, stands for the limit
    U32 chunkSize = 0;
    switch (STest::Pick::lowerUpper(0, 3)) {
        case 0:
            break;
        case 1:
            chunkSize = STest::Pick::lowerUpper(1, FileManagerConfig::GENERATE_DP_MAX_CHUNK_SIZE);
            break;
        case 2:
            chunkSize = FileManagerConfig::GENERATE_DP_MAX_CHUNK_SIZE + STest::Pick::lowerUpper(1, 1000);
            break;
        default:
            chunkSize = STest::Pick::lowerUpper(1, 16);
            break;
    }
    // Offsets within the file, at its end, or beyond; an end of 0 stands for the end of the file
    const U64 begin = (STest::Pick::lowerUpper(0, 1) == 0) ? 0 : STest::Pick::lowerUpper(0, static_cast<U32>(size) + 2);
    const U64 end = (STest::Pick::lowerUpper(0, 1) == 0) ? 0 : STest::Pick::lowerUpper(0, static_cast<U32>(size) + 2);
    const U32 priority = STest::Pick::lowerUpper(0, 3);
    const bool paced = STest::Pick::lowerUpper(0, 1) == 0;
    this->sendCmd_GenerateDp(0, cmdSeq, Fw::CmdStringArg(name.c_str()), chunkSize, begin, end, priority,
                             paced ? FileManager_GenerateDpMode::PACED : FileManager_GenerateDpMode::IMMEDIATE);
    this->rulesDispatch();
    // Failures show as events, and the command succeeds; nothing counts in the telemetry
    ASSERT_TLM_SIZE(0);

    if (this->m_rulesDpActive) {
        // One generation at a time
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_GenerateDpFailed(0, name.c_str(), FileManager_GenerateDpStage::BUSY, 0);
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_GENERATEDP, cmdSeq, Fw::CmdResponse::OK);
        ASSERT_EQ(0U, this->m_rulesProductsSent);
        return;
    }
    if (!this->rulesHasFile(index)) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_GenerateDpFailed(0, name.c_str(), FileManager_GenerateDpStage::OPEN,
                                       static_cast<U32>(Os::File::DOESNT_EXIST));
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_GENERATEDP, cmdSeq, Fw::CmdResponse::OK);
        return;
    }
    const U64 effectiveEnd = ((end == 0) || (end > size)) ? size : end;
    if ((begin > size) || ((size != 0) && (begin >= effectiveEnd))) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_GenerateDpInvalidRange(0, name.c_str(), begin, end, size);
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_GENERATEDP, cmdSeq, Fw::CmdResponse::OK);
        return;
    }
    if ((chunkSize == 0) || (chunkSize > FileManagerConfig::GENERATE_DP_MAX_CHUNK_SIZE)) {
        chunkSize = FileManagerConfig::GENERATE_DP_MAX_CHUNK_SIZE;
    }
    const U64 length = effectiveEnd - begin;
    ASSERT_EVENTS_GenerateDpStarted_SIZE(1);
    ASSERT_EVENTS_GenerateDpStarted(0, name.c_str(), length);
    this->m_rulesDpCmdSeq = cmdSeq;
    this->m_rulesDpFile = index;
    if ((length == 0) || (!paced)) {
        // All the data products at once; an empty file gives none
        const U32 chunks = static_cast<U32>((length + chunkSize - 1) / chunkSize);
        ASSERT_EVENTS_SIZE(2);
        ASSERT_EVENTS_GenerateDpComplete(0, name.c_str(), chunks);
        ASSERT_EQ(chunks, this->m_rulesProductsSent);
        this->rulesCheckDpDone();
        return;
    }
    // The data products come with the cycles, and the response after them
    ASSERT_EVENTS_SIZE(1);
    ASSERT_CMD_RESPONSE_SIZE(0);
    ASSERT_EQ(0U, this->m_rulesProductsSent);
    this->m_rulesDpActive = true;
    this->m_rulesDpOffset = begin;
    this->m_rulesDpEnd = effectiveEnd;
    this->m_rulesDpChunkSize = chunkSize;
    this->m_rulesDpChunks = 0;
}

bool FileManagerTester::Files__TruncateDpFile__precondition() const {
    // Not during a listing, which reports the sizes of the files
    return this->m_rulesDpActive && (!this->m_rulesDpTruncated) && (!this->m_rulesListing);
}

void FileManagerTester::Files__TruncateDpFile__action() {
    ASSERT_EQ(0, truncate(this->rulesFilePath(this->m_rulesDpFile).c_str(), 0));
    this->m_rulesDpTruncated = true;
}

// ----------------------------------------------------------------------
// Sandbox, cycles, ping
// ----------------------------------------------------------------------

bool FileManagerTester::Files__OutsideSandbox__precondition() const {
    return true;
}

void FileManagerTester::Files__OutsideSandbox__action() {
    this->rulesClear();
    const U32 cmdSeq = STest::Pick::any();
    const Fw::CmdStringArg outside(RULES_OUTSIDE_PATH);
    const Fw::CmdStringArg inside(this->rulesFilePath(0).c_str());
    FwOpcodeType opcode = 0;
    switch (STest::Pick::lowerUpper(0, 10)) {
        case 0:
            opcode = FileManager::OPCODE_CREATEDIRECTORY;
            this->sendCmd_CreateDirectory(0, cmdSeq, outside);
            break;
        case 1:
            opcode = FileManager::OPCODE_MOVEFILE;
            this->sendCmd_MoveFile(0, cmdSeq, outside, inside);
            break;
        case 2:
            opcode = FileManager::OPCODE_MOVEFILE;
            this->sendCmd_MoveFile(0, cmdSeq, inside, outside);
            break;
        case 3:
            opcode = FileManager::OPCODE_REMOVEDIRECTORY;
            this->sendCmd_RemoveDirectory(0, cmdSeq, outside);
            break;
        case 4:
            opcode = FileManager::OPCODE_REMOVEFILE;
            this->sendCmd_RemoveFile(0, cmdSeq, outside, STest::Pick::lowerUpper(0, 1) == 1);
            break;
        case 5:
            opcode = FileManager::OPCODE_APPENDFILE;
            this->sendCmd_AppendFile(0, cmdSeq, outside, inside);
            break;
        case 6:
            opcode = FileManager::OPCODE_APPENDFILE;
            this->sendCmd_AppendFile(0, cmdSeq, inside, outside);
            break;
        case 7:
            opcode = FileManager::OPCODE_FILESIZE;
            this->sendCmd_FileSize(0, cmdSeq, outside);
            break;
        case 8:
            opcode = FileManager::OPCODE_CALCULATECRC;
            this->sendCmd_CalculateCrc(0, cmdSeq, outside);
            break;
        case 9:
            // During a listing or a generation, those are refused for that reason first
            if (this->m_rulesListing || this->m_rulesDpActive) {
                opcode = FileManager::OPCODE_FILESIZE;
                this->sendCmd_FileSize(0, cmdSeq, outside);
            } else {
                opcode = FileManager::OPCODE_GENERATEDP;
                this->sendCmd_GenerateDp(0, cmdSeq, outside, 0, 0, 0, 0, FileManager_GenerateDpMode::IMMEDIATE);
            }
            break;
        default:
            if (this->m_rulesListing) {
                opcode = FileManager::OPCODE_FILESIZE;
                this->sendCmd_FileSize(0, cmdSeq, outside);
            } else {
                opcode = FileManager::OPCODE_LISTDIRECTORY;
                this->sendCmd_ListDirectory(0, cmdSeq, outside);
            }
            break;
    }
    this->rulesDispatch();
    // Refused before anything starts
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PathOutsideSandbox_SIZE(1);
    ASSERT_STREQ(RULES_OUTSIDE_PATH, this->eventHistory_PathOutsideSandbox->at(0).path.toChar());
    this->m_rulesErrors++;
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_Errors(0, this->m_rulesErrors);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, opcode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
}

bool FileManagerTester::Files__Sched__precondition() const {
    return true;
}

void FileManagerTester::Files__Sched__action() {
    this->rulesClear();
    this->invoke_to_schedIn(0, 0);
    this->rulesDispatch();
    U32 events = 0;
    U32 responses = 0;
    const bool listing = this->m_rulesListing;
    if (this->m_rulesDpActive) {
        this->rulesCheckDpCycle();
        events += this->m_rulesDpActive ? 0 : 1;
        responses += this->m_rulesDpActive ? 0 : 1;
    }
    if (listing) {
        this->rulesCheckListCycle();
        events += 1;
        responses += this->m_rulesListing ? 0 : 1;
    } else {
        ASSERT_TLM_SIZE(0);
    }
    ASSERT_EVENTS_SIZE(events);
    ASSERT_CMD_RESPONSE_SIZE(responses);
}

bool FileManagerTester::Files__SchedQueueFull__precondition() const {
    return true;
}

void FileManagerTester::Files__SchedQueueFull__action() {
    this->rulesClear();
    // Fill the queue with commands
    const std::string name = this->rulesFilePath(STest::Pick::lowerUpper(0, RULES_NUM_FILES - 1));
    for (U32 i = 0; i < RULES_QUEUE_DEPTH; i++) {
        this->sendCmd_CalculateCrc(0, i, Fw::CmdStringArg(name.c_str()));
    }
    // The cycle finds no room
    this->invoke_to_schedIn(0, 0);
    ASSERT_EVENTS_SIZE(0);
    for (U32 i = 0; i < RULES_QUEUE_DEPTH; i++) {
        this->rulesDispatch();
    }
    // Only the commands ran: no entry of a listing, no data product
    ASSERT_EVENTS_SIZE(2 * RULES_QUEUE_DEPTH);
    ASSERT_EVENTS_CalculateCrcStarted_SIZE(RULES_QUEUE_DEPTH);
    ASSERT_CMD_RESPONSE_SIZE(RULES_QUEUE_DEPTH);
    ASSERT_EQ(0U, this->m_rulesProductsSent);
    // The cycles that follow do run: the Sched rule finds out
}

bool FileManagerTester::Files__Ping__precondition() const {
    return true;
}

void FileManagerTester::Files__Ping__action() {
    this->rulesClear();
    const U32 key = STest::Pick::any();
    this->invoke_to_pingIn(0, key);
    this->rulesDispatch();
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
    ASSERT_EVENTS_SIZE(0);
}

}  // namespace Svc
