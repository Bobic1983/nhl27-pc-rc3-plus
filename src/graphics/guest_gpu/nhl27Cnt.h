#ifndef EMULATOR_SRC_GRAPHICS_GUEST_GPU_NHL27CNT_H_
#define EMULATOR_SRC_GRAPHICS_GUEST_GPU_NHL27CNT_H_

// CNT (30.11.2026, measurement only, printed only with KYTY_NHL_CNT=1): how many commands the
// execution thread records per game frame, from one flip of the game to the next. Counts only, no
// time per draw. Every thread counts for itself; only the execution thread's counts are read. The
// increments have no branch so the PGO profile of the hot functions still matches.

#include <cstdint>

namespace Libs::Graphics::Nhl27Cnt {

enum Item : uint32_t {
	Draw,         // direct draws
	DrawIndirect, // indirect draw calls (each may hold several draws)
	Dispatch,
	DispatchIndirect,
	Pass,    // beginRendering
	Barrier, // pipelineBarrier + pipelineBarrier2
	Copy,    // copies, blits, resolves, fills, updates and clears outside a pass
	Pipe,    // bindPipeline
	Desc,    // bindDescriptorSets + pushDescriptorSet
	Const,   // pushConstants
	// Operations the game's command buffers asked for (GpuOperationKind).
	OpFirst,
	OpLast = OpFirst + 7,
	// Draws by the area of the pass they are in.
	DrawsMain,   // 2000 or wider
	DrawsSquare, // width == height (shadow maps)
	DrawsMid,    // 600 to 1999
	DrawsSmall,
	ItemCount
};

struct Counts {
	uint64_t v[ItemCount];
	uint32_t bucket; // DrawsMain.. of the pass being recorded
};

inline thread_local constinit Counts t_counts {{}, DrawsSmall};

inline void Add(Item item) noexcept {
	t_counts.v[item]++;
}
inline void AddDraw(Item item) noexcept {
	auto& c = t_counts;
	c.v[item]++;
	c.v[c.bucket]++;
}
inline void AddOp(uint32_t kind) noexcept {
	t_counts.v[OpFirst + (kind & 7u)]++;
}

// Defined in nhl27Cnt.cpp.
void BeginPass(uint32_t width, uint32_t height) noexcept;
// Execution thread, at every flip of the game.
void Flip() noexcept;

} // namespace Libs::Graphics::Nhl27Cnt

#endif /* EMULATOR_SRC_GRAPHICS_GUEST_GPU_NHL27CNT_H_ */
