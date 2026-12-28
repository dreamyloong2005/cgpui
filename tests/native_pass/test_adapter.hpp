#pragma once

// The CPU contracts and the native probe share one mcpp dependency graph.
// Use the local adapter so the macOS probe never pulls in a Vulkan factory.
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#if defined(__APPLE__) && TARGET_OS_OSX
#include "cgpui/renderer/native_metal.hpp"

namespace native_test {
using Context = cgpui::MetalNativeContext;
inline constexpr auto backend = cgpui::RendererBackend::metal;
inline constexpr auto make_pass = cgpui::make_metal_native_pass;
} // namespace native_test
#else
#include "cgpui/renderer/native_vulkan.hpp"

namespace native_test {
using Context = cgpui::VulkanNativeContext;
inline constexpr auto backend = cgpui::RendererBackend::vulkan;
inline constexpr auto make_pass = cgpui::make_vulkan_native_pass;
} // namespace native_test
#endif
