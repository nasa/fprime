/*
 * FileDownlinkCfg.hpp:
 *
 * Configuration settings for file downlink component.
 */

#ifndef SVC_FILEDOWNLINK_FILEDOWNLINKCFG_HPP_
#define SVC_FILEDOWNLINK_FILEDOWNLINKCFG_HPP_
#include <Fw/FPrimeBasicTypes.hpp>

namespace Svc {

// If this is set, errors that would cause FileDownlink to return an error response, such as a
// missing file, attempting to send a partial chunk past the end of the file or a canceled
// downlink, will instead return success. This is recommended to avoid a non-serious FileDownlink
// error aborting a sequence early. These errors will still be logged as events.
static const bool FILEDOWNLINK_COMMAND_FAILURES_DISABLED = true;
// Size of the internal file downlink buffer. This must now be static as
// file down maintains its own internal buffer.
static const U32 FILEDOWNLINK_INTERNAL_BUFFER_SIZE = FW_FILE_BUFFER_MAX_SIZE;

}  // namespace Svc

#endif /* SVC_FILEDOWNLINK_FILEDOWNLINKCFG_HPP_ */
