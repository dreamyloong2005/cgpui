#pragma once

#include <filesystem>

namespace lab::pdf {

// Write a new three-page PDF with nested bookmarks, local targets, an
// untargeted group and an external action. No PDF runtime or assets required.
[[nodiscard]] bool write_outline_fixture(const std::filesystem::path& path);

} // namespace lab::pdf
