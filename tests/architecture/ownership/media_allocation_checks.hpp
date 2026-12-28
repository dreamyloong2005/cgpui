#pragma once

#include "r3_structure.hpp"

namespace r3_structure {

// A replacement operator is process-wide even if its counters are disabled.
// Restrict the include chain as well as keeping the bin out of test discovery.
inline void allocation_boundary() {
  const std::string suite = "tests/media_player/";
  const auto manifest = read(suite + "mcpp.toml");
  if (manifest.find("allocation_probe.cpp") != manifest.rfind("allocation_probe.cpp"))
    throw std::runtime_error("allocation_probe.cpp must have a single target");
  for (const auto& package : fs::directory_iterator(root / "packages")) {
    const auto name = package.path().filename().string();
    if (name == "media" || name.starts_with("media-"))
      check("packages/" + name + "/mcpp.toml", {}, {"tests/media_player/", "lab_media_allocations"});
  }
  for (const auto* dir : {"src/media", "include/cgpui/media", "examples/media", "examples/studio",
                          "tests/media", "tests/media_player"}) {
    for (auto it = fs::recursive_directory_iterator(root / dir); it != fs::recursive_directory_iterator{}; ++it) {
      const auto& file = it->path();
      if (file.filename() == "target") {
        it.disable_recursion_pending();
        continue;
      }
      const auto ext = file.extension();
      if (ext != ".cpp" && ext != ".hpp" && ext != ".mcpp" && ext != ".toml") continue;
      const auto path = file.lexically_relative(root).generic_string();
      const auto source = read(path);
      if (source.contains("cycle_allocations.hpp") && path != suite + "allocation_probe.cpp")
        throw std::runtime_error(path + " imports diagnostic replacement operators");
      if (source.contains("cycle_allocation_table.hpp") && path != suite + "cycle_allocations.hpp")
        throw std::runtime_error(path + " imports the private allocation table");
      if (source.contains("allocation_probe.cpp") && path != suite + "mcpp.toml")
        throw std::runtime_error(path + " imports the standalone diagnostic");
    }
  }
}

inline void allocation_leaves() {
  const std::string suite = "tests/media_player/";
  check(suite + "output_cycles_test.cpp", {"cycle_session.hpp", "cycle_session::once(", "decode-held", "paused"},
        {"operator new", "CaptureStackBackTrace"});
  check(suite + "cycle_session.hpp", {"CGPUI_MEDIA_CYCLE_REGIONS", "cycle_regions::report", "cycle_video.hpp",
        "open_mf", "open_xaudio", "set_muted(true)"}, {"operator new", "CaptureStackBackTrace"});
  check(suite + "cycle_video.hpp", {"open_mf", "displayed.expired()"});
  check(suite + "cycle_regions.hpp", {"VirtualQuery(", "GetProcessHeaps(", "MEM_PRIVATE"});
  check(suite + "allocation_probe.cpp", {"_WIN32", "_M_X64", "cycle_allocations.hpp", "cycle_session.hpp",
        "cycle_session::once(", "CGPUI_TEST_AUDIO", "CGPUI_TEST_MEDIA_CYCLES", "checkpoint(", "finish("},
        {"open_mf", "open_xaudio", "CaptureStackBackTrace"});
  check(suite + "cycle_allocations.hpp", {"_WIN32", "_M_X64", "cycle_allocation_table.hpp",
        "operator new(", "operator new[](", "operator delete(", "operator delete[](", "checkpoint(", "finish("});
  check(suite + "cycle_allocation_table.hpp", {"GetCurrentProcess(", "CaptureStackBackTrace(", "SizeOfImage",
        "std::array", "peak_bytes", "truncated"}, {"operator new", "operator delete"});
  for (const auto* file : {"allocation_probe.cpp", "cycle_allocations.hpp", "cycle_allocation_table.hpp",
                           "cycle_session.hpp", "cycle_video.hpp", "cycle_regions.hpp"}) {
    read(suite + file, 150);
    check(suite + file, {}, {"OpenProcess(", "ReadProcessMemory", "WriteProcessMemory", "VirtualQueryEx",
          "CreateRemoteThread", "DebugActiveProcess", "HeapSetInformation"});
  }
}

} // namespace r3_structure
