// D2i (21.11.2026, measurement only): see d2iDiag.h.
//
// "Type C" stalls: one execution-thread operation runs for seconds while guest threads sit in the
// page-fault handler and the GPU is idle. NHL27HITCHWHY only says "d_rest" (unnamed work). This
// watchdog names the work: when an operation has run 0.7 s (and again at 2.5 s), it suspends the
// execution thread for a moment, copies its registers and the top of its stack, resumes it, and
// prints the instruction pointer and the return addresses found on the stack (module+offset, to
// symbolize with llvm-symbolizer and the matching kyty_emulator.pdb). The same for up to three
// guest threads that have been in the page-fault handler for 0.5 s or longer.
//
// Nothing is printed and no lock is taken while a thread is suspended: the snapshot uses only
// GetThreadContext and ReadProcessMemory (system calls), so a suspended thread holding the CRT or
// loader lock cannot deadlock the watchdog.

#include "graphics/guest_gpu/d2iDiag.h"

#include "common/hitchWhy.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <thread>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
#endif

namespace Libs::Graphics {

namespace {

bool Enabled() {
	static const bool enabled = [] {
		const char* value = std::getenv("KYTY_D2I_STALL");
		return value == nullptr || value[0] != '0';
	}();
	return enabled;
}

int64_t NowNs() {
	return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
	    .count();
}

std::atomic<int>      g_queue {-1};
std::atomic<uint64_t> g_sequence {0};
std::atomic<uint64_t> g_kind {0};
std::atomic<int64_t>  g_op_start {0};
std::atomic<uint32_t> g_exec_tid {0};
std::atomic<bool>     g_started {false};

struct FaultSlot {
	std::atomic<uint32_t> tid {0};
	std::atomic<int64_t>  start {0};
	std::atomic<uint64_t>    address {0}; // D2k
	std::atomic<bool>        write {false};
	std::atomic<const char*> phase {nullptr}; // D2l
	std::atomic<int64_t>     phase_start {0};
};
constexpr size_t                  FaultSlots = 32;
std::array<FaultSlot, FaultSlots> g_fault_slots;
thread_local int                  t_fault_slot  = -1;
thread_local int                  t_fault_depth = 0;

#if defined(_WIN32)

struct Snapshot {
	bool                  ok  = false;
	uint64_t              rip = 0;
	uint64_t              rsp = 0;
	std::vector<uint64_t> stack;
};

Snapshot TakeSnapshot(uint32_t tid) {
	Snapshot snap;
	if (tid == 0 || tid == GetCurrentThreadId()) {
		return snap;
	}
	HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, tid);
	if (thread == nullptr) {
		return snap;
	}
	// Allocate before suspending: the suspended thread may hold the heap lock.
	constexpr size_t MaxBytes = 32 * 1024;
	snap.stack.resize(MaxBytes / 8);
	size_t kept = 0;
	if (SuspendThread(thread) != static_cast<DWORD>(-1)) {
		CONTEXT context {};
		context.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
		if (GetThreadContext(thread, &context) != 0) {
			snap.rip = context.Rip;
			snap.rsp = context.Rsp;
			// The top of the stack, as much of 32 KiB as is readable (ReadProcessMemory fails on a
			// range with an unreadable page, so try smaller sizes).
			for (size_t bytes = MaxBytes; bytes >= 4096; bytes /= 2) {
				SIZE_T read = 0;
				if (ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(context.Rsp), snap.stack.data(),
				                      bytes, &read) != 0) {
					kept = read / 8;
					break;
				}
			}
			snap.ok = true;
		}
		ResumeThread(thread);
	}
	CloseHandle(thread);
	snap.stack.resize(kept);
	return snap;
}

struct Module {
	uint64_t begin = 0;
	uint64_t end   = 0;
	char     name[64] {};
};

std::vector<Module> ListModules() {
	std::vector<Module> modules;
	std::array<HMODULE, 512> handles {};
	DWORD                    needed = 0;
	if (EnumProcessModules(GetCurrentProcess(), handles.data(), static_cast<DWORD>(sizeof(handles)), &needed) == 0) {
		return modules;
	}
	const size_t count = std::min<size_t>(needed / sizeof(HMODULE), handles.size());
	for (size_t i = 0; i < count; i++) {
		MODULEINFO info {};
		if (GetModuleInformation(GetCurrentProcess(), handles[i], &info, sizeof(info)) == 0) {
			continue;
		}
		Module module;
		module.begin = reinterpret_cast<uint64_t>(info.lpBaseOfDll);
		module.end   = module.begin + info.SizeOfImage;
		char path[MAX_PATH] {};
		GetModuleBaseNameA(GetCurrentProcess(), handles[i], path, MAX_PATH);
		std::snprintf(module.name, sizeof(module.name), "%s", path);
		modules.push_back(module);
	}
	return modules;
}

const Module* FindModule(const std::vector<Module>& modules, uint64_t address) {
	for (const auto& module: modules) {
		if (address >= module.begin && address < module.end) {
			return &module;
		}
	}
	return nullptr;
}

// A return address follows a call instruction: E8 rel32, FF /2 with a register, a [reg+disp8] or
// a [rip+disp32]/[reg+disp32] operand (with or without a REX prefix).
bool FollowsCall(uint64_t address) {
	uint8_t bytes[8] {};
	SIZE_T  read = 0;
	if (ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address - 8), bytes, 8, &read) == 0 ||
	    read != 8) {
		return false;
	}
	const auto is_call_modrm = [](uint8_t modrm, uint8_t mod) { return ((modrm >> 3u) & 7u) == 2 && (modrm >> 6u) == mod; };
	if (bytes[3] == 0xE8) {
		return true; // call rel32
	}
	if (bytes[6] == 0xFF && is_call_modrm(bytes[7], 3)) {
		return true; // call reg
	}
	if (bytes[5] == 0xFF && is_call_modrm(bytes[6], 1)) {
		return true; // call [reg+disp8]
	}
	if (bytes[4] == 0xFF && is_call_modrm(bytes[5], 1)) {
		return true; // call [reg+sib+disp8]
	}
	if (bytes[2] == 0xFF && (is_call_modrm(bytes[3], 0) || is_call_modrm(bytes[3], 2))) {
		return true; // call [rip+disp32] / [reg+disp32]
	}
	if (bytes[1] == 0xFF && is_call_modrm(bytes[2], 2)) {
		return true; // call [reg+sib+disp32]
	}
	return false;
}

void PrintSnapshot(const char* who, uint32_t tid, int64_t age_ns, const Snapshot& snap, const std::vector<Module>& modules) {
	char line[2048];
	int  used = std::snprintf(line, sizeof(line), "NHL27STALLSTACK who=%s tid=%u age=%.0fms", who, tid,
	                          static_cast<double>(age_ns) / 1e6);
	const auto append = [&](uint64_t address) {
		if (used <= 0 || static_cast<size_t>(used) >= sizeof(line) - 64) {
			return;
		}
		const auto* module = FindModule(modules, address);
		if (module != nullptr) {
			used += std::snprintf(line + used, sizeof(line) - used, " %s+0x%llx", module->name,
			                      static_cast<unsigned long long>(address - module->begin));
		} else {
			used += std::snprintf(line + used, sizeof(line) - used, " 0x%llx", static_cast<unsigned long long>(address));
		}
	};
	if (!snap.ok) {
		std::printf("%s (no snapshot)\n", line);
		return;
	}
	used += std::snprintf(line + used, sizeof(line) - used, " rip=");
	append(snap.rip);
	used += std::snprintf(line + used, sizeof(line) - used, " |");
	int frames = 0;
	for (uint64_t value: snap.stack) {
		if (frames >= 28) {
			break;
		}
		const auto* module = FindModule(modules, value);
		if (module == nullptr || value - module->begin < 0x1000 || !FollowsCall(value)) {
			continue;
		}
		append(value);
		frames++;
	}
	std::printf("%s\n", line);
}

void Report(int64_t age_ns, int sample) {
	const uint32_t exec_tid = g_exec_tid.load(std::memory_order_relaxed);
	const int64_t  now      = NowNs();
	// Snapshots first (threads are suspended only inside TakeSnapshot), printing afterwards.
	const Snapshot exec_snap = TakeSnapshot(exec_tid);
	struct Faulting {
		uint32_t tid;
		int64_t  age;
		Snapshot snap;
	};
	std::vector<Faulting> faulting;
	int                   in_fault = 0;
	for (auto& slot: g_fault_slots) {
		const uint32_t tid   = slot.tid.load(std::memory_order_acquire);
		const int64_t  start = slot.start.load(std::memory_order_acquire);
		if (tid == 0 || start == 0) {
			continue;
		}
		in_fault++;
		if (now - start >= 500'000'000 && faulting.size() < 3) {
			faulting.push_back({tid, now - start, {}});
		}
	}
	for (auto& f: faulting) {
		f.snap = TakeSnapshot(f.tid);
	}
	const auto modules = ListModules();
	const auto kind    = g_kind.load(std::memory_order_relaxed);
	const auto wall    = std::time(nullptr);
	std::tm    local {};
	localtime_s(&local, &wall);
	std::printf("NHL27STALL %02d:%02d:%02d sample=%d op_age=%.0fms kind=%u op=0x%x queue=0x%x seq=%llu "
	            "threads_in_fault=%d (>=0.5s: %zu)\n",
	            local.tm_hour, local.tm_min, local.tm_sec, sample, static_cast<double>(age_ns) / 1e6,
	            static_cast<uint32_t>(kind & 0xffu), static_cast<uint32_t>(kind >> 8u),
	            static_cast<uint32_t>(g_queue.load(std::memory_order_relaxed)),
	            static_cast<unsigned long long>(g_sequence.load(std::memory_order_relaxed)), in_fault, faulting.size());
	PrintSnapshot("exec", exec_tid, age_ns, exec_snap, modules);
	for (const auto& f: faulting) {
		PrintSnapshot("fault", f.tid, f.age, f.snap, modules);
	}
	std::fflush(stdout);
}

// D2k (21.11.2026): the 5.8 s freeze in overtime had no long operation at all: the execution
// thread was idle while guest threads sat in the page-fault handler. When a thread has been in the
// handler for 2 s (and again at 5 s), snapshot every thread of the process (NHL27FAULTWAIT, then
// NHL27STALLSTACK lines; who=exec / fault / thread): who waits, and who could release it.
// D2l (21.11.2026): the D2k report came too late (the waits had ended when it printed). Now the
// threads in the handler and the execution thread are snapshotted first, right away, and every
// slot is listed with its age, address and HandleFault step (NHL27FAULTSLOT), then the others.
void ReportFaultWait(uint32_t tid, int64_t age_ns, uint64_t address, bool write, int sample) {
	const int64_t  t0       = NowNs();
	const uint32_t exec_tid = g_exec_tid.load(std::memory_order_relaxed);
	const uint32_t self     = GetCurrentThreadId();
	struct SlotView {
		uint32_t    tid;
		int64_t     age;
		int64_t     phase_age;
		uint64_t    address;
		bool        write;
		const char* phase;
		Snapshot    snap;
	};
	std::vector<SlotView> slots;
	slots.reserve(FaultSlots);
	for (auto& slot: g_fault_slots) {
		const uint32_t t     = slot.tid.load(std::memory_order_acquire);
		const int64_t  begin = slot.start.load(std::memory_order_acquire);
		if (t == 0 || begin == 0) {
			continue;
		}
		const char* phase = slot.phase.load(std::memory_order_acquire);
		slots.push_back({t, t0 - begin, t0 - slot.phase_start.load(std::memory_order_relaxed),
		                 slot.address.load(std::memory_order_relaxed), slot.write.load(std::memory_order_relaxed),
		                 phase != nullptr ? phase : "?", {}});
	}
	for (auto& s: slots) {
		s.snap = TakeSnapshot(s.tid);
	}
	const Snapshot exec_first = TakeSnapshot(exec_tid);
	const int64_t  t1         = NowNs();
	{
		const auto modules = ListModules();
		const auto wall    = std::time(nullptr);
		std::tm    local {};
		localtime_s(&local, &wall);
		const int64_t op_start = g_op_start.load(std::memory_order_acquire);
		std::printf("NHL27FAULTWAIT %02d:%02d:%02d sample=%d tid=%u age=%.0fms addr=0x%llx %s slots=%zu exec_op=%s "
		            "op_age=%.0fms queue=0x%x seq=%llu snap_ms=%.1f\n",
		            local.tm_hour, local.tm_min, local.tm_sec, sample, tid, static_cast<double>(age_ns) / 1e6,
		            static_cast<unsigned long long>(address), write ? "write" : "read", slots.size(),
		            op_start != 0 ? "running" : "idle", op_start != 0 ? static_cast<double>(t0 - op_start) / 1e6 : 0.0,
		            static_cast<uint32_t>(g_queue.load(std::memory_order_relaxed)),
		            static_cast<unsigned long long>(g_sequence.load(std::memory_order_relaxed)),
		            static_cast<double>(t1 - t0) / 1e6);
		for (const auto& s: slots) {
			std::printf("NHL27FAULTSLOT tid=%u age=%.0fms addr=0x%llx %s step=%s step_age=%.0fms%s\n", s.tid,
			            static_cast<double>(s.age) / 1e6, static_cast<unsigned long long>(s.address),
			            s.write ? "write" : "read", s.phase, static_cast<double>(s.phase_age) / 1e6,
			            s.tid == exec_tid ? " (exec)" : "");
			PrintSnapshot("fault", s.tid, s.age, s.snap, modules);
		}
		PrintSnapshot("exec", exec_tid, 0, exec_first, modules);
		std::fflush(stdout);
	}
	std::vector<uint32_t> tids;
	tids.reserve(256);
	HANDLE list = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
	if (list != INVALID_HANDLE_VALUE) {
		THREADENTRY32 entry {};
		entry.dwSize = sizeof(entry);
		const DWORD pid = GetCurrentProcessId();
		for (BOOL ok = Thread32First(list, &entry); ok != 0; ok = Thread32Next(list, &entry)) {
			const uint32_t t = entry.th32ThreadID;
			// D2l: the handler threads and the execution thread were printed above.
			const bool done = t == exec_tid ||
			                  std::any_of(slots.begin(), slots.end(), [t](const SlotView& s) { return s.tid == t; });
			if (entry.th32OwnerProcessID == pid && t != self && !done && tids.size() < 256) {
				tids.push_back(t);
			}
		}
		CloseHandle(list);
	}
	struct Shot {
		uint32_t tid;
		Snapshot snap;
	};
	std::vector<Shot> shots;
	shots.reserve(tids.size());
	for (const auto t: tids) {
		shots.push_back({t, {}});
	}
	for (auto& s: shots) {
		s.snap = TakeSnapshot(s.tid);
	}
	int in_fault = 0;
	for (auto& slot: g_fault_slots) {
		if (slot.tid.load(std::memory_order_acquire) != 0) {
			in_fault++;
		}
	}
	const auto modules = ListModules();
	std::printf("NHL27FAULTWAIT others: threads=%zu still_in_fault=%d total_ms=%.1f\n", shots.size(), in_fault,
	            static_cast<double>(NowNs() - t0) / 1e6);
	for (const auto& s: shots) {
		PrintSnapshot("thread", s.tid, 0, s.snap, modules);
	}
	std::fflush(stdout);
}

void WatchLoop() {
	int64_t last_start = 0;
	int     samples    = 0;
	int     reports    = 0;
	int64_t fault_episode = 0; // D2k: start of the oldest fault already reported
	int     fault_samples = 0;
	int     fault_reports = 0;
	for (;;) {
		std::this_thread::sleep_for(std::chrono::milliseconds(50));
		{
			// D2k: the oldest guest thread in the page-fault handler.
			uint32_t old_tid = 0;
			int64_t  old_start = 0;
			uint64_t old_address = 0;
			bool     old_write   = false;
			for (auto& slot: g_fault_slots) {
				const uint32_t tid   = slot.tid.load(std::memory_order_acquire);
				const int64_t  begin = slot.start.load(std::memory_order_acquire);
				if (tid != 0 && begin != 0 && (old_start == 0 || begin < old_start)) {
					old_tid     = tid;
					old_start   = begin;
					old_address = slot.address.load(std::memory_order_relaxed);
					old_write   = slot.write.load(std::memory_order_relaxed);
				}
			}
			if (old_start != fault_episode) {
				fault_episode = old_start;
				fault_samples = 0;
			}
			if (old_start != 0) {
				const int64_t age = NowNs() - old_start;
				// D2l: 1 s and 3 s (D2k: 2 s and 5 s; the 2 s report found the waits already over).
				if ((fault_samples == 0 && age >= 1'000'000'000) || (fault_samples == 1 && age >= 3'000'000'000)) {
					fault_samples++;
					if (fault_reports < 16) {
						fault_reports++;
						ReportFaultWait(old_tid, age, old_address, old_write, fault_samples);
					}
				}
			}
		}
		const int64_t start = g_op_start.load(std::memory_order_acquire);
		if (start == 0) {
			continue;
		}
		if (start != last_start) {
			last_start = start;
			samples    = 0;
		}
		const int64_t age = NowNs() - start;
		if ((samples == 0 && age >= 700'000'000) || (samples == 1 && age >= 2'500'000'000)) {
			samples++;
			if (reports < 80) {
				reports++;
				Report(age, samples);
			}
		}
	}
}

#endif // _WIN32

// P60 (29.11.2026, measurement only, off unless KYTY_NHL_P60=1): a sampling profile of the execution
// thread while the game asks for 60 Hz. Every 5 ms the thread is suspended for a moment, its
// instruction pointer and the top of its stack are copied, and it is resumed. Samples and frames go
// to p60_<time>.txt in the working directory, all sorting is done offline:
//   M begin end name                    a module
//   F frame dt_ms rate wall_ms          a presented frame (samples carry the number of the last one)
//   S frame busy held_us rip|callers    busy = an operation is running, held_us = how long suspended
//   C samples failed held_us max_us     the cost of the sampler itself, about once per second
bool P60Enabled() {
	static const bool enabled = [] {
		const char* value = std::getenv("KYTY_NHL_P60");
		return value != nullptr && value[0] == '1';
	}();
	return enabled;
}

struct P60Frame {
	std::atomic<float>   dt {0.0f};
	std::atomic<int>     rate {0};
	std::atomic<int64_t> wall_ms {0};
};
constexpr uint32_t              P60Frames = 256;
std::array<P60Frame, P60Frames> g_p60_frames;
std::atomic<uint32_t>           g_p60_frame {0};

#if defined(_WIN32)

void P60Loop() {
	const auto wall = std::time(nullptr);
	std::tm    local {};
	localtime_s(&local, &wall);
	char name[64];
	std::snprintf(name, sizeof(name), "p60_%04d%02d%02d_%02d%02d%02d.txt", local.tm_year + 1900, local.tm_mon + 1,
	              local.tm_mday, local.tm_hour, local.tm_min, local.tm_sec);
	std::FILE* file  = std::fopen(name, "wb");
	HANDLE     timer = CreateWaitableTimerExW(nullptr, nullptr, 0x00000002 /* high resolution */, TIMER_ALL_ACCESS);
	std::printf("NHL27P60: on=1 file=%s open=%d timer=%d\n", name, file != nullptr ? 1 : 0, timer != nullptr ? 1 : 0);
	std::fflush(stdout);
	if (file == nullptr || timer == nullptr) {
		return;
	}
	// Above normal: it must not be descheduled while the execution thread is suspended.
	SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
	static std::array<uint64_t, 1024> stack; // 8 KiB, copied while the thread is suspended
	static char                       line[1024];
	std::vector<Module>               modules;
	const auto                        exe          = reinterpret_cast<uint64_t>(GetModuleHandleW(nullptr));
	uint64_t                          exe_end      = 0;
	HANDLE                            thread       = nullptr;
	uint32_t                          thread_tid   = 0;
	uint32_t                          seen_frame   = 0;
	uint64_t                          samples      = 0;
	uint64_t                          failed       = 0;
	int64_t                           held_sum     = 0;
	int64_t                           held_max     = 0;
	int64_t                           next_flush   = 0;
	int64_t                           next_modules = 0;
	for (;;) {
		LARGE_INTEGER due {};
		due.QuadPart = -50'000; // 5 ms
		if (SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE) == 0) {
			return;
		}
		WaitForSingleObject(timer, INFINITE);
		const int64_t now = NowNs();
		if (now >= next_modules) {
			next_modules = now + 60'000'000'000;
			modules      = ListModules();
			for (const auto& module: modules) {
				std::fprintf(file, "M %llx %llx %s\n", static_cast<unsigned long long>(module.begin),
				             static_cast<unsigned long long>(module.end), module.name);
				if (module.begin == exe) {
					exe_end = module.end;
				}
			}
		}
		const uint32_t frame = g_p60_frame.load(std::memory_order_acquire);
		if (frame - seen_frame > P60Frames / 2) {
			seen_frame = frame - P60Frames / 2;
		}
		while (seen_frame != frame) {
			seen_frame++;
			const auto& entry = g_p60_frames[seen_frame % P60Frames];
			std::fprintf(file, "F %u %.2f %d %lld\n", seen_frame,
			             static_cast<double>(entry.dt.load(std::memory_order_relaxed)),
			             entry.rate.load(std::memory_order_relaxed),
			             static_cast<long long>(entry.wall_ms.load(std::memory_order_relaxed)));
		}
		if (now >= next_flush) {
			next_flush = now + 1'000'000'000;
			std::fprintf(file, "C %llu %llu %.1f %.1f\n", static_cast<unsigned long long>(samples),
			             static_cast<unsigned long long>(failed), static_cast<double>(held_sum) / 1e3,
			             static_cast<double>(held_max) / 1e3);
			std::fflush(file);
			samples  = 0;
			failed   = 0;
			held_sum = 0;
			held_max = 0;
		}
		if (!Common::HitchWhy::InPlay()) {
			continue;
		}
		const uint32_t tid = g_exec_tid.load(std::memory_order_relaxed);
		if (tid != thread_tid) {
			if (thread != nullptr) {
				CloseHandle(thread);
			}
			thread     = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, tid);
			thread_tid = tid;
		}
		if (thread == nullptr) {
			continue;
		}
		CONTEXT context {};
		context.ContextFlags = CONTEXT_CONTROL;
		SIZE_T        read   = 0;
		bool          ok     = false;
		const bool    busy   = g_op_start.load(std::memory_order_acquire) != 0;
		const int64_t t0     = NowNs();
		// Between suspend and resume only system calls: no lock, no allocation, no output.
		if (SuspendThread(thread) != static_cast<DWORD>(-1)) {
			if (GetThreadContext(thread, &context) != 0) {
				ok = true;
				for (size_t bytes = sizeof(stack); bytes >= 1024; bytes /= 2) {
					if (ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(context.Rsp), stack.data(), bytes,
					                      &read) != 0) {
						break;
					}
					read = 0;
				}
			}
			ResumeThread(thread);
		}
		const int64_t held = NowNs() - t0;
		held_sum += held;
		held_max = std::max(held_max, held);
		samples++;
		if (!ok) {
			failed++;
			continue;
		}
		int used = std::snprintf(line, sizeof(line), "S %u %d %.0f %llx|", frame, busy ? 1 : 0,
		                         static_cast<double>(held) / 1e3, static_cast<unsigned long long>(context.Rip));
		// Only callers inside the emulator: return addresses found on the stack (a guess, old values
		// can look like callers).
		int frames = 0;
		for (size_t i = 0; i < read / 8 && frames < 20; i++) {
			const uint64_t value = stack[i];
			if (value < exe + 0x1000 || value >= exe_end || !FollowsCall(value)) {
				continue;
			}
			used += std::snprintf(line + used, sizeof(line) - static_cast<size_t>(used), " %llx",
			                      static_cast<unsigned long long>(value - exe));
			frames++;
		}
		std::fprintf(file, "%s\n", line);
	}
}

#endif // _WIN32

} // namespace

void P60NoteFrame(float dt_ms) {
	if (!P60Enabled()) {
		return;
	}
	const uint32_t frame = g_p60_frame.load(std::memory_order_relaxed) + 1;
	auto&          entry = g_p60_frames[frame % P60Frames];
	entry.dt.store(dt_ms, std::memory_order_relaxed);
	entry.rate.store(Common::HitchWhy::Rate(), std::memory_order_relaxed);
	entry.wall_ms.store(
	    std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count(),
	    std::memory_order_relaxed);
	g_p60_frame.store(frame, std::memory_order_release);
}

void D2iSetOperation(int queue, uint64_t sequence, uint64_t op_kind) {
	g_queue.store(queue, std::memory_order_relaxed);
	g_sequence.store(sequence, std::memory_order_relaxed);
	g_kind.store(op_kind, std::memory_order_relaxed);
	g_op_start.store(NowNs(), std::memory_order_release);
}

void D2iEndOperation() {
	g_op_start.store(0, std::memory_order_release);
}

int D2iCurrentQueue() {
	return g_queue.load(std::memory_order_relaxed);
}

uint64_t D2iCurrentSequence() {
	return g_sequence.load(std::memory_order_relaxed);
}

void D2iStartStallWatch() {
#if defined(_WIN32)
	g_exec_tid.store(GetCurrentThreadId(), std::memory_order_relaxed);
	static std::atomic<bool> p60_started {false};
	if (P60Enabled() && !p60_started.exchange(true)) {
		std::thread(P60Loop).detach();
	}
	if (!Enabled() || g_started.exchange(true)) {
		return;
	}
	std::printf("NHL27STALL: watchdog on (operations >= 0.7 s, page-fault waits >= 1 s; KYTY_D2I_STALL=0 turns it off)\n");
	std::fflush(stdout);
	std::thread(WatchLoop).detach();
#endif
}

void D2iFaultEnter(uint64_t address, bool write) {
#if defined(_WIN32)
	if (!Enabled() || t_fault_depth++ > 0) {
		return;
	}
	const uint32_t tid = GetCurrentThreadId();
	for (size_t n = 0; n < FaultSlots; n++) {
		auto&    slot     = g_fault_slots[(tid + n) % FaultSlots];
		uint32_t expected = 0;
		if (slot.tid.compare_exchange_strong(expected, tid, std::memory_order_acq_rel)) {
			const int64_t now = NowNs();
			slot.address.store(address, std::memory_order_relaxed);
			slot.write.store(write, std::memory_order_relaxed);
			slot.phase.store("enter", std::memory_order_relaxed);
			slot.phase_start.store(now, std::memory_order_relaxed);
			slot.start.store(now, std::memory_order_release);
			t_fault_slot = static_cast<int>((tid + n) % FaultSlots);
			return;
		}
	}
	t_fault_slot = -1;
#endif
}

void D2iFaultPhase(const char* phase) {
#if defined(_WIN32)
	if (!Enabled() || t_fault_slot < 0) {
		return;
	}
	auto& slot = g_fault_slots[static_cast<size_t>(t_fault_slot)];
	slot.phase_start.store(NowNs(), std::memory_order_relaxed);
	slot.phase.store(phase, std::memory_order_release);
#else
	(void)phase;
#endif
}

void D2iFaultLeave() {
#if defined(_WIN32)
	if (!Enabled() || --t_fault_depth > 0) {
		return;
	}
	if (t_fault_slot >= 0) {
		auto& slot = g_fault_slots[static_cast<size_t>(t_fault_slot)];
		slot.start.store(0, std::memory_order_release);
		slot.tid.store(0, std::memory_order_release);
		t_fault_slot = -1;
	}
#endif
}

} // namespace Libs::Graphics
