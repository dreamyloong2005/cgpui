#include "native_probe_loop.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#import <AppKit/AppKit.h>

#include <cstdio>
#include <cstdlib>
#include <utility>

namespace native_probe {

void guard_probe_exit() {
  // Early close and runtime failures can otherwise bypass the final
  // assertions in main and terminate the process with a zero status.
  [[NSNotificationCenter defaultCenter]
      addObserverForName:NSApplicationWillTerminateNotification object:NSApp queue:nil
      usingBlock:^(NSNotification*) {
        std::fputs("Cocoa terminated before probe verification\n", stderr);
        std::fflush(stderr);
        std::_Exit(EXIT_FAILURE);
      }];
}

void configure_probe_loop(cgpui::AppRunnerOptions& options) {
  guard_probe_exit();
  if (!options.runtime.request_initial_redraw) return;
  // Cocoa redraw is synchronous: a stop before NSApplication.run is lost.
  options.runtime.request_initial_redraw = false;
  options.setup = [setup = std::move(options.setup)](cgpui::WindowRuntime& runtime) {
    if (setup) setup(runtime);
    if (!runtime.schedule_timer(1, [](const auto& frame) { frame.request_render(); }).value)
      std::_Exit(EXIT_FAILURE);
  };
}

void stop_platform_probe(cgpui::PlatformApplication&) {
  [NSApp stop:nil];
  // Wake the event loop, without producing any mouse or keyboard event.
  [NSApp postEvent:[NSEvent otherEventWithType:NSEventTypeApplicationDefined
      location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:0
      context:nil subtype:0 data1:0 data2:0] atStart:NO];
}

} // namespace native_probe
