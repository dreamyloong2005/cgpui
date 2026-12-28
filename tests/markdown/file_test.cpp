#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/test_app.hpp"

#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
namespace fs = std::filesystem;

struct Fixture {
  fs::path dir;
  ~Fixture() {
    std::error_code ignored;
    fs::remove_all(dir, ignored); // Owned only after exclusive directory creation.
  }
};

bool write_file(const fs::path& path, std::string_view bytes) {
  std::ofstream file(path, std::ios::binary | std::ios::noreplace);
  file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  file.close();
  return file.good();
}

std::string read_file(const fs::path& path) {
  std::ifstream file(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(file), {});
}
} // namespace

int main() {
  using namespace cgpui;
  using lab::markdown::Scene;
  const auto id = std::chrono::steady_clock::now().time_since_epoch().count();
  const auto dir = fs::temp_directory_path() / ("cgpui-markdown-" + std::to_string(id));
  CHECK(fs::create_directory(dir));
  const Fixture owned{dir};
  const auto input = dir / u8"航海日志 🌊.md";
  const auto output = dir / u8"新副本.md";
  const std::string original = "\xef\xbb\xbf# 中文 👩‍💻\r\n[站点](charts/a(b).md)\n"
                               "> **潮汐**\r" + std::string("a\0b\x1a", 4) + "tail";
  CHECK(write_file(input, original));
  CHECK(!Scene(dir).loaded() && !Scene(dir / "missing").loaded());
  CHECK(write_file(dir / "bad", "\xed\xa0\x80"));
  const Scene invalid(dir / "bad");
  CHECK(!invalid.loaded() && invalid.status().contains("UTF-8"));
  CHECK(write_file(dir / "limit", ""));
  CHECK(Scene(dir / "limit").loaded());
  fs::resize_file(dir / "limit", 16 * 1024 * 1024 + 1);
  const Scene huge(dir / "limit");
  CHECK(!huge.loaded() && huge.status().contains("16 MiB"));

  TestApp app;
  const auto window = [&](fs::path target) {
    return app.open_window(WindowOptions{}.size(1120, 720), std::make_unique<Scene>(input, target));
  };
  auto win = window(output);
  win.draw_frame();
  auto& scene = *win.root_view_as<Scene>();
  auto& workspace = scene.workspace;
  const auto& doc = workspace.editor().document();
  CHECK(scene.ready && scene.loaded() && doc.source() == original && !fs::exists(output));
  win.dispatch_keystroke({.key_code = 117});
  CHECK(workspace.preview_active() && doc.source() == original);
  CHECK(win.dispatch_platform_event(TextInput{.text = "改动"}));
  CHECK(doc.source().starts_with("改动"));
  win.dispatch_keystroke({.key_code = 117});
  win.dispatch_keystroke({.key_code = 'Z', .modifiers = {.control = true}});
  CHECK(!workspace.preview_active() && doc.source() == original);
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "draft"}));
  win.dispatch_keystroke({.key_code = 'S', .modifiers = {.control = true}});
  CHECK(!fs::exists(output) && workspace.composing() && scene.status().contains("composition"));
  win.dispatch_keystroke({.key_code = 27});
  CHECK(!workspace.composing());
  win.dispatch_keystroke({.key_code = 'S', .modifiers = {.super = true}});
  CHECK(scene.status().contains("saved") && read_file(output) == original);
  win.dispatch_keystroke({.key_code = 'Y', .modifiers = {.control = true}});
  CHECK(doc.source() != original);
  win.dispatch_keystroke({.key_code = 'S', .modifiers = {.control = true}});
  CHECK(scene.status().contains("Cannot") && read_file(output) == original);

  auto same = window(input);
  same.draw_frame();
  CHECK(same.dispatch_platform_event(TextInput{.text = "must not overwrite"}));
  same.dispatch_keystroke({.key_code = 'S', .modifiers = {.control = true}});
  CHECK(same.root_view_as<Scene>()->status().contains("Cannot") && read_file(input) == original);
  auto disabled = window({});
  disabled.draw_frame();
  disabled.dispatch_keystroke({.key_code = 'S', .modifiers = {.control = true}});
  CHECK(disabled.root_view_as<Scene>()->status().contains("NEW_COPY"));
  auto changed = window(dir / "edited.md");
  changed.draw_frame();
  CHECK(changed.dispatch_platform_event(TextInput{.text = "edit "}));
  changed.dispatch_keystroke({.key_code = 'S', .modifiers = {.control = true}});
  CHECK(read_file(dir / "edited.md") == "edit " + original && read_file(input) == original);
  return 0;
}
