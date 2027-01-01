// ======================================================================
// \title Os/Linux/test/ut/LinuxCpuTests.cpp
// \brief tests using Linux implementation for Os::Cpu interface testing
// ======================================================================
#include <gtest/gtest.h>
#include <algorithm>
#include <cstring>
#include "Os/Cpu.hpp"
#include "Os/test/ut/interceptors/FileTestInterceptor.hpp"

namespace {

//! Serves fixed text as the content of /proc/stat; never calls `real`
class ProcStatFile : public Os::Test::FileTestInterceptor {
  public:
    explicit ProcStatFile(const char* content) : m_content(content), m_size(std::strlen(content)) {}

    Status open(Os::FileInterface& real, const char* path, Mode mode, OverwriteType overwrite) override {
        EXPECT_STREQ(path, "/proc/stat");
        this->m_position = 0;
        return Status::OP_OK;
    }
    void close(Os::FileInterface& real) override {}
    Status position(Os::FileInterface& real, FwSizeType& position_result) override {
        position_result = this->m_position;
        return Status::OP_OK;
    }
    Status seek(Os::FileInterface& real, FwSignedSizeType offset, SeekType seekType) override {
        const FwSizeType base = (seekType == SeekType::ABSOLUTE) ? 0 : this->m_position;
        this->m_position = base + static_cast<FwSizeType>(offset);
        return Status::OP_OK;
    }
    Status read(Os::FileInterface& real, U8* buffer, FwSizeType& size, WaitType wait) override {
        const FwSizeType start = std::min(this->m_position, this->m_size);
        size = std::min(size, this->m_size - start);
        (void)std::memcpy(buffer, this->m_content + start, static_cast<size_t>(size));
        this->m_position += size;
        return Status::OP_OK;
    }

  private:
    const char* const m_content;
    const FwSizeType m_size;
    FwSizeType m_position = 0;
};

}  // namespace

// Each column has its own decimal digit, so the sums show exactly which columns were counted
TEST(LinuxCpu, TicksCountIoWaitAndInterrupts) {
    // Columns: user nice system idle iowait irq softirq steal guest guest_nice
    ProcStatFile file(
        "cpu  9 9 9 9 9 9 9 9 9 9\n"
        "cpu0 1 20 300 4000 50000 600000 7000000 80000000 0 0\n");

    Os::Cpu::Ticks ticks = {0, 0};
    ASSERT_EQ(Os::Cpu::getTicks(ticks, 0), Os::Cpu::Status::OP_OK);
    // used = user + nice + system + irq + softirq
    EXPECT_EQ(ticks.used, 7600321);
    // total = used + idle + iowait
    EXPECT_EQ(ticks.total, 7654321);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
