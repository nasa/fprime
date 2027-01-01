// ======================================================================
// \title  PrmDbRulesFile.hpp
// \brief  In-memory file with fault injection for the PrmDb rules
// ======================================================================

#ifndef SVC_PRMDB_RULES_FILE_HPP
#define SVC_PRMDB_RULES_FILE_HPP

#include <Fw/FPrimeBasicTypes.hpp>
#include <Os/File.hpp>
#include <Os/FileSystem.hpp>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace Svc {

//! File system of the Prm rules. While the rules run, the file interceptor of
//! PrmDbTester forwards every Os::File call here, and its file system interceptor every rename;
//! the real implementation is never called.
class PrmDbRulesFile {
  public:
    using Status = Os::File::Status;
    using Mode = Os::File::Mode;
    using OverwriteType = Os::File::OverwriteType;
    using SeekType = Os::File::SeekType;
    using WaitType = Os::File::WaitType;

    //! Contents of every file, by path
    static std::map<std::string, std::vector<U8>> s_files;
    //! Number of the operation that fails, counting from 1; 0 for none
    static U32 s_failAt;
    //! Status of the operation that fails
    static Status s_failStatus;
    //! Operations since the fault was armed
    static U32 s_operations;
    //! Whether the armed fault has happened
    static bool s_failed;
    //! Whether the fault is a wrong size reported by a read or a write, with a good status
    static bool s_failSize;

    //! Make one of the next operations fail (0: none)
    static void arm(U32 failAt, Status status = Status::OTHER_ERROR, bool failSize = false) {
        s_failSize = failSize;
        s_failAt = failAt;
        s_failStatus = status;
        s_operations = 0;
        s_failed = false;
    }

    Status open(const char* path, Mode mode, OverwriteType overwrite) {
        const Status fault = this->count();
        if (fault != Status::OP_OK) {
            return fault;
        }
        if ((mode == Mode::OPEN_READ) && (s_files.count(path) == 0)) {
            return Status::DOESNT_EXIST;
        }
        s_path = path;
        s_position = 0;
        if (mode == Mode::OPEN_CREATE) {
            // Only this mode empties a file that exists; the others keep its contents
            s_files[s_path].clear();
        } else if (mode != Mode::OPEN_READ) {
            (void)s_files[s_path];
        }
        return Status::OP_OK;
    }

    //! Replace the file at destPath with the file at sourcePath
    Os::FileSystem::Status rename(const char* sourcePath, const char* destPath) {
        if (this->count() != Status::OP_OK) {
            return Os::FileSystem::OTHER_ERROR;
        }
        if (s_files.count(sourcePath) == 0) {
            return Os::FileSystem::DOESNT_EXIST;
        }
        s_files[destPath] = s_files[sourcePath];
        (void)s_files.erase(sourcePath);
        return Os::FileSystem::OP_OK;
    }

    void close() {}

    Status size(FwSizeType& size_result) {
        size_result = s_files[s_path].size();
        return this->count();
    }

    Status position(FwSizeType& position_result) {
        position_result = s_position;
        return this->count();
    }

    Status preallocate(FwSizeType offset, FwSizeType length) { return Status::OP_OK; }

    Status seek(FwSignedSizeType offset, SeekType seekType) {
        const Status fault = this->count();
        if (fault != Status::OP_OK) {
            return fault;
        }
        s_position = static_cast<U32>((seekType == SeekType::ABSOLUTE) ? offset : (s_position + offset));
        return Status::OP_OK;
    }

    Status flush() { return Status::OP_OK; }

    Status read(U8* buffer, FwSizeType& size, WaitType wait) {
        const Status fault = this->count();
        if (fault != Status::OP_OK) {
            size = 0;
            return fault;
        }
        const std::vector<U8>& contents = s_files[s_path];
        const FwSizeType left = (s_position < contents.size()) ? (contents.size() - s_position) : 0;
        const bool isChecksumRead = (size == FW_FILE_CHUNK_SIZE);
        size = FW_MIN(size, left);
        if (size > 0) {
            (void)memcpy(buffer, &contents[s_position], size);
        }
        s_position += static_cast<U32>(size);
        // A wrong size: not at the end of the file, which is a size of zero,
        // and not for the checksum, which accepts any size
        if (s_wrongSize && (size > 0) && (!isChecksumRead)) {
            s_failed = true;
            size += 1;
        }
        s_wrongSize = false;
        return Status::OP_OK;
    }

    Status write(const U8* buffer, FwSizeType& size, WaitType wait) {
        const Status fault = this->count();
        if (fault != Status::OP_OK) {
            size = 0;
            return fault;
        }
        std::vector<U8>& contents = s_files[s_path];
        if (contents.size() < s_position + size) {
            contents.resize(s_position + size);
        }
        if (size > 0) {
            (void)memcpy(&contents[s_position], buffer, size);
        }
        s_position += static_cast<U32>(size);
        if (s_wrongSize) {
            s_failed = true;
            size += 1;
        }
        s_wrongSize = false;
        return Status::OP_OK;
    }

  private:
    //! Count an operation. Return the status it must fail with, if any.
    Status count() {
        s_operations++;
        s_wrongSize = false;
        if (s_operations == s_failAt) {
            if (s_failSize) {
                // Only a read or a write acts on this
                s_wrongSize = true;
            } else {
                s_failed = true;
                return s_failStatus;
            }
        }
        return Status::OP_OK;
    }

    // The handle has no room for data. The m_impl has one file open at a time,
    // so the open file is kept here.
    static std::string s_path;
    static U32 s_position;
    //! Whether the operation under way must report a wrong size
    static bool s_wrongSize;
};

}  // namespace Svc

#endif
