// ======================================================================

// \title  DpCatalog.cpp
// \author tcanham
// \brief  cpp file for DpCatalog component implementation class
// ======================================================================

#include "Svc/DpCatalog/DpCatalog.hpp"
#include "Fw/Dp/DpContainer.hpp"
#include "Fw/FPrimeBasicTypes.hpp"

#include <new>  // placement new
#include "Fw/Types/StringUtils.hpp"
#include "Os/File.hpp"
#include "Os/FileSystem.hpp"
#include "Utils/Hash/Hash.hpp"

namespace Svc {
static_assert(DP_MAX_DIRECTORIES > 0, "Configuration DP_MAX_DIRECTORIES must be positive");
static_assert(DP_MAX_FILES > 0, "Configuration DP_MAX_FILES must be positive");
static_assert(DP_STATE_FILE_MAX_RECORDS_PER_SLOT > 0,
              "Configuration DP_STATE_FILE_MAX_RECORDS_PER_SLOT must be positive");
// maxStateFileRecords() and maxStateFileSize() multiply the constant by the number of record slots, which is
// at most DP_MAX_FILES, and by the size of a record
static_assert(DP_STATE_FILE_MAX_RECORDS_PER_SLOT <=
                  std::numeric_limits<FwSizeType>::max() /
                      (static_cast<FwSizeType>(DP_MAX_FILES) * (sizeof(FwIndexType) + DpRecord::SERIALIZED_SIZE)),
              "Configuration DP_STATE_FILE_MAX_RECORDS_PER_SLOT overflows the state file size limit");

// ----------------------------------------------------------------------
// Component construction and destruction
// ----------------------------------------------------------------------

DpCatalog ::DpCatalog(const char* const compName) : DpCatalogComponentBase(compName) {
    // Members are default-initialized via in-class initializers in the header.
}

void DpCatalog::configure(const Fw::ExternalArray<Fw::FileNameString>& directories,
                          Fw::FileNameString& stateFile,
                          FwEnumStoreType memId,
                          Fw::MemAllocator& allocator) {
    const FwSizeType numDirs = directories.getSize();
    // Do some assertion checks
    FW_ASSERT(numDirs <= DP_MAX_DIRECTORIES, static_cast<FwAssertArgType>(numDirs));

    this->m_stateFile = stateFile;

    // Request memory for state file data storage.
    // RedBlackTreeSet storage is allocated as a member variable, so we only need
    // to allocate memory for the state file tracking array.
    static const FwSizeType slotSize = sizeof(DpDstateFileEntry);
    this->m_memSize = DP_MAX_FILES * slotSize;
    bool notUsed;  // we don't need to recover the catalog.
    // request memory. this->m_memSize will be modified if there is less than we requested
    this->m_memPtr = allocator.allocate(memId, this->m_memSize, notUsed);

    // Initialize if there is enough room for at least one record and memory was allocated
    if ((this->m_memSize >= slotSize) and (this->m_memPtr != nullptr)) {
        // set the number of available record slots based on how much memory we actually got,
        // never exceeding the DP_MAX_FILES working arrays even if the allocator returned more
        // memory than was requested
        const FwSizeType allocatedSlots = this->m_memSize / slotSize;
        this->m_numDpSlots = (allocatedSlots < DP_MAX_FILES) ? allocatedSlots : DP_MAX_FILES;
        // Initialize the catalog
        this->resetCatalog();
        // assign pointer for the state file storage
        this->m_stateFileData = static_cast<DpDstateFileEntry*>(this->m_memPtr);
    } else {
        // if we don't have enough memory, set the number of records
        // to zero for later detection
        this->m_numDpSlots = 0;
    }

    // assign directory names
    for (FwSizeType dir = 0; dir < numDirs; dir++) {
        this->m_directories[dir] = directories[dir];
    }
    this->m_numDirectories = numDirs;

    // store allocator
    this->m_allocator = &allocator;
    this->m_allocatorId = memId;
    this->m_initialized = true;
}

void DpCatalog::configure(Fw::FileNameString directories[DP_MAX_DIRECTORIES],
                          FwSizeType numDirs,
                          Fw::FileNameString& stateFile,
                          FwEnumStoreType memId,
                          Fw::MemAllocator& allocator) {
    FW_ASSERT(numDirs <= DP_MAX_DIRECTORIES, static_cast<FwAssertArgType>(numDirs));
    const Fw::ExternalArray<Fw::FileNameString> directoryArray(directories, numDirs);
    this->configure(directoryArray, stateFile, memId, allocator);
}

void DpCatalog::resetCatalog() {
    // Clear the catalog
    this->m_dpCatalog.clear();
    // Clear transmission state
    this->m_hasCurrentXmit = false;
    // Reset counters
    this->m_pendingFiles = 0;
    this->m_pendingDpBytes = 0;
    // Mark the catalog as un-built
    this->m_catalogBuilt = false;
}

void DpCatalog::resetStateFileData() {
    // clear state file data
    for (FwSizeType slot = 0; slot < this->m_numDpSlots; slot++) {
        this->m_stateFileData[slot].used = false;
        this->m_stateFileData[slot].visited = false;
        (void)new (&this->m_stateFileData[slot].entry.record) DpRecord();
    }
    this->m_stateFileEntries = 0;
}

FwSizeType DpCatalog::maxStateFileRecords() const {
    return this->m_numDpSlots * DP_STATE_FILE_MAX_RECORDS_PER_SLOT;
}

FwSizeType DpCatalog::maxStateFileSize() const {
    const FwSizeType recordSize = sizeof(FwIndexType) + DpRecord::SERIALIZED_SIZE;
    return this->maxStateFileRecords() * recordSize;
}

Fw::CmdResponse DpCatalog::loadStateFile() {
    // counts the records read; stays zero when there is no file
    FwSizeType recordsRead = 0;
    const Fw::CmdResponse response = this->readStateFile(recordsRead);
    if (response == Fw::CmdResponse::OK) {
        this->m_recordsInStateFile = recordsRead;
    } else if (this->m_recordsInStateFile < recordsRead) {
        // A failed load read only part of the file, none of it if the file could not be opened. The file
        // is unchanged, so the count from before the load still holds: the larger of the two is kept,
        // and recordFileState stops appending when it reaches the record limit
        this->m_recordsInStateFile = recordsRead;
    }
    return response;
}

Fw::CmdResponse DpCatalog::readStateFile(FwSizeType& recordsRead) {
    FW_ASSERT(this->m_stateFileData != nullptr);
    recordsRead = 0;

    // Make sure that a file was specified
    if (this->m_stateFile.length() == 0) {
        this->log_WARNING_LO_NoStateFileSpecified();
        return Fw::CmdResponse::OK;
    }

    // buffer for reading entries

    BYTE buffer[sizeof(FwIndexType) + DpRecord::SERIALIZED_SIZE];
    Fw::ExternalSerializeBuffer entryBuffer(buffer, sizeof(buffer));

    // open the state file
    Os::File stateFile;
    Os::File::Status stat = stateFile.open(this->m_stateFile.toChar(), Os::File::OPEN_READ);
    if (stat == Os::File::DOESNT_EXIST) {
        // A missing state file is expected on first boot and is not an error
        this->log_WARNING_LO_NoStateFile(this->m_stateFile);
        return Fw::CmdResponse::OK;
    }
    if (stat != Os::File::OP_OK) {
        this->log_WARNING_HI_StateFileOpenError(this->m_stateFile, stat);
        return Fw::CmdResponse::EXECUTION_ERROR;
    }

    FwSizeType fileSize = 0;
    stat = stateFile.size(fileSize);
    if (stat != Os::File::OP_OK) {
        this->log_WARNING_HI_StateFileReadError(this->m_stateFile, stat, 0);
        stateFile.close();
        return Fw::CmdResponse::EXECUTION_ERROR;
    }

    FwSizeType fileLoc = 0;
    this->m_stateFileEntries = 0;
    this->log_WARNING_HI_StateFileDirectoryInvalid_ThrottleClear();

    // A product may have several records (a priority change, then its completion); the last one
    // read wins, so the walk is bounded by the record count rather than the slot count
    const FwSizeType fileRecords = fileSize / static_cast<FwSizeType>(sizeof(buffer)) + 1;
    // The file is read on this thread, so the number of records read is also limited, whatever size
    // the file reports. One read past the limit tells a file that ends there from a larger one.
    const FwSizeType recordLimit = this->maxStateFileRecords();
    const FwSizeType maxReads = (fileRecords <= recordLimit) ? fileRecords : (recordLimit + 1);
    for (FwSizeType record = 0; record < maxReads; record++) {
        FwSizeType size = static_cast<FwSizeType>(sizeof(buffer));
        // read the directory index
        stat = stateFile.read(buffer, size);
        if (stat != Os::File::OP_OK) {
            this->log_WARNING_HI_StateFileReadError(this->m_stateFile, stat, static_cast<I32>(fileLoc));
            stateFile.close();
            return Fw::CmdResponse::EXECUTION_ERROR;
        }

        if (0 == size) {
            // no more entries
            break;
        }

        if (record == recordLimit) {
            // the file holds data past the last record that is read
            this->log_WARNING_HI_StateFileTooLarge(this->m_stateFile, fileSize, this->maxStateFileSize());
            stateFile.close();
            return Fw::CmdResponse::EXECUTION_ERROR;
        }

        // check to see if the full entry was read. If not,
        // abandon it and finish. We can at least operate on
        // the entries that were read.
        if (size != sizeof(buffer)) {
            this->log_WARNING_HI_StateFileTruncated(this->m_stateFile, static_cast<I32>(fileLoc),
                                                    static_cast<I32>(size));
            stateFile.close();
            return Fw::CmdResponse::OK;
        }

        // a whole record is in the file, whether or not it is applied below
        recordsRead++;

        // reset the buffer for deserializing the entry
        Fw::SerializeStatus serStat = entryBuffer.setBuffLen(static_cast<Fw::Serializable::SizeType>(size));
        // should always fit
        FW_ASSERT(Fw::FW_SERIALIZE_OK == serStat, serStat);
        entryBuffer.resetDeser();

        // deserialization after this point should always work, since
        // the source buffer was specifically sized to hold the data

        // Deserialize the file directory index. If an error occurs processing the file,
        // generate event and return EXECUTION_ERROR.
        DpStateEntry fileEntry{};
        Fw::SerializeStatus status = entryBuffer.deserializeTo(fileEntry.dir);
        if (status != Fw::FW_SERIALIZE_OK) {
            this->log_WARNING_HI_FileCorruptedDataError(this->m_stateFile, static_cast<I32>(status));
            stateFile.close();
            return Fw::CmdResponse::EXECUTION_ERROR;
        }
        status = entryBuffer.deserializeTo(fileEntry.record);
        if (status != Fw::FW_SERIALIZE_OK) {
            this->log_WARNING_HI_FileCorruptedDataError(this->m_stateFile, static_cast<I32>(status));
            stateFile.close();
            return Fw::CmdResponse::EXECUTION_ERROR;
        }

        // A record whose directory is not configured (the directory list changed, or the file is corrupt) names a
        // file this configuration cannot locate. Skip it so that every loaded record has a valid directory index
        if ((fileEntry.dir < 0) || (fileEntry.dir >= static_cast<FwIndexType>(this->m_numDirectories))) {
            this->log_WARNING_HI_StateFileDirectoryInvalid(this->m_stateFile, static_cast<I32>(fileLoc), fileEntry.dir);
            fileLoc += size;
            continue;
        }

        const FwSizeType slot = this->findStateFileSlot(fileEntry);
        if (slot == this->m_stateFileEntries) {
            if (this->m_stateFileEntries >= this->m_numDpSlots) {
                // no slot for another product; later records for products that have a slot still apply
                fileLoc += size;
                continue;
            }
            this->m_stateFileEntries++;
        }
        this->m_stateFileData[slot].entry = fileEntry;
        this->m_stateFileData[slot].used = true;
        this->m_stateFileData[slot].visited = false;

        // increment the file location
        fileLoc += size;
    }
    stateFile.close();
    return Fw::CmdResponse::OK;
}

void DpCatalog::getFileState(DpStateEntry& entry) {
    FW_ASSERT(this->m_stateFileData != nullptr);
    const FwSizeType line = this->findStateFileSlot(entry);
    if (line < this->m_stateFileEntries) {
        // a recorded priority differs from the file header only if SET_DP_PRIORITY changed it
        entry.record.set_priority(this->m_stateFileData[line].entry.record.get_priority());
        // update the transmitted state
        entry.record.set_state(this->m_stateFileData[line].entry.record.get_state());
        entry.record.set_blocks(this->m_stateFileData[line].entry.record.get_blocks());
        // mark it as visited for later pruning if necessary
        this->m_stateFileData[line].visited = true;
    }
}

FwSizeType DpCatalog::findStateFileSlot(const DpStateEntry& entry) const {
    FW_ASSERT(this->m_stateFileData != nullptr);
    for (FwSizeType line = 0; line < this->m_stateFileEntries; line++) {
        if (this->m_stateFileData[line].entry.isSameProduct(entry)) {
            return line;
        }
    }
    return this->m_stateFileEntries;
}

FwSizeType DpCatalog::findStateFileSlotByIdentity(FwDpIdType id, U32 tSec, U32 tSub) const {
    FW_ASSERT(this->m_stateFileData != nullptr);
    for (FwSizeType line = 0; line < this->m_stateFileEntries; line++) {
        if (this->m_stateFileData[line].entry.hasIdentity(id, tSec, tSub)) {
            return line;
        }
    }
    return this->m_stateFileEntries;
}

DpCatalog_StateFileUpdateStatus DpCatalog::updateStateFileData(const DpStateEntry& entry) {
    FwSizeType slot = this->findStateFileSlot(entry);
    if (slot == this->m_stateFileEntries) {
        // outside a catalog build, a slot not visited by the last build is for a file that is gone
        for (FwSizeType line = 0; line < this->m_stateFileEntries; line++) {
            if (not this->m_stateFileData[line].visited) {
                slot = line;
                break;
            }
        }
    }
    if (slot == this->m_stateFileEntries) {
        if (this->m_stateFileEntries >= this->m_numDpSlots) {
            // only worth reporting when the state is kept in a state file
            if (this->m_stateFile.length() > 0) {
                this->log_WARNING_HI_StateFileFull(entry.record.get_id(), entry.record.get_tSec(),
                                                   entry.record.get_tSub());
            }
            return DpCatalog_StateFileUpdateStatus::FULL;
        }
        this->m_stateFileEntries++;
    }
    this->m_stateFileData[slot].entry = entry;
    this->m_stateFileData[slot].used = true;
    this->m_stateFileData[slot].visited = true;
    return DpCatalog_StateFileUpdateStatus::RECORDED;
}

DpCatalog_StateFileWriteStatus DpCatalog::pruneAndWriteStateFile() {
    FW_ASSERT(this->m_stateFileData != nullptr);

    // There is a chance that a data product file can disappear after
    // the state file is written from the last catalog build and transmit.
    // This function will walk the state file data and write back only
    // the entries that were visited during the last catalog build. This will
    // remove any entries that are no longer valid.

    // open the state file
    Os::File stateFile;
    // we open it as a new file so we don't accumulate invalid entries
    Os::File::Status stat =
        stateFile.open(this->m_stateFile.toChar(), Os::File::OPEN_CREATE, Os::FileInterface::OVERWRITE);

    if (stat != Os::File::OP_OK) {
        this->log_WARNING_HI_StateFileOpenError(this->m_stateFile, stat);
        return DpCatalog_StateFileWriteStatus::OPEN_ERROR;
    }
    // the file was emptied by the open
    this->m_recordsInStateFile = 0;

    // buffer for writing entries
    BYTE buffer[sizeof(FwIndexType) + DpRecord::SERIALIZED_SIZE];
    Fw::ExternalSerializeBuffer entryBuffer(buffer, sizeof(buffer));

    // write entries to the state file
    for (FwSizeType entry = 0; entry < this->m_numDpSlots; entry++) {
        // only write entries that were used
        if ((this->m_stateFileData[entry].used) and (this->m_stateFileData[entry].visited)) {
            // reset the buffer for serializing the entry
            entryBuffer.resetSer();
            // serialize the file directory index
            Fw::SerializeStatus serStat = entryBuffer.serializeFrom(this->m_stateFileData[entry].entry.dir);
            // Should always fit
            FW_ASSERT(Fw::FW_SERIALIZE_OK == serStat, serStat);
            serStat = entryBuffer.serializeFrom(this->m_stateFileData[entry].entry.record);
            // Should always fit
            FW_ASSERT(Fw::FW_SERIALIZE_OK == serStat, serStat);
            // write the entry
            FwSizeType size = entryBuffer.getSize();
            // Protect against overflow
            stat = stateFile.write(buffer, size);
            // counted also when the write failed, since part of the record may be in the file
            this->m_recordsInStateFile++;
            if (stat != Os::File::OP_OK) {
                this->log_WARNING_HI_StateFileWriteError(this->m_stateFile, stat);
                stateFile.close();
                // the file holds only part of the state file data until it is rewritten
                this->m_stateFileIncomplete = true;
                return DpCatalog_StateFileWriteStatus::WRITE_ERROR;
            }
        }
    }

    // close the state file
    stateFile.close();
    this->m_stateFileIncomplete = false;
    return DpCatalog_StateFileWriteStatus::WRITTEN;
}

void DpCatalog::appendFileState(const DpStateEntry& entry) {
    FW_ASSERT(this->m_stateFileData != nullptr);
    FW_ASSERT(entry.dir < static_cast<FwIndexType>(this->m_numDirectories), static_cast<FwAssertArgType>(entry.dir),
              static_cast<FwAssertArgType>(this->m_numDirectories));

    // We will append state to the existing state file

    // open the state file
    Os::File stateFile;
    // open for append; the records already in the file are kept
    Os::File::Status stat = stateFile.open(this->m_stateFile.toChar(), Os::File::OPEN_APPEND);
    if (stat != Os::File::OP_OK) {
        this->log_WARNING_HI_StateFileOpenError(this->m_stateFile, stat);
        return;
    }

    // buffer for writing entries
    BYTE buffer[sizeof(FwIndexType) + DpRecord::SERIALIZED_SIZE];
    Fw::ExternalSerializeBuffer entryBuffer(buffer, sizeof(buffer));
    // reset the buffer for serializing the entry
    entryBuffer.resetSer();
    // serialize the file directory index
    Fw::SerializeStatus serStat = entryBuffer.serializeFrom(entry.dir);
    // should fit
    FW_ASSERT(serStat == Fw::FW_SERIALIZE_OK, serStat);
    serStat = entryBuffer.serializeFrom(entry.record);
    // should fit
    FW_ASSERT(serStat == Fw::FW_SERIALIZE_OK, serStat);
    // write the entry
    FwSizeType size = entryBuffer.getSize();
    stat = stateFile.write(buffer, size);
    // counted also when the write failed, since part of the record may be in the file
    this->m_recordsInStateFile++;
    if (stat != Os::File::OP_OK) {
        stateFile.close();
        this->log_WARNING_HI_StateFileWriteError(this->m_stateFile, stat);
        return;
    }

    // close the state file
    stateFile.close();
}

void DpCatalog::recordFileState(const DpStateEntry& entry, DpCatalog_StateFileUpdateStatus updateStatus) {
    // The last load of the state file failed (for example it was refused as too large), and this
    // completion belongs to a catalog built earlier. The state file data does not describe the file, so
    // the file is not rewritten from it: the record is appended, and the file is otherwise left as it is.
    // At the record limit there is nothing left that keeps the file loadable, so the record is not
    // written and the completion is reported.
    if (not this->m_stateFileLoaded) {
        if (this->m_recordsInStateFile < this->maxStateFileRecords()) {
            this->appendFileState(entry);
        } else {
            this->log_WARNING_HI_StateFileRecordNotAppended(this->m_stateFile, entry.record.get_id(),
                                                            entry.record.get_tSec(), entry.record.get_tSub());
        }
        return;
    }
    // loadStateFile refuses a file that holds more than maxStateFileRecords() records. Each completed
    // transmission appends a record, so the file is rewritten before an append would pass that limit:
    // the component never writes a file that it would refuse to load. The file is also rewritten when
    // the last rewrite failed on a write and left only part of the state file data in it.
    const bool atLimit = (this->m_recordsInStateFile >= this->maxStateFileRecords());
    if ((not atLimit) && (not this->m_stateFileIncomplete)) {
        this->appendFileState(entry);
        return;
    }
    // The rewrite holds one record per product in the state file data, so it holds this entry when the
    // state file data has a slot for it. A failed rewrite is reported by event and nothing is appended;
    // the state stays in the state file data, and the next completion tries the rewrite again: after a
    // failed open the record count is unchanged, and after a failed write the file is marked incomplete.
    const DpCatalog_StateFileWriteStatus writeStatus = this->pruneAndWriteStateFile();
    if (writeStatus != DpCatalog_StateFileWriteStatus::WRITTEN) {
        // pruneAndWriteStateFile reported the open or write error, as appendFileState does for an append;
        // this event says that it was the rewrite that failed
        this->log_WARNING_HI_StateFileRewriteFailed(this->m_stateFile, entry.record.get_id(), entry.record.get_tSec(),
                                                    entry.record.get_tSub());
        return;
    }
    if ((updateStatus == DpCatalog_StateFileUpdateStatus::FULL) &&
        (this->m_recordsInStateFile < this->maxStateFileRecords())) {
        // no slot holds this entry (reported with StateFileFull), so the rewrite left it out
        this->appendFileState(entry);
    }
}

Fw::CmdResponse DpCatalog::doCatalogBuild() {
    // check initialization
    if (not this->checkInit()) {
        return Fw::CmdResponse::EXECUTION_ERROR;
    }

    // check that initialization got memory
    if (0 == this->m_numDpSlots) {
        this->log_WARNING_HI_NoDpMemory();
        return Fw::CmdResponse::EXECUTION_ERROR;
    }

    // make sure a downlink is not in progress
    if (this->m_xmitInProgress) {
        this->log_WARNING_LO_DpXmitInProgress();
        return Fw::CmdResponse::EXECUTION_ERROR;
    }

    // reset state file data
    this->resetStateFileData();

    // load state data from file; proceeding on a failed load would later
    // overwrite the state file and destroy the transmit state it records
    Fw::CmdResponse response = this->loadStateFile();
    // After a failed load the state file data does not describe the file, so the file must not be
    // rewritten from it when a transmission from a catalog built earlier completes (recordFileState)
    this->m_stateFileLoaded = (response == Fw::CmdResponse::OK);
    if (response != Fw::CmdResponse::OK) {
        this->resetStateFileData();
        return response;
    }

    // reset catalog
    this->resetCatalog();

    // fill the catalog with DP files
    response = this->fillBinaryTree();
    if (response != Fw::CmdResponse::OK) {
        // clean up the catalog
        this->resetCatalog();
        this->resetStateFileData();
        return response;
    }

    // prune and rewrite the state file. A failure is reported by event; the file then holds the records
    // written before the failure (or the previous contents if it could not be opened), and the build
    // still completes from the catalog in memory
    (void)this->pruneAndWriteStateFile();

    this->log_ACTIVITY_HI_CatalogBuildComplete();

    // Flag so addToCat knows it is good to go
    this->m_catalogBuilt = true;

    return Fw::CmdResponse::OK;
}

Fw::CmdResponse DpCatalog::fillBinaryTree() {
    // keep cumulative number of files
    FwSizeType totalFiles = 0;

    // get file listings from file system
    // double bounds to appease static analysis
    for (FwSizeType dir = 0; dir < this->m_numDirectories && dir < static_cast<FwSizeType>(DP_MAX_DIRECTORIES); dir++) {
        // read in each directory and keep track of total
        this->log_ACTIVITY_LO_ProcessingDirectory(this->m_directories[dir]);
        FwSizeType filesProcessed = 0;

        Os::Directory dpDir;
        Os::Directory::Status status = dpDir.open(this->m_directories[dir].toChar(), Os::Directory::OpenMode::READ);
        if (status != Os::Directory::OP_OK) {
            this->log_WARNING_HI_DirectoryOpenError(this->m_directories[dir], status);
            return Fw::CmdResponse::EXECUTION_ERROR;
        }

        // bound the read loop by the number of entries in the directory
        FwSizeType fileCount = 0;
        status = dpDir.getFileCount(fileCount);
        if (status != Os::Directory::OP_OK) {
            this->log_WARNING_HI_DirectoryOpenError(this->m_directories[dir], status);
            return Fw::CmdResponse::EXECUTION_ERROR;
        }

        // read entries one at a time so non-DP files do not consume catalog slots
        Fw::String fileName;
        for (FwSizeType entry = 0; entry < fileCount; entry++) {
            status = dpDir.read(fileName);
            if (status == Os::Directory::NO_MORE_FILES) {
                break;
            }
            if (status != Os::Directory::OP_OK) {
                this->log_WARNING_HI_DirectoryOpenError(this->m_directories[dir], status);
                return Fw::CmdResponse::EXECUTION_ERROR;
            }

            // only consider files with the DP extension
            const FwSizeType fileNameLength = fileName.length();
            const FwSizeType dpExtLength = Fw::StringUtils::string_length(DP_EXT, sizeof(DP_EXT));
            const FwSignedSizeType loc =
                Fw::StringUtils::substring_find_last(fileName.toChar(), fileNameLength, DP_EXT, dpExtLength);

            // Only accept files whose final suffix is the data product extension
            if ((-1 == loc) || (static_cast<FwSizeType>(loc) + dpExtLength != fileNameLength)) {
                continue;
            }

            // stop if there is no free catalog slot for this DP file
            if ((totalFiles + filesProcessed) == this->m_numDpSlots) {
                break;
            }

            Fw::String fullFile;
            Fw::FormatStatus formatStatus =
                fullFile.format("%s/%s", this->m_directories[dir].toChar(), fileName.toChar());
            if (formatStatus != Fw::FormatStatus::SUCCESS) {
                this->log_WARNING_HI_FileNameFormatError(fileName,
                                                         static_cast<Fw::StringFormatStatus::T>(formatStatus));
                continue;
            }

            const ProcessFileStatus ret = processFile(fullFile, dir);
            if (ret == ProcessFileStatus::QUIT) {
                break;
            }

            if (ret == ProcessFileStatus::SUCCESS) {
                filesProcessed++;
            }

        }  // end for each file in a directory

        totalFiles += filesProcessed;

        this->log_ACTIVITY_HI_ProcessingDirectoryComplete(this->m_directories[dir], static_cast<U32>(totalFiles),
                                                          this->m_pendingFiles, this->m_pendingDpBytes);

        // check to see if catalog is full
        // that means generated products exceed the catalog size
        if (totalFiles == this->m_numDpSlots) {
            this->log_WARNING_HI_CatalogFull(this->m_directories[dir]);
            break;
        }
    }  // end for each directory

    return Fw::CmdResponse::OK;

}  // end fillBinaryTree()

FwSizeType DpCatalog::determineDirectory(const Fw::String& fullFile) {
    FW_ASSERT(this->m_numDirectories <= DP_MAX_DIRECTORIES, static_cast<FwAssertArgType>(this->m_numDirectories));
    // Grab the directory string (up until the final slash)
    // Could be found directly w/ a dirname func or regex
    FwSignedSizeType loc = Fw::StringUtils::substring_find_last(
        fullFile.toChar(), fullFile.length(), DIRECTORY_DELIMITER,
        Fw::StringUtils::string_length(DIRECTORY_DELIMITER, sizeof(DIRECTORY_DELIMITER)));

    // Seems like the logic works so long as the path styles match (i.e. relative vs absolute)
    // Full path resolution might be a worthwhile add

    // No directory delimiter found; return DP_MAX_DIRECTORIES to signal failure
    if (-1 == loc) {
        return DP_MAX_DIRECTORIES;
    }

    for (FwSizeType dir = 0; dir < this->m_numDirectories; dir++) {
        const Fw::FileNameString& dir_string = this->m_directories[dir];

        // Compare both strings up to location of final slash
        // StringUtils::substring_find will return zero if both paths agree
        // memory safe since both are fixed width strings
        // and loc is before the fixed width
        if ((dir_string.length() == static_cast<FwSizeType>(loc)) &&
            (Fw::StringUtils::substring_find(dir_string.toChar(), dir_string.length(), fullFile.toChar(),
                                             static_cast<FwSizeType>(loc)) == 0)) {
            return dir;
        }
    }

    // No directory matched
    return DP_MAX_DIRECTORIES;
}

DpCatalog::ProcessFileStatus DpCatalog::processFile(const Fw::String& fullFile, FwSizeType dir) {
    FW_ASSERT(dir < static_cast<FwSizeType>(DP_MAX_DIRECTORIES), static_cast<FwAssertArgType>(dir));
    // file class instance for processing files
    Os::File dpFile;

    // Working buffer for DP headers
    U8 dpBuff[Fw::DpContainer::MIN_PACKET_SIZE];  // Header buffer
    Fw::Buffer hdrBuff(dpBuff, sizeof(dpBuff));   // buffer for container header decoding
    Fw::DpContainer container;                    // container object for extracting header fields

    this->log_ACTIVITY_LO_ProcessingFile(fullFile);

    // A path longer than a file name string cannot name a data product file: reject it before it is opened
    if (fullFile.length() > Fw::FileNameString::STRING_SIZE) {
        this->log_WARNING_HI_FilePathTooLong(fullFile, fullFile.length());
        return ProcessFileStatus::FAILED;
    }

    // get file size
    FwSizeType fileSize = 0;
    Os::FileSystem::Status sizeStat = Os::FileSystem::getFileSize(fullFile.toChar(), fileSize);
    if (sizeStat != Os::FileSystem::OP_OK) {
        this->log_WARNING_HI_FileSizeError(fullFile, sizeStat);
        return ProcessFileStatus::FAILED;
    }

    if (fileSize < Fw::DpContainer::MIN_PACKET_SIZE) {
        this->log_WARNING_HI_FileReadError(fullFile, Os::File::BAD_SIZE);
        return ProcessFileStatus::FAILED;
    }

    Os::File::Status stat = dpFile.open(fullFile.toChar(), Os::File::OPEN_READ);
    if (stat != Os::File::OP_OK) {
        this->log_WARNING_HI_FileOpenError(fullFile, stat);
        return ProcessFileStatus::FAILED;
    }

    // Read DP header and header hash
    FwSizeType size = Fw::DpContainer::MIN_PACKET_SIZE;

    stat = dpFile.read(dpBuff, size);
    if (stat != Os::File::OP_OK) {
        this->log_WARNING_HI_FileReadError(fullFile, stat);
        dpFile.close();
        return ProcessFileStatus::FAILED;
    }

    // if full header and hashes aren't read, something's wrong with the file, so skip
    if (size != Fw::DpContainer::MIN_PACKET_SIZE) {
        this->log_WARNING_HI_FileReadError(fullFile, Os::File::BAD_SIZE);
        dpFile.close();
        return ProcessFileStatus::FAILED;
    }

    // if all is well, don't need the file any more
    dpFile.close();

    // give buffer to container instance
    container.setBuffer(hdrBuff);

    // make sure the header metadata matches its stored hash before trusting it
    Utils::HashBuffer storedHash;
    Utils::HashBuffer computedHash;
    Fw::Success::T hashStatus = container.checkHeaderHash(storedHash, computedHash);
    if (hashStatus != Fw::Success::SUCCESS) {
        this->log_WARNING_HI_FileHdrError(fullFile, DpHdrField::CRC, computedHash.asBigEndianU32(),
                                          storedHash.asBigEndianU32());
        return ProcessFileStatus::FAILED;
    }

    // reset header deserialization in the container
    Fw::SerializeStatus desStat = container.deserializeHeader();
    if (desStat != Fw::FW_SERIALIZE_OK) {
        this->log_WARNING_HI_FileHdrDesError(fullFile, desStat);
        return ProcessFileStatus::FAILED;
    }

    const FwSizeType dataSize = container.getDataSize();
    const FwSizeType expectedDataSize = fileSize - Fw::DpContainer::MIN_PACKET_SIZE;
    if (dataSize != expectedDataSize) {
        this->log_WARNING_HI_FileReadError(fullFile, Os::File::BAD_SIZE);
        return ProcessFileStatus::FAILED;
    }

    Fw::FileNameString canonicalFileName;
    Fw::FormatStatus canonicalFormatStatus =
        canonicalFileName.format(DP_FILENAME_FORMAT, this->m_directories[dir].toChar(), container.getId(),
                                 container.getTimeTag().getSeconds(), container.getTimeTag().getUSeconds());
    if (canonicalFormatStatus != Fw::FormatStatus::SUCCESS) {
        this->log_WARNING_HI_FileNameFormatError(fullFile,
                                                 static_cast<Fw::StringFormatStatus::T>(canonicalFormatStatus));
        return ProcessFileStatus::FAILED;
    }
    if (canonicalFileName != fullFile) {
        this->log_WARNING_HI_InvalidFileName(fullFile, canonicalFileName);
        return ProcessFileStatus::FAILED;
    }

    // add entry to catalog.
    DpStateEntry entry{};
    entry.dir = static_cast<FwIndexType>(dir);
    entry.record.set_id(container.getId());
    entry.record.set_priority(container.getPriority());
    entry.record.set_state(container.getState());
    entry.record.set_tSec(container.getTimeTag().getSeconds());
    entry.record.set_tSub(container.getTimeTag().getUSeconds());
    entry.record.set_size(static_cast<U64>(fileSize));

    // check the state file to see if there is transmit state
    this->getFileState(entry);

    // skip a file the state file records as already transmitted
    if (entry.record.get_state() == Fw::DpState::TRANSMITTED) {
        this->log_ACTIVITY_HI_DpFileSkipped(fullFile);
        return ProcessFileStatus::FAILED;
    }

    // a duplicate insert updates the tree in place; skip it so pending counters are not double-counted.
    // The sort key includes the priority, which SET_DP_PRIORITY may have changed since the file was
    // added, so a file already in the catalog is recognized by its stable identity, not by the key
    DpStateEntry existing{};
    if (this->findEntryByIdentity(entry, existing) == DpCatalog_EntryLookupStatus::FOUND) {
        this->log_DIAGNOSTIC_DpDuplicate(entry.record);
        return ProcessFileStatus::FAILED;
    }

    // make sure there is a free slot before inserting, so a full catalog is reported as such
    // and the entry is not left in the tree uncounted
    if (this->m_dpCatalog.getSize() >= this->m_numDpSlots) {
        this->log_WARNING_HI_DpCatalogFull(entry.record);
        return ProcessFileStatus::QUIT;
    }

    // insert into the sorted catalog. A free slot was verified above, so a failure here is a tree
    // error, not a full catalog
    bool inserted = this->insertEntry(entry);
    if (!inserted) {
        this->log_WARNING_HI_DpInsertError(entry.record);
        return ProcessFileStatus::QUIT;
    }

    // increment our counters
    this->m_pendingFiles++;
    this->m_pendingDpBytes += entry.record.get_size();

    this->log_ACTIVITY_HI_DpFileAdded(canonicalFileName);

    // No need to track iterator state - begin() always gives us the highest priority entry
    // and we remove entries as we transmit them

    return ProcessFileStatus::SUCCESS;
}

// ----------------------------------------------------------------------
// DpStateEntry Comparison Ops
// ----------------------------------------------------------------------
I8 DpCatalog::DpStateEntry::compareEntries(const DpStateEntry& left, const DpStateEntry& right) {
    // check priority. Lower is higher priority
    if (left.record.get_priority() < right.record.get_priority()) {
        return -1;
    } else if (left.record.get_priority() > right.record.get_priority()) {
        return 1;
    }

    // check time. Older is higher priority
    else if (left.record.get_tSec() < right.record.get_tSec()) {
        return -1;
    } else if (left.record.get_tSec() > right.record.get_tSec()) {
        return 1;
    }

    // check subsecond time. Older is higher priority
    else if (left.record.get_tSub() < right.record.get_tSub()) {
        return -1;
    } else if (left.record.get_tSub() > right.record.get_tSub()) {
        return 1;
    }

    // check ID. Lower is higher priority
    else if (left.record.get_id() < right.record.get_id()) {
        return -1;
    } else if (left.record.get_id() > right.record.get_id()) {
        return 1;
    }

    // check directory. A file of the same name in two configured directories is two products, and the
    // key includes the directory so that a priority change can never move one onto the other's key
    else if (left.dir < right.dir) {
        return -1;
    } else if (left.dir > right.dir) {
        return 1;
    }

    // all fields equal: the same product
    else {
        return 0;
    }
}

bool DpCatalog::DpStateEntry::hasIdentity(FwDpIdType id, U32 tSec, U32 tSub) const {
    return (this->record.get_id() == id) && (this->record.get_tSec() == tSec) && (this->record.get_tSub() == tSub);
}

bool DpCatalog::DpStateEntry::isSameProduct(const DpStateEntry& other) const {
    return (this->dir == other.dir) &&
           this->hasIdentity(other.record.get_id(), other.record.get_tSec(), other.record.get_tSub());
}

bool DpCatalog::DpStateEntry::operator==(const DpStateEntry& other) const {
    return compareEntries(*this, other) == 0;
}
bool DpCatalog::DpStateEntry::operator!=(const DpStateEntry& other) const {
    return compareEntries(*this, other) != 0;
}

bool DpCatalog::DpStateEntry::operator>(const DpStateEntry& other) const {
    return compareEntries(*this, other) > 0;
}
bool DpCatalog::DpStateEntry::operator<(const DpStateEntry& other) const {
    return compareEntries(*this, other) < 0;
}

bool DpCatalog::insertEntry(DpStateEntry& entry) {
    // Insert into the RedBlackTreeSet
    // The tree maintains sorting by priority, time, ID, and directory via DpStateEntry comparison operators
    Fw::Success status = this->m_dpCatalog.insert(entry);
    return (status == Fw::Success::SUCCESS);
}

void DpCatalog::sendNextEntry() {
    // Use xmit flag to break upon STOP_XMIT_CATALOG
    if (this->m_xmitInProgress != true) {
        return;
    }
    // A send is still in flight (START_XMIT_CATALOG after a STOP, before the file completed): its
    // fileDone resumes the walk, so do not re-send the entry that is still in the catalog (#5777)
    if (this->m_hasCurrentXmit) {
        return;
    }

    // Look for the next entry to send
    DpStateEntry entry;
    if (!this->findNextEntry(entry)) {
        // if no entry found, we are done
        this->m_xmitInProgress = false;
        this->log_ACTIVITY_HI_CatalogXmitCompleted(this->m_xmitBytes);
        this->dispatchWaitedResponse(Fw::CmdResponse::OK);
        return;
    }

    // Save current entry for fileDone_handler
    this->m_currentXmitEntry = entry;
    this->m_hasCurrentXmit = true;

    // Build file name based on the found entry
    FW_ASSERT((entry.dir >= 0) && (entry.dir < static_cast<FwIndexType>(this->m_numDirectories)),
              static_cast<FwAssertArgType>(entry.dir), static_cast<FwAssertArgType>(this->m_numDirectories));
    Fw::FormatStatus formatStatus =
        this->m_currXmitFileName.format(DP_FILENAME_FORMAT, this->m_directories[entry.dir].toChar(),
                                        entry.record.get_id(), entry.record.get_tSec(), entry.record.get_tSub());
    if (formatStatus != Fw::FormatStatus::SUCCESS) {
        this->log_WARNING_HI_FileNameFormatError(this->m_currXmitFileName,
                                                 static_cast<Fw::StringFormatStatus::T>(formatStatus));
        // No send is in flight, so no fileDone will arrive: abort the transmit
        // rather than leaving it wedged in progress
        this->abortXmit(Fw::CmdResponse::EXECUTION_ERROR);
        return;
    }
    this->log_ACTIVITY_LO_SendingProduct(this->m_currXmitFileName, static_cast<U32>(entry.record.get_size()),
                                         entry.record.get_priority());
    Svc::SendFileResponse resp = this->fileOut_out(0, this->m_currXmitFileName, this->m_currXmitFileName, 0, 0);
    if (resp.get_status() != Svc::SendFileStatus::STATUS_OK) {
        this->log_WARNING_HI_DpFileSendError(this->m_currXmitFileName, resp.get_status());
        // A rejected send produces no fileDone callback: abort the transmit
        // rather than leaving it wedged in progress
        this->abortXmit(Fw::CmdResponse::EXECUTION_ERROR);
        return;
    }
    // FileDownlink echoes this context in fileDone; it identifies this send (#5777)
    this->m_currXmitContext = resp.get_context();
}  // end sendNextEntry()

static_assert(sizeof(FwDpPriorityType) <= sizeof(U32),
              "DpRecord stores priority as U32; a wider FwDpPriorityType would be truncated in the catalog");

bool DpCatalog::findNextEntry(DpStateEntry& entry) {
    // Entries are ordered by ascending priority value (begin() returns the most urgent) and are removed
    // as they are transmitted, so the next entry to send is the first one at or after m_xmitStartPriority.
    // Entries before the range are skipped (not removed) so a later START_XMIT_CATALOG can still send
    // them; once an entry past m_xmitEndPriority is reached nothing further can be in range.
    const FwSizeType size = this->m_dpCatalog.getSize();
    typename Fw::RedBlackTreeSet<DpStateEntry, DP_MAX_FILES>::ConstIterator iter = this->m_dpCatalog.begin();
    // index gives the walk a fixed upper bound (catalog size); the iterator check is the real end condition
    for (FwSizeType index = 0; (index < size) && (iter != this->m_dpCatalog.end()); index++, ++iter) {
        const FwDpPriorityType priority = (*iter).record.get_priority();
        if (priority < this->m_xmitStartPriority) {
            continue;
        }
        if (priority > this->m_xmitEndPriority) {
            break;
        }
        entry = *iter;
        return true;
    }

    return false;
}

bool DpCatalog::checkInit() {
    if (not this->m_initialized) {
        this->log_WARNING_HI_ComponentNotInitialized();
        return false;
    } else if (0 == this->m_numDpSlots) {
        this->log_WARNING_HI_ComponentNoMemory();
        return false;
    }

    return true;
}

void DpCatalog::shutdown() {
    // only try to deallocate if both pointers are non-zero
    // it's a way to more gracefully shut down if there are missing
    // pointers
    if ((this->m_allocator != nullptr) and (this->m_memPtr != nullptr)) {
        this->m_allocator->deallocate(this->m_allocatorId, this->m_memPtr);
    }
}

// ----------------------------------------------------------------------
// Handler implementations for user-defined typed input ports
// ----------------------------------------------------------------------

void DpCatalog ::fileDone_handler(FwIndexType portNum, const Svc::SendFileResponse& resp) {
    // Accept only the fileDone for the send in flight (matching FileDownlink context); anything
    // else is a late callback from an abandoned send (#5777) and must not touch the current transmit
    if (!this->m_hasCurrentXmit || resp.get_context() != this->m_currXmitContext) {
        this->log_WARNING_LO_StaleFileDone(resp.get_context(), resp.get_status());
        return;
    }

    // check file status
    if (resp.get_status() != Svc::SendFileStatus::STATUS_OK) {
        this->log_WARNING_HI_DpFileXmitError(this->m_currXmitFileName, resp.get_status());
        this->abortXmit(Fw::CmdResponse::EXECUTION_ERROR);
        return;
    }

    // Reduce pending
    this->m_pendingDpBytes -= this->m_currentXmitEntry.record.get_size();
    this->m_pendingFiles--;
    // Log File Complete & pending
    this->log_ACTIVITY_LO_ProductComplete(this->m_currXmitFileName, this->m_pendingFiles, this->m_pendingDpBytes);

    // mark the entry as transmitted
    this->m_currentXmitEntry.record.set_state(Fw::DpState::TRANSMITTED);
    // update the transmitted state in the state file data, so a later rewrite of the state file
    // keeps it (a full table is reported by the update), and in the state file
    const DpCatalog_StateFileUpdateStatus updateStatus = this->updateStateFileData(this->m_currentXmitEntry);
    this->recordFileState(this->m_currentXmitEntry, updateStatus);
    // add the size
    this->m_xmitBytes += this->m_currentXmitEntry.record.get_size();

    // Remove from catalog. The entry is located by its stable identity rather than by the copy kept
    // for the send, whose sort key may be stale if the priority changed during the send.
    // Not ground-reachable: the set is emptied only by resetCatalog, which also clears m_hasCurrentXmit (checked
    // above), and DELETE_DP refuses the product in flight (doDeleteDp)
    DpStateEntry catalogEntry{};
    const DpCatalog_EntryLookupStatus found = this->findEntryByIdentity(this->m_currentXmitEntry, catalogEntry);
    FW_ASSERT(found == DpCatalog_EntryLookupStatus::FOUND, static_cast<FwAssertArgType>(found.e));
    // catalogEntry is a copy of a set element, so its key is present
    const Fw::Success status = this->m_dpCatalog.remove(catalogEntry);
    FW_ASSERT(status == Fw::Success::SUCCESS, static_cast<FwAssertArgType>(status));

    this->m_hasCurrentXmit = false;

    // send the next entry, if it exists
    this->sendNextEntry();
}

void DpCatalog ::pingIn_handler(FwIndexType portNum, U32 key) {
    // return code for health ping
    this->pingOut_out(0, key);
}

void DpCatalog ::addToCat_handler(FwIndexType portNum,
                                  const Fw::StringBase& fileName,
                                  FwDpPriorityType priority,
                                  FwSizeType size) {
    // check initialization
    if (not this->checkInit()) {
        return;
    }

    // check that initialization got memory
    if (0 == this->m_numDpSlots) {
        this->log_WARNING_HI_NoDpMemory();
        return;
    }

    // Check the catalog has been built
    if (not this->m_catalogBuilt) {
        this->log_ACTIVITY_HI_NotLoaded(fileName);
        return;
    }

    // Both of these are grabbed from the header
    (void)priority;
    (void)size;

    // Since this is a runtime addition
    // Check if file is in one of our directories
    FwSizeType dir = this->determineDirectory(fileName);

    // Not in one of our directories; skip this file
    if (dir == DP_MAX_DIRECTORIES) {
        this->log_WARNING_HI_DirectoryNotManaged(fileName);
        return;
    }

    const ProcessFileStatus ret = processFile(fileName, dir);

    if (ret == ProcessFileStatus::SUCCESS) {
        this->resumeIfRemainActive();
        // The state file is not rewritten here: a newly written product has no transmit state to
        // record, and pruneAndWriteStateFile() would discard the TRANSMITTED records appended by
        // fileDone since the catalog was built.
    }
}

void DpCatalog ::resumeIfRemainActive() {
    // If the transmission already finished (or was stopped), resume only if m_remainActive and findNextEntry sees a
    // pending entry (the new product or one left behind) inside the active priority range. Probing first
    // avoids the CatalogXmitCompleted that sendNextEntry would report for an empty range.
    // Otherwise, the fileDone of the file in flight invokes sendNextEntry, which finds the right file,
    // or the product is transmitted by the next transmit command
    if (!this->m_xmitInProgress && this->m_remainActive) {
        DpStateEntry nextEntry{};
        if (this->findNextEntry(nextEntry)) {
            this->m_xmitInProgress = true;
            this->sendNextEntry();
        }
    }
}

// ----------------------------------------------------------------------
// Handler implementations for commands
// ----------------------------------------------------------------------

void DpCatalog ::BUILD_CATALOG_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    // invoke helper
    this->cmdResponse_out(opCode, cmdSeq, this->doCatalogBuild());
}

void DpCatalog ::START_XMIT_CATALOG_cmdHandler(FwOpcodeType opCode,
                                               U32 cmdSeq,
                                               const Fw::Wait& wait,
                                               bool remainActive) {
    this->startXmitCmd(opCode, cmdSeq, wait, remainActive, 0, std::numeric_limits<FwDpPriorityType>::max());
}

void DpCatalog ::START_XMIT_CATALOG_WITH_PRIORITY_cmdHandler(FwOpcodeType opCode,
                                                             U32 cmdSeq,
                                                             const Fw::Wait& wait,
                                                             bool remainActive,
                                                             FwDpPriorityType startPriority,
                                                             FwDpPriorityType endPriority) {
    this->startXmitCmd(opCode, cmdSeq, wait, remainActive, startPriority, endPriority);
}

void DpCatalog::startXmitCmd(FwOpcodeType opCode,
                             U32 cmdSeq,
                             const Fw::Wait& wait,
                             bool remainActive,
                             FwDpPriorityType startPriority,
                             FwDpPriorityType endPriority) {
    if (startPriority > endPriority) {
        this->log_WARNING_LO_XmitPriorityRangeInvalid(startPriority, endPriority);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
        return;
    }
    // A rejected command must not disturb the transmit in progress: keep its state to restore
    const bool prevRemainActive = this->m_remainActive;
    const bool prevXmitCmdWait = this->m_xmitCmdWait;
    const FwOpcodeType prevXmitOpCode = this->m_xmitOpCode;
    const U32 prevXmitCmdSeq = this->m_xmitCmdSeq;

    this->m_remainActive = remainActive;

    // Arm the waited response before starting: an empty catalog completes the
    // transmit inside doCatalogXmit and must still answer a waited command
    if (Fw::Wait::WAIT == wait) {
        this->m_xmitCmdWait = true;
        this->m_xmitOpCode = opCode;
        this->m_xmitCmdSeq = cmdSeq;
    }

    Fw::CmdResponse resp = this->doCatalogXmit(startPriority, endPriority);
    FW_ASSERT(resp.isValid(), static_cast<FwAssertArgType>(resp.e));

    if (resp != Fw::CmdResponse::OK) {
        this->m_remainActive = prevRemainActive;
        this->m_xmitCmdWait = prevXmitCmdWait;
        this->m_xmitOpCode = prevXmitOpCode;
        this->m_xmitCmdSeq = prevXmitCmdSeq;
        this->cmdResponse_out(opCode, cmdSeq, resp);
    } else if (Fw::Wait::NO_WAIT == wait) {
        this->cmdResponse_out(opCode, cmdSeq, resp);
    }
}

Fw::CmdResponse DpCatalog::doCatalogXmit(FwDpPriorityType startPriority, FwDpPriorityType endPriority) {
    FW_ASSERT(startPriority <= endPriority, static_cast<FwAssertArgType>(startPriority),
              static_cast<FwAssertArgType>(endPriority));
    // check initialization
    if (not this->checkInit()) {
        return Fw::CmdResponse::EXECUTION_ERROR;
    }

    // check that initialization got memory
    if (0 == this->m_numDpSlots) {
        this->log_WARNING_HI_NoDpMemory();
        return Fw::CmdResponse::EXECUTION_ERROR;
    }

    // make sure a downlink is not in progress
    if (this->m_xmitInProgress) {
        this->log_WARNING_LO_DpXmitInProgress();
        return Fw::CmdResponse::EXECUTION_ERROR;
    }

    // Check the catalog has been built
    if (not this->m_catalogBuilt) {
        this->log_WARNING_HI_XmitUnbuiltCatalog();
        return Fw::CmdResponse::EXECUTION_ERROR;
    }

    // start transmission; a START that resumes a send left in flight by STOP keeps the
    // session's byte tally, so CatalogXmitCompleted reports the whole session
    if (!this->m_hasCurrentXmit) {
        this->m_xmitBytes = 0;
    }
    this->m_xmitStartPriority = startPriority;
    this->m_xmitEndPriority = endPriority;
    this->log_ACTIVITY_HI_CatalogXmitRangeStarted(startPriority, endPriority);
    this->m_xmitInProgress = true;
    // Step 3b - search for and send first entry
    this->sendNextEntry();
    return Fw::CmdResponse::OK;
}

void DpCatalog ::STOP_XMIT_CATALOG_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    if (not this->m_xmitInProgress) {
        this->log_WARNING_LO_XmitNotActive();
        // benign error, so don't fail the command
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
    } else {
        this->log_ACTIVITY_HI_CatalogXmitStopped(this->m_xmitBytes);
        // Disarm xmitInProgress so sendNextEntry stops; keep hasCurrentXmit so the
        // in-flight file's fileDone is still recorded (the context check rejects any other)
        this->m_xmitInProgress = false;
        // Respond to original cmd to start xmit
        // (if we haven't already)
        this->dispatchWaitedResponse(Fw::CmdResponse::OK);

        // Respond to this command
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
    }
}

void DpCatalog ::CLEAR_CATALOG_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    // Dropping the send in flight closes the transmit session here, as STOP does, so a waited
    // START_XMIT_CATALOG is answered now and the next BUILD/START is not refused as in progress
    if (this->m_xmitInProgress) {
        this->abortXmit(Fw::CmdResponse::EXECUTION_ERROR);
    }
    this->log_ACTIVITY_HI_CatalogCleared(this->m_pendingFiles, this->m_pendingDpBytes);
    this->resetCatalog();
    this->resetStateFileData();

    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void DpCatalog ::dispatchWaitedResponse(Fw::CmdResponse response) {
    if (this->m_xmitCmdWait) {
        this->cmdResponse_out(this->m_xmitOpCode, this->m_xmitCmdSeq, response);

        // Prevent a Duplicate Cmd Response
        this->m_xmitCmdWait = false;
        this->m_xmitOpCode = 0;
        this->m_xmitCmdSeq = 0;
    }
}

void DpCatalog ::abortXmit(Fw::CmdResponse response) {
    this->m_hasCurrentXmit = false;
    this->m_xmitInProgress = false;
    this->dispatchWaitedResponse(response);
}

void DpCatalog ::SET_DP_PRIORITY_cmdHandler(FwOpcodeType opCode,
                                            U32 cmdSeq,
                                            FwDpIdType id,
                                            U32 tSec,
                                            U32 tSub,
                                            FwDpPriorityType priority) {
    if (not this->checkInit()) {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
        return;
    }

    DpStateEntry entry{};
    if (this->findProductEntry(id, tSec, tSub, entry) == DpCatalog_EntryLookupStatus::NOT_FOUND) {
        this->log_WARNING_HI_DpNotFound(id, tSec, tSub);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
        return;
    }

    const DpCatalog_PriorityChangeStatus status = this->setDpPriority(entry, priority);
    this->cmdResponse_out(opCode, cmdSeq,
                          (status == DpCatalog_PriorityChangeStatus::NOT_RECORDED) ? Fw::CmdResponse::EXECUTION_ERROR
                                                                                   : Fw::CmdResponse::OK);
}

DpCatalog_PriorityChangeStatus DpCatalog ::setDpPriority(DpStateEntry& entry, FwDpPriorityType priority) {
    const FwDpIdType id = entry.record.get_id();
    const U32 tSec = entry.record.get_tSec();
    const U32 tSub = entry.record.get_tSub();
    const FwDpPriorityType oldPriority = entry.record.get_priority();
    if (priority == oldPriority) {
        this->log_ACTIVITY_HI_DpPriorityUnchanged(id, tSec, tSub, priority);
        return DpCatalog_PriorityChangeStatus::UNCHANGED;
    }

    // Priority is part of the sort key, so the entry is re-linked by removing and re-inserting it.
    // Only this entry moves, and every send restarts the walk at begin(), so a transmit in
    // progress follows the new order from its next send
    // entry is a copy of a set element, so its key is present
    Fw::Success status = this->m_dpCatalog.remove(entry);
    FW_ASSERT(status == Fw::Success::SUCCESS, static_cast<FwAssertArgType>(status));
    entry.record.set_priority(priority);
    // the removal freed a node, and the key (which includes the full product identity) is held by no
    // other entry, so the insert cannot fail or collide
    status = this->m_dpCatalog.insert(entry);
    FW_ASSERT(status == Fw::Success::SUCCESS, static_cast<FwAssertArgType>(status));
    // The send in flight is not affected; its copy is kept current so that the record written on
    // completion carries the priority the product had (fileDone finds the catalog entry by identity)
    if (this->m_hasCurrentXmit && this->m_currentXmitEntry.isSameProduct(entry)) {
        this->m_currentXmitEntry.record.set_priority(priority);
    }
    this->log_ACTIVITY_HI_DpPrioritySet(id, tSec, tSub, oldPriority, priority);

    // Record the new priority with the product's state, as completion does, so that a rewrite of the
    // state file keeps it across a rebuild or restart. Nothing else depends on this record: a runtime
    // addToCat recognizes the product by identity, not by priority (processFile)
    const DpCatalog_StateFileUpdateStatus updateStatus = this->updateStateFileData(entry);
    if (this->m_stateFile.length() == 0) {
        return DpCatalog_PriorityChangeStatus::CHANGED;
    }
    if (updateStatus == DpCatalog_StateFileUpdateStatus::FULL) {
        return DpCatalog_PriorityChangeStatus::NOT_RECORDED;
    }
    const DpCatalog_StateFileWriteStatus writeStatus = this->pruneAndWriteStateFile();
    return (writeStatus == DpCatalog_StateFileWriteStatus::WRITTEN) ? DpCatalog_PriorityChangeStatus::CHANGED
                                                                    : DpCatalog_PriorityChangeStatus::NOT_RECORDED;
}

void DpCatalog ::DELETE_DP_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, FwDpIdType id, U32 tSec, U32 tSub) {
    this->cmdResponse_out(opCode, cmdSeq, this->doDeleteDp(id, tSec, tSub));
}

Fw::CmdResponse DpCatalog ::doDeleteDp(FwDpIdType id, U32 tSec, U32 tSub) {
    if (not this->checkInit()) {
        return Fw::CmdResponse::EXECUTION_ERROR;
    }
    // The file in flight is never preempted (3.6.4): removing it would break the send and its fileDone
    if (this->m_hasCurrentXmit && this->m_currentXmitEntry.hasIdentity(id, tSec, tSub)) {
        this->log_WARNING_HI_DpInFlight(id, tSec, tSub);
        return Fw::CmdResponse::EXECUTION_ERROR;
    }

    // A pending product has a catalog entry; a transmitted one is known only by its state file record
    DpStateEntry entry{};
    const bool inCatalog = (this->findProductEntry(id, tSec, tSub, entry) == DpCatalog_EntryLookupStatus::FOUND);
    FwSizeType slot = this->m_stateFileEntries;
    if (inCatalog) {
        slot = this->findStateFileSlot(entry);
    } else {
        slot = this->findStateFileSlotByIdentity(id, tSec, tSub);
        if (slot != this->m_stateFileEntries) {
            entry = this->m_stateFileData[slot].entry;
        }
    }
    const bool inStateFile = (slot != this->m_stateFileEntries);
    if (not inCatalog && not inStateFile) {
        this->log_WARNING_HI_DpNotFound(id, tSec, tSub);
        return Fw::CmdResponse::EXECUTION_ERROR;
    }
    // Catalog entries and loaded state file records only hold configured directory indices (3.6.5)
    FW_ASSERT((entry.dir >= 0) && (entry.dir < static_cast<FwIndexType>(this->m_numDirectories)),
              static_cast<FwAssertArgType>(entry.dir), static_cast<FwAssertArgType>(this->m_numDirectories));

    Fw::FileNameString fileName;
    const Fw::FormatStatus formatStatus =
        fileName.format(DP_FILENAME_FORMAT, this->m_directories[entry.dir].toChar(), entry.record.get_id(),
                        entry.record.get_tSec(), entry.record.get_tSub());
    if (formatStatus != Fw::FormatStatus::SUCCESS) {
        this->log_WARNING_HI_FileNameFormatError(fileName, static_cast<Fw::StringFormatStatus::T>(formatStatus));
        return Fw::CmdResponse::EXECUTION_ERROR;
    }

    // The file goes first so that a failure leaves the catalog and state file describing what is on disk.
    // A file already gone is a stale reference that the delete cleans up
    const Os::FileSystem::Status removeStatus = Os::FileSystem::removeFile(fileName.toChar());
    if ((removeStatus != Os::FileSystem::OP_OK) && (removeStatus != Os::FileSystem::DOESNT_EXIST)) {
        this->log_WARNING_HI_DpFileRemoveError(fileName, static_cast<I32>(removeStatus));
        return Fw::CmdResponse::EXECUTION_ERROR;
    }

    if (inCatalog) {
        // entry is a copy of a set element, so its key is present
        const Fw::Success status = this->m_dpCatalog.remove(entry);
        FW_ASSERT(status == Fw::Success::SUCCESS, static_cast<FwAssertArgType>(status));
        this->m_pendingDpBytes -= entry.record.get_size();
        this->m_pendingFiles--;
    }
    if (inStateFile) {
        // drop the slot by moving the last one into it; the slots in use stay contiguous
        this->m_stateFileEntries--;
        this->m_stateFileData[slot] = this->m_stateFileData[this->m_stateFileEntries];
        this->m_stateFileData[this->m_stateFileEntries].used = false;
        this->m_stateFileData[this->m_stateFileEntries].visited = false;
    }
    this->log_ACTIVITY_HI_DpDeleted(fileName, entry.record.get_state());

    // Rewrite the state file without the record so that a rebuild or restart does not resurrect it. A
    // failure is reported by the rewrite; the product is gone from disk and memory regardless
    if (inStateFile && (this->m_stateFile.length() > 0)) {
        const DpCatalog_StateFileWriteStatus writeStatus = this->pruneAndWriteStateFile();
        if (writeStatus != DpCatalog_StateFileWriteStatus::WRITTEN) {
            return Fw::CmdResponse::EXECUTION_ERROR;
        }
    }
    return Fw::CmdResponse::OK;
}

void DpCatalog ::RETRANSMIT_DP_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, FwDpIdType id, U32 tSec, U32 tSub) {
    this->cmdResponse_out(opCode, cmdSeq, this->doRetransmitDp(id, tSec, tSub));
}

void DpCatalog ::CLEAR_EVENT_THROTTLE_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    // One clear per event declared with a throttle in DpCatalog.fpp
    this->log_WARNING_HI_ComponentNotInitialized_ThrottleClear();
    this->log_WARNING_HI_ComponentNoMemory_ThrottleClear();
    this->log_WARNING_HI_CatalogFull_ThrottleClear();
    this->log_WARNING_HI_FileOpenError_ThrottleClear();
    this->log_WARNING_HI_FileReadError_ThrottleClear();
    this->log_WARNING_HI_FileHdrError_ThrottleClear();
    this->log_WARNING_HI_FileHdrDesError_ThrottleClear();
    this->log_WARNING_HI_DpInsertError_ThrottleClear();
    this->log_DIAGNOSTIC_DpDuplicate_ThrottleClear();
    this->log_WARNING_HI_DpCatalogFull_ThrottleClear();
    this->log_WARNING_LO_DpXmitInProgress_ThrottleClear();
    this->log_WARNING_HI_FileSizeError_ThrottleClear();
    this->log_WARNING_HI_DpFileXmitError_ThrottleClear();
    this->log_WARNING_HI_DpFileSendError_ThrottleClear();
    this->log_WARNING_HI_InvalidFileName_ThrottleClear();
    this->log_WARNING_HI_FileNameFormatError_ThrottleClear();
    this->log_WARNING_LO_StaleFileDone_ThrottleClear();
    this->log_WARNING_HI_StateFileDirectoryInvalid_ThrottleClear();
    this->log_WARNING_HI_FilePathTooLong_ThrottleClear();
    this->log_ACTIVITY_HI_EventThrottleCleared();
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

Fw::CmdResponse DpCatalog ::doRetransmitDp(FwDpIdType id, U32 tSec, U32 tSub) {
    if (not this->checkInit()) {
        return Fw::CmdResponse::EXECUTION_ERROR;
    }
    // processFile needs the state file data of the last build to recognize the product's record
    if (not this->m_catalogBuilt) {
        this->log_WARNING_HI_DpRetransmitError(id, tSec, tSub, DpCatalog_RetransmitRejectReason::NOT_BUILT);
        return Fw::CmdResponse::EXECUTION_ERROR;
    }
    // The product in flight is still cataloged (3.6.4); report it as in flight rather than pending
    if (this->m_hasCurrentXmit && this->m_currentXmitEntry.hasIdentity(id, tSec, tSub)) {
        this->log_WARNING_HI_DpRetransmitError(id, tSec, tSub, DpCatalog_RetransmitRejectReason::IN_FLIGHT);
        return Fw::CmdResponse::EXECUTION_ERROR;
    }
    DpStateEntry pendingEntry{};
    if (this->findProductEntry(id, tSec, tSub, pendingEntry) == DpCatalog_EntryLookupStatus::FOUND) {
        this->log_WARNING_HI_DpRetransmitError(id, tSec, tSub, DpCatalog_RetransmitRejectReason::PENDING);
        return Fw::CmdResponse::EXECUTION_ERROR;
    }

    // A transmitted product has no catalog entry, so its file is located by its canonical name in the managed
    // directories; the first directory holding the file is used, as the other commands use the first match
    Fw::String fullFile;
    FwSizeType dir = DP_MAX_DIRECTORIES;
    for (FwSizeType index = 0;
         (index < this->m_numDirectories) && (index < static_cast<FwSizeType>(DP_MAX_DIRECTORIES)); index++) {
        Fw::String candidate;
        const Fw::FormatStatus formatStatus =
            candidate.format(DP_FILENAME_FORMAT, this->m_directories[index].toChar(), id, tSec, tSub);
        if (formatStatus != Fw::FormatStatus::SUCCESS) {
            // a directory too long for the name is skipped; the file may still be in a shorter one
            this->log_WARNING_LO_DpRetransmitNameError(this->m_directories[index],
                                                       static_cast<Fw::StringFormatStatus::T>(formatStatus));
            continue;
        }
        if (Os::FileSystem::exists(candidate.toChar())) {
            fullFile = candidate;
            dir = index;
            break;
        }
    }
    if (dir == static_cast<FwSizeType>(DP_MAX_DIRECTORIES)) {
        this->log_WARNING_HI_DpRetransmitError(id, tSec, tSub, DpCatalog_RetransmitRejectReason::NOT_FOUND);
        return Fw::CmdResponse::EXECUTION_ERROR;
    }

    // The identity key of the product: its directory, id and time tag (priority and state are not compared)
    DpStateEntry product{};
    product.dir = static_cast<FwIndexType>(dir);
    product.record.set_id(id);
    product.record.set_tSec(tSec);
    product.record.set_tSub(tSub);
    // processFile applies the product's state file record through getFileState, which looks the slot up by the same
    // key: a record reading TRANSMITTED would make it skip the file, and a recorded priority would replace the header
    // priority. Drop the record (the last slot moves into its place, as DELETE_DP does) so the product is cataloged
    // from its header alone, and put it back if the file cannot be cataloged
    const FwSizeType slot = this->findStateFileSlot(product);
    const bool hadRecord = (slot != this->m_stateFileEntries);
    DpDstateFileEntry savedSlot{};
    DpDstateFileEntry savedLast{};
    if (hadRecord) {
        savedSlot = this->m_stateFileData[slot];
        savedLast = this->m_stateFileData[this->m_stateFileEntries - 1];
        this->m_stateFileEntries--;
        this->m_stateFileData[slot] = this->m_stateFileData[this->m_stateFileEntries];
        this->m_stateFileData[this->m_stateFileEntries].used = false;
        this->m_stateFileData[this->m_stateFileEntries].visited = false;
    }
    const ProcessFileStatus ret = this->processFile(fullFile, dir);
    if (ret != ProcessFileStatus::SUCCESS) {
        if (hadRecord) {
            this->m_stateFileData[this->m_stateFileEntries] = savedLast;
            this->m_stateFileData[slot] = savedSlot;
            this->m_stateFileEntries++;
        }
        this->log_WARNING_HI_DpRetransmitError(id, tSec, tSub, DpCatalog_RetransmitRejectReason::FILE_ERROR);
        return Fw::CmdResponse::EXECUTION_ERROR;
    }
    // Not ground-reachable: processFile succeeded only if the file's canonical name, built from its header id and
    // time tag, equals fullFile, which was built from the command's id and time tag in the same directory, so the
    // entry it inserted has exactly this identity and nothing has touched the set since
    DpStateEntry catalogEntry{};
    const DpCatalog_EntryLookupStatus found = this->findEntryByIdentity(product, catalogEntry);
    FW_ASSERT(found == DpCatalog_EntryLookupStatus::FOUND, static_cast<FwAssertArgType>(found.e));
    this->log_ACTIVITY_HI_DpRetransmitScheduled(fullFile, catalogEntry.record.get_priority());

    // Record the product UNTRANSMITTED at its header priority, as a completion records it, so that the state file
    // data holds the reset; a product that had a record always gets one (its slot was just freed), a product without
    // one may find the data full (StateFileFull, 3.6.8). Then rewrite the state file so that a rebuild after a
    // restart catalogs the product instead of skipping it, whether its TRANSMITTED record held a slot or was appended
    // without one. A write failure is reported by the rewrite and fails the command, as for DELETE_DP; the product
    // stays rescheduled in memory
    (void)this->updateStateFileData(catalogEntry);
    Fw::CmdResponse response = Fw::CmdResponse::OK;
    if (this->m_stateFile.length() > 0) {
        const DpCatalog_StateFileWriteStatus writeStatus = this->pruneAndWriteStateFile();
        if (writeStatus != DpCatalog_StateFileWriteStatus::WRITTEN) {
            response = Fw::CmdResponse::EXECUTION_ERROR;
        }
    }
    // From here on the product is scheduled as a runtime insert is (3.6.7)
    this->resumeIfRemainActive();
    return response;
}

DpCatalog_EntryLookupStatus DpCatalog ::findEntryByIdentity(const DpStateEntry& product, DpStateEntry& entry) const {
    // The sort key includes the priority, which SET_DP_PRIORITY changes, so the lookup is by the
    // identity fields alone; the walk is bounded by the catalog capacity
    for (Fw::RedBlackTreeSet<DpStateEntry, DP_MAX_FILES>::ConstIterator iter = this->m_dpCatalog.begin();
         iter != this->m_dpCatalog.end(); ++iter) {
        if ((*iter).isSameProduct(product)) {
            entry = *iter;
            return DpCatalog_EntryLookupStatus::FOUND;
        }
    }
    return DpCatalog_EntryLookupStatus::NOT_FOUND;
}

DpCatalog_EntryLookupStatus DpCatalog ::findProductEntry(FwDpIdType id, U32 tSec, U32 tSub, DpStateEntry& entry) const {
    // The command names the product by id and time tag. The sort key includes the priority, which the
    // command changes, so the lookup is a walk by the identity fields, bounded by the catalog capacity
    for (Fw::RedBlackTreeSet<DpStateEntry, DP_MAX_FILES>::ConstIterator iter = this->m_dpCatalog.begin();
         iter != this->m_dpCatalog.end(); ++iter) {
        if ((*iter).hasIdentity(id, tSec, tSub)) {
            entry = *iter;
            return DpCatalog_EntryLookupStatus::FOUND;
        }
    }
    return DpCatalog_EntryLookupStatus::NOT_FOUND;
}

}  // namespace Svc
