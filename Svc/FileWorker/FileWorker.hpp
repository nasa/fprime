// ======================================================================
// \title  FileWorker.hpp
// \author racheljt
// \brief  hpp file for FileWorker component implementation class
// ======================================================================

#ifndef Svc_FileWorker_HPP
#define Svc_FileWorker_HPP

#include <atomic>
#include "Fw/Types/BasicTypes.hpp"
#include "Fw/Types/FileNameString.hpp"
#include "Fw/Types/StringUtils.hpp"
#include "Os/File.hpp"
#include "Os/FileSystem.hpp"
#include "Os/Mutex.hpp"
#include "Svc/FileWorker/FileWorkerComponentAc.hpp"
#include "Svc/FileWorker/FileWorkerTypes.hpp"
#include "Utils/CRCChecker.hpp"
#include "Utils/Hash/Hash.hpp"

namespace Svc {

class FileWorker : public FileWorkerComponentBase {
    friend class FileWorkerTester;

  public:
    // ----------------------------------------------------------------------
    // Component construction and destruction
    // ----------------------------------------------------------------------

    //! Construct FileWorker object
    FileWorker(const char* const compName  //!< The component name
    );

    //! Destroy FileWorker object
    ~FileWorker();

    //! Set the file I/O chunk size. Optional: defaults to BLOCK_SIZE_BYTES.
    //! Timeouts scale with the chunk count implied by the configured size.
    void configure(U64 chunkSize);

  private:
    static constexpr U64 BLOCK_SIZE_BYTES = 4096;
    static constexpr U32 TIMEOUT_US = 1000000;
    static constexpr U32 MAX_LOOP_ITERATIONS = 32;
    static constexpr U64 USEC_PER_SEC = 1000000;

    Svc::FileWorkerState m_state;
    std::atomic<bool> m_abort;
    U64 m_chunkSize;

    // ----------------------------------------------------------------------
    // Handler implementations for typed input ports
    // ----------------------------------------------------------------------

    //! Handler implementation for cancelIn
    void cancelIn_handler(FwIndexType portNum  //!< The port number
                          ) override;

    //! Handler implementation for readIn
    void readIn_handler(FwIndexType portNum,  //!< The port number
                        const Fw::StringBase& path,
                        Fw::Buffer& buffer) override;

    //! Handler implementation for verifyIn
    void verifyIn_handler(FwIndexType portNum,  //!< The port number
                          const Fw::StringBase& path,
                          U32 crc) override;

    //! Handler implementation for writeIn
    void writeIn_handler(FwIndexType portNum,  //!< The port number
                         const Fw::StringBase& path,
                         Fw::Buffer& buffer,
                         FwSizeType offsetBytes,
                         bool append) override;

    // ----------------------------------------------------------------------
    // Helper functions
    // ----------------------------------------------------------------------

    Svc::FileWorkerStatus readBufferFromFile(Fw::Buffer& buffer, const char* const fileName);
    Svc::FileWorkerReadStatus readFile(Fw::Buffer& buffer,
                                       FwSizeType size,
                                       Os::File& file,
                                       const Fw::LogStringArg& fileNameStr);
    Svc::FileWorkerReadStatus readFileBytes(Fw::Buffer& buffer, FwSizeType size, Os::File& file, FwSizeType& bytesRead);

    bool getHash(const char* const hashFileName,
                 Utils::Hash& hash,
                 Utils::HashBuffer& hashBuffer,
                 const U8* const data,
                 const FwSizeType size);
    //! True if path plus the hash-file extension fits in an Fw::FileNameString
    static bool pathFitsWithHashExtension(const Fw::StringBase& path);
    bool writeBufferToFile(Fw::Buffer& buffer, const char* fileName, FwSizeType offset, bool append);
    //! Write the checksum file of a file just written. False if the checksum file could not be written.
    bool writeBufferHashToFile(Fw::Buffer& buffer, const char* fileName, FwSizeType offset, bool append);
    //! Microseconds from start to now. When now is earlier than start or in another time base,
    //! start is set to now and the result is 0.
    static U64 elapsedUs(Fw::Time& start, const Fw::Time& now);
    FwSizeType writeToFile(const U8* data, FwSizeType size, Os::File& file, const char* fileName);
};

}  // namespace Svc

#endif
