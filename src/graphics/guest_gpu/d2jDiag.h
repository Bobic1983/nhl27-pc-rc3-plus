#ifndef EMULATOR_SRC_GRAPHICS_GUEST_GPU_D2JDIAG_H_
#define EMULATOR_SRC_GRAPHICS_GUEST_GPU_D2JDIAG_H_

// D2j (21.11.2026, measurement only, implemented in bufferCache.cpp): a ring of every compute
// dispatch with what the emulator did with it, and the dispatch packets the command processor
// skipped. Reported next to NHL27GUARDHIST. KYTY_D2J=0 turns it off.

#include "graphics/guest_gpu/d2iDiag.h"

#include <cstdint>

namespace Libs::Graphics {

namespace D2jKind {
constexpr uint8_t Direct = 0, Indirect = 1, IndirectCpuArgs = 2, CpDispatch = 3, CpCondExec = 4;
} // namespace D2jKind
namespace D2jOutcome {
constexpr uint8_t Executed = 0, ZeroGroups = 1, NullShader = 2, BadShader = 3, FillOrClear = 4, DbgSkip = 5,
                  IndirectCpuZero = 6, PredSkip = 7, CondSkip = 8, EarlyOther = 9;
} // namespace D2jOutcome

uint64_t D2jCurrentNumber();
// D2k: a CPU-side event (write fault, upload) on a watched argument record, for NHL27GUARDHIST.
void D2kNoteCpuEvent(uint64_t vaddr, uint64_t size, const char* kind);
void     D2jNoteDispatch(uint8_t kind, uint8_t outcome, uint64_t cs_addr, uint64_t hash, uint32_t gx, uint32_t gy,
                         uint32_t gz, uint64_t args, bool writes, uint64_t tick, int queue);

// Set by the command processor around an indirect dispatch whose counts it read from guest memory
// on the CPU (USE_THREAD_DIMENSIONS), so the direct dispatch it becomes is recorded as such.
inline thread_local bool g_d2j_cpu_args = false;

// One per dispatch call in the render executor: records it when the call returns. The outcome
// stays EarlyOther unless the call sets it.
struct D2jDispatchScope {
	uint8_t  kind    = D2jKind::Direct;
	uint8_t  outcome = D2jOutcome::EarlyOther;
	uint64_t cs_addr = 0;
	uint64_t hash    = 0;
	uint32_t g[3]    = {};
	uint64_t args    = 0;
	bool     writes  = false;
	uint64_t tick    = 0;
	D2jDispatchScope(uint8_t k, uint64_t cs, uint32_t x, uint32_t y, uint32_t z, uint64_t a)
	    : kind(k), cs_addr(cs), g {x, y, z}, args(a) {}
	~D2jDispatchScope() { D2jNoteDispatch(kind, outcome, cs_addr, hash, g[0], g[1], g[2], args, writes, tick, D2iCurrentQueue()); }
	D2jDispatchScope(const D2jDispatchScope&)            = delete;
	D2jDispatchScope& operator=(const D2jDispatchScope&) = delete;
};

} // namespace Libs::Graphics

#endif // EMULATOR_SRC_GRAPHICS_GUEST_GPU_D2JDIAG_H_
