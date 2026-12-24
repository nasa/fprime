// ======================================================================
// \title  CfdpManagerCrcZeroTests.cpp
// \brief  Standalone regression tests for nasa/fprime#6643
//
// RxCrcCalcBytesPerCycle = 0 used to make r2CalcCrcChunk's processing loop
// never run, so the CRC of every Class 2 reception stayed at 0 bytes and the
// Finished (FIN) PDU was never sent. Setting the parameter to 0 must still
// let the CRC progress.
//
// This file is intentionally standalone (it does not modify the shared
// CfdpManagerTester sources) so the change merges cleanly into upstream
// `devel` regardless of how that harness has evolved. The test reuses the
// CfdpManagerTester helpers plus the component/history members, which are
// `private`/`protected`; we widen access for this translation unit only by
// pulling the harness chain in under a temporary `private`/`protected`
// redefinition (gtest is included first so standard headers keep normal
// access control).
// ======================================================================

#include <gtest/gtest.h>

// The CfdpManagerTester helpers and the component/history members the test
// needs are `private`/`protected`. We widen access for this translation unit
// only. gtest is included first so the common standard-library headers are
// already parsed with normal access control; the fprime harness chain is
// then pulled in under the redefinition so its members become reachable.
#define private public
#define protected public
#include "CfdpManagerTester.hpp"
#undef protected
#undef private

namespace Svc {
namespace Ccsds {
namespace Cfdp {

// RxCrcCalcBytesPerCycle = 0 must still let the Class 2 CRC complete (nasa/fprime#6643)
TEST(Transaction, Class2RxCrcZeroBytesPerCycle) {
    CfdpManagerTester tester;

    // A RxCrcCalcBytesPerCycle of 0 used to make r2CalcCrcChunk's processing loop never run,
    // so the CRC of every Class 2 reception stayed at 0 bytes and the Finished (FIN) PDU was
    // never sent. Setting the parameter to 0 must still let the CRC progress (nasa/fprime#6643).
    const char* groundSrcFile = "/ground/test_class2_rx_crczero_source.bin";
    const char* dstFile = "test/ut/output/test_class2_rx_crczero_received.bin";
    const U8 channelId = 0;
    const U32 transactionSeq = 509;
    const U16 dataSize = 16;
    U8 data[dataSize] = {};
    memset(data, 0x5A, sizeof(data));

    // Force the parameter to the value that previously stalled the CRC.
    tester.paramSet_RxCrcCalcBytesPerCycle(0, Fw::ParamValid::VALID);
    tester.paramSend_RxCrcCalcBytesPerCycle(0, 0);

    CfdpManagerTester::TransactionSetup setup;
    tester.setupRxTransaction(groundSrcFile, dstFile, channelId, CfdpManagerTester::TEST_GROUND_EID, Cfdp::Class::CLASS_2, dataSize,
                              transactionSeq, TxnState::TXN_STATE_R2, setup);

    tester.sendFileDataPdu(channelId, CfdpManagerTester::TEST_GROUND_EID, tester.component.getLocalEidParam(), transactionSeq, 0,
                           dataSize, data, Cfdp::Class::CLASS_2);
    tester.component.doDispatch();

    CFDP::Checksum crc;
    crc.update(data, 0, static_cast<U32>(dataSize));

    tester.sendEofPdu(channelId, CfdpManagerTester::TEST_GROUND_EID, tester.component.getLocalEidParam(), transactionSeq,
                      Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, crc.getValue(), static_cast<FileSize>(dataSize),
                      Cfdp::Class::CLASS_2);
    tester.component.doDispatch();

    EXPECT_TRUE(setup.txn->m_flags.rx.send_fin);

    // Drive cycles. The CRC must complete and a FIN PDU go out despite the parameter being 0.
    FwSizeType pduCountBefore = tester.fromPortHistory_dataOut->size();
    bool foundFin = false;
    for (U32 cycle = 0; cycle < 20 && !foundFin; ++cycle) {
        tester.invoke_to_run1Hz(0, 0);
        tester.component.doDispatch();

        if (tester.fromPortHistory_dataOut->size() > pduCountBefore) {
            FwIndexType lastIndex = static_cast<FwIndexType>(tester.fromPortHistory_dataOut->size() - 1);
            Fw::Buffer lastPdu = tester.getSentPduBuffer(lastIndex);
            Cfdp::FinPdu finPdu;
            const U8* pduData;
            FwSizeType pduSize;
            if (tester.getPduData(lastPdu, pduData, pduSize)) {
                Fw::SerialBuffer sb(const_cast<U8*>(pduData), pduSize);
                sb.setBuffLen(pduSize);
                if (finPdu.deserializeFrom(sb) == Fw::FW_SERIALIZE_OK) {
                    foundFin = true;
                }
            }
        }
    }

    ASSERT_TRUE(foundFin) << "FIN PDU must be sent even when RxCrcCalcBytesPerCycle is 0";
    EXPECT_TRUE(setup.txn->m_flags.com.crc_calc) << "CRC calculation must complete";

    tester.cleanupTestFile(dstFile);
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc
