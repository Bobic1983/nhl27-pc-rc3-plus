#include "graphics/host_gpu/renderer/pipeline/shaderResourceBarrier.h"
#include "graphics/host_gpu/renderer/nativeIndirect.h"
#include "graphics/host_gpu/renderer/bindEpoch.h"
#include "graphics/host_gpu/graphicContext.h"
#include "graphics/host_gpu/renderer/render.h"
#include "graphics/host_gpu/renderer/cache/streamBuffer.h"
#include "gpu_tiler_shaders/gpu_tiler_native_indirect_spv.h"
#include "gpu_tiler_shaders/gpu_tiler_dispatch_guard_spv.h"
#include "gpu_tiler_shaders/gpu_tiler_color_clear_check_spv.h"
#include "common/assert.h"
#include "kernel/memory.h"
#include <chrono>
#include <cstdio>
#include <cstring>
namespace Libs::Graphics {
// D1 diagnostics (14.11.2026), kept out of nativeIndirect.h so that unchanged files keep their PGO
// profile: the caller stores the shader hash of the indirect dispatch before DispatchArgsGuard::Record.
uint64_t g_dispatch_guard_shader_hash = 0;
// D2h diagnostics: the scheduler tick of the dispatch being recorded (set by the caller with the hash).
uint64_t g_d2h_current_tick = 0;
namespace {
// Dispatches with at least this many groups are counted (4K full screen at 8x8 is ~130,000).
constexpr uint32_t BigGroups = 1u << 18u;
int64_t g_last_big_report_ms = 0;
uint32_t g_reported_big = 0;
}
NativeIndirectPrep::NativeIndirectPrep(GraphicContext& graphics): m_graphics(graphics) {
 const vk::PushConstantRange range {vk::ShaderStageFlagBits::eCompute, 0, 24};
 vk::PipelineLayoutCreateInfo layout {};
 layout.pushConstantRangeCount = 1;
 layout.pPushConstantRanges = &range;
 RequireVulkanSuccess(graphics.device.createPipelineLayout(&layout, nullptr, &m_layout), "native indirect layout");
 const auto module = CompileSPV(GPU_TILER_NATIVE_INDIRECT_SPV, graphics.device);
 vk::ComputePipelineCreateInfo info {};
 info.layout = m_layout;
 info.stage.stage = vk::ShaderStageFlagBits::eCompute;
 info.stage.module = module;
 info.stage.pName = "main";
 const auto result = graphics.device.createComputePipelines(nullptr, 1, &info, nullptr, &m_pipeline);
 graphics.device.destroyShaderModule(module, nullptr);
 RequireVulkanSuccess(result, "native indirect count preparation");
}
NativeIndirectPrep::~NativeIndirectPrep() {
 m_graphics.device.destroyPipeline(m_pipeline, nullptr);
 m_graphics.device.destroyPipelineLayout(m_layout, nullptr);
}
DispatchArgsGuard::DispatchArgsGuard(GraphicContext& graphics, CommandScheduler& scheduler)
    : m_graphics(graphics) {
 m_ring = std::make_unique<Buffer>(graphics, scheduler, MemoryUsage::DeviceLocal, 0,
                                   AllFlags | vk::BufferUsageFlagBits::eShaderDeviceAddress,
                                   SlotBytes * SlotCount);
 m_trips = std::make_unique<Buffer>(graphics, scheduler, MemoryUsage::Stream, 0,
                                    AllFlags | vk::BufferUsageFlagBits::eShaderDeviceAddress, 256);
 std::memset(m_trips->Mapped().data(), 0, m_trips->Mapped().size());
 m_trips->Flush(0, m_trips->Size());
 const vk::PushConstantRange range {vk::ShaderStageFlagBits::eCompute, 0, 64};
 vk::PipelineLayoutCreateInfo layout {};
 layout.pushConstantRangeCount = 1;
 layout.pPushConstantRanges = &range;
 RequireVulkanSuccess(graphics.device.createPipelineLayout(&layout, nullptr, &m_layout), "dispatch guard layout");
 const auto module = CompileSPV(GPU_TILER_DISPATCH_GUARD_SPV, graphics.device);
 vk::ComputePipelineCreateInfo info {};
 info.layout = m_layout;
 info.stage.stage = vk::ShaderStageFlagBits::eCompute;
 info.stage.module = module;
 info.stage.pName = "main";
 const auto result = graphics.device.createComputePipelines(nullptr, 1, &info, nullptr, &m_pipeline);
 graphics.device.destroyShaderModule(module, nullptr);
 RequireVulkanSuccess(result, "dispatch guard pipeline");
}
DispatchArgsGuard::~DispatchArgsGuard() {
 m_graphics.device.destroyPipeline(m_pipeline, nullptr);
 m_graphics.device.destroyPipelineLayout(m_layout, nullptr);
}
std::pair<vk::Buffer, uint64_t> DispatchArgsGuard::Record(CommandBuffer& buffer, const Buffer& args,
                                                          uint64_t offset, uint64_t guest_address) {
 const uint64_t shader_hash = g_dispatch_guard_shader_hash;
 const auto command = buffer.Handle();
 // The trip counter is only reported: look every 64 dispatches (it lives in video memory the
 // CPU reads uncached, about 1% of the execution thread when read every time).
 if ((m_next & 63u) == 0) {
 if (!m_trips->IsCoherent()) m_trips->Invalidate(0, m_trips->Size());
 auto* base = m_trips->Mapped().data();
 const auto* trips = reinterpret_cast<const volatile uint32_t*>(base);
 if (const uint32_t count = trips[0]; count != m_reported_trips) {
  const auto* addresses = reinterpret_cast<const volatile uint64_t*>(base + 8);
  const uint64_t last = addresses[(count - 1u) % 16u];
  uint32_t backing[3] {};
  const bool readable = LibKernel::Memory::TryReadBacking(last, backing, sizeof(backing));
  // D1 diagnostics: counts and shader of the last zeroed record (offsets match the Trips block).
  const auto* bad = reinterpret_cast<const volatile uint32_t*>(base + 136);
  const uint64_t bad_hash = *reinterpret_cast<const volatile uint64_t*>(base + 152);
  std::printf("NHL27GUARD: zeroed %u indirect dispatch(es) with out-of-range group counts; last args at "
              "0x%016llx, CPU memory there holds %u %u %u%s; GPU counts %u x %u x %u, shader %016llx\n",
              count - m_reported_trips, static_cast<unsigned long long>(last), backing[0], backing[1],
              backing[2], readable ? "" : " (unreadable)", bad[0], bad[1], bad[2],
              static_cast<unsigned long long>(bad_hash));
  std::fflush(stdout);
  // D2h diagnostics (bufferCache.cpp): the last GPU buffer writer of that argument record.
  extern void D2hReportArgs(uint64_t args, uint64_t current_tick);
  D2hReportArgs(last, g_d2h_current_tick);
  m_reported_trips = count;
 }
 // D1 diagnostics: every 5 s the largest dispatch let through with at least BigGroups groups.
 const int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::steady_clock::now().time_since_epoch()).count();
 if (now_ms - g_last_big_report_ms >= 5000) {
  g_last_big_report_ms = now_ms;
  const uint32_t big = trips[37];
  if (big != g_reported_big) {
   auto* words = reinterpret_cast<volatile uint32_t*>(base + 160);
   const uint64_t max_hash = *reinterpret_cast<const volatile uint64_t*>(base + 176);
   const uint64_t max_address = *reinterpret_cast<const volatile uint64_t*>(base + 184);
   std::printf("NHL27BIGDISPATCH: last 5 s %u dispatch(es) with >= %u groups let through; largest %u groups "
               "(%u x %u x %u), shader %016llx, args at 0x%016llx\n",
               big - g_reported_big, BigGroups, words[0], words[1], words[2], words[3],
               static_cast<unsigned long long>(max_hash), static_cast<unsigned long long>(max_address));
   std::fflush(stdout);
   g_reported_big = big;
   words[0] = 0; // the GPU only raises max_groups; reset it for the next window
   m_trips->Flush(0, m_trips->Size());
  }
 }
 }
 const uint64_t slot = (m_next++ % SlotCount) * SlotBytes;
 vk::MemoryBarrier written {};
 written.srcAccessMask = vk::AccessFlagBits::eShaderWrite | vk::AccessFlagBits::eTransferWrite;
 written.dstAccessMask = vk::AccessFlagBits::eShaderRead | vk::AccessFlagBits::eShaderWrite;
 command.pipelineBarrier(vk::PipelineStageFlagBits::eAllGraphics | vk::PipelineStageFlagBits::eComputeShader |
                             vk::PipelineStageFlagBits::eTransfer | vk::PipelineStageFlagBits::eDrawIndirect,
                         vk::PipelineStageFlagBits::eComputeShader, {}, 1, &written, 0, nullptr, 0, nullptr);
 struct Params {
  uint64_t source, destination, trips, guest_address;
  uint32_t max_x, max_y, max_z, max_groups;
  uint64_t shader_hash;
  uint32_t big_groups, reserved;
 };
 static_assert(sizeof(Params) == 64);
 const auto& limits = m_graphics.GetPhysicalDeviceProperties().limits;
 // NHL 27 also dispatches a CS (9ba58a11, 8714aa79) with 50,589,920 x 1 x 1 groups from a record
 // that grows over a match: within the limits, but the GPU then runs for seconds (TDR, device
 // lost; caught by breadcrumbs). Its normal dispatches stay below 1,000 groups, a full-screen 4K
 // pass of 8x8 groups is about 130,000: more than 4M groups is taken as garbage.
 constexpr uint32_t MaxGroups = 1u << 22u;
 const Params params {args.BufferDeviceAddress() + offset, m_ring->BufferDeviceAddress() + slot,
                      m_trips->BufferDeviceAddress(), guest_address,
                      limits.maxComputeWorkGroupCount[0], limits.maxComputeWorkGroupCount[1],
                      limits.maxComputeWorkGroupCount[2], MaxGroups, shader_hash, BigGroups, 0};
 // Binding another compute pipeline invalidates the elided-bind caches of the dispatch path.
 Libs::Graphics::g_compute_pipeline_epoch.fetch_add(1, std::memory_order_relaxed);
 command.bindPipeline(vk::PipelineBindPoint::eCompute, m_pipeline);
 InvalidateRedundantBinds();
 command.pushConstants(m_layout, vk::ShaderStageFlagBits::eCompute, 0, sizeof(params), &params);
 command.dispatch(1, 1, 1);
 vk::MemoryBarrier guarded {};
 guarded.srcAccessMask = vk::AccessFlagBits::eShaderWrite;
 guarded.dstAccessMask = vk::AccessFlagBits::eIndirectCommandRead;
 command.pipelineBarrier(vk::PipelineStageFlagBits::eComputeShader, vk::PipelineStageFlagBits::eDrawIndirect,
                         {}, 1, &guarded, 0, nullptr, 0, nullptr);
 return {m_ring->Handle(), slot};
}
ColorClearCheck::ColorClearCheck(GraphicContext& graphics, CommandScheduler& scheduler)
    : m_graphics(graphics) {
 m_ring = std::make_unique<Buffer>(graphics, scheduler, MemoryUsage::DeviceLocal, 0,
                                   AllFlags | vk::BufferUsageFlagBits::eShaderDeviceAddress |
                                       vk::BufferUsageFlagBits::eConditionalRenderingEXT,
                                   SliceBytes * SlotCount);
 const vk::PushConstantRange range {vk::ShaderStageFlagBits::eCompute, 0, 40};
 vk::PipelineLayoutCreateInfo layout {};
 layout.pushConstantRangeCount = 1;
 layout.pPushConstantRanges = &range;
 RequireVulkanSuccess(graphics.device.createPipelineLayout(&layout, nullptr, &m_layout), "color clear check layout");
 const auto module = CompileSPV(GPU_TILER_COLOR_CLEAR_CHECK_SPV, graphics.device);
 vk::ComputePipelineCreateInfo info {};
 info.layout = m_layout;
 info.stage.stage = vk::ShaderStageFlagBits::eCompute;
 info.stage.module = module;
 info.stage.pName = "main";
 const auto result = graphics.device.createComputePipelines(nullptr, 1, &info, nullptr, &m_pipeline);
 graphics.device.destroyShaderModule(module, nullptr);
 RequireVulkanSuccess(result, "color clear check pipeline");
}
ColorClearCheck::~ColorClearCheck() {
 m_graphics.device.destroyPipeline(m_pipeline, nullptr);
 m_graphics.device.destroyPipelineLayout(m_layout, nullptr);
}
std::pair<vk::Buffer, uint64_t> ColorClearCheck::Record(CommandBuffer& buffer, vk::DeviceAddress metadata,
                                                        uint32_t slice_words, uint32_t slices,
                                                        std::span<const uint8_t> codes, bool expand) {
 EXIT_IF(slices == 0 || slices > SlotCount || codes.empty() || codes.size() > 8);
 const auto command = buffer.Handle();
 if (m_next + slices > SlotCount) m_next = 0;
 const uint64_t first = m_next * SliceBytes;
 m_next += slices;
 // The metadata was written by earlier GPU work; the ring slots by an earlier check.
 vk::MemoryBarrier written {};
 written.srcAccessMask = vk::AccessFlagBits::eMemoryWrite;
 written.dstAccessMask = vk::AccessFlagBits::eShaderRead | vk::AccessFlagBits::eShaderWrite;
 command.pipelineBarrier(vk::PipelineStageFlagBits::eAllCommands, vk::PipelineStageFlagBits::eComputeShader, {}, 1,
                         &written, 0, nullptr, 0, nullptr);
 struct Params { uint64_t metadata, predicates; uint32_t slice_words, candidates_lo, candidates_hi, count, expand, reserved; };
 static_assert(sizeof(Params) == 40);
 Params params {metadata, m_ring->BufferDeviceAddress() + first, slice_words, 0, 0,
                static_cast<uint32_t>(codes.size()), expand ? 1u : 0u, 0};
 for (size_t k = 0; k < codes.size(); ++k) {
  (k < 4 ? params.candidates_lo : params.candidates_hi) |= static_cast<uint32_t>(codes[k]) << (8u * (k & 3u));
 }
 Libs::Graphics::g_compute_pipeline_epoch.fetch_add(1, std::memory_order_relaxed);
 command.bindPipeline(vk::PipelineBindPoint::eCompute, m_pipeline);
 InvalidateRedundantBinds();
 command.pushConstants(m_layout, vk::ShaderStageFlagBits::eCompute, 0, sizeof(params), &params);
 command.dispatch(slices, 1, 1);
 vk::MemoryBarrier checked {};
 checked.srcAccessMask = vk::AccessFlagBits::eShaderWrite;
 checked.dstAccessMask = vk::AccessFlagBits::eConditionalRenderingReadEXT | vk::AccessFlagBits::eMemoryRead |
                         vk::AccessFlagBits::eMemoryWrite;
 command.pipelineBarrier(vk::PipelineStageFlagBits::eComputeShader,
                         vk::PipelineStageFlagBits::eConditionalRenderingEXT | vk::PipelineStageFlagBits::eAllCommands,
                         {}, 1, &checked, 0, nullptr, 0, nullptr);
 return {m_ring->Handle(), first};
}
void NativeIndirectPrep::Record(CommandBuffer& buffer, const NativeIndirectDraw& source) {
 const auto command = buffer.Handle();
 vk::MemoryBarrier ready {};
 ready.srcAccessMask = vk::AccessFlagBits::eTransferWrite;
 ready.dstAccessMask = vk::AccessFlagBits::eShaderRead | vk::AccessFlagBits::eShaderWrite;
 command.pipelineBarrier(vk::PipelineStageFlagBits::eTransfer, vk::PipelineStageFlagBits::eComputeShader,
                         {}, 1, &ready, 0, nullptr, 0, nullptr);
 struct Params { uint64_t address; uint32_t stride, maximum, limit, reserved; };
 static_assert(sizeof(Params) == 24);
 const Params params {source.snapshot->BufferDeviceAddress(), source.stride / 4,
                      source.max_count, source.index_count_limit, 0};
 Libs::Graphics::g_compute_pipeline_epoch.fetch_add(1, std::memory_order_relaxed);
 command.bindPipeline(vk::PipelineBindPoint::eCompute, m_pipeline);
 InvalidateRedundantBinds();
 command.pushConstants(m_layout, vk::ShaderStageFlagBits::eCompute, 0, sizeof(params), &params);
 command.dispatch((source.max_count + 63u) / 64u, 1, 1);
}
}
