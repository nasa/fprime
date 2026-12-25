/*
 * FileDownlinkCfg.hpp:
 *
 * Configuration settings for file downlink component.
 */

#ifndef SVC_DPCATALOG_CONFIG_HPP_
#define SVC_DPCATALOG_CONFIG_HPP_
#include <Fw/FPrimeBasicTypes.hpp>

namespace Svc {
// Sets the maximum number of directories where
// data products can be stored. The array passed
// to the initializer for DpCatalog cannot exceed
// this size.
static const FwIndexType DP_MAX_DIRECTORIES = 2;
static const FwIndexType DP_MAX_FILES = 127;
// Sets the maximum number of state file records read
// per record slot when the catalog is built. A state
// file that holds more records is not loaded and the
// catalog build fails. A rewrite of the state file
// leaves at most one record per slot, and each
// transmission completed before the next rewrite
// appends one more.
static constexpr FwSizeType DP_STATE_FILE_MAX_RECORDS_PER_SLOT = 1024;
}  // namespace Svc

#endif /* SVC_DPCATALOG_CONFIG_HPP_ */
