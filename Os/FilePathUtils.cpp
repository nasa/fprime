// ======================================================================
// \title Os/FilePathUtils.cpp
// \brief Implementation of file path utilities
// ======================================================================
#include <Fw/Types/Assert.hpp>
#include <Fw/Types/StringUtils.hpp>
#include <Os/FilePathUtils.hpp>
#include <Os/FileSystem.hpp>
#include <cstring>

namespace Os {
namespace FilePathUtils {

// Helper: validate that string_length did not return the buffer size
// (which indicates no null terminator was found — an invalid string).
static bool isValidCString(FwSizeType measuredLen, FwSizeType bufferLen) {
    return measuredLen < bufferLen;
}

// Helper: copy the raw (unresolved) absolute path into resolvedOut.
// If path is relative, it is prepended with baseDir.
static Status buildAbsolutePath(const char* path, const char* baseDir, char* resolvedOut, FwSizeType resolvedSize) {
    FW_ASSERT(path != nullptr);
    FW_ASSERT(resolvedOut != nullptr);

    if (path[0] != '/') {
        // Relative path: baseDir is required and must start with '/'
        if (baseDir == nullptr) {
            return INVALID_PATH;
        }
        const FwSizeType baseDirLen = Fw::StringUtils::string_length(baseDir, MAX_PATH_LENGTH);
        if (!isValidCString(baseDirLen, MAX_PATH_LENGTH)) {
            return INVALID_PATH;
        }
        if (baseDirLen == 0 || baseDir[0] != '/') {
            return INVALID_PATH;
        }
        const FwSizeType pathLen = Fw::StringUtils::string_length(path, MAX_PATH_LENGTH);
        if (!isValidCString(pathLen, MAX_PATH_LENGTH)) {
            return INVALID_PATH;
        }
        const FwSizeType needsSlash = (baseDir[baseDirLen - 1] != '/') ? 1 : 0;
        if ((baseDirLen + needsSlash + pathLen + 1) > resolvedSize) {
            return TOO_LONG;
        }
        (void)std::memcpy(resolvedOut, baseDir, baseDirLen);
        FwSizeType pos = baseDirLen;
        if (needsSlash) {
            resolvedOut[pos++] = '/';
        }
        (void)std::memcpy(&resolvedOut[pos], path, pathLen);
        pos += pathLen;
        resolvedOut[pos] = '\0';
    } else {
        const FwSizeType pathLen = Fw::StringUtils::string_length(path, MAX_PATH_LENGTH);
        if (!isValidCString(pathLen, MAX_PATH_LENGTH)) {
            return INVALID_PATH;
        }
        if (pathLen + 1 > resolvedSize) {
            return TOO_LONG;
        }
        (void)std::memcpy(resolvedOut, path, pathLen + 1);
    }
    return VALID;
}

// Helper: resolve `.`, `..`, and `//` in place within resolvedOut.
//
// Algorithm: single-pass using read (readPos) and write (writePos) pointers
// on the same buffer. Since resolving only shrinks or maintains length,
// writePos <= readPos always holds, making memmove safe for overlapping regions.
//
// For each path segment between '/' separators:
//   - Empty or `.` segments are skipped (no-op)
//   - `..` segments back up writePos to the previous '/'
//   - Normal segments are shifted left (via memmove) to writePos
static Status resolveInPlace(char* resolvedOut) {
    FW_ASSERT(resolvedOut != nullptr);
    FW_ASSERT(resolvedOut[0] == '/');

    const FwSizeType pathLength = Fw::StringUtils::string_length(resolvedOut, MAX_PATH_LENGTH);
    if (!isValidCString(pathLength, MAX_PATH_LENGTH)) {
        return INVALID_PATH;
    }

    FwSizeType writePos = 1;  // position past root '/'

    for (FwSizeType readPos = 1; readPos <= pathLength;) {
        // Mark start of current segment
        FwSizeType segStart = readPos;

        // Scan forward to find the end of this segment (next '/' or end of string)
        for (; readPos < pathLength && resolvedOut[readPos] != '/'; readPos++) {
        }
        FwSizeType segLen = readPos - segStart;

        // Advance readPos past the '/' separator (or force exit at end)
        if (readPos < pathLength) {
            readPos++;
        } else {
            readPos = pathLength + 1;
        }

        // Skip empty segments (caused by consecutive slashes like "//")
        if (segLen == 0) {
            continue;
        }
        // Skip `.` segments (current directory, no-op)
        if (segLen == 1 && resolvedOut[segStart] == '.') {
            continue;
        }
        // Handle `..` segments by backing up to the previous directory
        if (segLen == 2 && resolvedOut[segStart] == '.' && resolvedOut[segStart + 1] == '.') {
            if (writePos > 1) {
                writePos--;
                for (; writePos > 1 && resolvedOut[writePos - 1] != '/'; writePos--) {
                }
            }
            continue;
        }

        // Normal segment: shift left to writePos
        (void)std::memmove(&resolvedOut[writePos], &resolvedOut[segStart], segLen);
        writePos += segLen;
        resolvedOut[writePos++] = '/';
    }

    // Remove trailing '/' (unless path is root "/")
    if (writePos > 1) {
        writePos--;
    }
    resolvedOut[writePos] = '\0';
    return VALID;
}

Status resolvePath(const char* path, const char* baseDir, char* resolvedOut, FwSizeType resolvedSize) {
    FW_ASSERT(resolvedOut != nullptr);
    if (path == nullptr || path[0] == '\0') {
        return INVALID_PATH;
    }

    const Status buildStatus = buildAbsolutePath(path, baseDir, resolvedOut, resolvedSize);
    if (buildStatus != VALID) {
        return buildStatus;
    }
    return resolveInPlace(resolvedOut);
}

Status resolvePath(const Fw::ConstStringBase& path, const Fw::ConstStringBase& baseDir, Fw::StringBase& resolvedOut) {
    // SAFETY: write directly into resolvedOut's internal buffer to avoid a temporary copy.
    // StringBase::toChar() returns a pointer to the internal buffer, and resolvePath always
    // null-terminates the output, keeping the StringBase in a valid state.
    char* outBuffer = const_cast<char*>(resolvedOut.toChar());
    // Cap at MAX_PATH_LENGTH so resolveInPlace's string_length scan stays consistent
    const FwSizeType capacity = static_cast<FwSizeType>(resolvedOut.getCapacity());
    const FwSizeType resolvedSize = (capacity > MAX_PATH_LENGTH) ? MAX_PATH_LENGTH : capacity;
    return resolvePath(path.toChar(), baseDir.toChar(), outBuffer, resolvedSize);
}

Status resolveFromCwd(const char* path, char* resolvedOut, FwSizeType resolvedSize) {
    FW_ASSERT(path != nullptr);
    FW_ASSERT(resolvedOut != nullptr);

    if (path[0] != '/') {
        char cwdBuffer[MAX_PATH_LENGTH];
        const Os::FileSystem::Status cwdStatus = Os::FileSystem::getWorkingDirectory(cwdBuffer, MAX_PATH_LENGTH);
        if (cwdStatus != Os::FileSystem::Status::OP_OK) {
            return INVALID_PATH;
        }
        return resolvePath(path, cwdBuffer, resolvedOut, resolvedSize);
    }
    return resolvePath(path, "/", resolvedOut, resolvedSize);
}

Status resolveDirectoryFromCwd(const char* path, char* resolvedOut, FwSizeType resolvedSize) {
    FW_ASSERT(path != nullptr);
    FW_ASSERT(resolvedOut != nullptr);

    const Status status = resolveFromCwd(path, resolvedOut, resolvedSize);
    if (status != VALID) {
        return status;
    }
    const FwSizeType len = Fw::StringUtils::string_length(resolvedOut, resolvedSize);
    if (len == 0) {
        return INVALID_PATH;
    }
    if (resolvedOut[len - 1] != '/') {
        // Need room for the '/' and the terminator
        if (len + 2 > resolvedSize) {
            return TOO_LONG;
        }
        resolvedOut[len] = '/';
        resolvedOut[len + 1] = '\0';
    }
    return VALID;
}

// Internal containment check on already-resolved paths.
// Verifies that resolvedPath starts with allowedDirectory as a prefix,
// and that the match occurs at a `/` boundary.
Status checkContainment(const char* resolvedPath, const char* allowedDirectory) {
    FW_ASSERT(resolvedPath != nullptr);
    FW_ASSERT(allowedDirectory != nullptr);

    const FwSizeType allowedLen = Fw::StringUtils::string_length(allowedDirectory, MAX_PATH_LENGTH);
    const FwSizeType pathLen = Fw::StringUtils::string_length(resolvedPath, MAX_PATH_LENGTH);

    if (!isValidCString(allowedLen, MAX_PATH_LENGTH) || !isValidCString(pathLen, MAX_PATH_LENGTH)) {
        return INVALID_PATH;
    }
    if (allowedLen == 0 || pathLen == 0) {
        return OUTSIDE_SANDBOX;
    }
    if (allowedDirectory[allowedLen - 1] != '/') {
        return OUTSIDE_SANDBOX;
    }

    // Special case: path equals the allowed directory without trailing '/'.
    // e.g. path="/data/uplink" matches allowedDirectory="/data/uplink/"
    // This is valid because the path IS the sandbox directory itself.
    if (pathLen == allowedLen - 1 && std::memcmp(resolvedPath, allowedDirectory, pathLen) == 0) {
        return VALID;
    }

    // Normal case: path must be at least as long as allowed and start with it
    if (pathLen < allowedLen) {
        return OUTSIDE_SANDBOX;
    }
    if (std::memcmp(resolvedPath, allowedDirectory, allowedLen) != 0) {
        return OUTSIDE_SANDBOX;
    }
    return VALID;
}

// Helper: base name of path[0..pathLen) written to baseNameOut.
static Status baseNameOfLength(const char* path, FwSizeType pathLen, char* baseNameOut, FwSizeType baseNameSize) {
    FW_ASSERT(path != nullptr);
    FW_ASSERT(baseNameOut != nullptr);

    // Drop trailing separators
    FwSizeType end = pathLen;
    for (FwSizeType i = pathLen; (i > 0) && (path[i - 1] == '/'); i--) {
        end = i - 1;
    }
    if (end == 0) {
        return INVALID_PATH;
    }
    // Back up to the character after the last remaining separator
    FwSizeType start = end;
    for (FwSizeType i = end; (i > 0) && (path[i - 1] != '/'); i--) {
        start = i - 1;
    }
    const FwSizeType nameLen = end - start;
    if (nameLen >= baseNameSize) {
        return TOO_LONG;
    }
    (void)std::memcpy(baseNameOut, &path[start], nameLen);
    baseNameOut[nameLen] = '\0';
    return VALID;
}

// Helper: join directory[0..directoryLen) and name[0..nameLen) into joinedOut.
static Status joinOfLength(const char* directory,
                           FwSizeType directoryLen,
                           const char* name,
                           FwSizeType nameLen,
                           char* joinedOut,
                           FwSizeType joinedSize) {
    FW_ASSERT(directory != nullptr);
    FW_ASSERT(name != nullptr);
    FW_ASSERT(joinedOut != nullptr);

    if (directoryLen == 0) {
        return INVALID_PATH;
    }
    // Drop trailing separators of the directory; nothing left means the root directory
    FwSizeType dirEnd = directoryLen;
    for (FwSizeType i = directoryLen; (i > 0) && (directory[i - 1] == '/'); i--) {
        dirEnd = i - 1;
    }
    // Drop leading separators of the name
    FwSizeType nameStart = 0;
    for (FwSizeType i = 0; (i < nameLen) && (name[i] == '/'); i++) {
        nameStart = i + 1;
    }
    const FwSizeType keptNameLen = nameLen - nameStart;
    if (keptNameLen == 0) {
        return INVALID_PATH;
    }
    // Compare by subtraction so the sum of the lengths cannot overflow
    const FwSizeType separatorAndTerminator = 2;
    if ((joinedSize < separatorAndTerminator) || (dirEnd > (joinedSize - separatorAndTerminator)) ||
        (keptNameLen > (joinedSize - separatorAndTerminator - dirEnd))) {
        return TOO_LONG;
    }
    (void)std::memcpy(joinedOut, directory, dirEnd);
    joinedOut[dirEnd] = '/';
    (void)std::memcpy(&joinedOut[dirEnd + 1], &name[nameStart], keptNameLen);
    joinedOut[dirEnd + 1 + keptNameLen] = '\0';
    return VALID;
}

Status baseName(const char* path, char* baseNameOut, FwSizeType baseNameSize) {
    FW_ASSERT(path != nullptr);
    FW_ASSERT(baseNameOut != nullptr);

    const FwSizeType pathLen = Fw::StringUtils::string_length(path, MAX_PATH_LENGTH);
    if (!isValidCString(pathLen, MAX_PATH_LENGTH)) {
        return INVALID_PATH;
    }
    return baseNameOfLength(path, pathLen, baseNameOut, baseNameSize);
}

Status baseName(const Fw::ConstStringBase& path, Fw::StringBase& baseNameOut) {
    // SAFETY: write directly into baseNameOut's internal buffer to avoid a temporary copy.
    // baseNameOfLength writes only on success and always null-terminates what it writes.
    char* outBuffer = const_cast<char*>(baseNameOut.toChar());
    FW_ASSERT(outBuffer != path.toChar());
    return baseNameOfLength(path.toChar(), static_cast<FwSizeType>(path.length()), outBuffer,
                            static_cast<FwSizeType>(baseNameOut.getCapacity()));
}

Status joinPath(const char* directory, const char* name, char* joinedOut, FwSizeType joinedSize) {
    FW_ASSERT(directory != nullptr);
    FW_ASSERT(name != nullptr);
    FW_ASSERT(joinedOut != nullptr);

    const FwSizeType directoryLen = Fw::StringUtils::string_length(directory, MAX_PATH_LENGTH);
    const FwSizeType nameLen = Fw::StringUtils::string_length(name, MAX_PATH_LENGTH);
    if (!isValidCString(directoryLen, MAX_PATH_LENGTH) || !isValidCString(nameLen, MAX_PATH_LENGTH)) {
        return INVALID_PATH;
    }
    return joinOfLength(directory, directoryLen, name, nameLen, joinedOut, joinedSize);
}

Status joinPath(const Fw::ConstStringBase& directory, const Fw::ConstStringBase& name, Fw::StringBase& joinedOut) {
    // SAFETY: write directly into joinedOut's internal buffer to avoid a temporary copy.
    // joinOfLength writes only on success and always null-terminates what it writes.
    char* outBuffer = const_cast<char*>(joinedOut.toChar());
    FW_ASSERT(outBuffer != directory.toChar());
    FW_ASSERT(outBuffer != name.toChar());
    return joinOfLength(directory.toChar(), static_cast<FwSizeType>(directory.length()), name.toChar(),
                        static_cast<FwSizeType>(name.length()), outBuffer,
                        static_cast<FwSizeType>(joinedOut.getCapacity()));
}

}  // namespace FilePathUtils
}  // namespace Os
