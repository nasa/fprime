#ifndef SVC_SEQ_CMD_UID_HPP
#define SVC_SEQ_CMD_UID_HPP

#include <Fw/FPrimeBasicTypes.hpp>

namespace Svc {
//! Layout of the command UID a sequencer sends as the command context:
//! sequence index in the upper 16 bits, command index in the lower 16 bits
namespace SeqCmdUid {

//! Mask of a 16-bit index
constexpr U32 INDEX_MASK = 0xFFFF;

//! Shift of the sequence index within the UID
constexpr U32 SEQUENCE_INDEX_SHIFT = 16;

//! Mask of the sequence index within the UID
constexpr U32 SEQUENCE_INDEX_MASK = 0xFFFF0000;

}  // namespace SeqCmdUid
}  // namespace Svc

#endif
