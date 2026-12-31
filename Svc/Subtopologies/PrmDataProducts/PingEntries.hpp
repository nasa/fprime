#ifndef PRMDATAPRODUCTS_PINGENTRIES_HPP
#define PRMDATAPRODUCTS_PINGENTRIES_HPP

namespace PingEntries {
// A REQUEST_DP snapshot is probed in slices of PrmDpWriterCfg::IDS_PER_SLICE IDs, returning to
// the component's queue between slices, so a ping waits for at most one slice rather than for a
// whole request. Projects that raise IDS_PER_SLICE should check these counts against the ping
// rate-group period.
namespace PrmDataProducts_prmDpWriter {
enum { WARN = 3, FATAL = 5 };
}
}  // namespace PingEntries

#endif
