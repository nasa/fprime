// ======================================================================
// \title  PolyDbTester.cpp
// \author tcanham
// \brief  cpp file for PolyDb component test harness implementation class
// ======================================================================

#include "PolyDbTester.hpp"
#include "Fw/Test/UnitTest.hpp"

namespace Svc {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

PolyDbTester ::PolyDbTester() : PolyDbGTestBase("PolyDbTester", PolyDbTester::MAX_HISTORY_SIZE), component("PolyDb") {
    this->initComponents();
    this->connectPorts();
}

PolyDbTester ::~PolyDbTester() {}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void PolyDbTester::runNominalReadWrite() {
    enum {
        NUM_TEST_VALS = 12  // one for each type supported
    };

    Fw::PolyType vals[NUM_TEST_VALS];

    // set test values
    vals[0] = static_cast<U8>(1);
    vals[1] = static_cast<I8>(2);
    vals[2] = static_cast<U16>(3);
    vals[3] = static_cast<I16>(4);
    vals[4] = static_cast<U32>(5);
    vals[5] = static_cast<I32>(6);
    vals[6] = static_cast<U64>(7);
    vals[7] = static_cast<I64>(8);
    vals[8] = static_cast<F32>(9.0);
    vals[9] = static_cast<F64>(10.0);
    vals[10] = true;
    vals[11] = reinterpret_cast<void*>(0x100);

    Fw::Time ts(TimeBase::TB_NONE, 6, 7);

    bool r001Emitted = false;
    bool r002Emitted = false;
    bool r003Emitted = false;
    bool r004Emitted = false;

    // read and write normal values for each entry in the database with each status type
    for (MeasurementStatus::t mstatValue = MeasurementStatus::OK; mstatValue <= MeasurementStatus::STALE;) {
        MeasurementStatus mstat(mstatValue);
        for (U32 entry = 0; entry < Svc::PolyDbCfg::PolyDbEntry::NUM_CONSTANTS; entry++) {
            Svc::PolyDbCfg::PolyDbEntry dbEntry = static_cast<Svc::PolyDbCfg::PolyDbEntry::T>(entry);

            if (not r001Emitted) {
                REQUIREMENT("PDB-001");
                r001Emitted = true;
            }
            this->invoke_to_setValue(0, dbEntry, mstat, ts, vals[entry % NUM_TEST_VALS]);
            Fw::PolyType check;
            if (not r003Emitted) {
                REQUIREMENT("PDB-003");
                r003Emitted = true;
            }
            Fw::Time checkTs;
            MeasurementStatus checkStat;
            this->invoke_to_getValue(0, dbEntry, checkStat, checkTs, check);
            if (not r002Emitted) {
                REQUIREMENT("PDB-002");
                r002Emitted = true;
            }
            if (vals[entry % NUM_TEST_VALS].isF32() or vals[entry % NUM_TEST_VALS].isF64()) {
                ASSERT_NE(check, vals[entry % NUM_TEST_VALS]);
            } else {
                ASSERT_EQ(check, vals[entry % NUM_TEST_VALS]);
            }
            ASSERT_EQ(checkTs, ts);
            if (not r004Emitted) {
                REQUIREMENT("PDB-004");
                r004Emitted = true;
            }
            ASSERT_EQ(mstatValue, checkStat.e);
        }
        mstatValue = static_cast<MeasurementStatus::t>(mstatValue + 1);
    }
}

void PolyDbTester::runEntryIndexLimits() {
    const U32 numEntries = Svc::PolyDbCfg::PolyDbEntry::NUM_CONSTANTS;
    const Svc::PolyDbCfg::PolyDbEntry first = static_cast<Svc::PolyDbCfg::PolyDbEntry::T>(0);
    const Svc::PolyDbCfg::PolyDbEntry last = static_cast<Svc::PolyDbCfg::PolyDbEntry::T>(numEntries - 1);
    // The enumeration type rejects the value itself, so it is stored directly to reach the component
    Svc::PolyDbCfg::PolyDbEntry onePast;
    onePast.e = static_cast<Svc::PolyDbCfg::PolyDbEntry::T>(numEntries);

    Fw::PolyType firstVal(static_cast<U32>(0x11111111));
    Fw::PolyType lastVal(static_cast<U32>(0x22222222));
    Fw::Time firstTs(TimeBase::TB_NONE, 1, 2);
    Fw::Time lastTs(TimeBase::TB_NONE, 3, 4);
    MeasurementStatus firstStat(MeasurementStatus::OK);
    MeasurementStatus lastStat(MeasurementStatus::FAILURE);

    // At the limits: the first and last entries hold separate values
    REQUIREMENT("PDB-002");
    this->invoke_to_setValue(0, first, firstStat, firstTs, firstVal);
    this->invoke_to_setValue(0, last, lastStat, lastTs, lastVal);

    Fw::PolyType check;
    Fw::Time checkTs;
    MeasurementStatus checkStat;
    this->invoke_to_getValue(0, last, checkStat, checkTs, check);
    ASSERT_EQ(check, lastVal);
    ASSERT_EQ(checkTs, lastTs);
    ASSERT_EQ(checkStat, MeasurementStatus::FAILURE);
    this->invoke_to_getValue(0, first, checkStat, checkTs, check);
    ASSERT_EQ(check, firstVal);
    ASSERT_EQ(checkTs, firstTs);
    ASSERT_EQ(checkStat, MeasurementStatus::OK);

    // One past the limit: there is no such entry to write or read
    ASSERT_DEATH_IF_SUPPORTED(this->invoke_to_setValue(0, onePast, lastStat, lastTs, lastVal), "PolyDb.cpp");
    ASSERT_DEATH_IF_SUPPORTED(this->invoke_to_getValue(0, onePast, checkStat, checkTs, check), "PolyDb.cpp");
}

}  // namespace Svc
