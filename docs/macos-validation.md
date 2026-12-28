# macOS Validation

## Current target and verification boundary

The supported target is Cocoa + Metal on Apple Silicon (arm64), with
`MACOSX_DEPLOYMENT_TARGET=26.0`. Intel and Universal SDKs are not deliverables.
CI is configured for `macos-26`; that configuration alone is not evidence
that the current checkout has passed on that operating system.

Use the current [dependencies](platform-dependencies.md),
[SDK instructions](macos-sdk.md), and `scripts/ci/macos-*.sh` entrypoints.
Test registration belongs to `tests/*/mcpp.toml`, not a retired build-system
inventory.

## S1 rectangle effects (native results pending)

The [macOS smoke script](../scripts/ci/macos-example-smoke.sh) now includes
[metal_effect_pixel_test](../tests/renderer/metal/metal_effect_pixel_test.mm).
This uses two trusted, hand-authored MSL stages, not a mock renderer or an
external compiler. It tests both ends of the parameter block, DPI 2, time,
clipping, translation, alpha and submission counts. A deliberately ill-formed
candidate must fail Metal pipeline preparation without displacing a good one.
The test runs only on macOS through the existing renderer test glob.

Separately run [Slang packaging and target rejection](custom-effects.md#固定后端与-metal),
[the five Cocoa probes](frame-inspector.md#progress-原生回归) and
[live recompilation](live-effects.md#macos-预览与双窗回归). The smoke test alone
does not verify the Slang-to-MSL translation, a physical screen or input.

## S3 and S4 independent shader ABI tests (native results pending)

The macOS-only tests in the mesh and compute suites use hand-written Metal
sources and the normal package loaders. They need a Cocoa session and the
native Metal compiler, not an installation of Slang. Run both through the
smoke matrix above or individually:

~~~bash
bash scripts/dev/test.sh --profile release -p tests/meshes metal_mesh_pixel_test
bash scripts/dev/test.sh --profile release -p tests/compute metal_compute_pixel_test
~~~

- [S3](../tests/meshes/metal_mesh_pixel_test.mm) compares a pair of indexed
  meshes with different depth and blending settings. It exercises a padded
  layout, draw range ordering, parameter endpoints, slot reversal and recovery
  from a deliberately invalid fragment shader.
- [S4](../tests/compute/metal_compute_pixel_test.mm) launches three kernels
  at 32, 64 and 128 threads. Each dispatch has one input in its final group.
  It checks wraparound, a zero bucket, all 32 bits of each sum, repeated draws,
  reorder without reupload, a rejected kernel and selective replacement.
  The expected total staged input is 908 bytes initially, then 1,168 bytes
  after a 65-element change, with three allocations in each of three roles.

Both tests require three successful 64×64 captures, a failed compilation
that preserves the last capture and counters, and no software fallback.
They do not sign off the Slang transport. Run the separate
[S3](mesh-passes.md#metal-候选路径) and [S4](compute-passes.md#metal-候选路径)
external-package probes and retain their device logs and exit codes.

## S5 independent graph test (native results pending)

Run `bash scripts/dev/test.sh --profile release -p tests/render_graph metal_graph_pixel_test`
on a native Mac. The [MSL test](../tests/render_graph/metal_graph_pixel_test.mm)
exports all four meshes from a filter → mesh → mesh branch and a standalone
mesh → sampled mesh branch. It compares each 64×64 capture against an analytic
reference in three draw orders, with a rejected shader in between. A final
fully clipped frame must submit the clear but none of the four images.
Only the standalone mesh may reuse its previous color. A CPU test of the same planner
checks all 24 draw orders for each of two graphs; it is not a GPU result.
The [external-package probe](render-graph.md#metal-候选路径) additionally
requires an S4 producer, three separate wrong-target runs, asynchronous
completion checks, and six native Mach-O controls.

## S6 inline callbacks (native results pending)

The smoke script runs the portable Metal adapter and native-pass tests and
launches the [inline probe](../tests/native_pass/probe_metal.mm) with
`MTL_DEBUG_LAYER=1`. Also run the [ordered evidence check](native-passes.md#metal-候选路径)
in an interactive Apple Silicon session. Save the machine and OS details
separately: matching nonzero Metal device registry IDs across two renderers
check adapter affinity, not whether the host is physical.

Require 61,440 pixel comparisons, 18 completed batches covering 66 callbacks
(13 batches and 49 callbacks without readback), rejection of foreign and
expired handles, no orphan callback, and nine retired attachments. This is
not an external-image provider, a device-removal test or physical display
validation. The [seven Mach-O controls](native-passes.md#按需链接)
check shader payloads; retain Darwin link inputs separately.

## S6 provider-owned images (native results pending)

The [external-image probe](external-images.md#metal-候选路径) is a separate
consumer. Run it twice: ordinary publication, then `--queue` with a distinct
producer command queue. Verify the ordered logs, pixel comparisons and
GPU completion callbacks for each process. In queue mode, the UI must
keep presenting transparent placeholders while the producer is gated,
including a resize. A watchdog release fails the test.

Use `--external` for the eighth Mach-O payload control. This probe uses
blits and must not inherit the inline probe's MSL. Inspect the two native
adapters' actual linker inputs separately; neither the synthetic fixtures
nor the Windows/Linux link audits establish Darwin object ownership.

## Native validation (2026-11-25)

Apple M4, macOS 27.2.1 (26B131), Xcode 27.2 (27B52), Apple clang 21.0.0,
mcpp 2026.11.21.1, `MACOSX_DEPLOYMENT_TARGET=26.0`, CMake 4.5.1. Source:
`fc53fc9e` plus the fixes below, committed together with this record.

Fixes found by this run:

- Apple clang leaves C++20 module syntax off, so the shared `cgpui.build`
  module (`tools/mcpp/cgpui_build.cppm`) and every `build.mcpp` that imports
  it failed to compile. The macOS toolchain prefix is now `tools/macos-clang`,
  whose `clang++` runs `/usr/bin/clang++ -fcxx-modules`; mcpp's build-program
  sub-build receives only the toolchain path, so the flag lives in the driver
  (as `tools/linux-gcc/bin/g++` does on Linux). The SDK and ASan workspace
  generators rewrite the prefix path. `tests/ci/macos_clang_toolchain_test.py`
  checks the three workspaces and builds a `build.mcpp` that imports a module.
- `runtime_async_io_shutdown_reentry_test` crashed (SIGSEGV): runtime
  shutdown retired task callbacks with `std::move`, which libc++ implements
  as a copy for small `std::function` targets, so the moved-from slot kept
  its captures and destroyed them later against the dismantled runtime.
  Callback retirement now uses `std::exchange(callback, {})` (shutdown,
  async I/O cancellation, task completion and cancellation).

| Check | Command | Result |
|---|---|---|
| Shared renderer after DX12 extraction | `scripts/dev/build.sh -p packages/renderer`; `scripts/dev/test.sh -p tests/renderer-neutral`, `-p tests/header_cleanliness`, `-p tests/architecture renderer_planning_ownership_structure_test` | exit 0; 16, 47 and 1 passed, as expected; no skips |
| Debug | `scripts/ci/macos-debug.sh` | 39 members, 632 passed, 0 failed |
| Example smoke | `scripts/ci/macos-example-smoke.sh` | passed (12 test programs) |
| Architecture and headers | `scripts/ci/macos-architecture-header.sh` | 261 + 47 = 308 passed |
| ASan / UBSan | `scripts/dev/test.sh --asan` | 632 passed, no sanitizer report (no LeakSanitizer on arm64) |
| Performance | `scripts/ci/macos-performance-baseline.sh` | eight metrics at 64 iterations, passed |
| Stress | `scripts/ci/macos-stress-matrix.sh` | eight scenarios at scale 1, passed |
| Release SDK | `scripts/ci/macos-phase-j-release.sh arm64` on the clean tree at `8ffac12d` | clean-tree check passed before and after the build; two archives byte-identical (sha256 `73037203f3f68e111359d190d08e9945f1da9ab3d77b6334a66a415b2dd76f58`); manifest schema 4 with commit `8ffac12d`, `dirty: false`, deployment target 26.0, eight frameworks, clang 21.0.0, mcpp 2026.11.21.1; `hello_window` and `sdk_consumer` arm64 `minos 26.0` with system dependencies only; CMake 4.5.1 consumer built outside the checkout, SVG pixel checked, `sdk_consumer: first frame presented` |

Not covered: a macOS 13-25 runtime (the deployment target is 26.0),
cross-display Retina scaling (one 1x display), the hosted `macos-26` CI
jobs, and LeakSanitizer. Performance and stress use `TestApp` timings.

## Recorded native evidence (2026-11-21)

These results were recorded before the current checkout. They are retained
as historical evidence, not a fresh certification of subsequent changes.

- Native arm64 Debug and example smoke passed with mcpp 2026.11.20.1:
  466 tests, 21 examples, and 12 focused platform/renderer/lifecycle modes.
  The recorded machine used macOS 27.2.1 and Xcode. The original Debug/SDK
  runs used deployment target 13.0; Mach-O `minos 13.0` did not establish
  runtime compatibility with macOS 13, which was unavailable.
- Hosted arm64 CI passed six jobs at `d5013518`:
  [Phase H](https://github.com/dreamyloong2005/cgpui/actions/runs/44880423975)
  and [Phase J](https://github.com/dreamyloong2005/cgpui/actions/runs/44880423908).
  The latter uploaded the
  [Release SDK](https://github.com/dreamyloong2005/cgpui/actions/runs/44880423908/artifacts/14697923104)
  and [performance/stress reports](https://github.com/dreamyloong2005/cgpui/actions/runs/44880423908/artifacts/14697961504).
- A separate native arm64 sanitizer run used macOS 27.2.1, Xcode 27.2,
  deployment target 26.0, and passed 466/466 with ASan/UBSan and libc++
  hardening. Apple's arm64 ASan did not check leaks; no LeakSanitizer
  validation is claimed.
- Release SDK validation compared deterministic archives, checked manifest
  hashes, extracted outside the checkout, and built the CMake consumer.
  The consumer checked an SVG pixel and presented a Cocoa/Metal frame.
  These local results were not a published SDK or a macOS 13 runtime run.
- The architecture/header matrix passed 183 + 31 tests. Performance passed
  eight budgets at 64 iterations; stress passed eight scenarios at scale 1.
  Those timings used `TestApp`, not native startup/presentation latency.
- Generated Slang-to-Metal shaders compiled and primitive, clip/transform,
  text/image pixel tests passed. Cross-display Retina scaling was not verified.

The earlier Phase H 380/380 and Phase J `19c51989` results used xmake and
deployment target 13.0. They must not be substituted for current mcpp runs.

## Revalidation after source or toolchain changes

Re-run native build, Debug, architecture/header, example smoke, sanitizer,
Release consumer, and performance/stress entrypoints with the current
toolchain before claiming a new macOS verification result. Record the
commit, toolchain versions, OS, deployment target, and limitations.

The 2026-11-25 run still put an `ld64.lld` launcher delegating to
`/usr/bin/ld` on `PATH`: mcpp's host build programs ask for it, and LLD
22.1.2 rejects Xcode 27 SDK `arm64e.x1` targets. Recheck with newer mcpp.
