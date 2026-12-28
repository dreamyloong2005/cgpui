#pragma once

#include <filesystem>

namespace lab::pdf {

// Write 1..300 synthetic pages to a new file only. No external assets,
// embedded fonts, clock, network, or PDF runtime are needed to generate it.
[[nodiscard]] bool write_fixture(const std::filesystem::path& path, unsigned pages = 300);

} // namespace lab::pdf
