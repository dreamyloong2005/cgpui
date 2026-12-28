#pragma once

#include "../../examples/markdown/scene.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace markdown_probe {

// Use the example's actual notebook with a bilingual pair of tasks and
// mixed line endings. Only ever write in a directory created by this run.
class RoundTripFiles {
 public:
  static constexpr std::string_view phrase = "海湾 👩‍💻 مرحبا";
  static constexpr std::string_view replacement = "潮汐 🌊 שלום";
  static constexpr std::string_view second = "- [ ] [Chart](charts/tide.md)";
  std::string original, edited, fenced;
  std::filesystem::path input, output;

  RoundTripFiles() = default;
  RoundTripFiles(const RoundTripFiles&) = delete;
  RoundTripFiles& operator=(const RoundTripFiles&) = delete;

  bool prepare() {
    namespace fs = std::filesystem;
    const lab::markdown::Scene sample;
    const auto& doc = sample.workspace.editor().document();
    if (!dir_.empty() || doc.blocks().size() != 10'000 || !doc.line(6).starts_with("- [x]") ||
        !doc.line(7).starts_with("- [ ]")) return false;
    const auto begin = doc.line_start(6);
    original = doc.source();
    original.replace(begin, doc.line_start(8) - begin,
                     "- [x] **" + std::string(phrase) + "**\r\n" + std::string(second) + "\n");
    edited = original;
    edited.replace(edited.find(phrase), phrase.size(), replacement);
    fenced = edited;
    fenced.insert(fenced.find(second) + second.size(), "\n```");
    fenced.insert(begin, "```\r\n");
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto dir = fs::temp_directory_path() / ("cgpui-dual-" + std::to_string(stamp));
    if (!fs::create_directory(dir)) return false;
    dir_ = dir;
    input = dir / u8"日志.md";
    output = dir / u8"副本.md";
    std::ofstream file(input, std::ios::binary | std::ios::noreplace);
    file.write(original.data(), static_cast<std::streamsize>(original.size()));
    file.close();
    return file.good();
  }

  bool verify(bool saved) const {
    if (!saved) return !std::filesystem::exists(output);
    for (const auto* path : {&input, &output}) {
      std::ifstream file(*path, std::ios::binary);
      if (!file || std::string(std::istreambuf_iterator<char>(file), {}) != original || file.bad())
        return false;
    }
    return true;
  }

  ~RoundTripFiles() {
    if (dir_.empty()) return;
    std::error_code ignored;
    std::filesystem::remove(output, ignored);
    std::filesystem::remove(input, ignored);
    std::filesystem::remove(dir_, ignored);
  }

 private:
  std::filesystem::path dir_;
};

} // namespace markdown_probe
