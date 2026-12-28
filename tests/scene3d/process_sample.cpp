#include "process_sample.hpp"

#include <iostream>

#if defined(_WIN32)
#ifndef PSAPI_VERSION
#define PSAPI_VERSION 2
#endif
#include <windows.h>
#include <psapi.h>
#elif defined(__linux__)
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#elif defined(__APPLE__)
#include <mach/mach.h>
#endif

namespace lab::scene3d::probe {

bool print_process_sample(std::string_view stage, unsigned cycle) {
  const auto prefix = [&]() -> std::ostream& {
    return std::cout << "scene3d.process stage=" << stage << " cycle=" << cycle;
  };
#if defined(_WIN32)
  const auto process = GetCurrentProcess();
  PROCESS_MEMORY_COUNTERS_EX memory{};
  DWORD handles{};
  if (!GetProcessHandleCount(process, &handles) ||
      !K32GetProcessMemoryInfo(process, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory),
                               sizeof(memory))) return false;
  prefix() << " platform=windows working_set_bytes=" << memory.WorkingSetSize
           << " private_commit_bytes=" << memory.PrivateUsage << " handles=" << handles;
#elif defined(__linux__)
  // Count before opening status. The iterator itself holds one additional fd.
  std::error_code error;
  std::size_t descriptors = 0;
  for (std::filesystem::directory_iterator it("/proc/self/fd", error), end;
       !error && it != end; it.increment(error)) ++descriptors;
  if (error || !descriptors) return false;

  std::ifstream status("/proc/self/status");
  std::optional<std::uint64_t> rss, anonymous;
  std::string line;
  while (std::getline(status, line)) {
    if (!line.starts_with("VmRSS:") && !line.starts_with("RssAnon:")) continue;
    std::istringstream fields(line);
    std::string name, unit;
    std::uint64_t kib;
    if (!(fields >> name >> kib >> unit) || unit != "kB") return false;
    (name == "VmRSS:" ? rss : anonymous) = kib * 1024;
  }
  if (!status.eof() || status.bad() || !rss || !anonymous) return false;
  prefix() << " platform=linux rss_bytes=" << *rss << " rss_anon_bytes=" << *anonymous
           << " fds=" << descriptors - 1;
#elif defined(__APPLE__)
  task_vm_info_data_t memory{};
  mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
  if (task_info(mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>(&memory),
                &count) != KERN_SUCCESS || count < TASK_VM_INFO_REV1_COUNT) return false;
  prefix() << " platform=macos resident_bytes=" << memory.resident_size
           << " physical_footprint_bytes=" << memory.phys_footprint;
#else
  prefix() << " platform=other sample=unsupported";
#endif
  std::cout << std::endl;
  return bool(std::cout);
}

} // namespace lab::scene3d::probe
