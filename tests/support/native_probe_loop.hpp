#pragma once

namespace cgpui {
class PlatformApplication;
struct AppRunnerOptions;
}

namespace native_probe {

// For single-run test executables whose verdict is checked after run().
// Not suitable for embedding in an interactive application or test runner.
void guard_probe_exit();
void configure_probe_loop(cgpui::AppRunnerOptions& options);
void stop_platform_probe(cgpui::PlatformApplication& app);

} // namespace native_probe
