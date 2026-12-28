#include "cgpui/app/text_clipboard.hpp"
#include "cgpui/core/utf8.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <utility>

namespace cgpui {
namespace {

using Factory = std::function<std::unique_ptr<Clipboard>()>;

bool transferable(std::string_view text) {
  return !text.contains('\0') && utf8::valid(text);
}

class TextClipboard final : public Clipboard {
 public:
  explicit TextClipboard(Factory factory) : factory_(std::move(factory)) {}

  std::optional<std::string> read_text() const override {
    auto* service = get();
    if (!service) return {};
    auto result = service->read_text();
    if (result && !transferable(*result)) return {};
    return result;
  }

  bool write_text(std::string_view text) override {
    // A partial write to a NUL-terminated platform clipboard must not
    // count as a successful cut of the entire selection.
    if (!transferable(text)) return false;
    auto* service = get();
    return service && service->write_text(text);
  }

 private:
  Clipboard* get() const {
    // A native factory may pump events. A reentrant call during setup
    // sees an unavailable service, not a second connection.
    if (auto create = std::exchange(factory_, {})) service_ = create();
    return service_.get();
  }

  mutable Factory factory_;
  mutable std::unique_ptr<Clipboard> service_;
};

} // namespace

void enable_text_clipboard(AppRunnerOptions& options, Factory factory) {
  // run_app keeps options alive through destruction of the runtime,
  // including deferred callbacks and secondary windows.
  options.setup = [clipboard = std::make_shared<TextClipboard>(std::move(factory)),
                   setup = std::move(options.setup)](WindowRuntime& runtime) {
    runtime.set_clipboard(clipboard.get());
    if (setup) setup(runtime);
  };
}

} // namespace cgpui
