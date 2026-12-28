// Exercise the real CG1 request path between the two native-only identity checks.
#include "../../examples/inspector/preview_host.hpp"
#include "../../examples/component_lab/progress.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <charconv>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace cgpui;
using std::to_string;

struct Root final : View {
  WindowRuntime* runtime = nullptr;
  AnyElement render(ViewContext& cx) override {
    runtime = &cx.runtime;
    return {};
  }
  void paint(PaintList&, Size) override {}
};

int number(std::string_view row, std::string_view field) {
  const auto at = row.find(field);
  if (at == row.npos) throw std::runtime_error("missing CG1 counter");
  const auto* end = row.data() + row.size();
  int value = 0;
  const auto [next, error] = std::from_chars(row.data() + at + field.size(), end, value);
  if (error != std::errc{} || (next != end && *next != ' ') || value < 1)
    throw std::runtime_error("invalid CG1 counter");
  return value;
}

void run(float scale) {
  TestApp app;
  auto root = app.open_window({}, std::make_unique<Root>());
  root.draw_frame();
  auto& runtime = *root.root_view_as<Root>()->runtime;
  auto a = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  auto b = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  b.root_view_as<lab::Progress>()->set_percent(75);
  if (scale != 1) b.simulate_resize({400 * scale, 240 * scale}, {scale});
  inspector::PreviewHost host(runtime, a.runtime_id(), b.runtime_id(), false);
  a.draw_frame();
  b.draw_frame();
  const std::string targets[]{to_string(a.runtime_id().value) + " 1 ", to_string(b.runtime_id().value) + " 2 ", "0 0 "};
  int id = 0, sequence = 0, frames[]{1, 1};
  auto check = [&](bool ok) {
    if (!ok) throw std::runtime_error("CG1 rollback request " + to_string(id) + " scale " + to_string(scale));
  };
  auto send = [&](int w, const std::string& command) {
    const auto prefix = "CG1 " + to_string(++id) + " ";
    host.start(prefix + "3000 " + targets[w] + command);
    for (int i = 0; i < 4; ++i) {
      if (auto result = host.poll()) {
        const auto expected = prefix + targets[w];
        check(!host.busy() && result->pixels.empty() && result->header.starts_with(expected));
        return result->header.substr(expected.size());
      }
    }
    throw std::runtime_error("no CG1 reply at request " + to_string(id));
  };
  auto observe = [&](int w, int value, std::string key = {}) {
    const auto row = send(w, key.empty() ? "tree" : "act demo/slider " + key + " trace");
    const int revision = id < 6 ? 0 : id < 15 ? 6 : 15;
    const int frame = number(row, " frame=");
    check(row.starts_with("ok ") && frame >= frames[w] + int(!key.empty()));
    frames[w] = frame;
    check(row.contains(" revision=" + to_string(revision) + " viewport=400.000000,240.000000 dpi=" +
                       to_string(w ? scale : 1.f) + " percent=" + to_string(value) + " focused=" + to_string(id > 3)));
    check(row.contains(" root=0 demo/bar=150.000000,96.000000,100.000000,20.000000 "));
    check(row.contains(revision == 6 ? "demo/slider=136.000000,158.000000,128.000000,24.000000" :
                                      "demo/slider=100.000000,148.000000,200.000000,24.000000"));
    check(row.contains(" dispatch=") == !key.empty());
    if (key.empty()) return;
    const int dispatch = number(row, " dispatch=");
    check(dispatch > sequence);
    sequence = dispatch;
  };
  auto reload = [&](std::string patch, int revision, bool change) {
    const auto row = send(0, "reload " + patch);
    check(row.starts_with("ok revision=" + to_string(revision) + " frame="));
    const int x = number(row, " frame="), y = number(row, " other=");
    check(x >= frames[0] + change && y >= frames[1] + change);
    frames[0] = x;
    frames[1] = y;
  };
  auto verify = [&](int step) {
    observe(0, 75);
    observe(1, 25);
    observe(0, 75 - step, "left");
    observe(0, 75, "right");
    observe(1, 25 + step, "right");
    observe(1, 25, "left");
  };
  // TestApp has no native adapter. It must never pass the two device checks.
  check(send(2, "windows") == "device");
  observe(0, 25);
  observe(1, 75);
  observe(1, 25, "left");
  observe(0, 75, "right");
  const auto fine = R"({"schema":1,"scene":"progress","theme":{"spacing":{"demo.gap":20}},"layout":{"demo/slider":{"width":128,"action":"fine-adjust"}}})";
  const auto invalid = R"({"schema":1,"scene":"progress","layout":{"demo/slider":{"width":200,"action":"adjust"}},"parameters":{"fill":"oops"}})";
  reload(fine, 6, true);
  reload(fine, 6, false);
  check(send(0, std::string("reload ") + invalid) == "rejected revision=6 line=1 column=116");
  verify(5);
  reload(R"({"schema":1,"scene":"progress"})", 15, true);
  verify(50);
  check(send(2, "windows") == "device" && id == 22);
  check(send(1, "capture") == "denied");
}
} // namespace

int main() try {
  run(1);
  run(2);
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
