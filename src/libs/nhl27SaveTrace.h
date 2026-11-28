#ifndef EMULATOR_INCLUDE_EMULATOR_LIBS_NHL27SAVETRACE_H_
#define EMULATOR_INCLUDE_EMULATOR_LIBS_NHL27SAVETRACE_H_

// NHL debugging (probe S1): trace of every savedata file operation and SaveData API call, with
// result and candidate guest return addresses (guest-range values found on the stack above the
// call). Purpose: find which game code decides "save failed" when a franchise is loaded.
// KYTY_NHL_SAVE_TRACE=0 disables it. Diagnostic only, no behavior change.

#include <cstddef>
#include <string_view>

namespace Libs::Nhl27SaveTrace {

bool Enabled();

inline bool IsSavePath(std::string_view path) {
	return path.starts_with("/savedata");
}

inline bool IsSavePath(const char* path) {
	return path != nullptr && IsSavePath(std::string_view(path));
}

// One line "NHL27SAVE t=<ms> <text> callers=... [hex=...]"; data/size: optional payload (max 512 bytes shown).
[[gnu::noinline]] void LineHex(const void* data, size_t size, const char* fmt, ...);

} // namespace Libs::Nhl27SaveTrace

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define NHL27SAVE_LINE(...) ::Libs::Nhl27SaveTrace::LineHex(nullptr, 0, __VA_ARGS__)

#endif
