// ======================================================================
// \title  TlmChanImplCfg.hpp
// \brief  Unit-test configuration of TlmChan with a per-run cap below the bucket count
//
// A complete configuration for the capped unit-test executable only. The default configuration
// sets TLMCHAN_MAX_ENTRIES_PER_RUN to TLMCHAN_HASH_BUCKETS, which makes the per-run cap
// unreachable; here the cap is half the bucket count.
// ======================================================================
#ifndef TLMCHAN_CAPPED_IMPL_CFG_HPP_
#define TLMCHAN_CAPPED_IMPL_CFG_HPP_

namespace {

enum {
    TLMCHAN_NUM_TLM_HASH_SLOTS = 15,                         //!< Number of slots in the hash table
    TLMCHAN_HASH_MOD_VALUE = 99,                             //!< The modulo value of the hashing function
    TLMCHAN_HASH_BUCKETS = 500,                              //!< Buckets assignable to a hash slot
    TLMCHAN_MAX_ENTRIES_PER_RUN = TLMCHAN_HASH_BUCKETS / 2,  //!< Entries sent per run
};

}  // namespace

#endif /* TLMCHAN_CAPPED_IMPL_CFG_HPP_ */
