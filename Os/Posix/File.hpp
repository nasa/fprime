// ======================================================================
// \title Os/Posix/File.hpp
// \brief posix implementation for Os::File, header and test definitions
// ======================================================================
#include <Os/Interfaces/FileInterface.hpp>
#ifndef OS_POSIX_FILE_HPP
#define OS_POSIX_FILE_HPP

#include <sys/stat.h>

namespace Os {
namespace Posix {
namespace File {

//! FileHandle class definition for posix implementations.
//!
struct PosixFileHandle : public FileHandle {
    static constexpr int INVALID_FILE_DESCRIPTOR = -1;
    static constexpr int ERROR_RETURN_VALUE = -1;

    //! Posix file descriptor
    int m_file_descriptor = INVALID_FILE_DESCRIPTOR;
};

//! \brief posix implementation of Os::File
//!
//! Posix implementation of `FileInterface` for use as a delegate class handling posix file operations. Posix files use
//! standard `open`, `read`, and `write` posix calls. The handle is represented as a `PosixFileHandle` which wraps a
//! single `int` type file descriptor used in those API calls.
//!
class PosixFile : public FileInterface {
  public:
    //! \brief constructor
    //!
    PosixFile() = default;

    //! \brief copy constructor
    PosixFile(const PosixFile& other);

    //! \brief assignment operator that copies the internal representation
    PosixFile& operator=(const PosixFile& other);

    //! \brief destructor
    //!
    ~PosixFile() override = default;

    // ------------------------------------
    // Project options
    // ------------------------------------

    //! \brief what OPEN_READ does with a path that is not a regular file
    enum NonRegularRead {
        NON_REGULAR_READ_ALLOWED,  //!< Opened as the system opens it: a FIFO, a device (default)
        NON_REGULAR_READ_REFUSED,  //!< A FIFO or a device is refused with INVALID_ARGUMENT, without blocking
    };

    //! \brief choose what OPEN_READ does with a path that is not a regular file
    //!
    //! A project option for every PosixFile of the process. The default is NON_REGULAR_READ_ALLOWED, which
    //! opens any path the system opens. A project whose components open files named by commands or by
    //! received data can choose NON_REGULAR_READ_REFUSED, so that a FIFO or a device named that way cannot
    //! block the thread that opens or reads it. A file of a pseudo file system (for example /proc/kmsg on
    //! Linux) reports as a regular file and can still block a read. The project then cannot read a FIFO or
    //! a device through Os::File.
    //!
    //! Call this during initialization, before a task that opens files is started: the setting is not
    //! protected against a concurrent open.
    //!
    //! It is invalid to supply `nonRegularRead` as a non-enumerated value.
    //!
    //! \param nonRegularRead: the choice
    //!
    static void setNonRegularRead(NonRegularRead nonRegularRead);

    //! \brief get what OPEN_READ does with a path that is not a regular file
    //!
    //! \return the choice made with setNonRegularRead, or the default
    //!
    static NonRegularRead getNonRegularRead();

    // ------------------------------------
    // Functions overrides
    // ------------------------------------

    //! \brief open file with supplied path and mode
    //!
    //! Open the file passed in with the given mode. If overwrite is set to OVERWRITE, then opening files in
    //! OPEN_CREATE mode will clobber existing files. Set overwrite to NO_OVERWRITE to preserve existing files.
    //! The status of the open request is returned from the function call. Delegates to the chosen
    //! implementation's `open` function.
    //!
    //! When the project chose NON_REGULAR_READ_REFUSED (see setNonRegularRead), OPEN_READ mode opens
    //! only a regular file. A path that names a FIFO or a device is refused with INVALID_ARGUMENT and
    //! the call does not block, because reading one can block the caller or never reach the end of the
    //! file. A directory still opens, and fails when it is read. The write modes do not make this
    //! check. By default no check is made. A path that names a socket fails in the system open with
    //! either choice, and returns the status mapped from that error (OTHER_ERROR on Linux).
    //!
    //! It is invalid to send `nullptr` as the path.
    //! It is invalid to supply `mode` as a non-enumerated value.
    //! It is invalid to supply `overwrite` as a non-enumerated value.
    //!
    //! \param path: c-string of path to open
    //! \param mode: file operation mode
    //! \param overwrite: overwrite existing file on create
    //! \return: status of the open
    //!
    Os::FileInterface::Status open(const char* path, Mode mode, OverwriteType overwrite) override;

    //! \brief close the file, if not opened then do nothing
    //!
    //! Closes the file, if open. Otherwise this function does nothing. Delegates to the chosen implementation's
    //! `closeInternal` function. `mode` is set to `OPEN_NO_MODE`.
    //!
    void close() override;

    //! \brief get size of currently open file
    //!
    //! Get the size of the currently open file and fill the size parameter. Return status of the operation.
    //! \param size: output parameter for size.
    //! \return OP_OK on success otherwise error status
    //!
    Status size(FwSizeType& size_result) override;

    //! \brief get file pointer position of the currently open file
    //!
    //! Get the current position of the read/write pointer of the open file.
    //! \param position: output parameter for size.
    //! \return OP_OK on success otherwise error status
    //!
    Status position(FwSizeType& position_result) override;

    //! \brief pre-allocate file storage
    //!
    //! Pre-allocates file storage with at least `length` storage starting at `offset`. No-op on implementations
    //! that cannot pre-allocate.
    //!
    //! It is invalid to pass a negative `offset`.
    //! It is invalid to pass a negative `length`.
    //!
    //! \param offset: offset into file
    //! \param length: length after offset to preallocate
    //! \return OP_OK on success otherwise error status
    //!
    Status preallocate(FwSizeType offset, FwSizeType length) override;

    //! \brief seek the file pointer to the given offset
    //!
    //! Seek the file pointer to the given `offset`. If `seekType` is set to `ABSOLUTE` then the offset is calculated
    //! from the start of the file, and if it is set to `RELATIVE` it is calculated from the current position.
    //!
    //! \param offset: offset to seek to
    //! \param seekType: `ABSOLUTE` for seeking from beginning of file, `RELATIVE` to use current position.
    //! \return OP_OK on success otherwise error status
    //!
    Status seek(FwSignedSizeType offset, SeekType seekType) override;

    //! \brief flush file contents to storage
    //!
    //! Flushes the file contents to storage (i.e. out of the OS cache to disk). Does nothing in implementations
    //! that do not support flushing.
    //!
    //! \return OP_OK on success otherwise error status
    //!
    Status flush() override;

    //! \brief read data from this file into supplied buffer bounded by size
    //!
    //! Read data from this file up to the `size` and store it in `buffer`.  When `wait` is set to `WAIT`, this
    //! will block until the requested size has been read successfully read or the end of the file has been
    //! reached. When `wait` is set to `NO_WAIT` it will return whatever data is currently available.
    //!
    //! `size` will be updated to the count of bytes actually read. Status will reflect the success/failure of
    //! the read operation.
    //!
    //! It is invalid to pass `nullptr` to this function call.
    //! It is invalid to pass a negative `size`.
    //! It is invalid to supply wait as a non-enumerated value.
    //!
    //! \param buffer: memory location to store data read from file
    //! \param size: size of data to read
    //! \param wait: `WAIT` to wait for data, `NO_WAIT` to return what is currently available
    //! \return OP_OK on success otherwise error status
    //!
    Status read(U8* buffer, FwSizeType& size, WaitType wait) override;

    //! \brief read data from this file into supplied buffer bounded by size
    //!
    //! Write data to this file up to the `size` from the `buffer`.  When `wait` is set to `WAIT`, this
    //! will block until the requested size has been written successfully to disk. When `wait` is set to
    //! `NO_WAIT` it will return once the data is sent to the OS.
    //!
    //! `size` will be updated to the count of bytes actually written. Status will reflect the success/failure of
    //! the read operation.
    //!
    //! It is invalid to pass `nullptr` to this function call.
    //! It is invalid to pass a negative `size`.
    //! It is invalid to supply wait as a non-enumerated value.
    //!
    //! \param buffer: memory location to store data read from file
    //! \param size: size of data to read
    //! \param wait: `WAIT` to wait for data to write to disk, `NO_WAIT` to return what is currently available
    //! \return OP_OK on success otherwise error status
    //!
    Status write(const U8* buffer, FwSizeType& size, WaitType wait) override;

    //! \brief returns the raw file handle
    //!
    //! Gets the raw file handle from the implementation. Note: users must include the implementation specific
    //! header to make any real use of this handle. Otherwise it//!must* be passed as an opaque type.
    //!
    //! \return raw file handle
    //!
    FileHandle* getHandle() override;

  private:
    //! \brief Maps FILE_MODE_ constants in config/OsCfg.fpp to mode_t type for open
    //!
    //! \param create_mode: Bitmask of file permissions derived from the FILE_MODE_
    //!                     constants in OsCfg.fpp
    //!
    //! \return mode_t value that corresponds to the provided create_mode bitmask
    //!
    static mode_t map_open_create_mode(const U32 create_mode);

  private:
    //! What OPEN_READ does with a path that is not a regular file, for every PosixFile
    static NonRegularRead s_nonRegularRead;

    //! File handle for PosixFile
    PosixFileHandle m_handle;
};
}  // namespace File
}  // namespace Posix
}  // namespace Os

#endif  // OS_POSIX_FILE_HPP
