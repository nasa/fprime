// ======================================================================
// \title  FileChecksumRulesTester.cpp
// \brief  Black-box, rules-based tests for Utils::CRCChecker and Os::ValidateFile
//
// Both check a data file against a checksum file. The rules put the two
// files into every state the file system allows (missing, valid, wrong,
// short, unreadable, a directory, a full device), run each public
// function, and compare the result against a model of the two files.
// ======================================================================

#include <gtest/gtest.h>
#include <sys/stat.h>
#include <unistd.h>
#include <Fw/Types/FileNameString.hpp>
#include <Fw/Types/SerialBuffer.hpp>
#include <Os/File.hpp>
#include <Os/FileSystem.hpp>
#include <Os/ValidateFile.hpp>
#include <Utils/CRCChecker.hpp>
#include <Utils/Hash/Hash.hpp>
#include <Utils/Hash/HashBuffer.hpp>
#include <cstdio>
#include <string>
#include <vector>

#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

namespace {

//! Device whose writes always fail for lack of space
const char* const FULL_DEVICE = "/dev/full";

//! State of the data file
enum class Data { REGULAR, MISSING, UNREADABLE, DIRECTORY };

//! State of the checksum file
enum class Sum { VALID, WRONG, MISSING, SHORT, UNREADABLE, DIRECTORY, FULL };

class FileChecksumRulesTester {
  public:
    FileChecksumRulesTester()
        : m_directory("file_checksum_rules_" + std::to_string(getpid())),
          m_file(m_directory + "/data.bin"),
          m_data(Data::MISSING),
          m_sum(Sum::MISSING),
          m_crc(0),
          m_stored(0) {
        Fw::FileNameString name;
        EXPECT_EQ(Fw::FormatStatus::SUCCESS, Utils::Hash::addFileExtension(Fw::FileNameString(m_file.c_str()), name));
        this->m_sumFile = name.toChar();
        this->clear();
        (void)rmdir(this->m_directory.c_str());
        EXPECT_EQ(0, mkdir(this->m_directory.c_str(), 0700));
    }

    ~FileChecksumRulesTester() {
        this->clear();
        (void)rmdir(this->m_directory.c_str());
    }

    // ----------------------------------------------------------------------
    // Rules (group: Files)
    // ----------------------------------------------------------------------

    //! Put the data file into a random state
    FW_RBT_DEFINE_RULE(FileChecksumRulesTester, Files, ArrangeData);

    //! Put the checksum file into a random state
    FW_RBT_DEFINE_RULE(FileChecksumRulesTester, Files, ArrangeChecksum);

    //! Utils::create_checksum_file
    FW_RBT_DEFINE_RULE(FileChecksumRulesTester, Files, CrcCreate);

    //! Utils::read_crc32_from_file
    FW_RBT_DEFINE_RULE(FileChecksumRulesTester, Files, CrcRead);

    //! Utils::verify_checksum
    FW_RBT_DEFINE_RULE(FileChecksumRulesTester, Files, CrcVerify);

    //! Os::ValidateFile::validate
    FW_RBT_DEFINE_RULE(FileChecksumRulesTester, Files, Validate);

    //! Os::ValidateFile::createValidation from the data file
    FW_RBT_DEFINE_RULE(FileChecksumRulesTester, Files, CreateValidation);

    //! Os::ValidateFile::createValidation from a hash value
    FW_RBT_DEFINE_RULE(FileChecksumRulesTester, Files, CreateValidationFromHash);

  public:
    //! Apply the Files rules in a random order
    void runRandomScenario(U32 steps) {
        Files__ArrangeData arrangeData;
        Files__ArrangeChecksum arrangeChecksum;
        Files__CrcCreate crcCreate;
        Files__CrcRead crcRead;
        Files__CrcVerify crcVerify;
        Files__Validate validate;
        Files__CreateValidation createValidation;
        Files__CreateValidationFromHash createValidationFromHash;
        STest::Rule<FileChecksumRulesTester>* rules[] = {
            &arrangeData, &arrangeChecksum, &crcCreate,        &crcRead,
            &crcVerify,   &validate,        &createValidation, &createValidationFromHash};
        STest::RandomScenario<FileChecksumRulesTester> random("Random Files rules", rules,
                                                              FW_NUM_ARRAY_ELEMENTS(rules));
        STest::BoundedScenario<FileChecksumRulesTester> bounded("Bounded random Files rules", random, steps);
        const U32 applied = bounded.run(*this);
        ASSERT_EQ(steps, applied);
    }

  private:
    //! Remove a file, link or directory, whatever state it is in
    static void remove(const std::string& path) {
        (void)unlink(path.c_str());
        (void)rmdir(path.c_str());
    }

    //! Remove both files
    void clear() {
        remove(this->m_file);
        remove(this->m_sumFile);
    }

    //! Write a file
    static void write(const std::string& path, const std::vector<U8>& bytes) {
        FILE* const file = fopen(path.c_str(), "wb");
        ASSERT_NE(nullptr, file);
        if (!bytes.empty()) {
            ASSERT_EQ(bytes.size(), fwrite(bytes.data(), 1, bytes.size(), file));
        }
        ASSERT_EQ(0, fclose(file));
    }

    //! A checksum in the form the checksum file stores it
    static std::vector<U8> stored(U32 crc) {
        U8 bytes[sizeof(U32)];
        Fw::SerialBuffer buffer(bytes, sizeof bytes);
        EXPECT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(crc));
        return std::vector<U8>(bytes, bytes + sizeof bytes);
    }

    //! Whether the data file reads as a file with content the model knows
    bool dataReadable() const {
        return (this->m_data == Data::REGULAR) || ((this->m_data == Data::DIRECTORY) && (this->m_directorySize == 0));
    }

    //! Whether the checksum file can be read as a whole checksum
    bool sumReadable() const {
        return (this->m_sum == Sum::VALID) || (this->m_sum == Sum::WRONG);
    }

    //! Whether the checksum file can be written
    bool sumWritable() const {
        return (this->m_sum != Sum::UNREADABLE) && (this->m_sum != Sum::DIRECTORY) && (this->m_sum != Sum::FULL);
    }

    //! Record that a checksum was written successfully
    void sumWritten(U32 crc) {
        this->m_stored = crc;
        this->m_sum = (crc == this->m_crc) ? Sum::VALID : Sum::WRONG;
    }

    //! The result the CRC checker gives for the data file, or PASSED_FILE_CRC_CHECK if it reads
    Utils::crc_stat_t crcDataStatus() const {
        switch (this->m_data) {
            case Data::MISSING:
                return Utils::FAILED_FILE_SIZE;
            case Data::UNREADABLE:
                // Finding the size already needs read access, so this is not an open failure
                return Utils::FAILED_FILE_SIZE;
            case Data::DIRECTORY:
                // A directory opens, but reading from it fails
                return (this->m_directorySize == 0) ? Utils::PASSED_FILE_CRC_CHECK : Utils::FAILED_FILE_READ;
            default:
                return Utils::PASSED_FILE_CRC_CHECK;
        }
    }

    //! The result the CRC checker gives for reading the checksum file
    Utils::crc_stat_t crcSumStatus() const {
        switch (this->m_sum) {
            case Sum::MISSING:
            case Sum::UNREADABLE:
            case Sum::FULL:
                // A device is not opened for reading
                return Utils::FAILED_FILE_CRC_OPEN;
            case Sum::SHORT:
            case Sum::DIRECTORY:
                return Utils::FAILED_FILE_CRC_READ;
            default:
                return Utils::PASSED_FILE_CRC_CHECK;
        }
    }

    //! The result file validation gives for the data file, or VALIDATION_OK if it reads
    Os::ValidateFile::Status validateDataStatus() const {
        switch (this->m_data) {
            case Data::MISSING:
                return Os::ValidateFile::FILE_DOESNT_EXIST;
            case Data::UNREADABLE:
                return Os::ValidateFile::FILE_NO_PERMISSION;
            case Data::DIRECTORY:
                return Os::ValidateFile::OTHER_ERROR;
            default:
                return Os::ValidateFile::VALIDATION_OK;
        }
    }

    //! The result file validation gives for writing the checksum file
    Os::ValidateFile::Status validateWriteStatus() const {
        switch (this->m_sum) {
            case Sum::UNREADABLE:
                return Os::ValidateFile::VALIDATION_FILE_NO_PERMISSION;
            case Sum::DIRECTORY:
                return Os::ValidateFile::OTHER_ERROR;
            case Sum::FULL:
                return Os::ValidateFile::NO_SPACE;
            default:
                return Os::ValidateFile::VALIDATION_OK;
        }
    }

    //! The checksum held by a hash buffer
    static U32 value(const Utils::HashBuffer& buffer) { return buffer.asBigEndianU32(); }

  private:
    const std::string m_directory;   //!< Directory that holds the two files
    const std::string m_file;        //!< Data file
    std::string m_sumFile;           //!< Checksum file
    Data m_data;                     //!< State of the data file
    Sum m_sum;                       //!< State of the checksum file
    U32 m_crc;                       //!< Checksum of the data file content, when it is readable
    U32 m_stored;                    //!< Checksum in the checksum file, when it is readable
    FwSizeType m_directorySize = 0;  //!< Size the file system reports for a directory
};

bool FileChecksumRulesTester::Files__ArrangeData__precondition() const {
    return true;
}

void FileChecksumRulesTester::Files__ArrangeData__action() {
    remove(this->m_file);
    this->m_data = static_cast<Data>(STest::Pick::lowerUpper(0, 3));
    // Permissions do not stop the superuser
    if ((this->m_data == Data::UNREADABLE) && (geteuid() == 0)) {
        this->m_data = Data::REGULAR;
    }
    std::vector<U8> bytes;
    switch (this->m_data) {
        case Data::REGULAR:
        case Data::UNREADABLE: {
            // Sizes around the read block size, and empty
            const U32 block = static_cast<U32>(Utils::CRC_FILE_READ_BLOCK);
            const U32 sizes[] = {0, 1, block - 1, block, block + 1, 2 * block, STest::Pick::lowerUpper(0, 3 * block)};
            bytes.resize(sizes[STest::Pick::lowerUpper(0, FW_NUM_ARRAY_ELEMENTS(sizes) - 1)]);
            for (U8& byte : bytes) {
                byte = static_cast<U8>(STest::Pick::any());
            }
            write(this->m_file, bytes);
            if (this->m_data == Data::UNREADABLE) {
                ASSERT_EQ(0, chmod(this->m_file.c_str(), 0));
            }
            break;
        }
        case Data::DIRECTORY:
            ASSERT_EQ(0, mkdir(this->m_file.c_str(), 0700));
            ASSERT_EQ(Os::FileSystem::OP_OK, Os::FileSystem::getFileSize(this->m_file.c_str(), this->m_directorySize));
            break;
        default:
            break;
    }
    // The checksum of the content, computed independently of both units under test
    Utils::Hash hash;
    if (!bytes.empty()) {
        hash.update(bytes.data(), bytes.size());
    }
    hash.finalize(this->m_crc);
    // The checksum file is untouched, but whether it is right depends on the data
    if ((this->m_sum == Sum::VALID) || (this->m_sum == Sum::WRONG)) {
        this->sumWritten(this->m_stored);
    }
}

bool FileChecksumRulesTester::Files__ArrangeChecksum__precondition() const {
    return true;
}

void FileChecksumRulesTester::Files__ArrangeChecksum__action() {
    remove(this->m_sumFile);
    this->m_sum = static_cast<Sum>(STest::Pick::lowerUpper(0, 6));
    if ((this->m_sum == Sum::UNREADABLE) && (geteuid() == 0)) {
        this->m_sum = Sum::VALID;
    }
    if ((this->m_sum == Sum::FULL) && (access(FULL_DEVICE, W_OK) != 0)) {
        this->m_sum = Sum::MISSING;
    }
    this->m_stored = this->m_crc;
    switch (this->m_sum) {
        case Sum::WRONG:
            this->m_stored = this->m_crc + STest::Pick::lowerUpper(1, 0xFFFFFFFF);
            // fallthrough
        case Sum::VALID:
        case Sum::UNREADABLE:
            write(this->m_sumFile, stored(this->m_stored));
            if (this->m_sum == Sum::UNREADABLE) {
                ASSERT_EQ(0, chmod(this->m_sumFile.c_str(), 0));
            }
            break;
        case Sum::SHORT: {
            std::vector<U8> bytes = stored(this->m_stored);
            bytes.resize(STest::Pick::lowerUpper(0, sizeof(U32) - 1));
            write(this->m_sumFile, bytes);
            break;
        }
        case Sum::DIRECTORY:
            ASSERT_EQ(0, mkdir(this->m_sumFile.c_str(), 0700));
            break;
        case Sum::FULL:
            // Not opened for reading; every write fails for lack of space
            ASSERT_EQ(0, symlink(FULL_DEVICE, this->m_sumFile.c_str()));
            this->m_stored = 0;
            break;
        default:
            break;
    }
}

bool FileChecksumRulesTester::Files__CrcCreate__precondition() const {
    return true;
}

void FileChecksumRulesTester::Files__CrcCreate__action() {
    Utils::crc_stat_t expected = this->crcDataStatus();
    if (expected == Utils::PASSED_FILE_CRC_CHECK) {
        // The data file was read; the result depends on writing the checksum file
        if (this->m_sum == Sum::FULL) {
            expected = Utils::FAILED_FILE_CRC_WRITE;
        } else if (!this->sumWritable()) {
            expected = Utils::FAILED_FILE_CRC_OPEN;
        } else {
            expected = Utils::PASSED_FILE_CRC_WRITE;
        }
    }
    ASSERT_EQ(expected, Utils::create_checksum_file(this->m_file.c_str()));
    if (expected == Utils::PASSED_FILE_CRC_WRITE) {
        this->sumWritten(this->m_crc);
    }
}

bool FileChecksumRulesTester::Files__CrcRead__precondition() const {
    return true;
}

void FileChecksumRulesTester::Files__CrcRead__action() {
    // Only the checksum file matters
    const U32 unchanged = STest::Pick::any();
    U32 crc = unchanged;
    const Utils::crc_stat_t expected = this->crcSumStatus();
    ASSERT_EQ(expected, Utils::read_crc32_from_file(this->m_file.c_str(), crc));
    ASSERT_EQ((expected == Utils::PASSED_FILE_CRC_CHECK) ? this->m_stored : unchanged, crc);
}

bool FileChecksumRulesTester::Files__CrcVerify__precondition() const {
    return true;
}

void FileChecksumRulesTester::Files__CrcVerify__action() {
    // The data file is read first, then the checksum file, then the two are compared
    Utils::crc_stat_t expected = this->crcDataStatus();
    if (expected == Utils::PASSED_FILE_CRC_CHECK) {
        expected = this->crcSumStatus();
    }
    const bool mismatch = (expected == Utils::PASSED_FILE_CRC_CHECK) && (this->m_stored != this->m_crc);
    if (mismatch) {
        expected = Utils::FAILED_FILE_CRC_CHECK;
    }
    const U32 unchanged = STest::Pick::any();
    U32 fromFile = unchanged;
    U32 computed = unchanged;
    ASSERT_EQ(expected, Utils::verify_checksum(this->m_file.c_str(), fromFile, computed));
    // The two checksums are reported whenever both files were read
    const bool compared = mismatch || (expected == Utils::PASSED_FILE_CRC_CHECK);
    ASSERT_EQ(compared ? this->m_stored : unchanged, fromFile);
    ASSERT_EQ(compared ? this->m_crc : unchanged, computed);
}

bool FileChecksumRulesTester::Files__Validate__precondition() const {
    return true;
}

void FileChecksumRulesTester::Files__Validate__action() {
    // The checksum file is read first, then the data file, then the two are compared
    Os::ValidateFile::Status expected = Os::ValidateFile::VALIDATION_OK;
    switch (this->m_sum) {
        case Sum::MISSING:
            expected = Os::ValidateFile::VALIDATION_FILE_DOESNT_EXIST;
            break;
        case Sum::UNREADABLE:
            expected = Os::ValidateFile::VALIDATION_FILE_NO_PERMISSION;
            break;
        case Sum::SHORT:
            expected = Os::ValidateFile::VALIDATION_FILE_BAD_SIZE;
            break;
        case Sum::DIRECTORY:
        case Sum::FULL:
            expected = Os::ValidateFile::OTHER_ERROR;
            break;
        default:
            expected = this->validateDataStatus();
            break;
    }
    if ((expected == Os::ValidateFile::VALIDATION_OK) && (this->m_stored != this->m_crc)) {
        expected = Os::ValidateFile::VALIDATION_FAIL;
    }
    if (STest::Pick::lowerUpper(0, 1) == 1) {
        ASSERT_EQ(expected, Os::ValidateFile::validate(this->m_file.c_str(), this->m_sumFile.c_str()));
    } else {
        Utils::HashBuffer hash;
        ASSERT_EQ(expected, Os::ValidateFile::validate(this->m_file.c_str(), this->m_sumFile.c_str(), hash));
        // The stored hash is reported only when the file is valid
        if (expected == Os::ValidateFile::VALIDATION_OK) {
            ASSERT_EQ(this->m_stored, value(hash));
        }
    }
}

bool FileChecksumRulesTester::Files__CreateValidation__precondition() const {
    return true;
}

void FileChecksumRulesTester::Files__CreateValidation__action() {
    // The data file is read first, then the checksum file is written
    Os::ValidateFile::Status expected = this->validateDataStatus();
    const bool computed = (expected == Os::ValidateFile::VALIDATION_OK);
    if (computed) {
        expected = this->validateWriteStatus();
    }
    if (STest::Pick::lowerUpper(0, 1) == 1) {
        ASSERT_EQ(expected, Os::ValidateFile::createValidation(this->m_file.c_str(), this->m_sumFile.c_str()));
    } else {
        Utils::HashBuffer hash;
        ASSERT_EQ(expected, Os::ValidateFile::createValidation(this->m_file.c_str(), this->m_sumFile.c_str(), hash));
        // The computed hash is reported even if it could not be written
        if (computed) {
            ASSERT_EQ(this->m_crc, value(hash));
        }
    }
    if (expected == Os::ValidateFile::VALIDATION_OK) {
        this->sumWritten(this->m_crc);
    }
}

bool FileChecksumRulesTester::Files__CreateValidationFromHash__precondition() const {
    return true;
}

void FileChecksumRulesTester::Files__CreateValidationFromHash__action() {
    // Only the checksum file matters; the hash is stored as given
    const U32 crc = (STest::Pick::lowerUpper(0, 1) == 1) ? this->m_crc : STest::Pick::any();
    const std::vector<U8> bytes = stored(crc);
    const Utils::HashBuffer hash(bytes.data(), bytes.size());
    const Os::ValidateFile::Status expected = this->validateWriteStatus();
    ASSERT_EQ(expected, Os::ValidateFile::createValidation(this->m_sumFile.c_str(), hash));
    if (expected == Os::ValidateFile::VALIDATION_OK) {
        this->sumWritten(crc);
    }
}

}  // namespace

TEST(FileChecksumRules, Random) {
    STest::Random::seed();
    FileChecksumRulesTester tester;
    tester.runRandomScenario(3000);
}
