// ======================================================================
// \title  Catalog.cpp
// \brief  Rule implementations for the Catalog rule group
//
// The component is driven only through its ports and commands, and
// observed only through its requests to send a file, events, telemetry,
// command responses and the files. Expected behavior comes from a shadow
// model of the data products, the state file and the catalog.
// ======================================================================

#include <sys/stat.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include "Fw/Dp/DpContainer.hpp"
#include "Fw/Types/MemAllocator.hpp"
#include "Fw/Types/String.hpp"
#include "STest/Pick/Pick.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/DpCatalog/test/ut/DpCatalogTester.hpp"
#include "config/DpCfg.hpp"

namespace Svc {

constexpr U32 DpCatalogTester::RULES_NUM_PRODUCTS;

namespace {

constexpr FwEnumStoreType RULES_MEM_ID = 100;

constexpr U32 RULES_NUM_PRIORITIES = 5;  //!< Priorities in use: 0 to this value

// The opcodes of the commands
constexpr FwOpcodeType OP_BUILD = 0;
constexpr FwOpcodeType OP_START = 1;
constexpr FwOpcodeType OP_STOP = 2;
constexpr FwOpcodeType OP_CLEAR = 3;
constexpr FwOpcodeType OP_START_PRIORITY = 4;
constexpr FwOpcodeType OP_SET_PRIORITY = 5;
constexpr FwOpcodeType OP_DELETE = 6;
constexpr FwOpcodeType OP_RETRANSMIT = 7;

}  // namespace

//! Make the directories of the rules, and take over the answers to the requests to send a file
void DpCatalogTester::rulesSetUp() {
    // The rules report the end of a file themselves
    this->m_autoFileDone = false;

    // Two directories of data products and a state file, in a directory of this process
    char root[] = "/tmp/dpcat_rules_XXXXXX";
    EXPECT_NE(nullptr, mkdtemp(root));
    this->m_rulesRoot = root;
    for (U32 dir = 0; dir < 2; dir++) {
        this->m_rulesDirs[dir] = this->m_rulesRoot + "/dir" + std::to_string(dir);
        EXPECT_EQ(0, mkdir(this->m_rulesDirs[dir].c_str(), 0777));
    }
    this->m_rulesStateFile = this->m_rulesRoot + "/state.dat";

    // The products that may exist: each one has its own id and time, and its own directory
    for (U32 i = 0; i < RULES_NUM_PRODUCTS; i++) {
        RulesProduct& product = this->m_rulesProducts[i];
        product.dir = i % 2;
        product.id = 100 + (i / 3);
        product.sec = 1000 + (i % 4);
        product.usec = i * 10;
        Fw::String name;
        name.format(DP_FILENAME_FORMAT, this->m_rulesDirs[product.dir].c_str(), product.id, product.sec, product.usec);
        product.name = name.toChar();
    }
}

//! Give the memory back and remove the directories of the rules
void DpCatalogTester::rulesTearDown() {
    this->component.shutdown();
    const std::string command = "rm -rf " + this->m_rulesRoot;
    (void)system(command.c_str());
}

//! Configure the component with the two directories and the state file
void DpCatalogTester::rulesConfigure(Fw::MemAllocator& allocator) {
    Fw::FileNameString dirs[2] = {Fw::FileNameString(this->m_rulesDirs[0].c_str()),
                                  Fw::FileNameString(this->m_rulesDirs[1].c_str())};
    Fw::FileNameString stateFile(this->m_rulesStateFile.c_str());
    this->component.configure(Fw::ExternalArray<Fw::FileNameString>(dirs, 2), stateFile, RULES_MEM_ID, allocator);
}

//! Apply the Catalog rules in a random order
void DpCatalogTester::runRandomRules(U32 steps) {
    Catalog__WriteProduct writeProduct;
    Catalog__AddToCatalog addToCatalog;
    Catalog__Build build;
    Catalog__StartXmit startXmit;
    Catalog__FileDone fileDone;
    Catalog__StopXmit stopXmit;
    Catalog__Clear clear;
    Catalog__SetPriority setPriority;
    Catalog__Delete deleteProduct;
    Catalog__Retransmit retransmit;
    Catalog__RefuseNextSend refuseNextSend;
    Catalog__Ping ping;
    STest::Rule<DpCatalogTester>* rules[] = {
        &writeProduct, &writeProduct,  &writeProduct, &addToCatalog, &build,          &build,
        &startXmit,    &startXmit,     &startXmit,    &fileDone,     &fileDone,       &fileDone,
        &fileDone,     &fileDone,      &fileDone,     &stopXmit,     &clear,          &setPriority,
        &setPriority,  &deleteProduct, &retransmit,   &retransmit,   &refuseNextSend, &ping};
    STest::RandomScenario<DpCatalogTester> random("Random Catalog rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<DpCatalogTester> bounded("Bounded random Catalog rules", random, steps);
    const U32 applied = bounded.run(*this);
    ASSERT_EQ(steps, applied);
}

// ----------------------------------------------------------------------
// Helpers, public for the tests of a single path
// ----------------------------------------------------------------------
//! Run the component task once
void DpCatalogTester::rulesDispatch() {
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->component.doDispatch());
}

//! Write the file of a data product. The name is that of the product, unless another is given.
void DpCatalogTester::rulesWriteFile(U32 index,
                                     U32 priority,
                                     U32 dataSize,
                                     bool transmitted,
                                     bool corrupt,
                                     const std::string& otherName,
                                     U32 extraBytes) {
    RulesProduct& product = this->m_rulesProducts[index];
    const FwSizeType packetSize = Fw::DpContainer::getPacketSizeForDataSize(dataSize);
    std::vector<U8> packet(packetSize + extraBytes);
    Fw::Buffer buffer(packet.data(), static_cast<Fw::Buffer::SizeType>(packetSize));
    Fw::DpContainer container(product.id, buffer);
    container.setPriority(priority);
    container.setTimeTag(Fw::Time(product.sec, product.usec));
    container.setDpState(transmitted ? Fw::DpState::TRANSMITTED : Fw::DpState::UNTRANSMITTED);
    container.setDataSize(dataSize);
    for (U32 i = 0; i < dataSize; i++) {
        packet[Fw::DpContainer::DATA_OFFSET + i] = static_cast<U8>(i);
    }
    container.serializeHeader();
    container.updateDataHash();
    if (corrupt) {
        packet[Fw::DpContainer::HEADER_HASH_OFFSET]++;
    }
    std::ofstream stream(otherName.empty() ? product.name : otherName, std::ios::binary | std::ios::trunc);
    stream.write(reinterpret_cast<const char*>(packet.data()), static_cast<std::streamsize>(packet.size()));
    ASSERT_TRUE(stream.good());
    if (otherName.empty()) {
        product.onDisk = true;
        product.filePriority = priority;
        product.fileTransmitted = transmitted;
        product.corrupt = corrupt;
        product.size = static_cast<U32>(packet.size());
    }
}

//! Send a command, run it, and check its only response
void DpCatalogTester::rulesCheckBuild(Fw::CmdResponse response) {
    this->clearHistory();
    this->sendCmd_BUILD_CATALOG(TEST_INSTANCE_ID, 1);
    this->rulesDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OP_BUILD, 1, response);
}

//! Start the transmission of all priorities without waiting, and check the response
void DpCatalogTester::rulesCheckStart(Fw::CmdResponse response) {
    this->clearHistory();
    this->sendCmd_START_XMIT_CATALOG(TEST_INSTANCE_ID, 2, Fw::Wait::NO_WAIT, false);
    this->rulesDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OP_START, 2, response);
}

//! Report the good end of the file transmission under way
void DpCatalogTester::rulesFinishFile() {
    this->invoke_to_fileDone(0, Svc::SendFileResponse(Svc::SendFileStatus::STATUS_OK, this->m_lastContext));
    this->rulesDispatch();
}

//! Configure the component with the older form of the call: a plain array of directories
void DpCatalogTester::rulesConfigureWithPlainArray(Fw::MemAllocator& allocator) {
    Fw::FileNameString dirs[DP_MAX_DIRECTORIES];
    dirs[0] = this->m_rulesDirs[0].c_str();
    dirs[1] = this->m_rulesDirs[1].c_str();
    Fw::FileNameString stateFile(this->m_rulesStateFile.c_str());
    // The call is deprecated, and is still part of the component
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    this->component.configure(dirs, 2, stateFile, RULES_MEM_ID, allocator);
#pragma GCC diagnostic pop
}

//! Configure the component with one directory, and the state file
void DpCatalogTester::rulesConfigureWithDirectory(const std::string& directory, Fw::MemAllocator& allocator) {
    Fw::FileNameString dirs[1] = {Fw::FileNameString(directory.c_str())};
    Fw::FileNameString stateFile(this->m_rulesStateFile.c_str());
    this->component.configure(Fw::ExternalArray<Fw::FileNameString>(dirs, 1), stateFile, RULES_MEM_ID, allocator);
}

//! Tell the component of a file, by name
void DpCatalogTester::rulesAddFile(const std::string& name) {
    this->clearHistory();
    this->invoke_to_addToCat(0, Fw::String(name.c_str()), 0, 0);
    this->rulesDispatch();
}

//! Set the priority of a product, and check the response
void DpCatalogTester::rulesCheckSetPriority(U32 index, U32 priority, Fw::CmdResponse response) {
    const RulesProduct& product = this->m_rulesProducts[index];
    this->clearHistory();
    this->sendCmd_SET_DP_PRIORITY(TEST_INSTANCE_ID, 3, product.id, product.sec, product.usec, priority);
    this->rulesDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OP_SET_PRIORITY, 3, response);
}

// Check the number of events of one kind since the last command or port call
void DpCatalogTester::rulesAssertNoMemory(U32 size) {
    ASSERT_EVENTS_ComponentNoMemory_SIZE(size);
}

void DpCatalogTester::rulesAssertAdded(U32 size) {
    ASSERT_EVENTS_DpFileAdded_SIZE(size);
}

void DpCatalogTester::rulesAssertSkipped(U32 size) {
    ASSERT_EVENTS_DpFileSkipped_SIZE(size);
}

void DpCatalogTester::rulesAssertCompleted(U32 size) {
    ASSERT_EVENTS_ProductComplete_SIZE(size);
}

void DpCatalogTester::rulesAssertCatalogFull(U32 size) {
    ASSERT_EVENTS_CatalogFull_SIZE(size);
}

void DpCatalogTester::rulesAssertDpCatalogFull(U32 size) {
    ASSERT_EVENTS_DpCatalogFull_SIZE(size);
}

void DpCatalogTester::rulesAssertStateFileOpenError(U32 size) {
    ASSERT_EVENTS_StateFileOpenError_SIZE(size);
}

void DpCatalogTester::rulesAssertStateFileReadError(U32 size) {
    ASSERT_EVENTS_StateFileReadError_SIZE(size);
}

void DpCatalogTester::rulesAssertStateFileWriteError(U32 size) {
    ASSERT_EVENTS_StateFileWriteError_SIZE(size);
}

void DpCatalogTester::rulesAssertDirectoryOpenError(U32 size) {
    ASSERT_EVENTS_DirectoryOpenError_SIZE(size);
}

void DpCatalogTester::rulesAssertFileNameFormatError(U32 size) {
    ASSERT_EVENTS_FileNameFormatError_SIZE(size);
}

void DpCatalogTester::rulesAssertDirectoryNotManaged(U32 size) {
    ASSERT_EVENTS_DirectoryNotManaged_SIZE(size);
}

void DpCatalogTester::rulesAssertFileSizeError(U32 size) {
    ASSERT_EVENTS_FileSizeError_SIZE(size);
}

void DpCatalogTester::rulesAssertFileOpenError(U32 size) {
    ASSERT_EVENTS_FileOpenError_SIZE(size);
}

void DpCatalogTester::rulesAssertFileCorruptedDataError(U32 size) {
    ASSERT_EVENTS_FileCorruptedDataError_SIZE(size);
}

void DpCatalogTester::rulesAssertFileReadError(U32 size) {
    ASSERT_EVENTS_FileReadError_SIZE(size);
}

void DpCatalogTester::rulesAssertFileHdrDesError(U32 size) {
    ASSERT_EVENTS_FileHdrDesError_SIZE(size);
}

const std::string& DpCatalogTester::rulesRoot() const {
    return this->m_rulesRoot;
}

const std::string& DpCatalogTester::rulesDir(U32 index) const {
    return this->m_rulesDirs[index];
}

const std::string& DpCatalogTester::rulesStateFile() const {
    return this->m_rulesStateFile;
}

const std::string& DpCatalogTester::rulesProductName(U32 index) const {
    return this->m_rulesProducts[index].name;
}

// ----------------------------------------------------------------------
// The model
// ----------------------------------------------------------------------
//! Forget what the component sent, and what the model expects it to send
void DpCatalogTester::rulesBegin() {
    this->clearHistory();
    // The model does not move the test time: each step starts with fresh per-file event throttles
    // (DpCatalogCfg.FILE_EVENT_THROTTLE), as if their period had passed since the step before
    this->clearFileEventThrottles();
    this->m_rulesExpectAdded = 0;
    this->m_rulesExpectSkipped = 0;
    this->m_rulesExpectSends = 0;
    this->m_rulesExpectCompleted = 0;
    this->m_rulesExpectXmitDone = 0;
    this->m_rulesExpectResponses.clear();
    this->m_rulesRefusedBefore = this->m_rulesRefuseNextSend;
}

//! Check what the component sent against what the model expects
void DpCatalogTester::rulesCheck() {
    // A step can process more files than the per-file event throttle lets through
    ASSERT_EVENTS_DpFileAdded_SIZE(expectedFileEvents(this->m_rulesExpectAdded));
    ASSERT_EVENTS_DpFileSkipped_SIZE(expectedFileEvents(this->m_rulesExpectSkipped));
    ASSERT_EVENTS_SendingProduct_SIZE(this->m_rulesExpectSends);
    ASSERT_from_fileOut_SIZE(this->m_rulesExpectSends);
    ASSERT_EVENTS_ProductComplete_SIZE(this->m_rulesExpectCompleted);
    ASSERT_EVENTS_CatalogXmitCompleted_SIZE(this->m_rulesExpectXmitDone);
    ASSERT_EQ(this->m_rulesModelContext, this->m_lastContext);
    ASSERT_CMD_RESPONSE_SIZE(this->m_rulesExpectResponses.size());
    for (U32 i = 0; i < this->m_rulesExpectResponses.size(); i++) {
        const RulesResponse& response = this->m_rulesExpectResponses[i];
        ASSERT_CMD_RESPONSE(i, response.opcode, response.seq, response.response);
    }
}

void DpCatalogTester::rulesExpectResponse(FwOpcodeType opcode, U32 seq, Fw::CmdResponse response) {
    const RulesResponse expected = {opcode, seq, response};
    this->m_rulesExpectResponses.push_back(expected);
}

//! The component answers the command that waits for the transmission, if any
void DpCatalogTester::rulesAnswerWaiting(Fw::CmdResponse response) {
    if (this->m_rulesWaiting) {
        this->rulesExpectResponse(this->m_rulesWaitOpcode, this->m_rulesWaitSeq, response);
        this->m_rulesWaiting = false;
    }
}

//! The transmission is abandoned
void DpCatalogTester::rulesAbortXmit() {
    this->m_rulesHasCurrent = false;
    this->m_rulesXmit = false;
    this->rulesAnswerWaiting(Fw::CmdResponse::EXECUTION_ERROR);
}

//! Whether a product goes before another in the catalog
bool DpCatalogTester::rulesGoesBefore(const RulesProduct& a, const RulesProduct& b) const {
    if (a.priority != b.priority) {
        return a.priority < b.priority;
    }
    if (a.sec != b.sec) {
        return a.sec < b.sec;
    }
    if (a.usec != b.usec) {
        return a.usec < b.usec;
    }
    if (a.id != b.id) {
        return a.id < b.id;
    }
    return a.dir < b.dir;
}

//! The component takes the next product of the catalog, and asks for its file to be sent
void DpCatalogTester::rulesSendNext() {
    if ((!this->m_rulesXmit) || this->m_rulesHasCurrent) {
        return;
    }
    U32 next = RULES_NUM_PRODUCTS;
    for (U32 i = 0; i < RULES_NUM_PRODUCTS; i++) {
        const RulesProduct& product = this->m_rulesProducts[i];
        if (product.inCatalog && (product.priority >= this->m_rulesStartPriority) &&
            (product.priority <= this->m_rulesEndPriority) &&
            ((next == RULES_NUM_PRODUCTS) || this->rulesGoesBefore(product, this->m_rulesProducts[next]))) {
            next = i;
        }
    }
    if (next == RULES_NUM_PRODUCTS) {
        this->m_rulesXmit = false;
        this->m_rulesExpectXmitDone++;
        this->rulesAnswerWaiting(Fw::CmdResponse::OK);
        return;
    }
    this->m_rulesCurrent = next;
    this->m_rulesHasCurrent = true;
    this->m_rulesExpectSends++;
    if (this->m_rulesRefusedBefore) {
        // The tester refuses the request
        this->m_rulesRefusedBefore = false;
        this->rulesAbortXmit();
    } else {
        this->m_rulesCurrentContext = ++this->m_rulesModelContext;
    }
}

//! The component reads the file of a product, to put it in the catalog
//! \return Whether the product was put in the catalog
bool DpCatalogTester::rulesProcessFile(U32 index, bool useRecord) {
    RulesProduct& product = this->m_rulesProducts[index];
    if (product.corrupt) {
        return false;
    }
    const bool recorded = useRecord && this->m_rulesBuilt && product.recorded;
    const bool transmitted = recorded ? product.recordTransmitted : product.fileTransmitted;
    if (transmitted) {
        this->m_rulesExpectSkipped++;
        return false;
    }
    if (product.inCatalog) {
        return false;
    }
    product.inCatalog = true;
    product.priority = recorded ? product.recordPriority : product.filePriority;
    this->m_rulesPendingFiles++;
    this->m_rulesPendingBytes += product.size;
    this->m_rulesExpectAdded++;
    return true;
}

//! The transmission starts again, if it is to remain active and there is a product to send
void DpCatalogTester::rulesResumeIfRemainActive() {
    if ((!this->m_rulesXmit) && this->m_rulesRemainActive) {
        for (U32 i = 0; i < RULES_NUM_PRODUCTS; i++) {
            const RulesProduct& product = this->m_rulesProducts[i];
            if (product.inCatalog && (product.priority >= this->m_rulesStartPriority) &&
                (product.priority <= this->m_rulesEndPriority)) {
                this->m_rulesXmit = true;
                this->rulesSendNext();
                return;
            }
        }
    }
}

//! Tell the component of the file of a product, and check what it does
void DpCatalogTester::rulesAddToCatalog(U32 index) {
    this->rulesBegin();
    const RulesProduct& product = this->m_rulesProducts[index];
    this->invoke_to_addToCat(0, Fw::String(product.name.c_str()), 0, 0);
    this->rulesDispatch();
    if (!this->m_rulesBuilt) {
        ASSERT_EVENTS_NotLoaded_SIZE(1);
        ASSERT_EVENTS_NotLoaded(0, product.name.c_str());
    } else {
        ASSERT_EVENTS_ProcessingFile_SIZE(1);
        if (this->rulesProcessFile(index)) {
            ASSERT_EVENTS_DpFileAdded(0, product.name.c_str());
            this->rulesResumeIfRemainActive();
        }
    }
    this->rulesCheck();
}

//! Pick a product: one with a file if there is one
U32 DpCatalogTester::rulesPickProduct(bool onDisk) const {
    U32 candidates[RULES_NUM_PRODUCTS];
    U32 count = 0;
    for (U32 i = 0; i < RULES_NUM_PRODUCTS; i++) {
        if (this->m_rulesProducts[i].onDisk == onDisk) {
            candidates[count++] = i;
        }
    }
    return (count == 0) ? STest::Pick::lowerUpper(0, RULES_NUM_PRODUCTS - 1)
                        : candidates[STest::Pick::lowerUpper(0, count - 1)];
}

bool DpCatalogTester::rulesHasProduct(bool onDisk) const {
    for (U32 i = 0; i < RULES_NUM_PRODUCTS; i++) {
        if (this->m_rulesProducts[i].onDisk == onDisk) {
            return true;
        }
    }
    return false;
}

// ----------------------------------------------------------------------
// Files
// ----------------------------------------------------------------------

bool DpCatalogTester::Catalog__WriteProduct__precondition() const {
    return this->rulesHasProduct(false);
}

void DpCatalogTester::Catalog__WriteProduct__action() {
    const U32 index = this->rulesPickProduct(false);
    const U32 choice = STest::Pick::lowerUpper(0, 9);
    this->rulesWriteFile(index, STest::Pick::lowerUpper(0, RULES_NUM_PRIORITIES), STest::Pick::lowerUpper(0, 200),
                         choice == 0, choice == 1);
    if (STest::Pick::lowerUpper(0, 1) == 0) {
        this->rulesAddToCatalog(index);
    }
}

bool DpCatalogTester::Catalog__AddToCatalog__precondition() const {
    return this->rulesHasProduct(true);
}

void DpCatalogTester::Catalog__AddToCatalog__action() {
    this->rulesAddToCatalog(this->rulesPickProduct(true));
}

// ----------------------------------------------------------------------
// Catalog
// ----------------------------------------------------------------------

bool DpCatalogTester::Catalog__Build__precondition() const {
    return true;
}

void DpCatalogTester::Catalog__Build__action() {
    this->rulesBegin();
    const U32 seq = ++this->m_rulesSeq;
    this->sendCmd_BUILD_CATALOG(TEST_INSTANCE_ID, seq);
    this->rulesDispatch();
    if (this->m_rulesXmit) {
        this->rulesExpectResponse(OP_BUILD, seq, Fw::CmdResponse::EXECUTION_ERROR);
        ASSERT_EVENTS_CatalogBuildComplete_SIZE(0);
        this->rulesCheck();
        return;
    }
    // The catalog is made again from the files and the records of the state file
    this->m_rulesBuilt = true;
    this->m_rulesHasCurrent = false;
    this->m_rulesPendingFiles = 0;
    this->m_rulesPendingBytes = 0;
    for (U32 i = 0; i < RULES_NUM_PRODUCTS; i++) {
        this->m_rulesProducts[i].inCatalog = false;
    }
    ASSERT_EVENTS_ProcessingDirectory_SIZE(2);
    ASSERT_EVENTS_ProcessingDirectoryComplete_SIZE(2);
    U32 total = 0;
    U32 files = 0;
    for (U32 dir = 0; dir < 2; dir++) {
        for (U32 i = 0; i < RULES_NUM_PRODUCTS; i++) {
            if (this->m_rulesProducts[i].onDisk && (this->m_rulesProducts[i].dir == dir)) {
                files++;
                total += this->rulesProcessFile(i) ? 1 : 0;
            }
        }
        ASSERT_EVENTS_ProcessingDirectoryComplete(dir, this->m_rulesDirs[dir].c_str(), total, this->m_rulesPendingFiles,
                                                  this->m_rulesPendingBytes);
    }
    ASSERT_EVENTS_ProcessingFile_SIZE(expectedFileEvents(files));
    ASSERT_EVENTS_CatalogBuildComplete_SIZE(1);
    this->rulesExpectResponse(OP_BUILD, seq, Fw::CmdResponse::OK);
    this->rulesCheck();
}

bool DpCatalogTester::Catalog__Clear__precondition() const {
    return true;
}

void DpCatalogTester::Catalog__Clear__action() {
    this->rulesBegin();
    const U32 seq = ++this->m_rulesSeq;
    this->sendCmd_CLEAR_CATALOG(TEST_INSTANCE_ID, seq);
    this->rulesDispatch();
    if (this->m_rulesXmit) {
        this->rulesAbortXmit();
    }
    ASSERT_EVENTS_CatalogCleared_SIZE(1);
    ASSERT_EVENTS_CatalogCleared(0, this->m_rulesPendingFiles, this->m_rulesPendingBytes);
    this->m_rulesBuilt = false;
    this->m_rulesHasCurrent = false;
    this->m_rulesPendingFiles = 0;
    this->m_rulesPendingBytes = 0;
    for (U32 i = 0; i < RULES_NUM_PRODUCTS; i++) {
        this->m_rulesProducts[i].inCatalog = false;
    }
    this->rulesExpectResponse(OP_CLEAR, seq, Fw::CmdResponse::OK);
    this->rulesCheck();
}

// ----------------------------------------------------------------------
// Transmission
// ----------------------------------------------------------------------

bool DpCatalogTester::Catalog__StartXmit__precondition() const {
    return true;
}

void DpCatalogTester::Catalog__StartXmit__action() {
    this->rulesBegin();
    const U32 seq = ++this->m_rulesSeq;
    const bool wait = STest::Pick::lowerUpper(0, 1) == 0;
    const bool remainActive = STest::Pick::lowerUpper(0, 1) == 0;
    const bool range = STest::Pick::lowerUpper(0, 1) == 0;
    U32 startPriority = 0;
    U32 endPriority = std::numeric_limits<FwDpPriorityType>::max();
    FwOpcodeType opcode = OP_START;
    if (range) {
        // One time in ten or so, the range is not valid
        opcode = OP_START_PRIORITY;
        startPriority = STest::Pick::lowerUpper(0, RULES_NUM_PRIORITIES);
        endPriority = STest::Pick::lowerUpper((startPriority > 1) ? (startPriority - 1) : 0, RULES_NUM_PRIORITIES);
        this->sendCmd_START_XMIT_CATALOG_WITH_PRIORITY(TEST_INSTANCE_ID, seq, wait ? Fw::Wait::WAIT : Fw::Wait::NO_WAIT,
                                                       remainActive, startPriority, endPriority);
    } else {
        this->sendCmd_START_XMIT_CATALOG(TEST_INSTANCE_ID, seq, wait ? Fw::Wait::WAIT : Fw::Wait::NO_WAIT,
                                         remainActive);
    }
    this->rulesDispatch();
    if (startPriority > endPriority) {
        ASSERT_EVENTS_XmitPriorityRangeInvalid_SIZE(1);
        ASSERT_EVENTS_XmitPriorityRangeInvalid(0, startPriority, endPriority);
        this->rulesExpectResponse(opcode, seq, Fw::CmdResponse::VALIDATION_ERROR);
        this->rulesCheck();
        return;
    }
    if (this->m_rulesXmit || (!this->m_rulesBuilt)) {
        // A command that is refused changes nothing: the transmission under way keeps
        // its command that waits, and whether it remains active
        ASSERT_EVENTS_XmitUnbuiltCatalog_SIZE(this->m_rulesXmit ? 0 : 1);
        ASSERT_EVENTS_CatalogXmitRangeStarted_SIZE(0);
        this->rulesExpectResponse(opcode, seq, Fw::CmdResponse::EXECUTION_ERROR);
        this->rulesCheck();
        return;
    }
    this->m_rulesRemainActive = remainActive;
    if (wait) {
        this->m_rulesWaiting = true;
        this->m_rulesWaitOpcode = opcode;
        this->m_rulesWaitSeq = seq;
    }
    this->m_rulesStartPriority = startPriority;
    this->m_rulesEndPriority = endPriority;
    ASSERT_EVENTS_CatalogXmitRangeStarted_SIZE(1);
    ASSERT_EVENTS_CatalogXmitRangeStarted(0, startPriority, endPriority);
    this->m_rulesXmit = true;
    this->rulesSendNext();
    if (!wait) {
        this->rulesExpectResponse(opcode, seq, Fw::CmdResponse::OK);
    }
    this->rulesCheck();
    if (this->m_rulesHasCurrent && (this->m_rulesExpectSends == 1)) {
        const RulesProduct& product = this->m_rulesProducts[this->m_rulesCurrent];
        ASSERT_EVENTS_SendingProduct(0, product.name.c_str(), product.size, product.priority);
        const Fw::String name(product.name.c_str());
        ASSERT_from_fileOut(0, name, name, 0, 0);
    }
}

bool DpCatalogTester::Catalog__FileDone__precondition() const {
    return this->m_lastContext > 0;
}

void DpCatalogTester::Catalog__FileDone__action() {
    this->rulesBegin();
    const U32 choice = STest::Pick::lowerUpper(0, 9);
    const U32 context = (choice == 0) ? (this->m_lastContext + 1000) : this->m_lastContext;
    const bool good = choice != 1;
    this->invoke_to_fileDone(
        0, Svc::SendFileResponse(good ? Svc::SendFileStatus::STATUS_OK : Svc::SendFileStatus::STATUS_ERROR, context));
    this->rulesDispatch();
    if ((!this->m_rulesHasCurrent) || (context != this->m_rulesCurrentContext)) {
        // Not the file being sent: nothing changes
    } else if (!good) {
        this->rulesAbortXmit();
    } else {
        // The product is transmitted: it leaves the catalog, and its record says so
        RulesProduct& product = this->m_rulesProducts[this->m_rulesCurrent];
        this->m_rulesPendingFiles--;
        this->m_rulesPendingBytes -= product.size;
        this->m_rulesExpectCompleted++;
        ASSERT_EVENTS_ProductComplete_SIZE(1);
        ASSERT_EVENTS_ProductComplete(0, product.name.c_str(), this->m_rulesPendingFiles, this->m_rulesPendingBytes);
        product.recorded = true;
        product.recordPriority = product.priority;
        product.recordTransmitted = true;
        product.inCatalog = false;
        this->m_rulesHasCurrent = false;
        this->rulesSendNext();
    }
    this->rulesCheck();
}

bool DpCatalogTester::Catalog__StopXmit__precondition() const {
    return true;
}

void DpCatalogTester::Catalog__StopXmit__action() {
    this->rulesBegin();
    const U32 seq = ++this->m_rulesSeq;
    this->sendCmd_STOP_XMIT_CATALOG(TEST_INSTANCE_ID, seq);
    this->rulesDispatch();
    ASSERT_EVENTS_XmitNotActive_SIZE(this->m_rulesXmit ? 0 : 1);
    ASSERT_EVENTS_CatalogXmitStopped_SIZE(this->m_rulesXmit ? 1 : 0);
    if (this->m_rulesXmit) {
        // The file being sent, if any, is still expected to end
        this->m_rulesXmit = false;
        this->rulesAnswerWaiting(Fw::CmdResponse::OK);
    }
    this->rulesExpectResponse(OP_STOP, seq, Fw::CmdResponse::OK);
    this->rulesCheck();
}

bool DpCatalogTester::Catalog__RefuseNextSend__precondition() const {
    return !this->m_rulesRefuseNextSend;
}

void DpCatalogTester::Catalog__RefuseNextSend__action() {
    this->m_rulesRefuseNextSend = true;
}

// ----------------------------------------------------------------------
// Commands on a data product
// ----------------------------------------------------------------------

bool DpCatalogTester::Catalog__SetPriority__precondition() const {
    return true;
}

void DpCatalogTester::Catalog__SetPriority__action() {
    this->rulesBegin();
    const U32 seq = ++this->m_rulesSeq;
    const U32 index = this->rulesPickProduct(STest::Pick::lowerUpper(0, 9) != 0);
    RulesProduct& product = this->m_rulesProducts[index];
    const U32 priority = STest::Pick::lowerUpper(0, RULES_NUM_PRIORITIES);
    this->sendCmd_SET_DP_PRIORITY(TEST_INSTANCE_ID, seq, product.id, product.sec, product.usec, priority);
    this->rulesDispatch();
    if (!product.inCatalog) {
        ASSERT_EVENTS_DpNotFound_SIZE(1);
        ASSERT_EVENTS_DpNotFound(0, product.id, product.sec, product.usec);
        this->rulesExpectResponse(OP_SET_PRIORITY, seq, Fw::CmdResponse::EXECUTION_ERROR);
    } else if (priority == product.priority) {
        ASSERT_EVENTS_DpPriorityUnchanged_SIZE(1);
        ASSERT_EVENTS_DpPrioritySet_SIZE(0);
        this->rulesExpectResponse(OP_SET_PRIORITY, seq, Fw::CmdResponse::OK);
    } else {
        // The priority changes in the catalog, and the record keeps it
        ASSERT_EVENTS_DpPrioritySet_SIZE(1);
        ASSERT_EVENTS_DpPrioritySet(0, product.id, product.sec, product.usec, product.priority, priority);
        product.priority = priority;
        product.recorded = true;
        product.recordPriority = priority;
        product.recordTransmitted = false;
        this->rulesExpectResponse(OP_SET_PRIORITY, seq, Fw::CmdResponse::OK);
    }
    this->rulesCheck();
}

bool DpCatalogTester::Catalog__Delete__precondition() const {
    return true;
}

void DpCatalogTester::Catalog__Delete__action() {
    this->rulesBegin();
    const U32 seq = ++this->m_rulesSeq;
    const U32 index = this->rulesPickProduct(STest::Pick::lowerUpper(0, 9) != 0);
    RulesProduct& product = this->m_rulesProducts[index];
    this->sendCmd_DELETE_DP(TEST_INSTANCE_ID, seq, product.id, product.sec, product.usec);
    this->rulesDispatch();
    const bool recorded = this->m_rulesBuilt && product.recorded;
    if (this->m_rulesHasCurrent && (this->m_rulesCurrent == index)) {
        ASSERT_EVENTS_DpInFlight_SIZE(1);
        ASSERT_EVENTS_DpDeleted_SIZE(0);
        this->rulesExpectResponse(OP_DELETE, seq, Fw::CmdResponse::EXECUTION_ERROR);
    } else if ((!product.inCatalog) && (!recorded)) {
        ASSERT_EVENTS_DpNotFound_SIZE(1);
        ASSERT_EVENTS_DpDeleted_SIZE(0);
        this->rulesExpectResponse(OP_DELETE, seq, Fw::CmdResponse::EXECUTION_ERROR);
    } else {
        // The file, the entry in the catalog and the record all go
        ASSERT_EVENTS_DpDeleted_SIZE(1);
        if (product.inCatalog) {
            product.inCatalog = false;
            this->m_rulesPendingFiles--;
            this->m_rulesPendingBytes -= product.size;
        }
        if (recorded) {
            product.recorded = false;
        }
        product.onDisk = false;
        product.corrupt = false;
        ASSERT_NE(0, access(product.name.c_str(), F_OK));
        this->rulesExpectResponse(OP_DELETE, seq, Fw::CmdResponse::OK);
    }
    this->rulesCheck();
}

bool DpCatalogTester::Catalog__Retransmit__precondition() const {
    return true;
}

void DpCatalogTester::Catalog__Retransmit__action() {
    this->rulesBegin();
    const U32 seq = ++this->m_rulesSeq;
    const U32 index = this->rulesPickProduct(STest::Pick::lowerUpper(0, 9) != 0);
    RulesProduct& product = this->m_rulesProducts[index];
    this->sendCmd_RETRANSMIT_DP(TEST_INSTANCE_ID, seq, product.id, product.sec, product.usec);
    this->rulesDispatch();
    DpCatalog_RetransmitRejectReason reason = DpCatalog_RetransmitRejectReason::FILE_ERROR;
    bool rejected = true;
    if (!this->m_rulesBuilt) {
        reason = DpCatalog_RetransmitRejectReason::NOT_BUILT;
    } else if (this->m_rulesHasCurrent && (this->m_rulesCurrent == index)) {
        reason = DpCatalog_RetransmitRejectReason::IN_FLIGHT;
    } else if (product.inCatalog) {
        reason = DpCatalog_RetransmitRejectReason::PENDING;
    } else if (!product.onDisk) {
        reason = DpCatalog_RetransmitRejectReason::NOT_FOUND;
    } else {
        // The file is read again, without its record
        rejected = !this->rulesProcessFile(index, false);
    }
    if (rejected) {
        ASSERT_EVENTS_DpRetransmitError_SIZE(1);
        ASSERT_EVENTS_DpRetransmitError(0, product.id, product.sec, product.usec, reason);
        ASSERT_EVENTS_DpRetransmitScheduled_SIZE(0);
        this->rulesExpectResponse(OP_RETRANSMIT, seq, Fw::CmdResponse::EXECUTION_ERROR);
    } else {
        ASSERT_EVENTS_DpRetransmitScheduled_SIZE(1);
        ASSERT_EVENTS_DpRetransmitScheduled(0, product.name.c_str(), product.priority);
        product.recorded = true;
        product.recordPriority = product.priority;
        product.recordTransmitted = false;
        this->rulesExpectResponse(OP_RETRANSMIT, seq, Fw::CmdResponse::OK);
        this->rulesResumeIfRemainActive();
    }
    this->rulesCheck();
}

bool DpCatalogTester::Catalog__Ping__precondition() const {
    return true;
}

void DpCatalogTester::Catalog__Ping__action() {
    this->clearHistory();
    const U32 key = STest::Pick::any();
    this->invoke_to_pingIn(0, key);
    this->rulesDispatch();
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
}

}  // namespace Svc
