# Renderer frame readiness

`Renderer::begin_frame()` may return `ErrorCode::frame_not_ready` when it has
acquired no frame and submitted no work because presentation admission is still
pending. The renderer remains usable. This result is **begin-only**: `present()`
and `resize()` must not use it. No successful frame/capture is implied.
`render_view` converts a present-returned `frame_not_ready` to the fatal
`frame_acquisition_failed` code, with a contract-violation prefix and the original
error message preserved. Other present errors retain their code and message.

A platform wakeup is scheduling traffic, not input. X11 and Wayland broadcast
wakes to the registered native windows. Only the root handles the runtime
scheduler; [additional windows](../src/ui/runtime_event_windows.cpp) ignore
the duplicate wake instead of dispatching an unknown event to a child view.
This prevents a diagnostic redraw from triggering further diagnostic redraws.
The [broadcast regression](../tests/ui/window_runtime_wakeup_broadcast_test.cpp)
checks timer ownership, observer silence and delivery of a real event kind
using the controlled test transport.

When a root frame requests another frame during rendering, the
[scheduler](../src/ui/runtime_frame_scheduling.cpp) still issues one immediate
follow-up. X11, Wayland and Cocoa can dispatch that redraw inline. If that
second frame also requests a redraw, the runtime keeps one pending request
and wakes the event loop rather than recursively rendering a third frame.
An intervening native redraw can consume the request; clearing invalidation
or closing the window suppresses it. This requires an asynchronous platform
wakeup, not a per-frame timer. The
[chain regression](../tests/ui/window_runtime_frame_scheduling_chain_test.cpp)
checks 4,096 frames with a synchronous window and controlled wake delivery.
This is separate from the renderer admission retries below.

An additional window can also invalidate itself from a render or frame
callback. These requests no longer join the normal deferred queue: that
queue drains to completion and can otherwise keep the event loop busy
forever. The [child queue](../src/ui/runtime_child_redraws.cpp) stores
window IDs, not native pointers. A root wake [dispatches one batch](../src/ui/runtime_window_scheduling.cpp)
after timers and deferred work. A frame started by that batch can only queue
another batch. A native expose consumes its own ID even if another window
triggered it, and a closed window is skipped. Ordinary input still flushes
its invalidations at event completion. The [synchronous-window test](../tests/ui/window_runtime_child_frame_chain_test.cpp)
covers a 4,096-frame chain, closure before delivery, expose, test pumping
and two animated children sharing the scheduler.

On Win32 a busy foreground window can also repeatedly win the OS-generated
`WM_PAINT` even while another window has an outstanding update region.
After dispatching a paint, the message loop lets the [registry](../src/platform/win32/win32_window_registry.cpp)
service at most one other dirty, visible, non-minimized ordinary window,
rotating the starting index. It uses `UpdateWindow` after the initial
callback returns, not a synthetic paint, and does not invalidate clean
windows. See the [GPU-independent regression](../tests/platform/win32_paint_fairness_test.cpp)
and [3D child probe](scene3d.md#子窗口连续重绘). Neither measures scanout.

Timers registered by `setup_context` predate the native root. Once the root
and pending child windows are active, [run](../src/ui/runtime_run.cpp)
resynchronizes the platform clock and arms the earliest surviving deadline.
An overdue timer requests an immediate wake; a future timer keeps its original
deadline. Neither requires an initial paint. The
[startup regression](../tests/ui/window_runtime_setup_timer_test.cpp) covers
both paths, repeating timers and cancellation. The [preview](preview-session.md)
uses this wake to service its private pipes. Its input remains bound to the
addressed window, including after a child closes
([routing regression](../tests/ui/test_context_window_input_test.cpp)).

Startup and `TestContext::run_until_parked` share a [non-consuming readiness check](../src/ui/runtime_ready_work.cpp).
It covers queued tasks, I/O, cross-thread entity operations, deferred work,
due timers and pending follow-up frames. Startup posts work instead of
running user callbacks inside window creation. Worker notifications go
directly to the platform without reading the UI thread's window and quit
flags; a notification consumed between runs cannot discard its queued work.
On [Windows](../src/platform/win32/win32_timer_wakeup.cpp), cancelling only
the delayed wake preserves any immediate post waiting for the event-loop
thread to bind. Full private timer cancellation still clears both.
The [ready-work regression](../tests/ui/window_runtime_ready_work_test.cpp)
uses no initial redraw and checks delivery order without advancing a future
timer.

The WindowRuntime readiness implementation schedules a coalesced window-bound
one-shot timer and then requests an ordinary future redraw. Repeated pending
results do not immediately redraw or recreate a renderer. Early success cancels
the timer before after-frame callbacks. Recovery's existing
`frame_retry_required` remains a separate immediate retry; actual fatal errors
are not turned into presentation retries.

A native resize to zero width or height (for example, minimizing a Win32
window) suspends that window's surface. The runtime retains the reported
extent, cancels its obsolete resize and readiness timer, and consumes pending
paint events without calling the renderer. A positive extent reapplies the
current size and scale, then requests a fresh frame. Other windows and
non-render work such as media playback can continue. This is not a retry
loop or a 1×1 swapchain. Negative or non-finite dimensions and invalid
scale factors are not treated as suspension. Direct renderer callers must
still provide a valid nonempty surface.

Direct Renderer clients own their event-loop scheduling and should arrange a
bounded/cancellable future attempt without busy-waiting. A timer firing is only
permission to try admission again, not evidence the backend is ready. Neither
readiness nor a successful presentation-latency signal proves GPU retirement.

DX12 opaque HWND and composition swapchains perform admission before constructing
a frame (including the first frame). Without a cached ready grant, admission
polls the frame-latency handle once without blocking. A native
timeout returns this pending result. An observed ready grant survives abandoned
frames and pre-Present validation failures; every actual Present attempt consumes
it. Same-chain resize preserves the handle, and recovery closes/reconfigures it.
Both routes request the same waitable creation/resize flag. A native creation,
configuration or wait failure remains an error; there is no retry with flags zero
or unpaced success. Composition still commits its visual only after the first
successful, validated Present, not as a prerequisite for first-frame admission.

On **Wayland Vulkan**, begin polls the previous submission fence, then calls
`vkAcquireNextImageKHR` with zero timeout. A timeout or unavailable image
returns pending without resetting the fence, submitting commands, or waiting
on the compositor. A second begin with an open frame is an error. Abandoning
that frame or failing pre-submit validation preserves the acquired image and
its binary semaphore for the next begin. A suboptimal acquisition still
requires recreation after presenting. Replacing the swapchain retires an
unconsumed grant and its semaphore; a frame from the old chain cannot present
over the new one. See the [native lifecycle test](../tests/renderer/wayland_frame_admission_test.cpp).

Renderer timings include the successful admission calls, not the event-loop
delay between attempts. Measure wall time independently. Zero timeout does
not guarantee immediate display, or make resize, readback and driver calls
non-blocking. X11 Vulkan, Win32 Vulkan and Metal retain their previous
presentation paths. There is no public window mode, renderer callback
registration method, or native wait handle.

The hidden/visible first-begin tests exercise the actual composition Renderer
without pre-Present or pre-Commit warmup. The separately invoked
`dx12_composition_pacing_probe` is a native capability experiment, not a default
test or proof that every OS/driver supports the route. Its hidden runs do not
sample desktop pixels. Enabling admission does not expand the supported ordinary
window chrome/menu/alpha combinations documented in the DX12 backend guide.

The initial runtime policy polls at a private short delay and backs off sustained
pending windows. These intervals are not refresh-rate or latency guarantees.
Controlled-clock runtime tests cover scheduling independently of the GPU. Native
DX12 root/child recovery tests also exercise actual pending results through the
Win32 event loop; their observers return pending unchanged and never wait/retry
on the runtime's behalf. These are functional tests, not refresh-rate guarantees.
Platform implementations must supply a functioning delayed-wakeup transport;
the base PlatformApplication no-op is not such a transport.

## Wayland configure and idle views

On Wayland, an acknowledged resize does not guarantee a subsequent expose
event. A paused [media player](media.md) has no frame timer. Changing its
renderer extent alone left the original image on screen after fullscreen
was granted. The [configure handler](../src/platform/linux/wayland_window_configure.cpp)
now requests a redraw **after** resize, or on a fullscreen/maximized state
change at the same size. An initial configure, an uncommitted toplevel event
or an unchanged configure does not trigger this extra paint. If a lifecycle
or resize callback destroys the window, no further notification is sent.

When the compositor supplies a positive size on restore it wins. A zero
size leaves the choice to the client: on return to normal the window
recovers its prior logical size, not the fullscreen framebuffer extent.
The [compositor test](../tests/platform/wayland_configure_lifecycle_test.cpp)
covers event ordering, repeated configures and restoration via maximized
and fullscreen states. The WSLg Vulkan regression used a paused synthetic
frame, native configure events and injected keys, not a hardware decoder.
