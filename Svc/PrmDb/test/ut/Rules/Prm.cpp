// ======================================================================
// \title  Prm.cpp
// \brief  Rule implementations for the Prm rule group
//
// The component is driven only through its ports, commands and public
// start-up call, and observed only through its parameter values, events,
// command responses and the parameter file. Expected behavior comes from
// a shadow model of the active and staged databases and of the file.
// ======================================================================

#include <Fw/Test/UnitTest.hpp>
#include <Fw/Types/Serializable.hpp>
#include <Os/File.hpp>
#include <cstring>
#include "STest/Pick/Pick.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/PrmDb/test/ut/PrmDbTester.hpp"
#include "Svc/PrmDb/test/ut/Rules/PrmDbRulesFile.hpp"
#include "config/PrmDbImplCfg.hpp"

namespace Svc {

std::map<std::string, std::vector<U8>> PrmDbRulesFile::s_files;
std::string PrmDbRulesFile::s_path;
U32 PrmDbRulesFile::s_position = 0;
U32 PrmDbRulesFile::s_failAt = 0;
Os::File::Status PrmDbRulesFile::s_failStatus = Os::File::OTHER_ERROR;
U32 PrmDbRulesFile::s_operations = 0;
bool PrmDbRulesFile::s_failed = false;
bool PrmDbRulesFile::s_failSize = false;
bool PrmDbRulesFile::s_wrongSize = false;

namespace {

constexpr U32 RULES_CMD_SEQ = 17;

//! Limit of the throttled PrmIdNotFound event
constexpr U32 RULES_THROTTLE_NOT_FOUND = 5;

//! More IDs than the database holds, so that it fills up
constexpr U32 RULES_NUM_IDS = PRMDB_NUM_DB_ENTRIES + 6;

//! The parameter file that the test configures
const char* const RULES_FILE_NAME = "/prm/TestFile.prm";

//! The file that a save writes before it replaces the parameter file
const char* const RULES_TEMP_FILE_NAME = "/prm/TestFile.prm.tmp";

}  // namespace

//! Apply the Prm rules in a random order
void PrmDbTester::runRandomRules(U32 steps) {
    Prm__Set set;
    Prm__Get get;
    Prm__Ping ping;
    Prm__Save save;
    Prm__CorruptFile corruptFile;
    Prm__WriteFile writeFile;
    Prm__Load load;
    Prm__LoadNoName loadNoName;
    Prm__Commit commit;
    Prm__ReadAtStartup readAtStartup;
    // Set is frequent, so that the database fills up
    STest::Rule<PrmDbTester>* rules[] = {&set,  &set,  &set,        &set,         &set,       &set,          &set,
                                         &set,  &set,  &set,        &set,         &set,       &get,          &get,
                                         &ping, &save, &save,       &corruptFile, &writeFile, &writeFile,    &load,
                                         &load, &load, &loadNoName, &commit,      &commit,    &readAtStartup};
    STest::RandomScenario<PrmDbTester> random("Random Prm rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<PrmDbTester> bounded("Bounded random Prm rules", random, steps);
    // From here on the file interceptor forwards to the in-memory files of the rules
    this->m_rulesFileInUse = true;
    PrmDbRulesFile::s_files.clear();
    PrmDbRulesFile::arm(0);
    const U32 applied = bounded.run(*this);
    PrmDbRulesFile::s_files.clear();
    ASSERT_EQ(steps, applied);
}

//! Run the m_impl task once
void PrmDbTester::rulesDispatch() {
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
}

//! Check the response to the command just sent
void PrmDbTester::rulesCheckResponse(FwOpcodeType opcode, Fw::CmdResponse response) {
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, opcode, RULES_CMD_SEQ, response);
}

//! Check the refusal of an action while a file load is in a given state
void PrmDbTester::rulesCheckInvalidAction(PrmDb_PrmDbFileLoadState state, PrmDb_PrmLoadAction action) {
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmDbFileLoadInvalidAction_SIZE(1);
    ASSERT_EVENTS_PrmDbFileLoadInvalidAction(0, state, action);
}

//! Pick a file operation to fail, by its status or by its size: none half of the time
void PrmDbTester::rulesArmRandomFault(U32 maxOperation) {
    static const Os::File::Status statuses[] = {Os::File::DOESNT_EXIST, Os::File::NO_SPACE,   Os::File::NO_PERMISSION,
                                                Os::File::BAD_SIZE,     Os::File::NOT_OPENED, Os::File::OTHER_ERROR};
    const U32 failAt = (STest::Pick::lowerUpper(0, 1) == 0) ? 0 : STest::Pick::lowerUpper(1, maxOperation);
    PrmDbRulesFile::arm(failAt, statuses[STest::Pick::lowerUpper(0, FW_NUM_ARRAY_ELEMENTS(statuses) - 1)],
                        STest::Pick::lowerUpper(0, 2) == 0);
}

//! Model the reading of the file into a database.
//! Return whether it succeeds, how many records were new, updated and dropped,
//! and whether a record that cannot be read was met.
bool PrmDbTester::rulesModelRead(RulesDatabase& database, U32& added, U32& updated, U32& dropped, bool& broken) const {
    broken = false;
    added = 0;
    updated = 0;
    dropped = 0;
    if ((this->m_rulesFileState != RulesFileState::VALID) || PrmDbRulesFile::s_failed) {
        return false;
    }
    // The records before a broken one are read
    // No more records are read than the database holds: data left in the file after that
    // many records is a read error
    U32 recordsRead = 0;
    for (const auto& record : this->m_rulesFile) {
        if (recordsRead == PRMDB_NUM_DB_ENTRIES) {
            broken = true;
            return false;
        }
        recordsRead++;
        if (database.count(record.first) != 0) {
            database[record.first] = record.second;
            updated++;
        } else if (database.size() < PRMDB_NUM_DB_ENTRIES) {
            database[record.first] = record.second;
            added++;
        } else {
            dropped++;
        }
    }
    broken = this->m_rulesFileBroken;
    return (dropped == 0) && (!broken);
}

//! Append a record of the parameter file
void PrmDbTester::rulesAppendRecord(std::vector<U8>& contents, FwPrmIdType id, const std::vector<U8>& value) {
    U8 header[sizeof(U32) + sizeof(FwPrmIdType)];
    Fw::ExternalSerializeBuffer buffer(header, sizeof(header));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<U32>(sizeof(FwPrmIdType) + value.size())));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(id));
    contents.push_back(PRMDB_ENTRY_DELIMITER);
    contents.insert(contents.end(), header, header + sizeof(header));
    contents.insert(contents.end(), value.begin(), value.end());
}

//! Write the parameter file: its checksum, then the records given
void PrmDbTester::rulesWriteFile(const std::vector<U8>& records) {
    // Have the file interface compute the checksum of the records
    const char* const scratch = "/prm/scratch";
    PrmDbRulesFile::s_files[scratch] = records;
    U32 checksum = 0;
    Os::File file;
    ASSERT_EQ(Os::File::OP_OK, file.open(scratch, Os::File::OPEN_READ));
    ASSERT_EQ(Os::File::OP_OK, file.calculateCrc(checksum));
    file.close();
    PrmDbRulesFile::s_files.clear();

    U8 header[sizeof(U32)];
    Fw::ExternalSerializeBuffer buffer(header, sizeof(header));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(checksum));
    std::vector<U8>& contents = PrmDbRulesFile::s_files[RULES_FILE_NAME];
    contents.assign(header, header + sizeof(header));
    contents.insert(contents.end(), records.begin(), records.end());
}

// ----------------------------------------------------------------------
// Set, get, ping
// ----------------------------------------------------------------------

bool PrmDbTester::Prm__Set__precondition() const {
    return true;
}

void PrmDbTester::Prm__Set__action() {
    this->clearHistory();
    const FwPrmIdType id = static_cast<FwPrmIdType>(STest::Pick::lowerUpper(0, RULES_NUM_IDS - 1));
    // A value of any size the parameter buffer can hold, including none
    U8 bytes[FW_PARAM_BUFFER_MAX_SIZE];
    const U32 size = STest::Pick::lowerUpper(0, FW_PARAM_BUFFER_MAX_SIZE);
    for (U32 index = 0; index < size; index++) {
        bytes[index] = static_cast<U8>(STest::Pick::any());
    }
    Fw::ParamBuffer value;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, value.serializeFrom(bytes, size, Fw::Serialization::OMIT_LENGTH));
    this->invoke_to_setPrm(0, id, value);
    this->rulesDispatch();

    ASSERT_EVENTS_SIZE(1);
    if (this->m_rulesIsStaged) {
        this->rulesCheckInvalidAction(PrmDb_PrmDbFileLoadState::FILE_UPDATES_STAGED,
                                      PrmDb_PrmLoadAction::SET_PARAMETER);
    } else if (this->m_rulesActive.count(id) != 0) {
        ASSERT_EVENTS_PrmIdUpdated_SIZE(1);
        ASSERT_EVENTS_PrmIdUpdated(0, id);
        this->m_rulesActive[id].assign(bytes, bytes + size);
    } else if (this->m_rulesActive.size() < PRMDB_NUM_DB_ENTRIES) {
        ASSERT_EVENTS_PrmIdAdded_SIZE(1);
        ASSERT_EVENTS_PrmIdAdded(0, id);
        this->m_rulesActive[id].assign(bytes, bytes + size);
    } else {
        ASSERT_EVENTS_PrmDbFull_SIZE(1);
        ASSERT_EVENTS_PrmDbFull(0, id);
    }
}

bool PrmDbTester::Prm__Get__precondition() const {
    return true;
}

void PrmDbTester::Prm__Get__action() {
    this->clearHistory();
    const FwPrmIdType id = static_cast<FwPrmIdType>(STest::Pick::lowerUpper(0, RULES_NUM_IDS - 1));
    Fw::ParamBuffer value;
    const Fw::ParamValid valid = this->invoke_to_getPrm(0, id, value);
    // A staged file load does not change what is returned
    const auto entry = this->m_rulesActive.find(id);
    if (entry != this->m_rulesActive.end()) {
        ASSERT_EQ(Fw::ParamValid::VALID, valid.e);
        ASSERT_EQ(entry->second, std::vector<U8>(value.getBuffAddr(), value.getBuffAddr() + value.getSize()));
        ASSERT_EVENTS_SIZE(0);
    } else {
        ASSERT_EQ(Fw::ParamValid::INVALID, valid.e);
        // The event is throttled, and nothing ever clears the throttle
        if (this->m_rulesNotFoundCount < RULES_THROTTLE_NOT_FOUND) {
            this->m_rulesNotFoundCount++;
            ASSERT_EVENTS_SIZE(1);
            ASSERT_EVENTS_PrmIdNotFound_SIZE(1);
            ASSERT_EVENTS_PrmIdNotFound(0, id);
        } else {
            ASSERT_EVENTS_SIZE(0);
        }
    }
}

bool PrmDbTester::Prm__Ping__precondition() const {
    return true;
}

void PrmDbTester::Prm__Ping__action() {
    this->clearHistory();
    const U32 key = STest::Pick::any();
    this->invoke_to_pingIn(0, key);
    this->rulesDispatch();
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
    ASSERT_EVENTS_SIZE(0);
}

// ----------------------------------------------------------------------
// Save
// ----------------------------------------------------------------------

bool PrmDbTester::Prm__Save__precondition() const {
    return true;
}

void PrmDbTester::Prm__Save__action() {
    this->clearHistory();
    // Saving opens a temporary file, writes a placeholder and four items per parameter,
    // then finds its position, seeks, writes, seeks again, flushes and renames the file
    rulesArmRandomFault(static_cast<U32>(4 * this->m_rulesActive.size() + 8));
    this->sendCmd_PRM_SAVE_FILE(0, RULES_CMD_SEQ);
    this->rulesDispatch();

    ASSERT_EVENTS_SIZE(1);
    if (this->m_rulesIsStaged) {
        this->rulesCheckInvalidAction(PrmDb_PrmDbFileLoadState::FILE_UPDATES_STAGED,
                                      PrmDb_PrmLoadAction::SAVE_FILE_COMMAND);
        this->rulesCheckResponse(PrmDbImpl::OPCODE_PRM_SAVE_FILE, Fw::CmdResponse::BUSY);
        ASSERT_EQ(0U, PrmDbRulesFile::s_operations);
    } else if (PrmDbRulesFile::s_failed && PrmDbRulesFile::s_failSize &&
               (this->eventHistory_PrmFileSaveComplete->size() == 1)) {
        // A write that reports a wrong size with a good status: the m_impl checks the size of
        // some of its writes only, and which ones is not specified. Here it went on, and the file is whole.
        this->rulesCheckResponse(PrmDbImpl::OPCODE_PRM_SAVE_FILE, Fw::CmdResponse::OK);
        this->m_rulesFile = this->m_rulesActive;
        this->m_rulesFileBroken = false;
        this->m_rulesFileState = RulesFileState::VALID;
    } else if (PrmDbRulesFile::s_failed) {
        ASSERT_EVENTS_PrmFileWriteError_SIZE(1);
        this->rulesCheckResponse(PrmDbImpl::OPCODE_PRM_SAVE_FILE, Fw::CmdResponse::EXECUTION_ERROR);
        // A failed save leaves the parameter file as it was.
        // What it leaves of its temporary file is not specified: remove it
        (void)PrmDbRulesFile::s_files.erase(RULES_TEMP_FILE_NAME);
    } else {
        ASSERT_EVENTS_PrmFileSaveComplete_SIZE(1);
        ASSERT_EVENTS_PrmFileSaveComplete(0, static_cast<U32>(this->m_rulesActive.size()));
        this->rulesCheckResponse(PrmDbImpl::OPCODE_PRM_SAVE_FILE, Fw::CmdResponse::OK);
        this->m_rulesFile = this->m_rulesActive;
        this->m_rulesFileBroken = false;
        this->m_rulesFileState = RulesFileState::VALID;
    }
    PrmDbRulesFile::arm(0);
}

bool PrmDbTester::Prm__CorruptFile__precondition() const {
    return this->m_rulesFileState == RulesFileState::VALID;
}

void PrmDbTester::Prm__CorruptFile__action() {
    // Flip one bit of the only file there is; the checksum cannot miss that
    ASSERT_EQ(1U, PrmDbRulesFile::s_files.size());
    std::vector<U8>& contents = PrmDbRulesFile::s_files.begin()->second;
    ASSERT_FALSE(contents.empty());
    const U32 index = STest::Pick::lowerUpper(0, static_cast<U32>(contents.size() - 1));
    contents[index] = static_cast<U8>(contents[index] ^ (1U << STest::Pick::lowerUpper(0, 7)));
    this->m_rulesFileState = RulesFileState::CORRUPT;
}

bool PrmDbTester::Prm__WriteFile__precondition() const {
    return true;
}

void PrmDbTester::Prm__WriteFile__action() {
    enum Kind { SOUND, BAD_DELIMITER, BAD_RECORD_SIZE, CUT_SHORT, NO_CHECKSUM, NUM_KINDS };
    const U32 kind = STest::Pick::lowerUpper(0, NUM_KINDS - 1);
    // Records in the order of their IDs: possibly more than the database holds
    const U32 chance = STest::Pick::lowerUpper(1, 4);
    std::vector<U8> records;
    this->m_rulesFile.clear();
    for (U32 id = 0; id < RULES_NUM_IDS; id++) {
        if (STest::Pick::lowerUpper(1, 4) > chance) {
            continue;
        }
        const U32 size = (STest::Pick::lowerUpper(0, 9) == 0) ? static_cast<U32>(FW_PARAM_BUFFER_MAX_SIZE)
                                                              : STest::Pick::lowerUpper(0, 8);
        std::vector<U8> value(size);
        for (U32 index = 0; index < size; index++) {
            value[index] = static_cast<U8>(STest::Pick::any());
        }
        rulesAppendRecord(records, static_cast<FwPrmIdType>(id), value);
        this->m_rulesFile[static_cast<FwPrmIdType>(id)] = value;
    }
    this->m_rulesFileBroken = (kind != SOUND);
    this->m_rulesFileState = RulesFileState::VALID;
    // The record that cannot be read comes last
    const FwSizeType start = records.size();
    if (kind != SOUND) {
        rulesAppendRecord(records, static_cast<FwPrmIdType>(RULES_NUM_IDS),
                          std::vector<U8>(STest::Pick::lowerUpper(0, 8)));
    }
    switch (kind) {
        case BAD_DELIMITER:
            records[start] = static_cast<U8>(records[start] ^ STest::Pick::lowerUpper(1, 0xFF));
            break;
        case BAD_RECORD_SIZE: {
            // Too small for an ID, or too large for a value
            const U32 size =
                (STest::Pick::lowerUpper(0, 1) == 0)
                    ? STest::Pick::lowerUpper(0, sizeof(FwPrmIdType) - 1)
                    : STest::Pick::lowerUpper(FW_PARAM_BUFFER_MAX_SIZE + sizeof(FwPrmIdType) + 1, 0xFFFFFFFF);
            Fw::ExternalSerializeBuffer buffer(&records[start + 1], sizeof(U32));
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(size));
            break;
        }
        case CUT_SHORT:
            // Keep the delimiter, and lose at least the last byte
            records.resize(start + STest::Pick::lowerUpper(1, static_cast<U32>(records.size() - start - 1)));
            break;
        default:
            break;
    }
    rulesWriteFile(records);
    if (kind == NO_CHECKSUM) {
        // Nothing but a part of the checksum
        PrmDbRulesFile::s_files[RULES_FILE_NAME].resize(STest::Pick::lowerUpper(0, sizeof(U32) - 1));
        this->m_rulesFile.clear();
        this->m_rulesFileBroken = false;
        this->m_rulesFileState = RulesFileState::NO_CHECKSUM;
    }
}

// ----------------------------------------------------------------------
// Load and commit
// ----------------------------------------------------------------------

bool PrmDbTester::Prm__Load__precondition() const {
    return true;
}

void PrmDbTester::Prm__Load__action() {
    this->clearHistory();
    const bool merge = (STest::Pick::lowerUpper(0, 1) == 0);
    // One time in five the file named does not exist
    const bool exists = (STest::Pick::lowerUpper(0, 4) != 0);
    rulesArmRandomFault(static_cast<U32>(4 * this->m_rulesFile.size() + 8));
    this->sendCmd_PRM_LOAD_FILE(0, RULES_CMD_SEQ, Fw::CmdStringArg(exists ? RULES_FILE_NAME : "/prm/missing.prm"),
                                merge ? PrmDb_Merge::MERGE : PrmDb_Merge::RESET);
    this->rulesDispatch();

    if (this->m_rulesIsStaged) {
        this->rulesCheckInvalidAction(PrmDb_PrmDbFileLoadState::FILE_UPDATES_STAGED,
                                      PrmDb_PrmLoadAction::LOAD_FILE_COMMAND);
        this->rulesCheckResponse(PrmDbImpl::OPCODE_PRM_LOAD_FILE, Fw::CmdResponse::BUSY);
        ASSERT_EQ(0U, PrmDbRulesFile::s_operations);
    } else {
        // Merging starts from the parameters in use
        RulesDatabase staged = merge ? this->m_rulesActive : RulesDatabase();
        U32 added = 0;
        U32 updated = 0;
        U32 dropped = 0;
        bool broken = false;
        // Merging reports the copy of the parameters in use
        const U32 copies = merge ? 1 : 0;
        ASSERT_EVENTS_PrmDbCopyAllComplete_SIZE(copies);
        if (merge) {
            ASSERT_EVENTS_PrmDbCopyAllComplete(0, "ACTIVE", "STAGING");
        }
        if (exists && this->rulesModelRead(staged, added, updated, dropped, broken)) {
            ASSERT_EVENTS_SIZE(copies + 1);
            ASSERT_EVENTS_PrmFileLoadComplete_SIZE(1);
            ASSERT_EVENTS_PrmFileLoadComplete(0, "STAGING", added + updated, added, updated);
            this->rulesCheckResponse(PrmDbImpl::OPCODE_PRM_LOAD_FILE, Fw::CmdResponse::OK);
            this->m_rulesStaged = staged;
            this->m_rulesIsStaged = true;
        } else {
            // Parameters that do not fit are reported one by one
            if (!PrmDbRulesFile::s_failed) {
                ASSERT_EVENTS_PrmDbFull_SIZE(dropped);
            }
            ASSERT_EVENTS_PrmFileLoadComplete_SIZE(0);
            ASSERT_EVENTS_PrmDbFileLoadFailed_SIZE(1);
            this->rulesCheckResponse(PrmDbImpl::OPCODE_PRM_LOAD_FILE, Fw::CmdResponse::EXECUTION_ERROR);
        }
    }
    PrmDbRulesFile::arm(0);
}

bool PrmDbTester::Prm__LoadNoName__precondition() const {
    return !this->m_rulesIsStaged;
}

void PrmDbTester::Prm__LoadNoName__action() {
    this->clearHistory();
    this->sendCmd_PRM_LOAD_FILE(0, RULES_CMD_SEQ, Fw::CmdStringArg(""), PrmDb_Merge::MERGE);
    this->rulesDispatch();
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmDbFileLoadFailed_SIZE(1);
    this->rulesCheckResponse(PrmDbImpl::OPCODE_PRM_LOAD_FILE, Fw::CmdResponse::VALIDATION_ERROR);
}

bool PrmDbTester::Prm__Commit__precondition() const {
    return true;
}

void PrmDbTester::Prm__Commit__action() {
    this->clearHistory();
    this->sendCmd_PRM_COMMIT_STAGED(0, RULES_CMD_SEQ);
    this->rulesDispatch();
    ASSERT_EVENTS_SIZE(1);
    if (this->m_rulesIsStaged) {
        ASSERT_EVENTS_PrmDbCommitComplete_SIZE(1);
        this->rulesCheckResponse(PrmDbImpl::OPCODE_PRM_COMMIT_STAGED, Fw::CmdResponse::OK);
        this->m_rulesActive = this->m_rulesStaged;
        this->m_rulesStaged.clear();
        this->m_rulesIsStaged = false;
    } else {
        this->rulesCheckInvalidAction(PrmDb_PrmDbFileLoadState::IDLE, PrmDb_PrmLoadAction::COMMIT_STAGED_COMMAND);
        this->rulesCheckResponse(PrmDbImpl::OPCODE_PRM_COMMIT_STAGED, Fw::CmdResponse::VALIDATION_ERROR);
    }
}

// ----------------------------------------------------------------------
// Start-up
// ----------------------------------------------------------------------

bool PrmDbTester::Prm__ReadAtStartup__precondition() const {
    // Reading at start-up is only allowed when no file load is staged
    return !this->m_rulesIsStaged;
}

void PrmDbTester::Prm__ReadAtStartup__action() {
    this->clearHistory();
    this->m_impl.readParamFile();
    // The database is emptied, then filled from the file if it can be read
    this->m_rulesActive.clear();
    U32 added = 0;
    U32 updated = 0;
    U32 dropped = 0;
    bool broken = false;
    if (this->rulesModelRead(this->m_rulesActive, added, updated, dropped, broken)) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_PrmFileLoadComplete_SIZE(1);
        ASSERT_EVENTS_PrmFileLoadComplete(0, "ACTIVE", added, added, 0);
    } else if ((this->m_rulesFileState == RulesFileState::NONE) ||
               (this->m_rulesFileState == RulesFileState::NO_CHECKSUM)) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_PrmFileReadError_SIZE(1);
    } else if (this->m_rulesFileState == RulesFileState::CORRUPT) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_PrmFileBadCrc_SIZE(1);
    } else {
        // The parameters before a broken record stay; those that do not fit are reported one by one
        const U32 readErrors = broken ? 1 : 0;
        ASSERT_EVENTS_SIZE(dropped + readErrors);
        ASSERT_EVENTS_PrmDbFull_SIZE(dropped);
        ASSERT_EVENTS_PrmFileReadError_SIZE(readErrors);
    }
    ASSERT_CMD_RESPONSE_SIZE(0);
}

}  // namespace Svc
