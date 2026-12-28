#pragma once

#include "cgpui/pdf/reader.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <atomic>
#include <chrono>
#include <memory>
#include <semaphore>
#include <thread>
#include <utility>

namespace search_fixture {
using namespace cgpui;
using namespace cgpui::pdf;
using namespace std::chrono_literals;

struct Trace {
  const std::thread::id ui = std::this_thread::get_id();
  std::atomic<unsigned> active = 0, reads = 0, pause = 0;
  std::atomic<bool> violated = false, blocked = false, stopped = false;
  std::binary_semaphore resume{0};

  void arm(unsigned nth) {
    blocked = false;
    stopped = false;
    pause = reads.load() + nth;
  }
  void extract(std::stop_token token) {
    if (++reads != pause) return;
    std::stop_callback signal(token, [&] { stopped = true; });
    blocked = true;
    if (!resume.try_acquire_for(5s)) violated = true;
    // Deliberately return the text even after a request to stop.
  }
};

// All provider instances share this guard, including a replacement document.
struct Call {
  Trace& trace;
  explicit Call(Trace& t) : trace(t) {
    if (++trace.active != 1 || std::this_thread::get_id() == trace.ui) trace.violated = true;
  }
  ~Call() { --trace.active; }
};

struct Provider : PdfDocumentProvider {
  std::shared_ptr<Trace> trace;
  std::filesystem::path path;
  std::uint32_t pages = 0;

  explicit Provider(std::shared_ptr<Trace> t) : trace(std::move(t)) {}
  PdfResult<void> open(const std::filesystem::path& input, std::stop_token) override {
    Call call(*trace);
    path = input;
    pages = path == "long" ? 21 : 3;
    return {};
  }
  std::uint32_t page_count() const override {
    Call call(*trace);
    return pages;
  }
  PdfResult<Size> page_size(std::uint32_t page, std::stop_token) override {
    Call call(*trace);
    if (page >= pages) trace->violated = true;
    return Size{90, 120};
  }
  PdfResult<DecodedImageBitmap> render(std::uint32_t page, std::uint32_t w, std::uint32_t h,
                                      int, std::stop_token) override {
    Call call(*trace);
    if (page >= pages) trace->violated = true;
    DecodedImageBitmap image{.width = w, .height = h, .stride = w * 4};
    image.pixels.assign(w * h * 4, 128);
    return image;
  }
  PdfResult<std::string> text(std::uint32_t page, std::stop_token token) override {
    Call call(*trace);
    if (page >= pages) trace->violated = true;
    if (path == "broken" && page == 1) return std::unexpected(PdfError::io);
    std::string result = path == "blank" ? "" : page == 19 ? "海ababa" : "stale";
    trace->extract(token);
    return result;
  }
  PdfResult<std::vector<PdfLink>> links(std::uint32_t, std::stop_token) override {
    return std::vector<PdfLink>{};
  }
};

struct Scene final : View {
  Reader& reader;
  bool hidden = false;
  explicit Scene(Reader& model) : reader(model) {}
  AnyElement render(ViewContext& cx) override {
    if (hidden) reader.suspend(cx);
    else reader.layout({{}, {180, 200}}, cx);
    return {};
  }
  void paint(PaintList& list, Size) override {
    if (!hidden) reader.paint(list, {});
  }
};

} // namespace search_fixture
