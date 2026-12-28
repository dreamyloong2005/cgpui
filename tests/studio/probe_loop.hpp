#pragma once

#include "../support/native_probe_loop.hpp"
#include "cgpui/platform/platform_application.hpp"

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

namespace studio_probe {

// Keep the PE and ELF size-trial input sets unchanged. Only Cocoa needs
// a deferred first redraw and a non-terminating stop for post-run checks.
inline void configure_loop(cgpui::AppRunnerOptions& options) {
#if defined(__APPLE__) && TARGET_OS_OSX
  native_probe::configure_probe_loop(options);
#else
  (void)options;
#endif
}

inline void stop_loop(cgpui::PlatformApplication& app) {
#if defined(__APPLE__) && TARGET_OS_OSX
  native_probe::stop_platform_probe(app);
#else
  app.quit();
#endif
}

} // namespace studio_probe
