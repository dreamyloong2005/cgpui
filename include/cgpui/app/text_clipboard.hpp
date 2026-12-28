#pragma once

#include "cgpui/platform/clipboard.hpp"

#include <functional>
#include <memory>

namespace cgpui {

struct AppRunnerOptions;

// Opt in before run(). Installs a lazy text service in options.setup;
// existing setup callbacks still run and may override the clipboard.
// Copies of these options share one service. Use fresh options for
// independent runs. As with other runtime services, use on the UI thread.
void enable_text_clipboard(
    AppRunnerOptions& options,
    std::function<std::unique_ptr<Clipboard>()> factory = create_platform_clipboard);

} // namespace cgpui
