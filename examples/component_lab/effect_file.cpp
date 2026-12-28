#include "effect_file.hpp"

#include <fstream>
#include <vector>

namespace lab {
cgpui::Result<cgpui::EffectHandle> load_effect(const std::filesystem::path& file) {
  using namespace cgpui;
  std::ifstream input(file, std::ios::binary | std::ios::ate);
  const auto end = input.tellg();
  if (!input || end <= 0 || end > std::streamoff(EffectProgram::max_package_bytes))
    return std::unexpected(Error{ErrorCode::asset_io_failed, "Expected a readable S1 effect package"});
  std::vector<std::byte> bytes(static_cast<std::size_t>(end));
  if (!input.seekg(0).read(reinterpret_cast<char*>(bytes.data()), bytes.size()))
    return std::unexpected(Error{ErrorCode::asset_io_failed, "Cannot read effect package"});
  return EffectProgram::load(bytes);
}
} // namespace lab
