// ======================================================================
// \title  TlmChanImplCfg.hpp
// \brief  Unit-test configuration of TlmChan with a per-run cap below the bucket count
//
// The default configuration sets TLMCHAN_MAX_ENTRIES_PER_RUN to TLMCHAN_HASH_BUCKETS, which
// makes the per-run cap unreachable. This header replaces only that value, for the capped
// unit-test executable, and takes every other value from the default configuration.
// ======================================================================
#ifndef TLMCHAN_CAPPED_IMPL_CFG_HPP_
#define TLMCHAN_CAPPED_IMPL_CFG_HPP_

// Rename the default cap while the default configuration is read
#define TLMCHAN_MAX_ENTRIES_PER_RUN TLMCHAN_DEFAULT_MAX_ENTRIES_PER_RUN
#include <Fw/FPrimeBasicTypes.hpp>
#include <default/config/TlmChanImplCfg.hpp>
#undef TLMCHAN_MAX_ENTRIES_PER_RUN

namespace {

//! Per-run cap for the capped unit-test executable
constexpr U32 TLMCHAN_MAX_ENTRIES_PER_RUN = TLMCHAN_HASH_BUCKETS / 2;

}  // namespace

#endif /* TLMCHAN_CAPPED_IMPL_CFG_HPP_ */
