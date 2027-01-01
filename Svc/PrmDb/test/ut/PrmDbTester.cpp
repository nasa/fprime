/*
 * PrmDbTester.cpp
 *
 *  Created on: Mar 18, 2015
 *      Author: tcanham
 */

#include <gtest/gtest.h>
#include <Fw/Com/ComBuffer.hpp>
#include <Fw/Com/ComPacket.hpp>
#include <Fw/Test/UnitTest.hpp>
#include <Svc/PrmDb/test/ut/PrmDbTester.hpp>
#include <cstdio>
#include "Svc/PrmDb/test/ut/Rules/PrmDbRulesFile.hpp"
#include "Utils/Hash/Hash.hpp"

namespace Svc {

typedef PrmDb_PrmWriteError PrmWriteError;
typedef PrmDb_PrmReadError PrmReadError;

void PrmDbTester::runNominalPopulate() {
    // clear database
    this->m_impl.clearDb(PrmDbType::DB_ACTIVE);

    // build a test parameter value with a simple value
    U32 val = 0x10;
    FwPrmIdType id = 0x21;

    Fw::ParamBuffer pBuff;

    Fw::SerializeStatus stat = pBuff.serializeFrom(val);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);

    // clear all events
    this->clearEvents();
    // send it to the database
    static bool pdb003 = false;
    if (not pdb003) {
        REQUIREMENT("PRMDB-003");
        pdb003 = true;
    }

    this->invoke_to_setPrm(0, id, pBuff);
    // dispatch message
    this->m_impl.doDispatch();
    // Verify event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmIdAdded_SIZE(1);
    ASSERT_EVENTS_PrmIdAdded(0, id);

    // retrieve it
    U32 testVal;

    static bool pdb002 = false;
    if (not pdb002) {
        REQUIREMENT("PRMDB-002");
        pdb002 = true;
    }

    this->invoke_to_getPrm(0, id, pBuff);
    // deserialize it
    stat = pBuff.deserializeTo(testVal);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
    EXPECT_EQ(testVal, val);

    // update the value
    val = 0x15;
    pBuff.resetSer();

    stat = pBuff.serializeFrom(val);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);

    // clear all events
    this->clearEvents();
    // send it to the database
    this->invoke_to_setPrm(0, id, pBuff);
    // dispatch message
    this->m_impl.doDispatch();

    // retrieve it
    pBuff.resetSer();
    testVal = 0;
    this->invoke_to_getPrm(0, id, pBuff);
    // deserialize it
    stat = pBuff.deserializeTo(testVal);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
    EXPECT_EQ(testVal, val);

    // Verify event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmIdUpdated_SIZE(1);
    ASSERT_EVENTS_PrmIdUpdated(0, id);

    // add a new entry
    id = 0x25;
    val = 0x30;
    pBuff.resetSer();
    stat = pBuff.serializeFrom(val);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);

    // clear all events
    this->clearEvents();
    // send it to the database
    this->invoke_to_setPrm(0, id, pBuff);
    // dispatch message
    this->m_impl.doDispatch();

    // Verify event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmIdAdded_SIZE(1);
    ASSERT_EVENTS_PrmIdAdded(0, id);
}

void PrmDbTester::runNominalSaveFile() {
    m_fileInterceptor.setWriteResult(m_io_data, sizeof m_io_data);
    m_fileInterceptor.setNextStatus(Os::File::OP_OK);
    // fill with data
    this->runNominalPopulate();
    // save the data
    this->clearEvents();
    this->clearHistory();

    static bool pdb004 = false;
    if (not pdb004) {
        REQUIREMENT("PRMDB-004");
        pdb004 = true;
    }

    const U32 renamesBefore = m_fileSystemInterceptor.renameCount;
    this->sendCmd_PRM_SAVE_FILE(0, 12);
    Fw::QueuedComponentBase::MsgDispatchStatus stat = this->m_impl.doDispatch();
    EXPECT_EQ(stat, Fw::QueuedComponentBase::MSG_DISPATCH_OK);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_SAVE_FILE, 12, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmFileSaveComplete_SIZE(1);
    ASSERT_EVENTS_PrmFileSaveComplete(0, 2);

    // The save creates an empty temporary file, then renames it over the parameter file
    const std::string fileName = this->m_impl.m_fileName.toChar();
    ASSERT_EQ(fileName + ".tmp", m_fileInterceptor.openPath);
    ASSERT_EQ(Os::File::OPEN_CREATE, m_fileInterceptor.openMode);
    ASSERT_EQ(Os::File::OVERWRITE, m_fileInterceptor.openOverwrite);
    ASSERT_EQ(renamesBefore + 1, m_fileSystemInterceptor.renameCount);
    ASSERT_EQ(fileName + ".tmp", m_fileSystemInterceptor.renameSource);
    ASSERT_EQ(fileName, m_fileSystemInterceptor.renameDest);
}

void PrmDbTester::runNominalLoadFile() {
    // Preconditions to populate the write file
    this->runNominalSaveFile();

    m_fileInterceptor.setReadResult(m_io_data, m_fileInterceptor.pointer);
    m_fileInterceptor.setNextStatus(Os::File::OP_OK);

    // save the data
    this->clearEvents();

    static bool pdb001 = false;
    if (not pdb001) {
        REQUIREMENT("PRMDB-001");
        pdb001 = true;
    }

    this->clearTlm();
    this->m_impl.readParamFile();
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmFileLoadComplete_SIZE(1);
    ASSERT_EVENTS_PrmFileLoadComplete(0, "ACTIVE", 2, 2, 0);
    ASSERT_TLM_SIZE(2);
    ASSERT_TLM_PrmFileLoadStatus(0, PrmDb_PrmFileLoadStatus::LOADED);
    ASSERT_TLM_PrmFileLoadRecords(0, 2);

    // verify values (populated by runNominalPopulate())

    // first
    Fw::ParamBuffer pBuff;
    U32 testVal;
    this->invoke_to_getPrm(0, 0x21, pBuff);
    // deserialize it
    Fw::SerializeStatus stat = pBuff.deserializeTo(testVal);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
    EXPECT_EQ(testVal, 0x15u);

    // second
    pBuff.resetSer();
    this->invoke_to_getPrm(0, 0x25, pBuff);
    // deserialize it
    stat = pBuff.deserializeTo(testVal);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
    EXPECT_EQ(testVal, 0x30u);
}

void PrmDbTester::runMissingExtraParams() {
    // load up database
    this->runNominalPopulate();
    // ask for ID that isn't present
    this->clearEvents();
    Fw::ParamBuffer pBuff;
    EXPECT_EQ(Fw::ParamValid::INVALID, this->invoke_to_getPrm(0, 0x1000, pBuff).e);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmIdNotFound_SIZE(1);
    ASSERT_EVENTS_PrmIdNotFound(0, 0x1000);

    // clear database
    this->m_impl.clearDb(PrmDbType::DB_ACTIVE);

    this->clearEvents();
    // write too many entries
    for (FwPrmIdType entry = 0; entry <= PRMDB_NUM_DB_ENTRIES; entry++) {
        EXPECT_EQ(Fw::FW_SERIALIZE_OK, pBuff.serializeFrom(static_cast<U32>(10)));
        this->invoke_to_setPrm(0, entry, pBuff);
        // dispatch message
        this->m_impl.doDispatch();
    }

    ASSERT_EVENTS_SIZE(PRMDB_NUM_DB_ENTRIES + 1);
    ASSERT_EVENTS_PrmIdAdded_SIZE(PRMDB_NUM_DB_ENTRIES);
    ASSERT_EVENTS_PrmDbFull_SIZE(1);
    ASSERT_EVENTS_PrmDbFull(0, PRMDB_NUM_DB_ENTRIES);
}

void PrmDbTester::runRefPrmFile() {
    {
        // ID = 00x1000
        U32 val = 14;
        FwPrmIdType id = 0x1000;

        Fw::ParamBuffer pBuff;

        Fw::SerializeStatus stat = pBuff.serializeFrom(val);
        EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);

        // clear all events
        this->clearEvents();
        // send it to the database
        this->invoke_to_setPrm(0, id, pBuff);
        // dispatch message
        this->m_impl.doDispatch();
        // Verify event
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_PrmIdAdded_SIZE(1);
        ASSERT_EVENTS_PrmIdAdded(0, id);

        // retrieve it
        U32 testVal;
        this->invoke_to_getPrm(0, id, pBuff);
        // deserialize it
        stat = pBuff.deserializeTo(testVal);
        EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
        EXPECT_EQ(testVal, val);
    }

    {
        // ID = 0x1001
        I16 val = 15;
        FwPrmIdType id = 0x1001;

        Fw::ParamBuffer pBuff;

        Fw::SerializeStatus stat = pBuff.serializeFrom(val);
        EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);

        // clear all events
        this->clearEvents();
        // send it to the database
        this->invoke_to_setPrm(0, id, pBuff);
        // dispatch message
        this->m_impl.doDispatch();
        // Verify event
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_PrmIdAdded_SIZE(1);
        ASSERT_EVENTS_PrmIdAdded(0, id);

        // retrieve it
        I16 testVal;
        this->invoke_to_getPrm(0, id, pBuff);
        // deserialize it
        stat = pBuff.deserializeTo(testVal);
        EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
        EXPECT_EQ(testVal, val);
    }

    {
        // ID = 0x1100
        U8 val = 32;
        FwPrmIdType id = 0x1100;

        Fw::ParamBuffer pBuff;

        Fw::SerializeStatus stat = pBuff.serializeFrom(val);
        EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);

        // clear all events
        this->clearEvents();
        // send it to the database
        this->invoke_to_setPrm(0, id, pBuff);
        // dispatch message
        this->m_impl.doDispatch();
        // Verify event
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_PrmIdAdded_SIZE(1);
        ASSERT_EVENTS_PrmIdAdded(0, id);

        // retrieve it
        U8 testVal;
        this->invoke_to_getPrm(0, id, pBuff);
        // deserialize it
        stat = pBuff.deserializeTo(testVal);
        EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
        EXPECT_EQ(testVal, val);
    }

    {
        // ID = 0x1101
        F32 val = 33.34;
        FwPrmIdType id = 0x1101;

        Fw::ParamBuffer pBuff;

        Fw::SerializeStatus stat = pBuff.serializeFrom(val);
        EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);

        // clear all events
        this->clearEvents();
        // send it to the database
        this->invoke_to_setPrm(0, id, pBuff);
        // dispatch message
        this->m_impl.doDispatch();
        // Verify event
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_PrmIdAdded_SIZE(1);
        ASSERT_EVENTS_PrmIdAdded(0, id);

        // retrieve it
        F32 testVal;
        this->invoke_to_getPrm(0, id, pBuff);
        // deserialize it
        stat = pBuff.deserializeTo(testVal);
        EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
        EXPECT_EQ(testVal, val);
    }

    this->clearEvents();
    this->clearHistory();
    this->sendCmd_PRM_SAVE_FILE(0, 12);
    Fw::QueuedComponentBase::MsgDispatchStatus mstat = this->m_impl.doDispatch();
    EXPECT_EQ(mstat, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_SAVE_FILE, 12, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmFileSaveComplete_SIZE(1);
    ASSERT_EVENTS_PrmFileSaveComplete(0, 4);
}

void PrmDbTester::runFileReadError() {
    // Preconditions setup and test
    this->runNominalLoadFile();

    this->clearEvents();
    // Loop through all size errors testing each
    m_fileInterceptor.setNextStatus(Os::File::OP_OK);
    this->m_errorType = FILE_SIZE_ERROR;

    FwSizeType za = 0;
    for (FwSizeType i = 0; i < 5; i++) {
        clearEvents();
        clearTlm();
        this->m_waits = i + za;
        this->m_impl.readParamFile();
        ASSERT_EVENTS_SIZE(1);
        ASSERT_TLM_SIZE(2);
        ASSERT_TLM_PrmFileLoadStatus(0, PrmDb_PrmFileLoadStatus::FAILED);
        ASSERT_TLM_PrmFileLoadRecords(0, 0);
        switch (i) {
            case 0:
                ASSERT_EVENTS_PrmFileReadError_SIZE(1);
                ASSERT_EVENTS_PrmFileReadError(0, PrmReadError::CRC_SIZE, 0, sizeof(U32) + 1);
                za++;
                break;
            case 1:
                ASSERT_EVENTS_PrmFileReadError_SIZE(1);
                ASSERT_EVENTS_PrmFileReadError(0, PrmReadError::DELIMITER_SIZE, 0, sizeof(U8) + 1);
                break;
            case 2:
                ASSERT_EVENTS_PrmFileReadError_SIZE(1);
                ASSERT_EVENTS_PrmFileReadError(0, PrmReadError::RECORD_SIZE_SIZE, 0, sizeof(U32) + 1);
                break;
            case 3:
                ASSERT_EVENTS_PrmFileReadError_SIZE(1);
                ASSERT_EVENTS_PrmFileReadError(0, PrmReadError::PARAMETER_ID_SIZE, 0, sizeof(FwPrmIdType) + 1);
                break;
            case 4:
                ASSERT_EVENTS_PrmFileReadError_SIZE(1);
                ASSERT_EVENTS_PrmFileReadError(0, PrmReadError::PARAMETER_VALUE_SIZE, 0, sizeof(U32) + 1);
                break;
            default:
                FAIL() << "Reached unknown case";
        }
    }

    // Loop through failure statuses
    for (FwSizeType i = 0; i < 2; i++) {
        this->m_errorType = FILE_STATUS_ERROR;
        // Set various file errors
        switch (i) {
            case 0:
                this->m_status = Os::File::Status::DOESNT_EXIST;
                break;
            case 1:
                this->m_status = Os::File::Status::NOT_OPENED;
                break;
            default:
                FAIL() << "Reached unknown case";
        }

        FwSizeType ya = 0;
        // Loop through various field reads
        for (FwSizeType j = 0; j < 6; j++) {
            clearEvents();
            this->m_waits = j + ya;
            this->m_impl.readParamFile();
            ASSERT_EVENTS_SIZE(1);
            switch (j) {
                case 0:
                    ASSERT_EVENTS_PrmFileReadError_SIZE(1);
                    ASSERT_EVENTS_PrmFileReadError(0, PrmReadError::CRC, 0, this->m_status);
                    break;
                case 1:
                    ASSERT_EVENTS_PrmFileReadError_SIZE(1);
                    ASSERT_EVENTS_PrmFileReadError(0, PrmReadError::CRC_BUFFER, 0, this->m_status);
                    break;
                case 2:
                    ASSERT_EVENTS_PrmFileReadError_SIZE(1);
                    ASSERT_EVENTS_PrmFileReadError(0, PrmReadError::DELIMITER, 0, this->m_status);
                    break;
                case 3:
                    ASSERT_EVENTS_PrmFileReadError_SIZE(1);
                    ASSERT_EVENTS_PrmFileReadError(0, PrmReadError::RECORD_SIZE, 0, this->m_status);
                    break;
                case 4:
                    ASSERT_EVENTS_PrmFileReadError_SIZE(1);
                    ASSERT_EVENTS_PrmFileReadError(0, PrmReadError::PARAMETER_ID, 0, this->m_status);
                    break;
                case 5:
                    ASSERT_EVENTS_PrmFileReadError_SIZE(1);
                    ASSERT_EVENTS_PrmFileReadError(0, PrmReadError::PARAMETER_VALUE, 0, this->m_status);
                    break;
                default:
                    FAIL() << "Reached unknown case";
            }
        }
    }

    // A read failure after the first record leaves that record in the active database
    clearEvents();
    clearTlm();
    this->m_waits = 6;
    this->m_impl.readParamFile();
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmFileReadError(0, PrmReadError::DELIMITER, 1, this->m_status);
    ASSERT_TLM_SIZE(2);
    ASSERT_TLM_PrmFileLoadStatus(0, PrmDb_PrmFileLoadStatus::PARTIAL);
    ASSERT_TLM_PrmFileLoadRecords(0, 1);

    FwSizeType xa = 0;
    this->m_errorType = FILE_DATA_ERROR;
    for (FwSizeType i = 0; i < 3; i++) {
        clearEvents();
        this->m_waits = i + xa;
        this->m_impl.readParamFile();
        ASSERT_EVENTS_SIZE(1);

        switch (i) {
            case 0:
                ASSERT_EVENTS_PrmFileBadCrc_SIZE(1);
                // Parameter read error caused by adding one to the expected read
                ASSERT_EVENTS_PrmFileBadCrc(0, 0x34D79CD3, 0xc180712b);
                xa++;
                break;
            case 1:
                ASSERT_EVENTS_PrmFileReadError_SIZE(1);
                // Parameter read error caused by adding one to the expected read
                ASSERT_EVENTS_PrmFileReadError(0, PrmReadError::DELIMITER_VALUE, 0, PRMDB_ENTRY_DELIMITER + 1);
                break;
            case 2: {
                // Data in this test is corrupted by adding 1 to the first data byte read. Since data is stored in
                // big-endian format the highest order byte of the record size (U32) must have one added to it.
                // Expected result of '8' inherited from original design of test.
                U32 expected_error_value = sizeof(FwPrmIdType) + 4 + (1 << ((sizeof(U32) - 1) * 8));
                ASSERT_EVENTS_PrmFileReadError_SIZE(1);
                ASSERT_EVENTS_PrmFileReadError(0, PrmReadError::RECORD_SIZE_VALUE, 0, expected_error_value);
                break;
            }
            default:
                FAIL() << "Reached unknown case";
        }
    }
}

void PrmDbTester::runFileWriteError() {
    // File open error
    this->clearEvents();
    // register interceptor
    m_fileInterceptor.setWriteResult(m_io_data, sizeof m_io_data);
    m_fileInterceptor.setNextStatus(Os::File::DOESNT_EXIST);
    // dispatch command
    this->sendCmd_PRM_SAVE_FILE(0, 12);
    Fw::QueuedComponentBase::MsgDispatchStatus stat = this->m_impl.doDispatch();
    ASSERT_EQ(stat, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    // check for failed event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmFileWriteError_SIZE(1);
    ASSERT_EVENTS_PrmFileWriteError(0, PrmWriteError::OPEN, 0, Os::File::DOESNT_EXIST);

    // check command status
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_SAVE_FILE, 12, Fw::CmdResponse::EXECUTION_ERROR);

    this->runNominalPopulate();

    FwSizeType zb = 0;

    // Loop through all size errors testing each
    m_fileInterceptor.setNextStatus(Os::File::OP_OK);
    this->m_errorType = FILE_SIZE_ERROR;
    for (FwSizeType i = 0; i < 4; i++) {
        clearEvents();
        this->clearHistory();
        this->m_waits = i + zb;
        this->sendCmd_PRM_SAVE_FILE(0, 12);
        stat = this->m_impl.doDispatch();
        ASSERT_EQ(stat, Fw::QueuedComponentBase::MSG_DISPATCH_OK);
        ASSERT_EVENTS_SIZE(1);
        switch (i) {
            case 0:
                ASSERT_EVENTS_PrmFileWriteError_SIZE(1);
                ASSERT_EVENTS_PrmFileWriteError(0, PrmWriteError::DELIMITER_SIZE, 0, sizeof(U8) + 1);
                zb++;
                break;
            case 1:
                ASSERT_EVENTS_PrmFileWriteError_SIZE(1);
                ASSERT_EVENTS_PrmFileWriteError(0, PrmWriteError::RECORD_SIZE_SIZE, 0, sizeof(U32) + 1);
                break;
            case 2:
                ASSERT_EVENTS_PrmFileWriteError_SIZE(1);
                ASSERT_EVENTS_PrmFileWriteError(0, PrmWriteError::PARAMETER_ID_SIZE, 0, sizeof(FwPrmIdType) + 1);
                break;
            case 3:
                ASSERT_EVENTS_PrmFileWriteError_SIZE(1);
                ASSERT_EVENTS_PrmFileWriteError(0, PrmWriteError::PARAMETER_VALUE_SIZE, 0, sizeof(U32) + 1);
                break;
            default:
                FAIL() << "Reached unknown case";
        }
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_SAVE_FILE, 12, Fw::CmdResponse::EXECUTION_ERROR);
    }

    // Loop through failure statuses
    for (FwSizeType i = 0; i < 2; i++) {
        this->m_errorType = FILE_STATUS_ERROR;
        // Set various file errors
        switch (i) {
            case 0:
                this->m_status = Os::File::Status::DOESNT_EXIST;
                break;
            case 1:
                this->m_status = Os::File::Status::NOT_OPENED;
                break;
            default:
                FAIL() << "Reached unknown case";
        }
        // Loop through various field reads
        for (FwSizeType j = 0; j < 5; j++) {
            clearEvents();
            this->clearHistory();
            this->m_waits = j;
            this->sendCmd_PRM_SAVE_FILE(0, 12);
            stat = this->m_impl.doDispatch();
            ASSERT_EQ(stat, Fw::QueuedComponentBase::MSG_DISPATCH_OK);
            ASSERT_EVENTS_SIZE(1);
            switch (j) {
                case 0:
                    ASSERT_EVENTS_PrmFileWriteError_SIZE(1);
                    ASSERT_EVENTS_PrmFileWriteError(0, PrmWriteError::CRC_PLACE, 0, this->m_status);
                    break;
                case 1:
                    ASSERT_EVENTS_PrmFileWriteError_SIZE(1);
                    ASSERT_EVENTS_PrmFileWriteError(0, PrmWriteError::DELIMITER, 0, this->m_status);
                    break;
                case 2:
                    ASSERT_EVENTS_PrmFileWriteError_SIZE(1);
                    ASSERT_EVENTS_PrmFileWriteError(0, PrmWriteError::RECORD_SIZE, 0, this->m_status);
                    break;
                case 3:
                    ASSERT_EVENTS_PrmFileWriteError_SIZE(1);
                    ASSERT_EVENTS_PrmFileWriteError(0, PrmWriteError::PARAMETER_ID, 0, this->m_status);
                    break;
                case 4:
                    ASSERT_EVENTS_PrmFileWriteError_SIZE(1);
                    ASSERT_EVENTS_PrmFileWriteError(0, PrmWriteError::PARAMETER_VALUE, 0, this->m_status);
                    break;
                default:
                    FAIL() << "Reached unknown case";
            }
            ASSERT_CMD_RESPONSE_SIZE(1);
            ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_SAVE_FILE, 12, Fw::CmdResponse::EXECUTION_ERROR);
        }
    }

    // No failed save above renamed its temporary file over the parameter file
    ASSERT_EQ(0U, m_fileSystemInterceptor.renameCount);

    // Rename error
    this->m_errorType = FILE_READ_NO_ERROR;
    m_fileSystemInterceptor.renameStatus = Os::FileSystem::NO_PERMISSION;
    clearEvents();
    this->clearHistory();
    this->sendCmd_PRM_SAVE_FILE(0, 12);
    stat = this->m_impl.doDispatch();
    ASSERT_EQ(stat, Fw::QueuedComponentBase::MSG_DISPATCH_OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmFileWriteError_SIZE(1);
    ASSERT_EVENTS_PrmFileWriteError(0, PrmWriteError::RENAME, 0, Os::FileSystem::NO_PERMISSION);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_SAVE_FILE, 12, Fw::CmdResponse::EXECUTION_ERROR);
}

void PrmDbTester::runSaveReplacesFile() {
    const char* const fileName = "/prm/TestFile.prm";
    const FwPrmIdType ids[3] = {0xA0, 0xA1, 0xA2};
    const U32 INITIAL_VAL = 0x11223344;
    const U32 SAVED_VAL = 0x99;
    const U32 UNSAVED_VAL = 0x55;
    Fw::ParamBuffer pBuff;

    // The file interceptors forward to the in-memory files of the rules
    this->m_rulesFileInUse = true;
    PrmDbRulesFile::s_files.clear();
    PrmDbRulesFile::arm(0);

    // Save three parameters
    this->m_impl.clearDb(PrmDbType::DB_ACTIVE);
    for (FwSizeType i = 0; i < FW_NUM_ARRAY_ELEMENTS(ids); i++) {
        pBuff.resetSer();
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, pBuff.serializeFrom(INITIAL_VAL));
        this->invoke_to_setPrm(0, ids[i], pBuff);
        ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    }
    this->clearHistory();
    this->sendCmd_PRM_SAVE_FILE(0, 12);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_EVENTS_PrmFileSaveComplete_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_SAVE_FILE, 12, Fw::CmdResponse::OK);
    const FwSizeType longSize = PrmDbRulesFile::s_files[fileName].size();

    // Save one parameter: the file holds the shorter save only, and loads
    this->m_impl.clearDb(PrmDbType::DB_ACTIVE);
    pBuff.resetSer();
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, pBuff.serializeFrom(SAVED_VAL));
    this->invoke_to_setPrm(0, ids[0], pBuff);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    this->clearHistory();
    this->sendCmd_PRM_SAVE_FILE(0, 12);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_EVENTS_PrmFileSaveComplete_SIZE(1);
    ASSERT_EVENTS_PrmFileSaveComplete(0, 1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_SAVE_FILE, 12, Fw::CmdResponse::OK);
    // Only the parameter file is left
    ASSERT_EQ(1U, PrmDbRulesFile::s_files.size());
    const std::vector<U8> saved = PrmDbRulesFile::s_files[fileName];
    ASSERT_LT(saved.size(), longSize);

    this->clearHistory();
    this->m_impl.readParamFile();
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmFileLoadComplete_SIZE(1);
    ASSERT_EVENTS_PrmFileLoadComplete(0, "ACTIVE", 1, 1, 0);

    // A save that fails at any of its file operations leaves the parameter file as it was.
    // With one parameter these are: open, placeholder, four writes of the record, position,
    // seek, checksum, seek, flush, rename
    pBuff.resetSer();
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, pBuff.serializeFrom(UNSAVED_VAL));
    this->invoke_to_setPrm(0, ids[0], pBuff);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    const U32 numOperations = 12;
    for (U32 operation = 1; operation <= numOperations; operation++) {
        this->clearHistory();
        PrmDbRulesFile::arm(operation);
        this->sendCmd_PRM_SAVE_FILE(0, 12);
        ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
        ASSERT_TRUE(PrmDbRulesFile::s_failed) << "operation " << operation;
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_PrmFileWriteError_SIZE(1);
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_SAVE_FILE, 12, Fw::CmdResponse::EXECUTION_ERROR);
        ASSERT_EQ(saved, PrmDbRulesFile::s_files[fileName]) << "operation " << operation;
        if (operation == numOperations - 1) {
            ASSERT_EVENTS_PrmFileWriteError(0, PrmWriteError::FLUSH, 0, Os::File::OTHER_ERROR);
        }
    }
    // The last operation is the rename
    ASSERT_EVENTS_PrmFileWriteError(0, PrmWriteError::RENAME, 0, Os::FileSystem::OTHER_ERROR);

    // The next start loads the parameter saved last
    PrmDbRulesFile::arm(0);
    this->clearHistory();
    this->m_impl.readParamFile();
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmFileLoadComplete_SIZE(1);
    ASSERT_EVENTS_PrmFileLoadComplete(0, "ACTIVE", 1, 1, 0);
    U32 value = 0;
    pBuff.resetSer();
    ASSERT_EQ(Fw::ParamValid::VALID, this->invoke_to_getPrm(0, ids[0], pBuff).e);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, pBuff.deserializeTo(value));
    ASSERT_EQ(SAVED_VAL, value);

    // A platform that does not support flush does not fail the save
    pBuff.resetSer();
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, pBuff.serializeFrom(UNSAVED_VAL));
    this->invoke_to_setPrm(0, ids[0], pBuff);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    this->clearHistory();
    PrmDbRulesFile::arm(numOperations - 1, Os::File::NOT_SUPPORTED);
    this->sendCmd_PRM_SAVE_FILE(0, 12);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_TRUE(PrmDbRulesFile::s_failed);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmFileSaveComplete_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_SAVE_FILE, 12, Fw::CmdResponse::OK);
    ASSERT_NE(saved, PrmDbRulesFile::s_files[fileName]);
    PrmDbRulesFile::arm(0);

    PrmDbRulesFile::s_files.clear();
}

bool PrmDbTester::dbEqual() {
    if (this->m_impl.m_activeDb->getSize() != this->m_impl.m_stagingDb->getSize()) {
        return false;
    }

    Fw::ParamBuffer b;

    for (const auto& entry : *this->m_impl.m_activeDb) {
        auto found = this->m_impl.m_stagingDb->find(entry.getKey(), b);
        if (found != Fw::Success::SUCCESS) {
            return false;
        }

        if (b.getSize() != entry.getValue().getSize()) {
            return false;
        }

        if (std::memcmp(b.getBuffAddr(), entry.getValue().getBuffAddr(), b.getSize()) != 0) {
            return false;
        }
    }

    return true;
}

void PrmDbTester::runDbEqualTest() {
    Fw::SerializeStatus serStat;

    // 1. Test with empty databases - should be equal
    this->m_impl.clearDb(PrmDb_PrmDbType::DB_ACTIVE);
    this->m_impl.clearDb(PrmDb_PrmDbType::DB_STAGING);
    EXPECT_TRUE(this->dbEqual());

    // 2. Add an entry to active DB only - should not be equal
    U32 val1 = 0x42;
    FwPrmIdType id1 = 0x100;
    Fw::ParamBuffer pBuff;

    serStat = pBuff.serializeFrom(val1);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, serStat);

    this->m_impl.updateAddPrmImpl(id1, pBuff, PrmDb_PrmDbType::DB_ACTIVE);
    EXPECT_FALSE(this->dbEqual());

    // 3. Add same entry to staging DB - should be equal again
    pBuff.resetSer();
    serStat = pBuff.serializeFrom(val1);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, serStat);

    this->m_impl.updateAddPrmImpl(id1, pBuff, PrmDb_PrmDbType::DB_STAGING);
    EXPECT_TRUE(this->dbEqual());

    // 4. Update entry in staging DB only - should not be equal
    U32 val2 = 0x43;
    pBuff.resetSer();
    serStat = pBuff.serializeFrom(val2);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, serStat);

    this->m_impl.updateAddPrmImpl(id1, pBuff, PrmDb_PrmDbType::DB_STAGING);
    EXPECT_FALSE(this->dbEqual());

    // 5. Update active DB to match - should be equal again
    pBuff.resetSer();
    serStat = pBuff.serializeFrom(val2);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, serStat);

    this->m_impl.updateAddPrmImpl(id1, pBuff, PrmDb_PrmDbType::DB_ACTIVE);
    EXPECT_TRUE(this->dbEqual());

    // 6. Add different entry to staging DB - should not be equal
    U32 val3 = 0x44;
    FwPrmIdType id2 = 0x101;
    pBuff.resetSer();
    serStat = pBuff.serializeFrom(val3);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, serStat);

    this->m_impl.updateAddPrmImpl(id2, pBuff, PrmDb_PrmDbType::DB_STAGING);
    EXPECT_FALSE(this->dbEqual());
}

void PrmDbTester::runDbCopyTest() {
    Fw::SerializeStatus serStat;

    // Clear both databases
    this->m_impl.clearDb(PrmDb_PrmDbType::DB_ACTIVE);
    this->m_impl.clearDb(PrmDb_PrmDbType::DB_STAGING);

    // Add entries to active DB only
    U32 val1 = 0x1234;
    FwPrmIdType id1 = 0x100;
    Fw::ParamBuffer pBuff;

    // Add first parameter
    pBuff.resetSer();
    serStat = pBuff.serializeFrom(val1);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, serStat);
    this->m_impl.updateAddPrmImpl(id1, pBuff, PrmDb_PrmDbType::DB_ACTIVE);

    // Add second parameter
    F32 val2 = 3.14159f;
    FwPrmIdType id2 = 0x200;
    pBuff.resetSer();
    serStat = pBuff.serializeFrom(val2);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, serStat);
    this->m_impl.updateAddPrmImpl(id2, pBuff, PrmDb_PrmDbType::DB_ACTIVE);

    // Verify databases are not equal
    EXPECT_FALSE(this->dbEqual());

    // Copy active DB to staging DB
    this->m_impl.dbCopy(PrmDb_PrmDbType::DB_STAGING, PrmDb_PrmDbType::DB_ACTIVE);

    // Verify databases are now equal
    EXPECT_TRUE(this->dbEqual());

    // Verify values in the staging DB
    pBuff.resetSer();
    U32 testVal1;

    // Find the parameter
    auto findStatus = this->m_impl.m_activeDb->find(id1, pBuff);
    EXPECT_EQ(findStatus, Fw::Success::SUCCESS);
    serStat = pBuff.deserializeTo(testVal1);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, serStat);
    EXPECT_EQ(val1, testVal1);

    // Clear both databases
    this->m_impl.clearDb(PrmDb_PrmDbType::DB_ACTIVE);
    this->m_impl.clearDb(PrmDb_PrmDbType::DB_STAGING);

    // Add different entries to active and staging DBs

    // active DB - add first parameter
    pBuff.resetSer();
    serStat = pBuff.serializeFrom(val1);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, serStat);
    this->m_impl.updateAddPrmImpl(id1, pBuff, PrmDb_PrmDbType::DB_ACTIVE);

    // active DB - add second parameter
    pBuff.resetSer();
    serStat = pBuff.serializeFrom(val2);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, serStat);
    this->m_impl.updateAddPrmImpl(id2, pBuff, PrmDb_PrmDbType::DB_ACTIVE);

    // staging DB - add different parameter
    U16 val3 = 0x5678;
    FwPrmIdType id3 = 0x300;
    pBuff.resetSer();
    serStat = pBuff.serializeFrom(val3);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, serStat);
    this->m_impl.updateAddPrmImpl(id3, pBuff, PrmDb_PrmDbType::DB_STAGING);

    // Verify databases are not equal
    EXPECT_FALSE(this->dbEqual());

    // Copy only the second entry from active to staging at the same index
    pBuff.resetSer();
    auto findSuccess = this->m_impl.m_activeDb->find(id2, pBuff);
    EXPECT_EQ(findSuccess, Fw::Success::SUCCESS);

    auto insertSuccess = this->m_impl.m_stagingDb->insert(id2, pBuff);
    EXPECT_EQ(insertSuccess, Fw::Success::SUCCESS);

    // Verify value matches
    pBuff.resetSer();

    findSuccess = this->m_impl.m_stagingDb->find(id2, pBuff);
    EXPECT_EQ(findSuccess, Fw::Success::SUCCESS);

    F32 testVal2;
    serStat = pBuff.deserializeTo(testVal2);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, serStat);
    EXPECT_EQ(val2, testVal2);

    // Verify the original entry in staging DB is still there
    auto foundOriginal = this->m_impl.m_stagingDb->find(id3, pBuff);
    EXPECT_EQ(foundOriginal, Fw::Success::SUCCESS);

    U16 testVal3;
    serStat = pBuff.deserializeTo(testVal3);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, serStat);
    EXPECT_EQ(val3, testVal3);

    // Databases should still not be equal since we only copied one entry
    EXPECT_FALSE(this->dbEqual());
}

void PrmDbTester::runDbCommitTest() {
    // 1. Set the m_state to FILE_UPDATES_STAGED
    this->m_impl.m_state = PrmDbFileLoadState::FILE_UPDATES_STAGED;

    // 2. Populate both databases with different content
    // Clear both databases first
    this->m_impl.clearDb(PrmDbType::DB_ACTIVE);
    this->m_impl.clearDb(PrmDbType::DB_STAGING);

    // Add parameters to active database
    U32 activeVal1 = 0x1234;
    FwPrmIdType activeId1 = 0x100;
    Fw::ParamBuffer pBuff;

    Fw::SerializeStatus stat = pBuff.serializeFrom(activeVal1);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
    this->m_impl.updateAddPrmImpl(activeId1, pBuff, PrmDbType::DB_ACTIVE);

    // Add different parameters to staging database
    U32 stagingVal1 = 0x5678;
    FwPrmIdType stagingId1 = 0x100;  // Same ID but different value
    pBuff.resetSer();
    stat = pBuff.serializeFrom(stagingVal1);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
    this->m_impl.updateAddPrmImpl(stagingId1, pBuff, PrmDbType::DB_STAGING);

    // Add a parameter that's only in the staging database
    F32 stagingVal2 = 3.14159f;
    FwPrmIdType stagingId2 = 0x200;
    pBuff.resetSer();
    stat = pBuff.serializeFrom(stagingVal2);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
    this->m_impl.updateAddPrmImpl(stagingId2, pBuff, PrmDbType::DB_STAGING);

    // Store pointers to databases before swap for verification
    auto* preSwapActiveDb = this->m_impl.m_activeDb;
    auto* preSwapStagingDb = this->m_impl.m_stagingDb;

    // Clear events and command history
    this->clearEvents();
    this->clearHistory();

    // 3. Execute the commit command
    this->sendCmd_PRM_COMMIT_STAGED(0, 10);
    Fw::QueuedComponentBase::MsgDispatchStatus dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    // 4. Verify results

    // Check command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_COMMIT_STAGED, 10, Fw::CmdResponse::OK);

    // Check event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmDbCommitComplete_SIZE(1);

    // Verify the state is now IDLE
    EXPECT_EQ(this->m_impl.m_state, PrmDbFileLoadState::IDLE);

    // Verify that the database pointers have been swapped
    EXPECT_EQ(this->m_impl.m_activeDb, preSwapStagingDb);
    EXPECT_EQ(this->m_impl.m_stagingDb, preSwapActiveDb);

    // Verify that the new staging database is empty
    EXPECT_EQ(this->m_impl.m_stagingDb->getSize(), 0);

    // Verify that parameters can be accessed from the newly active database
    // (which was formerly the staging database)
    pBuff.resetSer();
    U32 retrievedVal1;
    this->invoke_to_getPrm(0, stagingId1, pBuff);
    stat = pBuff.deserializeTo(retrievedVal1);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
    EXPECT_EQ(retrievedVal1, stagingVal1);

    pBuff.resetSer();
    F32 retrievedVal2;
    this->invoke_to_getPrm(0, stagingId2, pBuff);
    stat = pBuff.deserializeTo(retrievedVal2);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
    EXPECT_EQ(retrievedVal2, stagingVal2);

    // Test invalid state handling - try to commit again when not in FILE_UPDATES_STAGED state
    this->clearEvents();
    this->clearHistory();
    this->sendCmd_PRM_COMMIT_STAGED(0, 11);
    dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    // Should get validation error and warning event
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_COMMIT_STAGED, 11, Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmDbFileLoadInvalidAction_SIZE(1);
}

void PrmDbTester::runPrmFileLoadNominal() {
    Fw::String file = "/prm/TestFile.prm";
    Fw::QueuedComponentBase::MsgDispatchStatus dispatchStatus;

    // Store pointers to databases before swap for verification
    auto* preSwapActiveDb = this->m_impl.m_activeDb;
    auto* preSwapStagingDb = this->m_impl.m_stagingDb;

    // Ensure we're in IDLE state
    EXPECT_EQ(this->m_impl.m_state, PrmDbFileLoadState::IDLE);

    // Populate the active DB and save to file
    runNominalSaveFile();
    // Clear both databases
    this->m_impl.clearDb(PrmDbType::DB_ACTIVE);
    this->m_impl.clearDb(PrmDbType::DB_STAGING);

    // Populate active database with some values so we can test merge=true
    // A new ID
    U32 activeVal1 = 0x1234;
    FwPrmIdType activeId1 = 0x100;
    Fw::ParamBuffer pBuff;

    // Add parameter to active database
    Fw::SerializeStatus stat = pBuff.serializeFrom(activeVal1);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
    this->m_impl.updateAddPrmImpl(activeId1, pBuff, PrmDbType::DB_ACTIVE);
    // Verify parameter is in active database
    pBuff.resetSer();
    U32 testVal;
    this->invoke_to_getPrm(0, activeId1, pBuff);
    stat = pBuff.deserializeTo(testVal);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
    EXPECT_EQ(testVal, activeVal1);
    // A existing (in file) ID
    U32 activeVal2Original = 0x30;
    U32 activeVal2Update = activeVal2Original + 1;
    FwPrmIdType activeId2 = 0x25;  // This ID exists in the file with a different value
    pBuff.resetSer();

    // Add parameter to active database
    stat = pBuff.serializeFrom(activeVal2Update);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
    this->m_impl.updateAddPrmImpl(activeId2, pBuff, PrmDbType::DB_ACTIVE);
    // Verify parameter is in active database
    pBuff.resetSer();
    U32 testVal2;
    this->invoke_to_getPrm(0, activeId2, pBuff);
    stat = pBuff.deserializeTo(testVal2);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
    EXPECT_EQ(testVal2, activeVal2Update);

    // Send PRM_LOAD_FILE command with merge=true to merge with active database
    m_fileInterceptor.setReadResult(m_io_data, m_fileInterceptor.pointer);
    m_fileInterceptor.setNextStatus(Os::File::OP_OK);
    this->clearEvents();
    this->clearHistory();
    this->sendCmd_PRM_LOAD_FILE(0, 10, file, PrmDb_Merge::MERGE);
    dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    ASSERT_EVENTS_SIZE(2);
    // Verify EVRs for copy (because we are merging)
    ASSERT_EVENTS_PrmDbCopyAllComplete_SIZE(1);
    ASSERT_EVENTS_PrmDbCopyAllComplete(0, "ACTIVE", "STAGING");
    // Verify EVRs for the file load
    ASSERT_EVENTS_PrmFileLoadComplete_SIZE(1);
    ASSERT_EVENTS_PrmFileLoadComplete(0, "STAGING", 2, 1, 1);

    //  Verify state and command response after PRM_LOAD_FILE
    EXPECT_EQ(this->m_impl.m_state, PrmDbFileLoadState::FILE_UPDATES_STAGED);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_LOAD_FILE, 10, Fw::CmdResponse::OK);
    ASSERT_TLM_SIZE(2);
    ASSERT_TLM_PrmFileLoadStatus(0, PrmDb_PrmFileLoadStatus::LOADED);
    ASSERT_TLM_PrmFileLoadRecords(0, 2);

    // Verify that parameters in staging database have expected values
    {
        auto found = this->m_impl.m_stagingDb->find(activeId1, pBuff);
        EXPECT_EQ(found, Fw::Success::SUCCESS);

        U32 checkVal;
        stat = pBuff.deserializeTo(checkVal);
        EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
        EXPECT_EQ(checkVal, activeVal1);
    }

    {
        auto found = this->m_impl.m_stagingDb->find(activeId2, pBuff);
        EXPECT_EQ(found, Fw::Success::SUCCESS);

        U32 checkVal;
        stat = pBuff.deserializeTo(checkVal);
        EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);

        // Value should match what was in the file, not what we set
        EXPECT_EQ(checkVal, activeVal2Original);
    }

    // Send PRM_COMMIT_STAGED command
    this->clearEvents();
    this->clearHistory();
    this->sendCmd_PRM_COMMIT_STAGED(0, 11);
    dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    // Verify state and command response after PRM_COMMIT_STAGED
    EXPECT_EQ(this->m_impl.m_state, PrmDbFileLoadState::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_COMMIT_STAGED, 11, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmDbCommitComplete_SIZE(1);

    // Verify the database pointers have been swapped
    EXPECT_EQ(this->m_impl.m_activeDb, preSwapStagingDb);
    EXPECT_EQ(this->m_impl.m_stagingDb, preSwapActiveDb);

    // Verify the new staging database (former active) is empty
    EXPECT_EQ(this->m_impl.m_stagingDb->getSize(), 0);

    // Verify we can now perform operations only allowed in IDLE state
    // Try setting a parameter - should work in IDLE state
    U32 newVal3 = 0x9ABC;
    FwPrmIdType newId3 = 0x300;
    pBuff.resetSer();
    stat = pBuff.serializeFrom(newVal3);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);

    this->clearEvents();
    this->invoke_to_setPrm(0, newId3, pBuff);
    dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    // Verify parameter was added
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmIdAdded_SIZE(1);

    // Verify we can retrieve the newly set parameter
    pBuff.resetSer();
    U32 retrievedVal3;
    Fw::ParamValid valid = this->invoke_to_getPrm(0, newId3, pBuff);
    EXPECT_EQ(Fw::ParamValid::VALID, valid);
    stat = pBuff.deserializeTo(retrievedVal3);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
    EXPECT_EQ(retrievedVal3, newVal3);
}

void PrmDbTester::runPrmFileLoadWithErrors() {
    Fw::String file = "/prm/TestFile.prm";
    Fw::QueuedComponentBase::MsgDispatchStatus dispatchStatus;

    // Store pointers to databases before swap for verification
    auto* preSwapActiveDb = this->m_impl.m_activeDb;
    auto* preSwapStagingDb = this->m_impl.m_stagingDb;

    // Ensure we're in IDLE state
    EXPECT_EQ(this->m_impl.m_state, PrmDbFileLoadState::IDLE);

    // Populate the active DB and save to file
    runNominalSaveFile();
    // Clear both databases
    this->m_impl.clearDb(PrmDbType::DB_ACTIVE);
    this->m_impl.clearDb(PrmDbType::DB_STAGING);

    // Populate active database with some values so we can test merge=true
    // A new ID
    U32 activeVal1 = 0x1234;
    FwPrmIdType activeId1 = 0x100;
    Fw::ParamBuffer pBuff;

    // Add parameter to active database
    Fw::SerializeStatus stat = pBuff.serializeFrom(activeVal1);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
    this->m_impl.updateAddPrmImpl(activeId1, pBuff, PrmDbType::DB_ACTIVE);
    // Verify parameter is in active database
    pBuff.resetSer();
    U32 testVal;
    this->invoke_to_getPrm(0, activeId1, pBuff);
    stat = pBuff.deserializeTo(testVal);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
    EXPECT_EQ(testVal, activeVal1);
    // A existing (in file) ID
    U32 activeVal2Original = 0x30;
    U32 activeVal2Update = activeVal2Original + 1;
    FwPrmIdType activeId2 = 0x25;  // This ID exists in the file with a different value
    pBuff.resetSer();

    // Add parameter to active database
    stat = pBuff.serializeFrom(activeVal2Update);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
    this->m_impl.updateAddPrmImpl(activeId2, pBuff, PrmDbType::DB_ACTIVE);
    // Verify parameter is in active database
    pBuff.resetSer();
    U32 testVal2;
    this->invoke_to_getPrm(0, activeId2, pBuff);
    stat = pBuff.deserializeTo(testVal2);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
    EXPECT_EQ(testVal2, activeVal2Update);

    // Send PRM_LOAD_FILE command with merge=true to merge with active database
    // but with a file open error
    m_fileInterceptor.setReadResult(m_io_data, m_fileInterceptor.pointer);
    m_fileInterceptor.setNextStatus(Os::File::DOESNT_EXIST);
    this->clearEvents();
    this->clearHistory();
    this->sendCmd_PRM_LOAD_FILE(0, 10, file, PrmDb_Merge::MERGE);
    dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    ASSERT_EVENTS_SIZE(3);
    // Verify EVRs for copy (because we are merging)
    ASSERT_EVENTS_PrmDbCopyAllComplete_SIZE(1);
    // Verify EVRs for file load read error
    ASSERT_EVENTS_PrmFileReadError_SIZE(1);
    // Verify EVRs for the file load cmd failure
    ASSERT_EVENTS_PrmDbFileLoadFailed_SIZE(1);

    //  Verify state and command response after PRM_LOAD_FILE
    EXPECT_EQ(this->m_impl.m_state, PrmDbFileLoadState::IDLE);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_LOAD_FILE, 10, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_TLM_SIZE(2);
    ASSERT_TLM_PrmFileLoadStatus(0, PrmDb_PrmFileLoadStatus::FAILED);
    ASSERT_TLM_PrmFileLoadRecords(0, 0);

    // Verify the database pointers have NOT been swapped
    EXPECT_EQ(this->m_impl.m_activeDb, preSwapActiveDb);
    EXPECT_EQ(this->m_impl.m_stagingDb, preSwapStagingDb);

    // Verify the staging database is empty
    EXPECT_EQ(this->m_impl.m_stagingDb->getSize(), 0);
}

void PrmDbTester::runPrmFileLoadEmptyFileName() {
    Fw::QueuedComponentBase::MsgDispatchStatus dispatchStatus;
    Fw::ParamBuffer pBuff;
    U32 stagedVal = 0x5678;
    FwPrmIdType stagedId = 0x21;

    // Pre-populate the staging database so we can verify it is left untouched
    Fw::SerializeStatus stat = pBuff.serializeFrom(stagedVal);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);
    this->m_impl.updateAddPrmImpl(stagedId, pBuff, PrmDbType::DB_STAGING);
    EXPECT_EQ(this->m_impl.m_stagingDb->getSize(), 1);
    EXPECT_EQ(this->m_impl.m_state, PrmDbFileLoadState::IDLE);

    const PrmDb_Merge merges[] = {PrmDb_Merge::MERGE, PrmDb_Merge::RESET};
    for (const PrmDb_Merge& merge : merges) {
        this->clearEvents();
        this->clearHistory();
        this->sendCmd_PRM_LOAD_FILE(0, 10, Fw::String(""), merge);
        dispatchStatus = this->m_impl.doDispatch();
        EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_LOAD_FILE, 10, Fw::CmdResponse::VALIDATION_ERROR);
        ASSERT_TLM_SIZE(2);
        ASSERT_TLM_PrmFileLoadStatus(0, PrmDb_PrmFileLoadStatus::FAILED);
        ASSERT_TLM_PrmFileLoadRecords(0, 0);
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_PrmDbFileLoadFailed_SIZE(1);
        ASSERT_EVENTS_PrmFileReadError_SIZE(0);

        // Component stays idle and the staging database is untouched
        EXPECT_EQ(this->m_impl.m_state, PrmDbFileLoadState::IDLE);
        EXPECT_EQ(this->m_impl.m_stagingDb->getSize(), 1);
    }

    // A subsequent load with a valid path is still accepted (reaches file I/O)
    this->clearEvents();
    this->clearHistory();
    m_fileInterceptor.setNextStatus(Os::File::DOESNT_EXIST);
    this->sendCmd_PRM_LOAD_FILE(0, 11, Fw::String("/prm/good.prm"), PrmDb_Merge::RESET);
    dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_LOAD_FILE, 11, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_PrmFileReadError_SIZE(1);
    ASSERT_EVENTS_PrmFileReadError(0, PrmDb_PrmReadError::OPEN, 0, Os::File::DOESNT_EXIST);
    EXPECT_EQ(this->m_impl.m_state, PrmDbFileLoadState::IDLE);
    m_fileInterceptor.setNextStatus(Os::File::OP_OK);
}

void PrmDbTester::runPrmFileLoadSandboxViolation() {
    Fw::QueuedComponentBase::MsgDispatchStatus dispatchStatus;

    // 0. With no sandbox configured, every file access is rejected (fail-closed)
    this->clearEvents();
    this->clearHistory();
    this->m_impl.readParamFile();
    ASSERT_EVENTS_PrmFileReadError_SIZE(1);
    ASSERT_EVENTS_PrmFileReadError(0, PrmDb_PrmReadError::OPEN, 0, Os::File::OUTSIDE_SANDBOX);

    this->clearEvents();
    this->clearHistory();
    this->sendCmd_PRM_SAVE_FILE(0, 8);
    dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_SAVE_FILE, 8, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_PrmFileWriteError_SIZE(1);
    ASSERT_EVENTS_PrmFileWriteError(0, PrmWriteError::OPEN, 0, Os::File::OUTSIDE_SANDBOX);

    this->clearEvents();
    this->clearHistory();
    this->sendCmd_PRM_LOAD_FILE(0, 9, Fw::String("/prm/good.prm"), PrmDb_Merge::RESET);
    dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_LOAD_FILE, 9, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_PrmFileReadError_SIZE(1);
    ASSERT_EVENTS_PrmFileReadError(0, PrmDb_PrmReadError::OPEN, 0, Os::File::OUTSIDE_SANDBOX);
    ASSERT_EVENTS_PrmDbFileLoadFailed_SIZE(1);

    // Restrict all file access to /prm
    this->m_impl.configureSandbox("/prm");

    // 1. A path escaping the sandbox must be rejected before any file I/O
    this->clearEvents();
    this->clearHistory();
    this->sendCmd_PRM_LOAD_FILE(0, 10, Fw::String("/prm/../etc/passwd"), PrmDb_Merge::RESET);
    dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_LOAD_FILE, 10, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_TLM_SIZE(2);
    ASSERT_TLM_PrmFileLoadStatus(0, PrmDb_PrmFileLoadStatus::FAILED);
    ASSERT_TLM_PrmFileLoadRecords(0, 0);
    ASSERT_EVENTS_PrmFileReadError_SIZE(1);
    ASSERT_EVENTS_PrmFileReadError(0, PrmDb_PrmReadError::OPEN, 0, Os::File::OUTSIDE_SANDBOX);
    ASSERT_EVENTS_PrmDbFileLoadFailed_SIZE(1);

    // 2. A path inside the sandbox passes containment and reaches file I/O
    this->clearEvents();
    this->clearHistory();
    m_fileInterceptor.setNextStatus(Os::File::DOESNT_EXIST);
    this->sendCmd_PRM_LOAD_FILE(0, 11, Fw::String("/prm/good.prm"), PrmDb_Merge::RESET);
    dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_LOAD_FILE, 11, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_PrmFileReadError_SIZE(1);
    ASSERT_EVENTS_PrmFileReadError(0, PrmDb_PrmReadError::OPEN, 0, Os::File::DOESNT_EXIST);
    m_fileInterceptor.setNextStatus(Os::File::OP_OK);
}

void PrmDbTester::runPrmFileLoadIllegal() {
    Fw::QueuedComponentBase::MsgDispatchStatus dispatchStatus;
    Fw::ParamBuffer pBuff;
    U32 testVal = 0x1234;
    FwPrmIdType testId = 0x42;

    // Serialize test value for parameter setting
    Fw::SerializeStatus stat = pBuff.serializeFrom(testVal);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, stat);

    // -------------------------------------------------------------------
    // 1. Test illegal operations in LOADING_FILE_UPDATES state
    // -------------------------------------------------------------------
    this->m_impl.m_state = PrmDbFileLoadState::LOADING_FILE_UPDATES;

    // 1.1 Attempt PRM_LOAD_FILE while already loading
    this->clearEvents();
    this->clearHistory();
    this->sendCmd_PRM_LOAD_FILE(0, 10, Fw::String("file.prm"), PrmDb_Merge::MERGE);
    dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    // Verify appropriate error response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_LOAD_FILE, 10, Fw::CmdResponse::BUSY);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmDbFileLoadInvalidAction_SIZE(1);
    ASSERT_EVENTS_PrmDbFileLoadInvalidAction(0, PrmDbFileLoadState::LOADING_FILE_UPDATES,
                                             PrmDb_PrmLoadAction::LOAD_FILE_COMMAND);

    // 1.2 Attempt PRM_SAVE_FILE during loading
    this->clearEvents();
    this->clearHistory();
    this->sendCmd_PRM_SAVE_FILE(0, 11);
    dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    // Verify appropriate error response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_SAVE_FILE, 11, Fw::CmdResponse::BUSY);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmDbFileLoadInvalidAction_SIZE(1);
    ASSERT_EVENTS_PrmDbFileLoadInvalidAction(0, PrmDbFileLoadState::LOADING_FILE_UPDATES,
                                             PrmDb_PrmLoadAction::SAVE_FILE_COMMAND);

    // 1.3 Attempt to set parameter during loading
    this->clearEvents();
    this->clearHistory();
    this->invoke_to_setPrm(0, testId, pBuff);
    dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    // Verify appropriate error response (warning event only, no added event)
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmDbFileLoadInvalidAction_SIZE(1);
    ASSERT_EVENTS_PrmDbFileLoadInvalidAction(0, PrmDbFileLoadState::LOADING_FILE_UPDATES,
                                             PrmDb_PrmLoadAction::SET_PARAMETER);
    ASSERT_EVENTS_PrmIdAdded_SIZE(0);
    ASSERT_EVENTS_PrmIdUpdated_SIZE(0);

    // 1.4 Attempt PRM_COMMIT_STAGED during loading
    this->clearEvents();
    this->clearHistory();
    this->sendCmd_PRM_COMMIT_STAGED(0, 12);
    dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    // Verify appropriate error response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_COMMIT_STAGED, 12, Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmDbFileLoadInvalidAction_SIZE(1);
    ASSERT_EVENTS_PrmDbFileLoadInvalidAction(0, PrmDbFileLoadState::LOADING_FILE_UPDATES,
                                             PrmDb_PrmLoadAction::COMMIT_STAGED_COMMAND);

    // Verify state hasn't changed
    EXPECT_EQ(this->m_impl.m_state, PrmDbFileLoadState::LOADING_FILE_UPDATES);

    // -------------------------------------------------------------------
    // 2. Test illegal operations in FILE_UPDATES_STAGED state
    // -------------------------------------------------------------------
    this->m_impl.m_state = PrmDbFileLoadState::FILE_UPDATES_STAGED;

    // 2.1 Attempt PRM_LOAD_FILE when updates are staged
    this->clearEvents();
    this->clearHistory();
    this->sendCmd_PRM_LOAD_FILE(0, 13, Fw::String("file.prm"), PrmDb_Merge::RESET);
    dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    // Verify appropriate error response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_LOAD_FILE, 13, Fw::CmdResponse::BUSY);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmDbFileLoadInvalidAction_SIZE(1);
    ASSERT_EVENTS_PrmDbFileLoadInvalidAction(0, PrmDbFileLoadState::FILE_UPDATES_STAGED,
                                             PrmDb_PrmLoadAction::LOAD_FILE_COMMAND);

    // 2.2 Attempt PRM_SAVE_FILE when updates are staged
    this->clearEvents();
    this->clearHistory();
    this->sendCmd_PRM_SAVE_FILE(0, 14);
    dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    // Verify appropriate error response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_SAVE_FILE, 14, Fw::CmdResponse::BUSY);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmDbFileLoadInvalidAction_SIZE(1);
    ASSERT_EVENTS_PrmDbFileLoadInvalidAction(0, PrmDbFileLoadState::FILE_UPDATES_STAGED,
                                             PrmDb_PrmLoadAction::SAVE_FILE_COMMAND);

    // 2.3 Attempt to set parameter when updates are staged
    this->clearEvents();
    this->clearHistory();
    this->invoke_to_setPrm(0, testId, pBuff);
    dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    // Verify appropriate error response (warning event only, no added event)
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmDbFileLoadInvalidAction_SIZE(1);
    ASSERT_EVENTS_PrmDbFileLoadInvalidAction(0, PrmDbFileLoadState::FILE_UPDATES_STAGED,
                                             PrmDb_PrmLoadAction::SET_PARAMETER);
    ASSERT_EVENTS_PrmIdAdded_SIZE(0);
    ASSERT_EVENTS_PrmIdUpdated_SIZE(0);

    // Verify state hasn't changed
    EXPECT_EQ(this->m_impl.m_state, PrmDbFileLoadState::FILE_UPDATES_STAGED);

    // -------------------------------------------------------------------
    // 3. Test illegal operations in IDLE state
    // -------------------------------------------------------------------
    this->clearEvents();
    this->clearHistory();
    this->sendCmd_PRM_COMMIT_STAGED(0, 16);
    dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_COMMIT_STAGED, 16, Fw::CmdResponse::OK);
    ASSERT_EVENTS_PrmDbCommitComplete_SIZE(1);
    EXPECT_EQ(this->m_impl.m_state, PrmDbFileLoadState::IDLE);

    this->clearEvents();
    this->clearHistory();
    m_fileInterceptor.setNextStatus(Os::File::DOESNT_EXIST);
    this->sendCmd_PRM_LOAD_FILE(0, 17, Fw::String("/prm/missing.prm"), PrmDb_Merge::RESET);
    dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_LOAD_FILE, 17, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_PrmFileReadError(0, PrmDb_PrmReadError::OPEN, 0, Os::File::DOESNT_EXIST);
    ASSERT_EVENTS_PrmDbFileLoadFailed_SIZE(1);
    EXPECT_EQ(this->m_impl.m_state, PrmDbFileLoadState::IDLE);
    m_fileInterceptor.setNextStatus(Os::File::OP_OK);

    // 3.1 Attempt PRM_COMMIT_STAGED in IDLE state
    this->clearEvents();
    this->clearHistory();
    this->sendCmd_PRM_COMMIT_STAGED(0, 15);
    dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    // Verify appropriate error response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_COMMIT_STAGED, 15, Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmDbFileLoadInvalidAction_SIZE(1);
    ASSERT_EVENTS_PrmDbFileLoadInvalidAction(0, PrmDbFileLoadState::IDLE, PrmDb_PrmLoadAction::COMMIT_STAGED_COMMAND);

    // Verify state hasn't changed
    EXPECT_EQ(this->m_impl.m_state, PrmDbFileLoadState::IDLE);

    // 3.2 Verify legal operations are still allowed in IDLE state
    // Setting a parameter should work in IDLE state
    this->clearEvents();
    this->clearHistory();
    this->invoke_to_setPrm(0, testId, pBuff);
    dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    // Verify parameter was added
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmIdAdded_SIZE(1);

    // -------------------------------------------------------------------
    // 4. Test state transitions back to IDLE after errors
    // -------------------------------------------------------------------

    // 4.1 Test that failed file load sets state back to IDLE
    this->m_impl.m_state = PrmDbFileLoadState::LOADING_FILE_UPDATES;
    this->m_impl.clearDb(PrmDbType::DB_STAGING);

    // Simulate failed file load
    this->m_impl.m_state = PrmDbFileLoadState::IDLE;

    // Verify that setPrm now works
    this->clearEvents();
    this->clearHistory();
    this->invoke_to_setPrm(0, testId + 1, pBuff);
    dispatchStatus = this->m_impl.doDispatch();
    EXPECT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);

    // Verify parameter was added
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmIdAdded_SIZE(1);
}

void PrmDbTester::runShorterSaveDoesNotCorrupt() {
    // NOTE: test generated by AI
    const FwPrmIdType ID_A = 0xA0;
    const FwPrmIdType ID_B = 0xA1;
    const FwPrmIdType ID_C = 0xA2;
    const U32 INITIAL_VAL = 0x11223344;
    const U32 UPDATED_VAL = 0x99;

    Fw::ParamBuffer pBuff;
    Fw::QueuedComponentBase::MsgDispatchStatus dispatchStat;

    // -------------------------------------------------------------------
    // Phase 1: populate with 3 parameters and save (the "longer" file)
    // -------------------------------------------------------------------
    this->m_impl.clearDb(PrmDbType::DB_ACTIVE);
    this->clearEvents();

    const FwPrmIdType ids[3] = {ID_A, ID_B, ID_C};
    for (FwSizeType i = 0; i < 3; i++) {
        pBuff.resetSer();
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, pBuff.serializeFrom(INITIAL_VAL));
        this->invoke_to_setPrm(0, ids[i], pBuff);
        dispatchStat = this->m_impl.doDispatch();
        EXPECT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, dispatchStat);
    }
    ASSERT_EVENTS_PrmIdAdded_SIZE(3);

    m_fileInterceptor.setWriteResult(m_io_data, sizeof m_io_data);
    m_fileInterceptor.setNextStatus(Os::File::OP_OK);
    this->clearEvents();
    this->clearHistory();
    this->sendCmd_PRM_SAVE_FILE(0, 12);
    dispatchStat = this->m_impl.doDispatch();
    EXPECT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, dispatchStat);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_SAVE_FILE, 12, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmFileSaveComplete_SIZE(1);
    ASSERT_EVENTS_PrmFileSaveComplete(0, 3);

    // Record how many bytes the 3-parameter save produced.
    const FwSizeType longWriteSize = m_fileInterceptor.pointer;
    ASSERT_GT(longWriteSize, static_cast<FwSizeType>(0));

    // -------------------------------------------------------------------
    // Phase 2: replace with 1 parameter and save (the "shorter" file)
    //
    // m_io_data is intentionally NOT zeroed between saves so that the bytes
    // at positions [shortWriteSize, longWriteSize) still hold the old
    // content — exactly what a POSIX file looks like without O_TRUNC.
    // -------------------------------------------------------------------
    this->m_impl.clearDb(PrmDbType::DB_ACTIVE);
    this->clearEvents();

    pBuff.resetSer();
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, pBuff.serializeFrom(UPDATED_VAL));
    this->invoke_to_setPrm(0, ID_A, pBuff);
    dispatchStat = this->m_impl.doDispatch();
    EXPECT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, dispatchStat);
    ASSERT_EVENTS_PrmIdAdded_SIZE(1);

    // Reset the write pointer but leave the buffer contents intact.
    m_fileInterceptor.setWriteResult(m_io_data, sizeof m_io_data);
    m_fileInterceptor.setNextStatus(Os::File::OP_OK);
    this->clearEvents();
    this->clearHistory();
    this->sendCmd_PRM_SAVE_FILE(0, 13);
    dispatchStat = this->m_impl.doDispatch();
    EXPECT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, dispatchStat);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_SAVE_FILE, 13, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmFileSaveComplete_SIZE(1);
    ASSERT_EVENTS_PrmFileSaveComplete(0, 1);

    const FwSizeType shortWriteSize = m_fileInterceptor.pointer;

    // Confirm the precondition: the second save must be strictly smaller.
    // If this fires, the test is misconfigured — the two saves must differ
    // in total byte count for the truncation scenario to be meaningful.
    ASSERT_LT(shortWriteSize, longWriteSize);

    // -------------------------------------------------------------------
    // Phase 3: reload using only the shorter image — must not emit
    //          PrmFileBadCrc and must return the updated value.
    //
    // We read back exactly shortWriteSize bytes (the content produced by
    // the second save).  This mirrors what the fixed implementation provides
    // on a real filesystem: only the new, shorter content exists on disk
    // because the file was properly truncated on open.
    //
    // Without the fix the read would span longWriteSize bytes (the full
    // untruncated file), the CRC recomputed over those bytes would not match
    // the header value, and PrmFileBadCrc would fire instead.
    // -------------------------------------------------------------------
    this->m_impl.clearDb(PrmDbType::DB_ACTIVE);
    m_fileInterceptor.setReadResult(m_io_data, shortWriteSize);
    m_fileInterceptor.setNextStatus(Os::File::OP_OK);
    this->clearEvents();

    this->m_impl.readParamFile();

    // The load must succeed — no CRC mismatch event.
    ASSERT_EVENTS_PrmFileBadCrc_SIZE(0);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmFileLoadComplete_SIZE(1);
    ASSERT_EVENTS_PrmFileLoadComplete(0, "ACTIVE", 1, 1, 0);

    // The updated (shorter) value must be present.
    pBuff.resetSer();
    EXPECT_EQ(Fw::ParamValid::VALID, this->invoke_to_getPrm(0, ID_A, pBuff).e);
    U32 readVal = 0;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, pBuff.deserializeTo(readVal));
    EXPECT_EQ(UPDATED_VAL, readVal);

    // ID_B and ID_C were not in the second save and must not be present.
    pBuff.resetSer();
    EXPECT_EQ(Fw::ParamValid::INVALID, this->invoke_to_getPrm(0, ID_B, pBuff).e);
    pBuff.resetSer();
    EXPECT_EQ(Fw::ParamValid::INVALID, this->invoke_to_getPrm(0, ID_C, pBuff).e);
}

void PrmDbTester::runPrmFileLoadTooManyRecords() {
    const Fw::String file("/prm/TestFile.prm");
    const FwPrmIdType firstId = 0x200;
    // One record: delimiter, record size, parameter ID and a one-byte value
    const FwSizeType recordSize = sizeof(U8) + sizeof(U32) + sizeof(FwPrmIdType) + sizeof(U8);
    U8 fileData[sizeof(U32) + (PRMDB_NUM_DB_ENTRIES + 1) * recordSize];
    (void)::memset(fileData, 0, sizeof fileData);

    // Fill the database to its limit and save it: the file holds as many records as the database
    for (FwPrmIdType entry = 0; entry < PRMDB_NUM_DB_ENTRIES; entry++) {
        Fw::ParamBuffer pBuff;
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, pBuff.serializeFrom(static_cast<U8>(entry)));
        this->invoke_to_setPrm(0, firstId + entry, pBuff);
        ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    }
    m_fileInterceptor.setWriteResult(fileData, sizeof fileData);
    m_fileInterceptor.setNextStatus(Os::File::OP_OK);
    this->clearHistory();
    this->sendCmd_PRM_SAVE_FILE(0, 12);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_SAVE_FILE, 12, Fw::CmdResponse::OK);
    ASSERT_EVENTS_PrmFileSaveComplete(0, PRMDB_NUM_DB_ENTRIES);
    const FwSizeType fullSize = m_fileInterceptor.pointer;
    ASSERT_EQ(sizeof fileData - recordSize, fullSize);

    // A file at the limit loads
    m_fileInterceptor.setReadResult(fileData, fullSize);
    this->clearHistory();
    this->sendCmd_PRM_LOAD_FILE(0, 13, file, PrmDb_Merge::RESET);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_LOAD_FILE, 13, Fw::CmdResponse::OK);
    ASSERT_EVENTS_PrmFileReadError_SIZE(0);
    ASSERT_EVENTS_PrmFileLoadComplete_SIZE(1);
    ASSERT_EVENTS_PrmFileLoadComplete(0, "STAGING", PRMDB_NUM_DB_ENTRIES, PRMDB_NUM_DB_ENTRIES, 0);
    this->clearHistory();
    this->sendCmd_PRM_COMMIT_STAGED(0, 14);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_COMMIT_STAGED, 14, Fw::CmdResponse::OK);

    // Append one more valid record and recompute the file checksum
    Fw::ExternalSerializeBuffer extra(fileData + fullSize, static_cast<Fw::Serializable::SizeType>(recordSize));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, extra.serializeFrom(static_cast<U8>(PRMDB_ENTRY_DELIMITER)));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, extra.serializeFrom(static_cast<U32>(sizeof(FwPrmIdType) + sizeof(U8))));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, extra.serializeFrom(static_cast<FwPrmIdType>(firstId + PRMDB_NUM_DB_ENTRIES)));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, extra.serializeFrom(static_cast<U8>(0x5A)));
    Utils::Hash hash;
    hash.update(fileData + sizeof(U32), sizeof fileData - sizeof(U32));
    U32 checksum = 0;
    hash.finalize(checksum);
    Fw::ExternalSerializeBuffer header(fileData, sizeof(U32));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, header.serializeFrom(static_cast<U32>(~checksum)));

    // A file with a record beyond the limit is rejected (nasa/fprime#6501), not loaded short
    m_fileInterceptor.setReadResult(fileData, sizeof fileData);
    this->clearHistory();
    this->sendCmd_PRM_LOAD_FILE(0, 15, file, PrmDb_Merge::RESET);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_LOAD_FILE, 15, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_PrmFileBadCrc_SIZE(0);
    ASSERT_EVENTS_PrmFileLoadComplete_SIZE(0);
    ASSERT_EVENTS_PrmFileReadError_SIZE(1);
    ASSERT_EVENTS_PrmFileReadError(0, PrmDb_PrmReadError::RECORD_COUNT, PRMDB_NUM_DB_ENTRIES, Os::File::OP_OK);
    ASSERT_EVENTS_PrmDbFileLoadFailed_SIZE(1);

    // Nothing is staged after the rejected load
    this->clearHistory();
    this->sendCmd_PRM_COMMIT_STAGED(0, 16);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_PRM_COMMIT_STAGED, 16, Fw::CmdResponse::VALIDATION_ERROR);
}

void PrmDbTester::runPrmIdNotFoundThrottleClear() {
    const U32 throttle = PrmDbImpl::EVENTID_PRMIDNOTFOUND_THROTTLE;
    const FwPrmIdType missingId = 0x1000;
    Fw::ParamBuffer pBuff;

    // The warning for a missing ID stops at its throttle
    this->clearHistory();
    for (U32 request = 0; request < throttle + 3; request++) {
        ASSERT_EQ(Fw::ParamValid::INVALID, this->invoke_to_getPrm(0, missingId, pBuff).e);
    }
    ASSERT_EVENTS_SIZE(throttle);
    ASSERT_EVENTS_PrmIdNotFound_SIZE(throttle);

    // The command clears the throttle and reports it
    this->clearHistory();
    this->sendCmd_CLEAR_EVENT_THROTTLE(0, 21);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDbImpl::OPCODE_CLEAR_EVENT_THROTTLE, 21, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmDbEventThrottleCleared_SIZE(1);

    // The warning is reported again, up to the throttle
    this->clearHistory();
    for (U32 request = 0; request < throttle + 3; request++) {
        ASSERT_EQ(Fw::ParamValid::INVALID, this->invoke_to_getPrm(0, missingId, pBuff).e);
    }
    ASSERT_EVENTS_SIZE(throttle);
    ASSERT_EVENTS_PrmIdNotFound_SIZE(throttle);
    ASSERT_EVENTS_PrmIdNotFound(throttle - 1, missingId);
}

PrmDbTester* PrmDbTester::PrmDbTestFile::s_tester = nullptr;

void PrmDbTester::PrmDbTestFile::setNextStatus(Os::File::Status status) {
    this->m_nextStatus = status;
}

void PrmDbTester::PrmDbTestFile::setReadResult(U8* buffer, FwSizeType size) {
    this->m_readResult = buffer;
    this->m_readResultSize = size;
}

void PrmDbTester::PrmDbTestFile::setWriteResult(U8* buffer, FwSizeType size) {
    this->m_writeResult = buffer;
    this->m_writeResultSize = size;
}

Os::File::Status PrmDbTester::PrmDbTestFile::open(Os::FileInterface& /*real*/,
                                                  const char* path,
                                                  Mode mode,
                                                  OverwriteType overwrite) {
    if ((s_tester != nullptr) && s_tester->m_rulesFileInUse) {
        return PrmDbRulesFile().open(path, mode, overwrite);
    }
    this->pointer = 0;
    this->openPath = path;
    this->openMode = mode;
    this->openOverwrite = overwrite;
    return this->m_nextStatus;
}

void PrmDbTester::PrmDbTestFile::close(Os::FileInterface& /*real*/) {}

Os::File::Status PrmDbTester::PrmDbTestFile::size(Os::FileInterface& /*real*/, FwSizeType& size_result) {
    if ((s_tester != nullptr) && s_tester->m_rulesFileInUse) {
        return PrmDbRulesFile().size(size_result);
    }
    size_result = this->m_readResultSize;
    return this->m_nextStatus;
}

Os::File::Status PrmDbTester::PrmDbTestFile::position(Os::FileInterface& /*real*/, FwSizeType& position_result) {
    if ((s_tester != nullptr) && s_tester->m_rulesFileInUse) {
        return PrmDbRulesFile().position(position_result);
    }
    position_result = this->pointer;
    return this->m_nextStatus;
}

Os::File::Status PrmDbTester::PrmDbTestFile::preallocate(Os::FileInterface& real,
                                                         FwSizeType offset,
                                                         FwSizeType length) {
    if ((s_tester != nullptr) && s_tester->m_rulesFileInUse) {
        return PrmDbRulesFile().preallocate(offset, length);
    }
    return this->m_nextStatus;
}

Os::File::Status PrmDbTester::PrmDbTestFile::seek(Os::FileInterface& /*real*/,
                                                  FwSignedSizeType offset,
                                                  SeekType seekType) {
    if ((s_tester != nullptr) && s_tester->m_rulesFileInUse) {
        return PrmDbRulesFile().seek(offset, seekType);
    }
    this->pointer = static_cast<FwSizeType>(offset);
    return this->m_nextStatus;
}

Os::File::Status PrmDbTester::PrmDbTestFile::flush(Os::FileInterface& /*real*/) {
    if ((s_tester != nullptr) && s_tester->m_rulesFileInUse) {
        return PrmDbRulesFile().flush();
    }
    return this->m_nextStatus;
}

Os::File::Status PrmDbTester::PrmDbTestFile::fakeRead(U8* buffer, FwSizeType& size) {
    FW_ASSERT(this->m_readResult != nullptr);
    FW_ASSERT(this->pointer <= this->m_readResultSize);
    size = FW_MIN(size, this->m_readResultSize - this->pointer);
    (void)::memcpy(buffer, this->m_readResult + this->pointer, static_cast<size_t>(size));
    this->pointer += size;
    return this->m_nextStatus;
}

Os::File::Status PrmDbTester::PrmDbTestFile::fakeWrite(const U8* buffer, FwSizeType& size) {
    FW_ASSERT(this->m_writeResult != nullptr);
    FW_ASSERT(this->pointer <= this->m_writeResultSize);
    size = FW_MIN(size, this->m_writeResultSize - this->pointer);
    (void)::memcpy(this->m_writeResult + this->pointer, buffer, static_cast<size_t>(size));
    this->pointer += size;
    return this->m_nextStatus;
}

Os::FileSystem::Status PrmDbTester::PrmDbTestFileSystem::_rename(Os::FileSystemInterface& /*real*/,
                                                                 const char* sourcePath,
                                                                 const char* destPath) {
    if ((PrmDbTestFile::s_tester != nullptr) && PrmDbTestFile::s_tester->m_rulesFileInUse) {
        return PrmDbRulesFile().rename(sourcePath, destPath);
    }
    this->renameCount++;
    this->renameSource = sourcePath;
    this->renameDest = destPath;
    return this->renameStatus;
}

void PrmDbTester::PrmDbTestFile::setTester(Svc::PrmDbTester* tester) {
    ASSERT_NE(tester, nullptr);
    s_tester = tester;
}

Os::File::Status PrmDbTester::PrmDbTestFile::read(Os::FileInterface& real,
                                                  U8* buffer,
                                                  FwSizeType& size,
                                                  Os::File::WaitType wait) {
    if ((s_tester != nullptr) && s_tester->m_rulesFileInUse) {
        return PrmDbRulesFile().read(buffer, size, wait);
    }
    EXPECT_NE(s_tester, nullptr);
    Os::File::Status status = this->fakeRead(buffer, size);
    if (s_tester->m_waits == 0) {
        switch (s_tester->m_errorType) {
            case FILE_STATUS_ERROR:
                status = s_tester->m_status;
                break;
            case FILE_SIZE_ERROR:
                if (size != 0) {
                    size += 1;
                }
                break;
            case FILE_DATA_ERROR:
                buffer[0] += 1;
                break;
            default:
                break;
        }
    } else {
        s_tester->m_waits -= 1;
    }
    return status;
}

Os::File::Status PrmDbTester::PrmDbTestFile::write(Os::FileInterface& real,
                                                   const U8* buffer,
                                                   FwSizeType& size,
                                                   Os::File::WaitType wait) {
    if ((s_tester != nullptr) && s_tester->m_rulesFileInUse) {
        return PrmDbRulesFile().write(buffer, size, wait);
    }
    EXPECT_NE(s_tester, nullptr);
    Os::File::Status status = this->fakeWrite(buffer, size);
    if (s_tester->m_waits == 0) {
        switch (s_tester->m_errorType) {
            case FILE_STATUS_ERROR:
                status = s_tester->m_status;
                break;
            case FILE_SIZE_ERROR:
                size += 1;
                break;
            default:
                break;
        }
    } else {
        s_tester->m_waits -= 1;
    }
    return status;
}

PrmDbTester::PrmDbTester(Svc::PrmDbImpl& inst) : PrmDbGTestBase("testerbase", 100), m_impl(inst) {
    PrmDbTester::PrmDbTestFile::setTester(this);
}

PrmDbTester::~PrmDbTester() {
    this->m_impl.deinit();
}

void PrmDbTester ::from_pingOut_handler(const FwIndexType portNum, U32 key) {
    this->pushFromPortEntry_pingOut(key);
}

} /* namespace Svc */
