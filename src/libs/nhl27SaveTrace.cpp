#include "libs/nhl27SaveTrace.h"

#include "loader/timer.h"

#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace Libs::Nhl27SaveTrace {

static constexpr int MAX_LINES = 6000;

bool Enabled() {
	static const bool enabled = [] {
		const char* v = std::getenv("KYTY_NHL_SAVE_TRACE");
		const bool  e = (v == nullptr || v[0] != '0');
		std::printf("NHL27SAVETRACE: on=%d\n", e ? 1 : 0);
		std::fflush(stdout);
		return e;
	}();
	return enabled;
}

// Host and guest share the thread stack, so guest caller frames lie above this one. Stale values
// are possible; the first hits are the most reliable.
[[gnu::noinline]] static void AppendGuestCallers(std::string* out) {
	volatile uint64_t marker = 0;
	const auto        start  = reinterpret_cast<uintptr_t>(&marker) & ~uintptr_t {7};
	uintptr_t         end    = start + 0x1800;
#if defined(_WIN32)
	MEMORY_BASIC_INFORMATION info {};
	if (VirtualQuery(reinterpret_cast<const void*>(start), &info, sizeof(info)) == 0) {
		return;
	}
	const auto region_end = reinterpret_cast<uintptr_t>(info.BaseAddress) + info.RegionSize;
	if (region_end < end) {
		end = region_end;
	}
#endif
	int  hits = 0;
	char buf[24];
	out->append(" callers=");
	for (uintptr_t p = start; p + 8 <= end && hits < 12; p += 8) {
		const uint64_t v = *reinterpret_cast<const uint64_t*>(p);
		if (v >= 0x0000000900000000ull && v < 0x0000000980000000ull) {
			std::snprintf(buf, sizeof(buf), "%s%llx", hits == 0 ? "" : ",",
			              static_cast<unsigned long long>(v));
			out->append(buf);
			hits++;
		}
	}
}

static void AppendHex(std::string* out, const void* data, size_t size) {
	static constexpr size_t MAX_BYTES = 512;
	if (data == nullptr || size == 0) {
		return;
	}
	const auto*  b = static_cast<const uint8_t*>(data);
	const size_t n = size < MAX_BYTES ? size : MAX_BYTES;
	out->append(" hex=");
	char buf[4];
	for (size_t i = 0; i < n; i++) {
		std::snprintf(buf, sizeof(buf), "%02x", b[i]);
		out->append(buf);
	}
	if (n < size) {
		out->append("..");
	}
}

void LineHex(const void* data, size_t size, const char* fmt, ...) {
	if (!Enabled()) {
		return;
	}
	static std::atomic_int count {0};
	const int              n = count.fetch_add(1);
	if (n >= MAX_LINES) {
		if (n == MAX_LINES) {
			std::printf("NHL27SAVE limit %d reached, further lines dropped\n", MAX_LINES);
			std::fflush(stdout);
		}
		return;
	}
	char    text[768];
	va_list args;
	va_start(args, fmt);
	std::vsnprintf(text, sizeof(text), fmt, args);
	va_end(args);

	std::string line = "NHL27SAVE t=" +
	                   std::to_string(static_cast<uint64_t>(Loader::Timer::GetTimeMs())) + " " +
	                   text;
	AppendGuestCallers(&line);
	AppendHex(&line, data, size);
	line.push_back('\n');

	static std::mutex mutex;
	std::lock_guard   lock(mutex);
	std::fputs(line.c_str(), stdout);
	std::fflush(stdout);
}

} // namespace Libs::Nhl27SaveTrace
