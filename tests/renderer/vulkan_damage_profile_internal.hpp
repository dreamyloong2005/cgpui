#pragma once

#include "vulkan_damage_benchmark_test_support.hpp"
#include "vulkan_damage_queries_test_support.hpp"

#include <array>
#include <chrono>

namespace cgpui_test::damage_profile {

struct Recording {
  VkCommandBuffer buffer = VK_NULL_HANDLE;
  std::uint64_t epoch = 0;
  std::uint32_t image = 0;
  VkRect2D area{};
  unsigned passes = 0, copies = 0, draws = 0;
  bool ended = false;
};

struct State {
  cgpui::VulkanWindowsFunctions real;
  DamageDevice info;
  DamageQueries queries;
  VkPhysicalDevice physical = VK_NULL_HANDLE;
  VkDevice device = VK_NULL_HANDLE;
  VkSwapchainKHR chain = VK_NULL_HANDLE;
  VkFence fence = VK_NULL_HANDLE;
  std::chrono::steady_clock::time_point submitted_at;
  DamageSample* current = nullptr;
  DamageSample* pending = nullptr;
  std::array<Recording, 32> buffers{};
  std::uint64_t epoch = 0;
  bool partial = false, valid = true;
  bool idle = false, retired = false;
  bool acquired = false, submitted = false, presented = false;
};

extern State* active;
void install_commands();
void install_submission();
Recording* find(VkCommandBuffer buffer, bool create = false);
bool retire(State& state);

} // namespace cgpui_test::damage_profile
