#pragma once

#include "cgpui/media/session.hpp"
#include "cgpui/renderer/renderer_backend_info.hpp"

#ifdef _WIN32
#include "cgpui/media/mf.hpp"
#include "cgpui/media/xaudio.hpp"
#else
#include "../media_mjpeg/sync_picture.hpp"
#include "cgpui/media/avi.hpp"
#include "cgpui/media/mjpeg.hpp"
#if defined(__APPLE__)
#include "cgpui/media/coreaudio.hpp"
#else
#include "cgpui/media/pulse.hpp"
#endif
#endif

#include <atomic>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string_view>

namespace lab::media::probe {

struct Launch {
  std::filesystem::path file;
  std::optional<cgpui::RendererBackend> backend;
  bool mjpeg = false;
#ifdef _WIN32
  cgpui::media::OpenDecoder decode = cgpui::media::open_mf;
  cgpui::media::OpenOutput output = cgpui::media::open_xaudio;
  bool verified() const { return true; }
#else
  // Count actual opens, not just generation changes (a seek also changes it).
  std::atomic<unsigned> decoders{}, devices{};
  cgpui::media::OpenDecoder decode = [this](const auto& path, auto stop) {
    ++decoders;
    return mjpeg ? cgpui::media::open_avi_mjpeg(path, stop) : cgpui::media::open_avi(path, stop);
  };
  cgpui::media::OpenOutput output = [this](cgpui::media::Format format) {
    ++devices;
#if defined(__APPLE__)
    return cgpui::media::open_coreaudio(format);
#else
    return cgpui::media::open_pulse(format);
#endif
  };
#if defined(__APPLE__)
  static constexpr std::string_view renderer = "metal";
  static constexpr auto expected = cgpui::RendererBackend::metal;
#else
  static constexpr std::string_view renderer = "vulkan";
  static constexpr auto expected = cgpui::RendererBackend::vulkan;
#endif
  bool verified() const {
    std::cout << "media.sync decoders=" << decoders.load() << " devices=" << devices.load() << '\n';
    return decoders == 1 && devices == 2;
  }
#endif

  bool load(int argc, char** argv) {
    const std::string_view name = argc == 2 ? argv[1] : "";
#ifdef _WIN32
    const auto* enabled = _wgetenv(L"CGPUI_TEST_AUDIO");
    const auto* root = _wgetenv(L"CGPUI_MEDIA_FIXTURE");
    if (!enabled || std::wstring_view(enabled) != L"1") return false;
    if (name == "dx12") backend = cgpui::RendererBackend::dx12;
    else if (name == "vulkan") backend = cgpui::RendererBackend::vulkan;
    else if (argc != 1) return false;
#else
    const auto* enabled = std::getenv("CGPUI_TEST_AUDIO");
    if (!enabled || std::string_view(enabled) != "1") return false;
    mjpeg = argc == 3 && std::string_view(argv[1]) == renderer && std::string_view(argv[2]) == "--mjpeg";
    if (!mjpeg && argc != 1 && (argc != 2 || name != renderer)) return false;
    backend = expected;
    if (mjpeg) {
      const auto* dir = std::getenv("CGPUI_MJPEG_FIXTURE");
      if (!dir || !*dir) return false;
      file = std::filesystem::path(dir) / "sync-mjpeg.avi";
      if (!mjpeg_sync::fixture(file)) return false;
      std::cout << "media.sync fixture=sync-mjpeg.avi codec=MJPG physical_sync=untested\n";
      return true;
    }
    const auto* root = std::getenv("CGPUI_MEDIA_FIXTURE");
#endif
    if (!root || !*root) return false;
    file = std::filesystem::path(root) / "sync.avi";
    std::error_code ec;
    return std::filesystem::is_regular_file(file, ec);
  }

  void usage() const {
    std::cerr << "Set CGPUI_TEST_AUDIO=1 and CGPUI_MEDIA_FIXTURE to the sync.avi directory\n";
#ifndef _WIN32
    std::cerr << "For " << renderer << " --mjpeg set CGPUI_TEST_AUDIO=1 and CGPUI_MJPEG_FIXTURE to the sync-mjpeg.avi directory\n";
#endif
  }
};

} // namespace lab::media::probe
