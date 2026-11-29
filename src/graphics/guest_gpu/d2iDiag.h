#ifndef EMULATOR_SRC_GRAPHICS_GUEST_GPU_D2IDIAG_H_
#define EMULATOR_SRC_GRAPHICS_GUEST_GPU_D2IDIAG_H_

// D2i (21.11.2026, measurement only, see d2iStallWatch.cpp):
// - the guest queue and sequence of the operation the execution thread runs (for NHL27GUARDHIST),
// - NHL27STALL / NHL27STALLSTACK: when one operation runs 0.7 s or longer, a watchdog thread takes a
//   snapshot of the execution thread's stack and of guest threads stuck in the page-fault handler.
// KYTY_D2I_STALL=0 turns the watchdog off.

#include <cstdint>

namespace Libs::Graphics {

void     D2iSetOperation(int queue, uint64_t sequence, uint64_t op_kind);
void     D2iEndOperation();
int      D2iCurrentQueue();
uint64_t D2iCurrentSequence();
void     D2iStartStallWatch();
void     D2iFaultEnter(uint64_t address = 0, bool write = false);
void     D2iFaultLeave();
// P60: a presented frame and its length (KYTY_NHL_P60=1, see d2iStallWatch.cpp).
void     P60NoteFrame(float dt_ms);
// D2l: the step of HandleFault the calling thread is in (a string literal), shown by NHL27FAULTWAIT.
void     D2iFaultPhase(const char* phase);

struct D2iOperationScope {
	D2iOperationScope() = default;
	~D2iOperationScope() { D2iEndOperation(); }
	D2iOperationScope(const D2iOperationScope&)            = delete;
	D2iOperationScope& operator=(const D2iOperationScope&) = delete;
};

struct D2iFaultScope {
	D2iFaultScope() { D2iFaultEnter(); }
	D2iFaultScope(uint64_t address, bool write) { D2iFaultEnter(address, write); }
	~D2iFaultScope() { D2iFaultLeave(); }
	D2iFaultScope(const D2iFaultScope&)            = delete;
	D2iFaultScope& operator=(const D2iFaultScope&) = delete;
};

} // namespace Libs::Graphics

#endif // EMULATOR_SRC_GRAPHICS_GUEST_GPU_D2IDIAG_H_
