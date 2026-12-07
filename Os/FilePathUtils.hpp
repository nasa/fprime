// ======================================================================
// \title Os/FilePathUtils.hpp
// \brief Utilities for resolving and validating file paths
// ======================================================================
#ifndef Os_FilePathUtils_hpp_
#define Os_FilePathUtils_hpp_

#include <Fw/FPrimeBasicTypes.hpp>
#include <Fw/Types/StringBase.hpp>
#include <config/FppConstantsAc.hpp>

namespace Os {

//! \brief Utility for canonicalizing file paths and checking directory containment
//!
//! Provides standalone functions for resolving relative paths (collapsing `.` and `..` segments),
//! verifying that a resolved path falls within an allowed directory prefix, and taking the base
//! name of a path or joining a directory and a name. No function allocates memory.
//! These utilities can be used independently of SandboxedFile for any path-validation need.
//!
namespace FilePathUtils {

enum Status {
    VALID,            //!< Path is valid and within the allowed directory
    OUTSIDE_SANDBOX,  //!< Resolved path falls outside the allowed directory
    INVALID_PATH,     //!< Path is malformed or cannot be resolved
    TOO_LONG,         //!< Combined path length exceeds the output buffer size
};

//! Maximum supported path length for resolution buffers
static constexpr FwSizeType MAX_PATH_LENGTH = FileNameStringSize;

//! \brief Resolve a path by collapsing `.` and `..` segments
//!
//! Performs purely textual path resolution without filesystem access.
//! Handles `./`, `../`, and redundant `/` separators.
//! The result is always an absolute path; relative inputs are resolved
//! against the provided base directory.
//!
//! \param path: input path to resolve (may be relative or absolute)
//! \param baseDir: base directory for resolving relative paths (must be absolute, null-terminated;
//!                 ignored if path is absolute)
//! \param resolvedOut: output buffer for the resolved path
//! \param resolvedSize: size of the output buffer
//! \return VALID on success, INVALID_PATH if the path cannot be resolved, TOO_LONG if the buffer
//!         is too small
//!
Status resolvePath(const char* path, const char* baseDir, char* resolvedOut, FwSizeType resolvedSize);

//! \brief Resolve a path (Fw::StringBase overload)
//!
//! \param path: input path string
//! \param baseDir: base directory for relative paths
//! \param resolvedOut: output string (resized to hold result)
//! \return VALID on success, INVALID_PATH or TOO_LONG on failure
//!
Status resolvePath(const Fw::ConstStringBase& path, const Fw::ConstStringBase& baseDir, Fw::StringBase& resolvedOut);

//! \brief Resolve a path using CWD as the base for relative paths
//!
//! Convenience wrapper: relative paths are resolved against the process's
//! current working directory; absolute paths are resolved as-is.
//! Returns INVALID_PATH if CWD cannot be determined.
//!
//! \param path: input path to resolve (may be relative or absolute)
//! \param resolvedOut: output buffer for the resolved path
//! \param resolvedSize: size of the output buffer
//! \return VALID on success, INVALID_PATH or TOO_LONG on failure
//!
Status resolveFromCwd(const char* path, char* resolvedOut, FwSizeType resolvedSize);

//! \brief Resolve a directory path from CWD into the form checkContainment expects
//!
//! Resolves the directory like resolveFromCwd, then guarantees the result ends
//! with a trailing `/`, which checkContainment requires of its allowedDirectory
//! argument. Use this to build a sandbox root from a configured directory.
//!
//! \param path: input directory path (may be relative or absolute)
//! \param resolvedOut: output buffer for the canonical directory with trailing `/`
//! \param resolvedSize: size of the output buffer
//! \return VALID on success; INVALID_PATH if the path cannot be resolved or resolves
//!         to an empty string; TOO_LONG if the directory plus trailing `/` does not fit
//!
Status resolveDirectoryFromCwd(const char* path, char* resolvedOut, FwSizeType resolvedSize);

//! \brief Check whether an already-resolved path is within an allowed directory
//!
//! Both arguments must already be canonical absolute paths (output of resolvePath
//! or resolveFromCwd). Use this when you have already resolved paths and want to
//! check containment without redundant resolution.
//!
//! \param resolvedPath: canonical absolute path (output of resolvePath)
//! \param allowedDirectory: canonical allowed directory prefix (must end with `/`)
//! \return VALID if contained, OUTSIDE_SANDBOX or INVALID_PATH otherwise
//!
Status checkContainment(const char* resolvedPath, const char* allowedDirectory);

//! \brief Get the base name (final component) of a path
//!
//! Purely textual: the base name is the text after the last `/`, ignoring any
//! trailing `/` separators, so `/data/file.bin`, `/data/file.bin/` and
//! `/data/file.bin//` all give `file.bin`. A path without a `/` is its own base
//! name. `.` and `..` are not interpreted. The output is written only on success
//! and must not overlap the input.
//!
//! \param path: input path (null-terminated, shorter than MAX_PATH_LENGTH)
//! \param baseNameOut: output buffer for the base name
//! \param baseNameSize: size of the output buffer
//! \return VALID on success; INVALID_PATH if the path is empty, consists only of
//!         `/` separators, or is not terminated within MAX_PATH_LENGTH; TOO_LONG if
//!         the base name and its terminator do not fit in the output buffer
//!
Status baseName(const char* path, char* baseNameOut, FwSizeType baseNameSize);

//! \brief Get the base name of a path (Fw::StringBase overload)
//!
//! Same as the buffer form, bounded by the length of path and the capacity of
//! baseNameOut instead of MAX_PATH_LENGTH.
//!
//! \param path: input path string
//! \param baseNameOut: output string (must not be the same object as path)
//! \return VALID on success, INVALID_PATH or TOO_LONG on failure
//!
Status baseName(const Fw::ConstStringBase& path, Fw::StringBase& baseNameOut);

//! \brief Join a directory and a name as `<directory>/<name>`
//!
//! Purely textual: exactly one `/` separates the two parts. Trailing `/`
//! separators of the directory and leading `/` separators of the name are
//! dropped, so `/data`, `/data/` and `/data//` joined with `file.bin` all give
//! `/data/file.bin`; a directory made only of `/` is the root and gives
//! `/file.bin`. The name is otherwise copied unchanged (it may contain `/`).
//! The output is written only on success and must not overlap the inputs.
//!
//! \param directory: directory part (null-terminated, shorter than MAX_PATH_LENGTH)
//! \param name: name part (null-terminated, shorter than MAX_PATH_LENGTH)
//! \param joinedOut: output buffer for the joined path
//! \param joinedSize: size of the output buffer
//! \return VALID on success; INVALID_PATH if the directory is empty, the name is
//!         empty or consists only of `/` separators, or either is not terminated
//!         within MAX_PATH_LENGTH; TOO_LONG if the joined path and its terminator do
//!         not fit in the output buffer
//!
Status joinPath(const char* directory, const char* name, char* joinedOut, FwSizeType joinedSize);

//! \brief Join a directory and a name (Fw::StringBase overload)
//!
//! Same as the buffer form, bounded by the lengths of the inputs and the capacity
//! of joinedOut instead of MAX_PATH_LENGTH.
//!
//! \param directory: directory part
//! \param name: name part
//! \param joinedOut: output string (must not be the same object as either input)
//! \return VALID on success, INVALID_PATH or TOO_LONG on failure
//!
Status joinPath(const Fw::ConstStringBase& directory, const Fw::ConstStringBase& name, Fw::StringBase& joinedOut);

}  // namespace FilePathUtils
}  // namespace Os

#endif
