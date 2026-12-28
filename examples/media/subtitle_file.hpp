#pragma once

#include "cgpui/media/subtitles.hpp"

#include <filesystem>

namespace lab::media {

// Explicit sidecar only. Never search for or download a track.
[[nodiscard]] cgpui::media::Result<cgpui::media::Subtitles> load_srt(const std::filesystem::path& path);

} // namespace lab::media
