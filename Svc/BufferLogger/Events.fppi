@ The Buffer Logger closed a log file
event BL_LogFileClosed(
                        file: string size 256 @< The file
                      ) \
  severity diagnostic \
  id 0x00 \
  format "File {} closed"

@ The Buffer Logger encountered an error opening a log file
event BL_LogFileOpenError(
                           errornum: U32 @< The error number returned from the open operation
                           file: string size 256 @< The file
                         ) \
  severity warning high \
  id 0x01 \
  format "Error {} opening file {}"

@ The Buffer Logger encountered an error writing a validation file
event BL_LogFileValidationError(
                                 validationFile: string size 256 @< The validation file
                                 status: U32 @< The Os::Validate::Status return
                               ) \
  severity warning high \
  id 0x02 \
  format "Failed creating validation file {} with status {}"

@ The Buffer Logger encountered an error writing to a log file
event BL_LogFileWriteError(
                            errornum: U32 @< The error number returned from the write operation
                            bytesWritten: U32 @< The number of bytes successfully written
                            bytesToWrite: U32 @< The number of bytes attempted
                            file: string size 256 @< The file
                          ) \
  severity warning high \
  id 0x03 \
  format "Error {} while writing {} of {} bytes to {}"

@ Buffer logger was activated
event BL_Activated \
  severity activity low \
  id 0x04 \
  format "Buffer logger was activated"

@ Buffer logger was deactivated
event BL_Deactivated \
  severity activity low \
  id 0x05 \
  format "Buffer logger was deactivated"

@ No log file open command was received by BufferLogger
event BL_NoLogFileOpenInitError \
  severity warning high \
  id 0x06 \
  format "No log file open command"

@ The Buffer Logger encountered an error formatting a log file name
event BL_LogFileNameError(
                           status: Fw.StringFormatStatus @< The status returned from the format operation
                         ) \
  severity warning high \
  id 0x07 \
  format "Error {} formatting log file name"

@ Reason a BL_OpenFile file name argument was rejected
enum OpenFileRejectReason : U8 {
  EMPTY = 0            @< File name was empty
  PATH_SEPARATOR = 1   @< File name contained a path separator ('/' or '\')
  RELATIVE_SEGMENT = 2 @< File name was '.' or '..'
  NAME_TOO_LONG = 3    @< Formatted log file name plus hash extension exceeded FileNameStringSize
}

@ BL_OpenFile rejected an invalid file name without changing the active log
event BL_OpenFileInvalidName(
                              file: string size 40 @< The rejected file name argument
                              reason: OpenFileRejectReason @< Why the file name was rejected
                            ) \
  severity warning high \
  id 0x08 \
  format "Rejected BL_OpenFile name '{}' (reason {})"

@ A formatted log file name plus its hash file extension exceeds FileNameStringSize
event BL_LogFileNameTooLong(
                             length: U32 @< Formatted log file name length including hash extension
                             maxLength: U32 @< Maximum allowed path length (FileNameStringSize)
                           ) \
  severity warning high \
  id 0x09 \
  format "Log file name length {} (with hash extension) exceeds maximum {}"

@ Received a buffer with a null data pointer on bufferSendIn while logging is enabled
event BL_NullBufferReceived \
  severity warning low \
  id 0x0A \
  format "Received null buffer on bufferSendIn; skipping log write" \
  throttle 5
