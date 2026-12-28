#pragma once

#include "cgpui/media/decoder.hpp"

#include <filesystem>

namespace cgpui::media {

// Windows desktop only, cgpui.media-win32. A trusted local file, not a URL.
// Call on a worker that can initialize COM MTA; destroy on that same thread.
[[nodiscard]] Result<std::unique_ptr<Decoder>> open_mf(
    const std::filesystem::path& path, std::stop_token stop = {});

} // namespace cgpui::media
