#include "scene.hpp"

#include <fstream>
#include <string>
#include <utility>

namespace lab::markdown {
namespace {
namespace fs = std::filesystem;
constexpr std::size_t limit = 16 * 1024 * 1024;
} // namespace

Scene::Scene(const fs::path& input, fs::path new_copy) : output_(std::move(new_copy)), local_(true) {
  status_ = "Cannot read input file";
  std::error_code ec;
  if (!fs::is_regular_file(input, ec)) return;
  std::ifstream file(input, std::ios::binary | std::ios::ate);
  const std::streamoff size = file.tellg();
  if (size < 0) return;
  if (size > static_cast<std::streamoff>(limit)) {
    status_ = "Input exceeds 16 MiB";
    return;
  }
  std::string bytes(static_cast<std::size_t>(size), '\0');
  if (!file.seekg(0).read(bytes.data(), size) || file.peek() != std::char_traits<char>::eof() || file.bad())
    return;
  if (!workspace.editor().reset(bytes)) {
    status_ = "Invalid UTF-8 input";
    return;
  }
  workspace.set_table_sizing(cgpui::markdown::TableSizing::adaptive);
  loaded_ = true;
  status_ = output_.empty() ? "No export path" : "Ctrl / Cmd+S    Export new copy";
}

bool Scene::loaded() const { return loaded_; }
std::string_view Scene::status() const { return status_; }

void Scene::export_copy() {
  if (workspace.composing()) {
    status_ = "Finish text composition first";
    return;
  }
  if (output_.empty()) {
    status_ = "Pass NEW_COPY.md to export";
    return;
  }
  const auto bytes = workspace.editor().document().source();
  if (bytes.size() > limit) {
    status_ = "Export exceeds 16 MiB";
    return;
  }
  // One exclusive create, never an exists() check followed by truncation.
  // This also rejects the source itself and a competing writer's copy.
  std::ofstream out(output_, std::ios::binary | std::ios::noreplace);
  if (!out) {
    status_ = "Cannot create copy · use a new path";
    return;
  }
  out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  out.close();
  status_ = out ? "New copy saved" : "Write failed · copy may be incomplete";
}

} // namespace lab::markdown
