/**
 * \file
 * \author T. Canham
 * \brief Configuration file for Telemetry Channel component
 *
 * \copyright
 * Copyright 2009-2015, by the California Institute of Technology.
 * ALL RIGHTS RESERVED.  United States Government Sponsorship
 * acknowledged.
 * <br /><br />
 */

#ifndef TLMCHANIMPLCFG_HPP_
#define TLMCHANIMPLCFG_HPP_

// Anonymous namespace for configuration parameters

// TLMCHAN_MAX_ENTRIES defines the maximum number of unique telemetry channels
// the component can store. This is the capacity of the underlying
// Fw::RedBlackTreeMap. It must be >= the number of telemetry channels in the
// system. To determine the number of channels, run "make comp_report_gen" from
// the deployment directory and count the IDs in ComponentReport.txt.
//
// TLMCHAN_MAX_ENTRIES_PER_RUN caps the number of updated entries that
// Run_handler will serialize per invocation. The default (equal to
// TLMCHAN_MAX_ENTRIES) disables the cap and preserves uncapped behavior.
// Lowering this value bounds Run_handler's worst-case execution time, but is
// an observable behavioral change: entries beyond the cap are dropped for the
// cycle and a WARNING_HI TlmChanEpochProcessingCapReached event is emitted.
// Reducing it requires CCB approval for the affected deployment.

namespace {

enum {
    // Maximum number of unique telemetry channels the component can store.
    // This defines the capacity of the underlying RedBlackTreeMap.
    TLMCHAN_MAX_ENTRIES = 500,

    // Maximum number of updated telemetry entries Run_handler will serialize
    // per invocation. The default of TLMCHAN_MAX_ENTRIES makes the cap a
    // no-op and preserves the original uncapped behavior (all updated entries
    // are processed each cycle). Lowering this value bounds Run_handler's
    // worst-case execution time, but it is an observable behavioral change:
    // updated entries beyond the cap are dropped for the cycle and a
    // WARNING_HI TlmChanEpochProcessingCapReached event is emitted. Reducing
    // it therefore requires CCB approval for the affected deployment.
    TLMCHAN_MAX_ENTRIES_PER_RUN = TLMCHAN_MAX_ENTRIES,
};

}

#endif /* TLMCHANIMPLCFG_HPP_ */
