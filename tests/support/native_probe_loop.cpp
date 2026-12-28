#include "native_probe_loop.hpp"
#include "cgpui/platform/platform_application.hpp"

namespace native_probe {

void guard_probe_exit() {}
void configure_probe_loop(cgpui::AppRunnerOptions&) {}
void stop_platform_probe(cgpui::PlatformApplication& app) { app.quit(); }

} // namespace native_probe
