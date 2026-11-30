#include "graphics/guest_gpu/nhl27Cnt.h"

#include "common/hitchWhy.h"

#include <SDL3/SDL_timer.h>

#include <cstdio>
#include <cstdlib>

namespace Libs::Graphics::Nhl27Cnt {

void BeginPass(uint32_t width, uint32_t height) noexcept {
	auto& c  = t_counts;
	c.bucket = width >= 2000 ? DrawsMain : width == height ? DrawsSquare : width >= 600 ? DrawsMid : DrawsSmall;
	c.v[Pass]++;
}

namespace {
constexpr int Bins = 3; // busy < 14 ms, 14 to 16.7 ms, longer

struct Bin {
	uint64_t n;
	double   dt, busy, wait;
	uint64_t v[ItemCount];
};

void Print(const char* head, const Bin& b) {
	static constexpr const char* names[ItemCount] = {"draw",  "drawi", "disp",   "dispi", "pass",  "barr", "copy", "pipe",
	                                                 "desc",  "const", "oIdx",   "oAuto", "oInd",  "oDisp", "oDispi", "oCb",
	                                                 "o6",    "o7",    "dMain",  "dSq",   "dMid",  "dSmall"};
	const double n = static_cast<double>(b.n);
	char         text[1024];
	int used = std::snprintf(text, sizeof(text), "%s dt=%.2f busy=%.2f wait=%.2f", head, b.dt / n, b.busy / n, b.wait / n);
	for (uint32_t i = 0; i < ItemCount && used > 0 && used < static_cast<int>(sizeof(text)); i++) {
		used += std::snprintf(text + used, sizeof(text) - static_cast<size_t>(used), " %s=%.0f", names[i],
		                      static_cast<double>(b.v[i]) / n);
	}
	std::printf("%s\n", text);
}
} // namespace

void Flip() noexcept {
	static const bool on = [] {
		const char* value = std::getenv("KYTY_NHL_CNT");
		const bool  r     = value != nullptr && value[0] == '1' && Common::HitchWhy::Enabled();
		std::printf("NHL27CNT: rev=a on=%d\n", r ? 1 : 0);
		std::fflush(stdout);
		return r;
	}();
	if (!on) {
		return;
	}
	namespace W = Common::HitchWhy;

	constexpr int   draw         = static_cast<int>(W::Role::Draw);
	static Counts   seen         = {};
	static uint64_t seen_ns      = 0;
	static uint64_t seen_idle    = 0;
	static uint64_t seen_wait    = 0;
	static uint64_t window_start = 0;
	static Bin      bins[Bins]   = {};
	const uint64_t  now          = W::NowNs();
	const uint64_t  idle         = W::Detail::g_idle[draw].ns.load(std::memory_order_relaxed);
	uint64_t        wait         = 0;
	for (auto& slot: W::Detail::g_slots[draw]) {
		wait += slot.wait_ns.load(std::memory_order_relaxed);
	}
	const bool first = seen_ns == 0;
	Bin        frame {};
	frame.n    = 1;
	frame.dt   = static_cast<double>(now - seen_ns) / 1e6;
	frame.wait = static_cast<double>(wait - seen_wait) / 1e6;
	frame.busy = frame.dt - static_cast<double>(idle - seen_idle) / 1e6;
	for (uint32_t i = 0; i < ItemCount; i++) {
		frame.v[i] = t_counts.v[i] - seen.v[i];
	}
	seen      = t_counts;
	seen_ns   = now;
	seen_idle = idle;
	seen_wait = wait;
	if (first) {
		window_start = now;
		return;
	}
	const double t = static_cast<double>(SDL_GetTicks()) / 1000.0;
	char         head[96];
	if (W::Rate() == 0) {
		const int b   = frame.busy < 14.0 ? 0 : frame.busy <= 16.7 ? 1 : 2;
		auto&     bin = bins[b];
		bin.n++;
		bin.dt += frame.dt;
		bin.busy += frame.busy;
		bin.wait += frame.wait;
		for (uint32_t i = 0; i < ItemCount; i++) {
			bin.v[i] += frame.v[i];
		}
		if (b == 2 || frame.dt > 22.0) {
			std::snprintf(head, sizeof(head), "NHL27CNT: f t=%.2f", t);
			Print(head, frame);
		}
	}
	if (now - window_start >= 1000000000ull) {
		window_start = now;
		for (int b = 0; b < Bins; b++) {
			if (bins[b].n != 0) {
				std::snprintf(head, sizeof(head), "NHL27CNT: s t=%.2f bin=%d n=%llu", t, b,
				              static_cast<unsigned long long>(bins[b].n));
				Print(head, bins[b]);
			}
			bins[b] = {};
		}
	}
}

} // namespace Libs::Graphics::Nhl27Cnt
