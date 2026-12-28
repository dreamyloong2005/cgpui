#include "../../examples/scene_gltf/viewer.hpp"
#include "cgpui/ui/test_app.hpp"
#include "gltf_texture_fixture.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>

namespace {
namespace fs = std::filesystem;
using namespace cgpui;
using namespace gltf_fixture;
using namespace std::chrono_literals;
using lab::model::Viewer;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

struct Files {
  fs::path root = fs::temp_directory_path() /
      ("scene with spaces " + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  fs::path glb_file = root / u8"\u5e06\u8239.GLB", json_file = root / "mesh.gltf", bin = root / "mesh.bin";
  bool owned = fs::create_directory(root);
  ~Files() {
    if (!owned) return;
    std::error_code ec;
    for (const auto& path : {glb_file, json_file, bin, root}) fs::remove(path, ec);
  }
};

std::string path_arg(const fs::path& p) {
  const auto bytes = p.u8string();
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

bool write(const fs::path& path, const auto& bytes) {
  std::ofstream stream(path, std::ios::binary);
  stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  stream.close();
  return bool(stream);
}

bool switching() {
  Files files;
  CHECK(files.owned);
  const auto pair = textured({corners()});
  CHECK(write(files.glb_file, glb(document(2, false), binary())));
  CHECK(write(files.json_file, pair.json) && write(files.bin, pair.bytes));
  std::stop_source cancellation;
  cancellation.request_stop();
  CHECK(!lab::model::read_model(files.glb_file, {}, cancellation.get_token()));

  TestApp app;
  auto window = app.open_window(WindowOptions{}.size(840, 580), std::make_unique<Viewer>());
  auto& view = *window.root_view_as<Viewer>();
  const auto drop = [&](std::vector<std::string> paths, DragDropAction action = DragDropAction::copy) {
    DragDropPayload payload{.kind = DragDropPayloadKind::files, .files = std::move(paths)};
    const Point pos{420, 290};
    return window.dispatch_platform_event(DragEntered{.position = pos, .payload = payload, .action = action}) &&
           window.dispatch_platform_event(DragDropped{.position = pos, .payload = std::move(payload), .action = action});
  };
  const auto settle = [&] {
    const auto until = std::chrono::steady_clock::now() + 5s;
    do {
      app.drain_task_completions();
      window.draw_frame();
      if (!view.loading()) return true;
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < until);
    return false;
  };
  const auto glb = path_arg(files.glb_file), gltf = path_arg(files.json_file), bin = path_arg(files.bin);
  CHECK(drop({glb}) && view.loading() && settle());
  CHECK(view.ready && !view.failed() && view.model.pass() && !view.model.pass()->textured);
  CHECK(drop({gltf, bin}, DragDropAction::move) && !view.loading() && !view.failed());
  CHECK(view.model.set_camera({.yaw = .15F, .distance = 3.5F}));
  window.draw_frame();
  const auto before = view.model.pass();
  const auto center = view.model.bounds().origin;
  const auto size = view.model.bounds().size;
  const Point click{center.x + size.width / 2, center.y + size.height / 2};
  window.dispatch_pointer_button(MouseButton::left, true, click);
  window.dispatch_pointer_button(MouseButton::left, false, click);
  CHECK(view.model.selected() == 1);
  CHECK(drop({gltf, bin}) && view.loading() && view.model.pass() == before);
  window.dispatch_keystroke({.key_code = 27});
  CHECK(!view.loading() && !view.failed());
  CHECK(view.model.pass() == before && view.model.selected() == 1);

  CHECK(drop({gltf}) && view.failed() && !view.loading());
  CHECK(drop({gltf, path_arg(files.root / "wrong.bin")}) && settle());
  CHECK(view.failed() && view.model.pass() == before && view.model.selected() == 1);
  CHECK(drop({glb}) && drop({bin, gltf}) && settle());
  CHECK(!view.failed() && !view.model.selected() && view.model.pass() != before && view.model.pass()->textured);
  CHECK(view.model.camera().yaw == .15F && view.model.camera().distance == 3.5F);
  const auto textured_pass = view.model.pass();
  window.dispatch_keystroke({.key_code = 'R'});
  CHECK(view.loading() && settle());
  CHECK(!view.failed() && view.model.pass() != textured_pass && view.model.pass()->textured);
  CHECK(drop({glb}) && settle() && !view.failed() && !view.model.pass()->textured);
  return true;
}
} // namespace

int main() { return switching() ? 0 : 1; }
