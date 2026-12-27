/**
 * \file
 * \author T.Canham
 * \brief Component for managing parameters
 *
 * \copyright
 * Copyright 2009-2015, by the California Institute of Technology.
 * ALL RIGHTS RESERVED.  United States Government Sponsorship
 * acknowledged.
 * <br /><br />
 */

#ifndef PRMDBIMPL_HPP_
#define PRMDBIMPL_HPP_

#include <Fw/DataStructures/ArrayMap.hpp>
#include <Fw/Types/String.hpp>
#include <Os/Mutex.hpp>
#include <Os/SandboxedFile.hpp>
#include <Svc/PrmDb/PrmDbComponentAc.hpp>
#include <Svc/PrmDb/PrmDb_PrmDbFileLoadStateEnumAc.hpp>
#include <Svc/PrmDb/PrmDb_PrmDbTypeEnumAc.hpp>
#include <Utils/Hash/Hash.hpp>
#include <config/PrmDbImplCfg.hpp>
#include <cstring>

namespace Svc {

typedef PrmDb_PrmWriteError PrmWriteError;
typedef PrmDb_PrmReadError PrmReadError;
typedef PrmDb_PrmDbType PrmDbType;
typedef PrmDb_PrmDbFileLoadState PrmDbFileLoadState;

//! \class PrmDbImpl
//! \brief Component class for managing parameters
//!
//! This component supports storing, setting and saving of serialized parameters
//! for components.
//!

class PrmDbImpl final : public PrmDbComponentBase {
    friend class PrmDbTester;

    using PrmDbStore = Fw::ArrayMap<FwPrmIdType, Fw::ParamBuffer, PRMDB_NUM_DB_ENTRIES>;

  public:
    //!  \brief PrmDb constructor
    //!
    //!  The constructor for the PrmDbImpl class.
    //!   The constructor clears the database and initiates the internal state.
    //!
    //!  \param name component instance name
    PrmDbImpl(const char* name);

    //!  \brief PrmDb configure method
    //!
    //!  The configure method stores the file name for opening later.
    //!
    //!  \param file file where parameters are stored.
    void configure(const char* file);

    //!  \brief PrmDb sandbox configure method
    //!
    //!  Restricts every file access (startup read, PRM_SAVE_FILE, PRM_LOAD_FILE) to a directory.
    //!  Fail-closed: until called, every file open is rejected. Configure `/` to allow any path.
    //!
    //!  \param directory directory that all parameter file accesses are restricted to.
    void configureSandbox(const char* directory);

    //!  \brief PrmDb file read function
    //!
    //!  The readFile function reads the set of parameters from the file passed in to
    //!  the constructor.
    //!
    void readParamFile();  // NOTE: Assumed to run at initialization time. No guard of data structure.

    //!  \brief PrmDb destructor
    //!
    virtual ~PrmDbImpl();

    // Parameter update status for an individual parameter update or add
    enum PrmUpdateType {
        NO_SLOTS,       //!< No slots available to add new parameter
        PARAM_ADDED,    //!< Parameter added to database
        PARAM_UPDATED,  //!< Parameter already in database, updated parameter
        MAX_PARAM_UPDATE_TYPES
    };

    // Enum to return status of parameter file load
    enum PrmLoadStatus {
        SUCCESS,  //!< File load successful
        ERROR,    //!< File load error
    };

  protected:
  private:
    Fw::String m_fileName;    //!< filename for parameter storage
    Fw::String m_sandboxDir;  //!< directory restriction for all file access (empty = all opens rejected)

    PrmDbFileLoadState m_state;  // Current file load state of the parameter database

    // Pointers to the active and staging databases
    // These point to the actual storage arrays below
    // The active database is the ONLY one used for getting parameters
    // The staging database is used for loading parameters from a file
    // when commanded. Upon reading the file, the parameters are "staged"
    // into the staging database, and then committed to the active database
    // when a commit command is received.
    PrmDbStore* m_activeDb;   //!< Pointer to the active database
    PrmDbStore* m_stagingDb;  //!< Pointer to the staging database

    // Actual storage for the active and staging databases
    PrmDbStore m_dbStore1;
    PrmDbStore m_dbStore2;

    //! ----------------------------------------------------------------------
    //! Port & Command Handlers
    //! ----------------------------------------------------------------------

    //! \brief Read a parameter file and store parameter values into a database
    //!
    //!  This method reads a parameter file and applies the values to the specified database
    //!  (i.e. active or staging).
    //!
    //!
    //!  \param fileName The name of the parameter file to read
    //!  \param dbType The type of database to read into  (active or staging)
    //!  \param recordNumTotal Set to the number of records read from the file, including on failure
    //!  \return status success (True) / failure(False)
    PrmLoadStatus readParamFileImpl(const Fw::StringBase& fileName, PrmDbType dbType, U32& recordNumTotal);

    //!  \brief Write the parameter file load telemetry channels
    //!
    //!  \param status outcome of the file load
    //!  \param numRecords number of records read from the file
    void writeLoadTlm(PrmDb_PrmFileLoadStatus status, U32 numRecords);

    //!  \brief Apply the configured sandbox directory (if any) to a file object
    //!
    //!  \param file sandboxed file to configure
    void applySandbox(Os::SandboxedFile& file) const;

    //! Write one chunk of the parameter file. Does not touch the lock or call any port (log or
    //! command response); the caller is responsible for unlocking and reporting a failure once,
    //! after its per-entry write loop.
    //!
    //! \param statusStage PrmWriteError stage to report if the underlying write fails
    //! \param sizeStage PrmWriteError stage to report if fewer bytes are written than requested
    //! \param crc running CRC, updated with the written bytes on success
    //! \param outStage set to statusStage or sizeStage on failure; unspecified on success
    //! \param outErrorValue set to the Os::File::Status (on write failure) or the actual byte
    //!                      count written (on a size mismatch); unspecified on success
    //! \return true on success, false on failure
    bool writeSaveFileChunk(Os::SandboxedFile& paramFile,
                            const U8* data,
                            FwSizeType size,
                            PrmWriteError::T statusStage,
                            PrmWriteError::T sizeStage,
                            Utils::Hash& crc,
                            PrmWriteError::T& outStage,
                            I32& outErrorValue);

    //!  \brief PrmDb parameter get handler
    //!
    //!  This function retrieves a parameter value from the loaded set of stored parameters
    //!  It ALWAYS searches the active database, only
    //!
    //!  \param portNum input port number. Should always be zero
    //!  \param id identifier for parameter being used.
    //!  \param val buffer where value is placed.
    //!  \return status of retrieval. PARAM_VALID = successful read, PARAM_INVALID = unsuccessful read
    Fw::ParamValid getPrm_handler(FwIndexType portNum, FwPrmIdType id, Fw::ParamBuffer& val);

    //!  \brief PrmDb parameter set handler
    //!
    //!  This function updates the value of the parameter stored in RAM. The PRM_SAVE_FILE
    //!  must be called to save the value to a file.
    //!
    //!  \param portNum input port number. Should always be zero
    //!  \param id identifier for parameter being used.
    //!  \param val buffer where value to be saved is stored.
    void setPrm_handler(FwIndexType portNum, FwPrmIdType id, Fw::ParamBuffer& val);

    //!  \brief PrmDb parameter add or update (set) helper
    //!
    //!  This function does the underlying parameter update
    //!
    //!  \param id identifier for parameter being used.
    //!  \param val buffer where value to be saved is stored.
    //!  \param dbType The type of database to read into (active or staging)
    PrmDbImpl::PrmUpdateType updateAddPrmImpl(FwPrmIdType id, Fw::ParamBuffer& val, PrmDbType prmDbType);

    //!  \brief component ping handler
    //!
    //!  The ping handler responds to messages to verify that the task
    //!  is still executing. Will call output ping port
    //!
    //!  \param portNum the number of the incoming port.
    //!  \param opCode the opcode being registered.
    //!  \param key the key value that is returned with the ping response
    void pingIn_handler(FwIndexType portNum, U32 key);

    //!  \brief PrmDb PRM_SAVE_FILE command handler
    //!
    //!  This function saves the parameter values stored in RAM to the file
    //!  specified in the constructor. Any updates to parameters are not saved
    //!  until this function is called.
    //!
    //!  \param opCode The opcode of this commands
    //!  \param cmdSeq The sequence number of the command
    void PRM_SAVE_FILE_cmdHandler(FwOpcodeType opCode, U32 cmdSeq);

    //!  \brief PrmDb PRM_SAVE_FILE command handler
    //!
    //!  This function loads the parameter values from a specified
    //!  file into the backup parameter database. The command
    //!  takes a reset argument which specifies whether the existing
    //!  backup database should be cleared before loading the file, otherwise
    //!  the file contents are merged with the existing database.
    //!
    //!  \param opCode The opcode of this commands
    //!  \param cmdSeq The sequence number of the command
    //!  \param fileName The name of the parameter load file
    //!  \param merge Whether to merge (true) or fully reset (false) the parameter database from the file contents
    void PRM_LOAD_FILE_cmdHandler(FwOpcodeType opCode,
                                  U32 cmdSeq,
                                  const Fw::CmdStringArg& fileName,
                                  const PrmDb_Merge& merge);

    //!  \brief PrmDb PRM_COMMIT_STAGED command handler
    //!
    //! This function copies the contents of the staging parameter database
    //!  to the active parameter database, making the staged parameters
    //!  active. This command should only be called after a successful
    //!  PRM_LOAD_FILE command.
    //!
    //!  \param opCode The opcode of this commands
    //!  \param cmdSeq The sequence number of the command
    void PRM_COMMIT_STAGED_cmdHandler(FwOpcodeType opCode, U32 cmdSeq);

    //!  \brief PrmDb CLEAR_EVENT_THROTTLE command handler
    //!
    //!  This function clears the throttle of the PrmIdNotFound event and emits PrmDbEventThrottleCleared.
    //!
    //!  \param opCode The opcode of this commands
    //!  \param cmdSeq The sequence number of the command
    void CLEAR_EVENT_THROTTLE_cmdHandler(FwOpcodeType opCode, U32 cmdSeq);

    //! ----------------------------------------------------------------------
    //! Helpers for database management
    //! ----------------------------------------------------------------------

    //!  \brief PrmDb clear database function
    //!
    //!  This function clears all entries from the RAM database
    //!
    //!  \param dbType The type of database to clear (active or staging)
    void clearDb(PrmDbType prmDbType);

    //!  \brief PrmDb get db pointer function
    //!  This function returns a pointer to the requested database
    //!  \param dbType The type of database requested (active or staging)
    //!  \return Pointer to the database array to be set
    PrmDbStore* getDbPtr(PrmDbType dbType);

    //!  \brief PrmDb get db string function
    //!  This function returns a string for the requested database
    //!  \param dbType The type of database requested (active or staging)
    //!  \return string representing the database
    static Fw::String getDbString(PrmDbType dbType);

    //! \brief Deep copy for db
    //!
    //!  Copies one db to another
    //! \param dest The destination db to copy to  (active or staging)
    //! \param src The source db to copy from  (active or staging)
    void dbCopy(PrmDbType dest, PrmDbType src);
};
}  // namespace Svc

#endif /* PRMDBIMPL_HPP_ */
