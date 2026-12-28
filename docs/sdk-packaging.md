# SDK packages (C10)

CGPUI ships as a static-library SDK per platform and build mode, built
only from a clean committed tree. CodeStudio Next consumes it (C++23, MSVC
on Windows).

| Package | Platform | Runtime / toolchain |
|---|---|---|
| `cgpui-sdk-windows-x64-debug` | Windows x64, Win32 + DX12 / Vulkan | MSVC, `/MD` (no optimization, `/Z7`) |
| `cgpui-sdk-windows-x64-release` | Windows x64, Win32 + DX12 / Vulkan | MSVC, `/MD` |
| `cgpui-sdk-linux-x86_64-debug` | Linux x86_64, Wayland (+ X11) + Vulkan | GCC, libstdc++ |
| `cgpui-sdk-linux-x86_64-release` | Linux x86_64, Wayland (+ X11) + Vulkan | GCC, libstdc++ |

macOS uses the **Phase J** archive pipeline. Like the packages above it
builds only a clean committed tree (`sdk-package.py check-clean` before the
build, again after it) and writes a schema 4 `manifest.json` with the commit,
mcpp, compiler, library origins and vendored dependencies; it adds
`deployment_target`, `frameworks` and `metadata/build.json` (OS, Xcode,
mcpp, commit). On an Apple Silicon Mac with a native arm64 shell, mcpp,
Python 3.12+, CMake, and a Metal-capable graphical session, run
`MACOSX_DEPLOYMENT_TARGET=26.0 scripts/ci/macos-phase-j-release.sh arm64`.
It verifies the release archive and builds and runs its CMake consumer outside
the checkout. The archive, SHA-256 sidecar and content manifest are under
`build/phase-j-release/macos-arm64/artifacts/`. See
[using the macOS SDK](macos-sdk.md) for the consumer commands.

## Building the packages

Windows (PowerShell, from the repository root):

```powershell
scripts/ci/windows-sdk-package.ps1 -Mode Debug
scripts/ci/windows-sdk-package.ps1 -Mode Release
scripts/ci/windows-sdk-package.ps1 -Mode Release -WithOffscreen -ZipMethod deflate-9
```

Linux (from the repository root of a clean clone):

```sh
scripts/ci/linux-sdk-package.sh debug
scripts/ci/linux-sdk-package.sh release
```

Each run writes, under the ignored `build/release/ide-workbench/`:

- `<platform>-<mode>/`: the extracted package;
- `cgpui-sdk-<platform>-<arch>-<mode>.zip` (Windows) or `.tar.gz` (Linux);
- the same name plus `.sha256`, in `sha256sum` format with an LF line
  ending on both platforms (`sha256sum -c` reads it unchanged).

Optional groups append suffixes to `<mode>` in the directory and archive
names. On Windows and Linux the order is `-tools-widgets-content-offscreen`,
omitting unselected groups. The [offscreen group](#optional-offscreen-components)
is not available for macOS.

Windows defaults to `-ZipMethod stored`. The optional `deflate-9` preset
puts **all** outputs, including the detached build tree, unpacked package,
ZIP and checksum, under `<OutputRoot>/deflate-9/`. Inside that directory
the names, component order and consumer commands are unchanged. This keeps
the default files separate. The [comparison below](#windows-zip-download-trial)
uses one fixed input tree: two builds in different directories are not
necessarily byte-identical even before compression.

Steps:

1. **Clean tree.** `sdk-package.py check-clean` reads
   `git status --porcelain --untracked-files=all`. On Windows, tracked
   changes are refused. Untracked files (here `.vscode/`, `artifacts/`) are
   tolerated because the build runs in a temporary
   `git worktree add --detach` of HEAD under the output root, which only
   holds committed files. The worktree is checked again, with untracked
   files refused too, and is removed afterwards (`-KeepWorktree` keeps it).
   On Linux the clone is built in place and must be fully clean.
2. **Build.** `windows-package.ps1` / `linux-package.sh` write a packaging
   workspace under the output root (`sdk-package.py workspace`: the root
   `mcpp.toml`'s library and example members, read from there, with the
   package's C++ runtime: the CRT is one setting for the whole graph) and
   build every member with mcpp, in parallel, with the `dev` (debug) or
   `release` profile. On Windows the SDK passes `-Runtimes MD`
   (`cxx_runtime = "toolchain-coupled"`) for both modes: mcpp has no debug
   CRT. On Linux the system libstdc++ is used (`host-coupled`).
3. **Finalize.** `sdk-package.py finalize` first validates the staged public
   header closure and rejects any stale package-root `src/` directory. It
   takes the link order from the
   `example_workbench` dependency graph (each library before those it
   depends on, read from the members' `mcpp.toml`), copies the CGPUI and
   vendored (lunasvg, plutovg) static libraries from the build directory,
   and takes the system libraries from `example_workbench`'s link line in
   mcpp's `build.ninja`. On Windows it reads the `/DEFAULTLIB` directives of
   every library and refuses one compiled for a different CRT. It writes
   `manifest.json`, `lib/cmake/cgpui/cgpuiConfig.cmake`,
   `cgpuiConfigVersion.cmake`, `README.md` and copies the consumer sample.
   The tree must still be clean afterwards.
4. **Archive.** `create-release-artifact.py --mode <mode>` (the Phase J
   archiver) writes `release-manifest.json` and a deterministic archive
   (sorted paths, fixed mtime `SOURCE_DATE_EPOCH=1704067200`, modes 0644 /
   0755 for `bin/`). The Linux intermediate build output is deleted
   (`CGPUI_SDK_KEEP_BUILD=1` keeps it).

## Package layout

```text
include/cgpui/...                 public headers
lib/*.lib | lib/*.a               CGPUI + bundled static libraries
lib/cmake/cgpui/cgpuiConfig.cmake, cgpuiConfigVersion.cmake
bin/hello_window, bin/example_workbench (.exe on Windows)
share/cgpui/sdk_consumer/         main.cpp, observation.cpp, CMakeLists.txt, xmake.lua
metadata/licenses/Unicode-3.0.txt renderer's embedded Unicode bidi data notice
README.md, manifest.json, release-manifest.json
```

All three desktop SDKs include the Unicode notice from
`docs/licenses/Unicode-3.0.txt`. Keep it with software that redistributes the
embedded data, or in the associated documentation. The notice is listed in
`manifest.json` under `files` (Windows/Linux) or `metadata` (macOS) and hashed
in `release-manifest.json` on all three platforms.

Public headers close over `include/`; no private source headers are shipped.
`WindowRuntime` owns opaque state implemented in the library, rather than
including its storage definitions from `src/ui/`. This changes its binary
layout: rebuild the libraries and consumers together, even though existing
public method signatures remain source-compatible.

Before copying libraries, both SDK `finalize` and macOS `stage-macos` check
every quoted include in the staged headers, including conditional platform
branches. Resolution uses the current header's directory and then the SDK's
`include/` root. Missing headers, paths escaping that root, absolute include
paths and header symlinks are rejected. A leftover package-root `src/` from
an older SDK is also rejected, not silently reused or deleted; choose a fresh
output directory. System angle includes remain toolchain dependencies.

The fast packaging regression suite is
`python -B tests/ci/sdk_package_headers_test.py`. It does not replace the
external include-only compile and packaged-library link smoke tests. Current
working-tree validation is not a new clean committed SDK release; native
macOS validation must be performed on a Mac.

Base shaders are written in Slang and compiled to SPIR-V at development time
(`scripts/dev/compile_shaders.py`); the SPIR-V is embedded in
`cgpui_renderer_vulkan`, and the package has no shader files. The Vulkan
renderer requires Vulkan 1.1 (SPIR-V 1.3).

Windows packages include the backend dispatcher and DX12 library, whose
rectangle/text/image/shadow/backdrop DXIL is embedded (no runtime shader compiler).
Automatic selection tries DX12 first; only a classified unavailable-backend
initialization failure with checked same-window cleanup permits Vulkan fallback.
Explicit selections never fall back and runtime failures never switch APIs. See
[DX12 selection and scope](dx12-backend.md#selection-and-testing).
`python -B tests/ci/dx12_package_graph_test.py` checks both the SDK graph and the
base Windows package's copied libraries so neither can omit the factory owner.

Newly built Windows SDKs do not statically import `vulkan-1.dll`. Only selecting
Vulkan initializes its private runtime loader; explicit DX12 selection and
successful automatic DX12 selection do not load Vulkan. Loading uses the safe
default search (application directory, System32 and directories registered with
`AddDllDirectory`), not the current
directory or ambient `PATH`. All 88 required exports must bind before the typed
table is published; existing optional version/device-extension queries remain
optional under their previous checks. Missing/damaged DLLs and missing required
exports return `renderer_initialization_failed`, with the DLL/Win32 error or
missing symbol. A failed explicit Vulkan selection never tries DX12; a failed
automatic Vulkan fallback retains both initialization causes in the returned
error and stops. Failed bindings are retryable; a successful binding retains the
DLL for process lifetime.

Building the repository or packaging these libraries still requires the Vulkan
SDK headers on Windows. An installed consumer needs no Vulkan SDK, Vulkan import
library or delay-load flags/hooks; a Vulkan runtime is needed only if Vulkan is
explicitly selected or reached through the checked automatic fallback. Linux
keeps its direct system Vulkan linkage. This describes the current packaging
code, not a claim that a new clean committed SDK release has been published.

## manifest.json

`schema_version` 4 removes the obsolete `private_headers` and
`private_headers_reason` fields. Version 3 was the first mcpp SDK schema;
version 2 was the xmake build. The separate macOS Phase J manifest advances
from version 1 to version 2 for the same public-header-only contract; its
build-metadata schema is unchanged. Windows/Linux SDK fields:

| Field | Meaning |
|---|---|
| `package`, `version` | package name; `version` of `packages/core/mcpp.toml` |
| `git_commit`, `dirty`, `source_check` | HEAD of the packaged tree; `false` only after the clean-tree checks |
| `build_system` | mcpp `version` and `path`, the workspace `toolchain`, `cxx_runtime` and `profile` |
| `platform`, `architecture`, `mode`, `cxx_standard` | `windows`/`linux`, `x64`/`x86_64`, `debug`/`release`, `c++23` |
| `compiler` | id, path, version (Windows: `cl` version and MSVC toolset) |
| `msvc_runtime`, `vulkan_sdk_version` | Windows only |
| `system_packages` | Linux only: native package names and versions for HarfBuzz, FreeType, Fontconfig, Wayland, xkbcommon, D-Bus, Vulkan and libxml2 |
| `libraries`, `link_names`, `library_origins` | default libraries in link order and where each came from (`cgpui` or `vendored <name> <version>`) |
| `components` (optional variants only) | each opt-in component's package, archive, imported target and ordered direct requirements; never appended to the default link order |
| `vendored_dependencies` | per row of `third_party/VENDORED.md`: name, directory, version, upstream commit, license, source archive SHA-256, `tree_sha256` (SHA-256 over `<sha256>  <path>` lines of the directory's files as committed at HEAD, so checkout line endings cannot change it) and `bundled` (copied into `lib/`) |
| `system_libraries` | libraries the consumer links from the system, in order |
| `header_root` | `include/cgpui`; quoted dependencies must remain inside the SDK's `include/` tree |
| `executables`, `cmake_config`, `consumer_sample`, `shaders`, `documents` | package contents |
| `files` | path, size and SHA-256 of every file except `manifest.json` and `release-manifest.json` |

`release-manifest.json`, written by the archiver, lists every file
including `manifest.json` with its SHA-256 and archive mode.

## Consuming with CMake

```cmake
find_package(cgpui 0.1 REQUIRED CONFIG)
add_executable(app main.cpp)
target_link_libraries(app PRIVATE cgpui::cgpui)
```

Point CMake at the package with `-Dcgpui_DIR=<sdk>/lib/cmake/cgpui` or
`CMAKE_PREFIX_PATH=<sdk>`. Each library is an imported static target
(`cgpui::cgpui_core`, ..., `cgpui::lunasvg`); `cgpui::cgpui` carries the
include directory, `cxx_std_23` and `INTERFACE_LINK_LIBRARIES` with all of
them in link order followed by the system libraries. Current Windows packages
omit `vulkan-1` from `system_libraries`, so the config does not call
`find_dependency(Vulkan)` or require `VULKAN_SDK`. For legacy packages whose
manifest still lists `vulkan-1`, that entry becomes `Vulkan::Vulkan` and retains
`find_dependency(Vulkan)` (set `VULKAN_SDK`). See [C++ runtime (Windows)](#c-runtime-windows) for the
CRT the config enforces. The version file accepts requests up to the package version
with the same major version (same minor while the major is 0), 64-bit
only.

## Installed image consumers

Release packaging requires CMake and CTest 3.21 or newer, plus Ninja on
Windows or Make on Linux and macOS. The [image checks](../scripts/ci/sdk_image_consumer.py)
run on staged Windows and Linux packages before archiving, and on the
extracted Phase J archive on macOS. To repeat them from the matching source
revision with a trusted, extracted Release SDK:

```powershell
./scripts/ci/windows-image-consumer.ps1 -Prefix 'E:\Local SDK'
```

```sh
python3 -B scripts/ci/sdk_image_consumer.py "/path/to/Local SDK"
```

The harness copies only its external test sources to a fresh directory.
The three executables link through `cgpui::cgpui`: PNG/JPEG (including
corruption and limits), animated GIF plus still-image rejection, and
[GIF alone](../tests/ci/sdk_images/gif_only_decode_test.cpp). The last one
cannot pull in the still decoder directly and mask a reversed archive
order. The checks compare the actual CMake link inputs with the SDK
manifest and workbench graph, inspect loaded members in linker maps and
require [one external definition](../scripts/ci/sdk_image_symbols.py)
of each of six decoder symbols across the base archives. Private symbols
in other libraries, e.g. PlutoVG, do not count as exported definitions.
These tests do not alter the installed sample, its size comparisons, or
its CTest count. They do not ship the optional MJPEG media package.

The raw Phase G Release package has no SDK config. For that package only,
use `-PhaseG` (PowerShell) or `--phase-g` (Python). It links directly to the
packaged renderer and, when declared, the image codec archive after it.
This verifies a narrow archive subset, **not** SDK consumption. The
Windows Phase G run uses `/MT`; the SDK consumer uses `/MD`. A missing
SDK config must fail rather than retry in raw mode.

### Local all-component installation

To exercise all four optional groups in **one** relocated prefix, use the
[offscreen build instructions](#reproducing-the-offscreen-comparison) with
a fresh workspace and the same source revision throughout. Build all members
as shown there, or select every base, tool, widget, content and offscreen
archive **and** both `hello_window` and `example_workbench` in one Release
invocation. Use the matching x64 MSVC developer shell on Windows or GCC
environment on Linux. Run the following instead of the two-prefix comparison,
with a new output directory outside the checkout and workspace:

```powershell
python -B scripts/ci/sdk_full_install.py $w (Join-Path $env:TEMP 'cgpui-full-report') --jobs 1
```

```sh
python3 -B scripts/ci/sdk_full_install.py "$w" /tmp/cgpui-full-report --jobs 1
```

The [driver](../scripts/ci/sdk_full_install.py) verifies both demo records and
all static archives against the current mcpp result, then compares the staged
headers and binaries to the extracted files before and after consumption.
Windows libraries must declare a single consistent `/MD` runtime; mixed CRT
directives or a failed dump are errors. It builds the root sample, standalone
offscreen project and three image consumers in separate build directories
against that one prefix. The image probes link only the base interface, but
the six external decoder definitions are checked across **all** archives,
including optional ones. File hashes are pinned before staging; they cannot
detect a replacement made between compilation and this measurement. Use a
fresh, isolated build and keep the source tree fixed.

`full-install.json` is written only after verifying the exact CMake link orders,
CTest cases, link maps and unchanged archive. Expect 32 linked programs and
31 passing tests on Windows, 29 and 28 on Linux. The root GUI is link-only;
the two packaged demos are not run. These are local checks, not the eight
variant size comparison or a clean release. The local archive intentionally
lacks a release manifest. Do not publish it.

### Windows full-install measurements

Rounds 852–853, x64 MSVC 19.44.35230, mcpp 2026.12.13.2, Release `/MD`.
Two fresh builds selected the same 1,502 translation units. The experimental
layout changed four mcpp manifests, moving the two still-image units out of
the renderer. Both prefixes included 21 optional components, 483 public
header files and the same two demos by name. Sizes below are bytes.

| Local installation | Embedded | Split | Split minus embedded |
|---|---:|---:|---:|
| Static archives (33 / 34) | 187,310,268 | 187,325,394 | +15,126 |
| Two demo EXEs | 4,519,424 | 4,519,424 | 0 |
| Extracted files (543 / 544) | 192,607,026 | 192,622,387 | +15,361 |
| Stored ZIP | 192,701,752 | 192,717,259 | +15,507 |
| DEFLATE-9 ZIP | 33,832,859 | 33,835,181 | +2,322 |

The renderer archive lost 213,604 B, but the new archive cost 228,730 B
and the CMake config grew 235 B. Link order was unchanged apart from the
new archive following the renderer and its SVG dependencies. The independent
viewport target still linked only its own library. All six decoder definitions
were unique across the installed archives. Only `decode_gif` stayed in
the renderer in the split layout.

The [ZIP trial](../scripts/ci/sdk_zip_trial.py) used Python 3.12.11 and zlib
1.3.1. Each layout produced two identical compressed archives from its
stored ZIP. Rebuilding against a separate extraction of each compressed
archive gave the same program sizes, direct imports and link orders as its
stored counterpart. Across both layouts and both methods, all four runs
linked 32 programs and passed 31 CTests each. Between the two stored layouts,
22 of 32 EXE hashes matched; the other ten were equal in size, not identical.
Separate build paths can affect the binaries. The **82.44%** reduction is
in download bytes relative to each stored ZIP, not an EXE or installation
size reduction. Neither split packaging nor compression was made the default.

## Headless frame observation consumer

Configure from the extracted SDK in an empty directory outside the checkout.
Use the matching package and configuration (Release here). No display server
or GPU is required for this test.

```sh
cmake -S <sdk>/share/cgpui/sdk_consumer -B consumer-build -Dcgpui_DIR=<sdk>/lib/cmake/cgpui -DCMAKE_BUILD_TYPE=Release
cmake --build consumer-build --config Release --target sdk_observation_consumer
ctest --test-dir consumer-build -C Release -R "^observation$" --no-tests=error --output-on-failure
```

The [observation sample](../examples/sdk_consumer/observation.cpp) links only
`cgpui::cgpui`. It schedules a timer in one TestApp window, checks the paired
paint/layout requests across two windows, draws both, reads UI timings, and
replaces the observer while retaining an immutable old frame. It does not
exercise native input, presentation or the separate inspector and testing
packages. Rebuild both sides together: observation records now carry ordering
metadata and frame samples can contain optional UI timings.

Local integration, 2026-12-21: the WSL2 Arch Release prefix contained 11
libraries. Both samples built outside the source tree, the GUI sample presented
on X11 and Wayland, and CTest 4.1.2 passed `observation` without a display.
On Windows x64 a separate MSVC 19.44 consumer compiled outside the checkout
against the 12 local Release libraries and passed the same assertions. That
direct link used verified **/MT** libraries, not the **/MD** SDK config. Neither
run qualifies a release archive built from a clean commit.

## Optional development components

The default SDK still carries the public include tree. Header availability is
not evidence of a packaged library. Build the separate **-tools** variant
from a clean commit using the same toolchain and runtime as the base package:

```powershell
scripts/ci/windows-sdk-package.ps1 -Mode Release -WithTools
```

```sh
scripts/ci/linux-sdk-package.sh release --with-tools
MACOSX_DEPLOYMENT_TARGET=26.0 scripts/ci/macos-phase-j-release.sh arm64 --with-tools
```

The extracted folder and archive stem gain `-tools` on Windows and Linux.
On macOS the output is `build/phase-j-release/macos-arm64-tools/artifacts/`;
an optional custom output directory must be under `build/` and precede
`--with-tools`. Neither variant replaces the other's default output.

```cmake
find_package(cgpui 0.1 CONFIG REQUIRED COMPONENTS ui_testing)
target_link_libraries(my_test PRIVATE cgpui::ui_testing)
# Add selection, preview and reload APIs only when needed:
find_package(cgpui 0.1 CONFIG REQUIRED COMPONENTS devtools)
target_link_libraries(my_inspector PRIVATE cgpui::devtools)
```

Each component links `cgpui::cgpui` **after** its own static archive, not
the other component. Request both for a combined program. Merely loading the
tools SDK does not add either library to `cgpui::cgpui`. Missing or unknown
required components fail configuration. Use `OPTIONAL_COMPONENTS` and test
`cgpui_<name>_FOUND` for optional requests. Do not mix SDK prefixes. The
[packager](../scripts/ci/sdk_package_tools.py) checks both leaves' declared UI
dependency before staging. It does not distribute the Slang compiler or start
any watchers, inspector windows or background processes.

Test a relocated installation outside the checkout. Use a fresh build
directory, with CMake, a C++23 compiler and system dependencies as above:

```sh
cmake -S <sdk>/share/cgpui/sdk_consumer -B tools-build -Dcgpui_DIR=<sdk>/lib/cmake/cgpui -DCMAKE_BUILD_TYPE=Release -DCGPUI_SDK_TEST_TOOLS=ON
cmake --build tools-build --config Release
ctest --test-dir tools-build -C Release --no-tests=error --output-on-failure
```

In addition to `observation`, expect [devtools](../examples/sdk_consumer/devtools.cpp)
(CG1 request order and target validation), [ui_testing](../examples/sdk_consumer/ui_testing.cpp)
(ambiguous names, keyed lookup and wait budget), and [tools](../examples/sdk_consumer/tools.cpp)
(select, click, check the stale handle, reject another click). These are
headless API checks, not native OS input tests.

### Local component measurements

See also the [I5 read-only session consumer](local-inspection.md#验证与成本). The paired headless programs link the same six local archives. Only the program using the optional grant API retains `InspectionSession`; neither includes a preview host or the inspection panel.

2026-12-21, Release. Consumer sizes in bytes, **different programs**, not a
size delta attributable to a library. All four checks ran outside the checkout.

| Local toolchain | Observation | Devtools only | Testing only | Both | Two optional static archives, uncompressed |
|---|---:|---:|---:|---:|---:|
| Windows x64, MSVC 19.44, direct /MT | 753,664 | 216,064 | 762,880 | 794,624 | 4,650,594 + 495,814 |
| WSL2 Arch x86_64, GCC 16.2.1, CMake | 3,794,504 | 21,632 | 3,814,160 | 3,921,712 | 307,850 + 104,272 |

The WSL2 relocated tools prefix passed 4/4 CTests; the base prefix passed
1/1 and rejected a required tools request. The two prefixes produced
byte-identical GUI (5,314,296 B) and observation (3,794,504 B) executables
respectively. Neither default link command contained a tool archive; each
standalone tool linked just its own archive before the base. This measures
link isolation, not two clean builds or a compressed package. Windows used
12 verified base libraries plus zero, one or two verified /MT libraries,
not a /MD CMake package. The macOS scripts have only fixture coverage here.
Logs: `build/devtools/r5/m4-tools-sdk-consumer-02.log` and
`build/devtools/r5/m4-linux-05/tools-sdk-{external-02,link-01}.log`.

## Optional workspace widgets

Use `-WithWidgets` (PowerShell) or `--with-widgets` (Bash) for the separate
`-widgets` SDK. Combine it with the tools flag for `-tools-widgets`. These
variants have separate output directories and archive names. From a clean tree:

```powershell
scripts/ci/windows-sdk-package.ps1 -Mode Release -WithWidgets
scripts/ci/windows-sdk-package.ps1 -Mode Release -WithTools -WithWidgets
```

```sh
scripts/ci/linux-sdk-package.sh release --with-widgets
MACOSX_DEPLOYMENT_TARGET=26.0 scripts/ci/macos-phase-j-release.sh arm64 --with-tools --with-widgets
```

Request only the targets your executable needs:

```cmake
find_package(cgpui 0.1 CONFIG REQUIRED COMPONENTS dock dates data_grid)
target_link_libraries(workspace PRIVATE cgpui::dock cgpui::dates cgpui::data_grid)
```

| CMake component | Direct requirements | Installed sample |
|---|---|---|
| `viewport` | none | sparse billion-row axis, anchor and overscan |
| `data_grid` | `cgpui::viewport`, `cgpui::cgpui` | stale result rejection, stable selection across sorting |
| `dock` | `cgpui::cgpui` | split, failed detach rollback, merge and restore |
| `dates` | `cgpui::cgpui` | disabled range, leap day and headless calendar layout |

The [combined sample](../examples/sdk_consumer/widgets/workspace.cpp) commits
a date filter, merges the panels and restores the split with the same business
key selected. It does not open a native window. In the CMake sample commands
above, use `-DCGPUI_SDK_TEST_WIDGETS=ON` for six CTests including observation.
Enable tools and widgets together for nine. The standalone viewport executable links only
the viewport archive, not the UI. The base package must still be intact.
Missing base archives invalidate the installation. A missing viewport makes
an optional grid unavailable without disabling Dock. Imports from a different
prefix are refused. Only [listed sample sources](../scripts/ci/sdk_package_components.py)
are copied, not local build products.

## Optional content components

The content group adds three opt-in targets without changing the base
link list. Use `-WithContent` on Windows or `--with-content` on Linux and
macOS, independently of tools and widgets. The three groups use the suffix
order `-tools-widgets-content`, omitting unselected groups.

```powershell
scripts/ci/windows-sdk-package.ps1 -Mode Release -WithContent
scripts/ci/windows-sdk-package.ps1 -Mode Release -WithTools -WithWidgets -WithContent
```

```sh
scripts/ci/linux-sdk-package.sh release --with-content
MACOSX_DEPLOYMENT_TARGET=26.0 scripts/ci/macos-phase-j-release.sh arm64 --with-content
```

```cmake
find_package(cgpui 0.1 CONFIG REQUIRED COMPONENTS charts markdown)
target_link_libraries(notebook PRIVATE cgpui::charts cgpui::markdown)
```

| Component | Direct requirements | Installed sample |
|---|---|---|
| `raster` | `cgpui::cgpui` | [Shared edge coverage, reuse and clearing](../examples/sdk_consumer/content/raster.cpp) |
| `charts` | `cgpui::raster`, `cgpui::cgpui` | [Million-sample overview versus full geometry](../examples/sdk_consumer/content/charts.cpp), spike, gap, no repeated upload |
| `markdown` | `cgpui::cgpui` | [10,000 blocks](../examples/sdk_consumer/content/markdown.cpp), edit, undo and redo against full parses |

The [notebook](../examples/sdk_consumer/content/notebook.cpp) resolves a
sample's original index to the corresponding note, edits it, then checks
that appending a higher peak outside the selected interval does not rebuild
the plot. Resetting the viewport makes the new peak visible. Only charts
and markdown are explicitly linked. Missing raster invalidates charts, not
markdown; requesting raster alone does not import charts.

Both telemetry samples plot ordinary series. Their [link-map check](../scripts/ci/sdk_consumer_content.py)
rejects the market data, candle rasterizer and [market binding](../src/charts/chart_market.cpp)
objects, as well as interactive input, keyboard inspection and compact uploads.
This is a constraint on those two executables, not on the contents of
`cgpui_charts` itself. A consumer using `Chart::add_market` still needs the
market implementation. Compare archive and executable bytes separately;
the historical component matrix predates this split.

Configure the installed sample with `-DCGPUI_SDK_TEST_CONTENT=ON` for five
CTest cases including observation. With all three options enabled expect
13 tests. The GUI smoke check is separate. This group has no additional
third-party binaries or network resources.

### Optional market linkage

On Windows, rounds 892 and 893 built the complete chart archives with
mcpp 2026.12.13.2 and MSVC 19.44.35230, Release `/O2 /MD`. Each used the
same public headers and prebuilt dependencies from the local round 852 SDK
for the other libraries. The two [chart](../examples/sdk_consumer/content/charts.cpp)
and [notebook](../examples/sdk_consumer/content/notebook.cpp) consumer sources
were unchanged. The positive control compiled the same [four-trace test](../tests/charts/market_binding_test.cpp)
against both archives. All six programs ran successfully.

| File | Before (B) | After (B) | Change (B) | File-backed `.text` change (B) |
|---|---:|---:|---:|---:|
| Charts + paint | 390,144 | 385,024 | −5,120 | −4,096 |
| Notebook | 112,640 | 107,520 | −5,120 | −4,096 |
| Mixed line, two candle series and close-price line (TestApp) | 745,472 | 745,984 | +512 | +512 |
| Full `cgpui_charts.lib` | 1,939,798 | 1,959,198 | +19,400 | — |

The two telemetry maps lost exactly `cgpui_charts:market` and
`cgpui_charts:market_raster`. The mixed control retained both and gained
`cgpui_charts:chart_market`. Direct DLL names were unchanged for each
pair. No archive member was manually dropped. These results describe
archive extraction for the stated programs, not a reduction in SDK download
size, a desktop application linked from loose objects, or a new SDK release.

As a second check, each of the two compiled consumer objects was relinked
with each archive for all three programs (12 diagnostic links). With a
given chart archive, both telemetry programs matched their corresponding
original EXE byte for byte regardless of which caller object was used.
For the mixed TestApp control, the two cross-links matched the expected
file and section sizes, member lists and imports, but not the complete
EXE bytes. Only the original six runs above count as execution tests.

### Reproducing the component comparison

[sdk_consumer_matrix.py](../scripts/ci/sdk_consumer_matrix.py) is a local
measurement, **not** the release pipeline. Use Python 3.12+, CMake/CTest,
an x64 MSVC developer shell with Ninja or Linux GCC with GNU Make, ld and
readelf. From the checkout, choose a new workspace, use
`toolchain-coupled` on Windows or `host-coupled` on Linux, and a new
output directory outside both trees:

```sh
python scripts/ci/sdk-package.py workspace --repo-root . --output build/sdk-trial --cxx-runtime host-coupled
(cd build/sdk-trial && mcpp build --profile release -j 2)
python scripts/ci/sdk_consumer_matrix.py build/sdk-trial /tmp/sdk-installed
python scripts/ci/sdk_consumer_matrix.py build/sdk-trial /tmp/sdk-control --fixed-source
```

The successful build result must include every SDK archive and
`example_workbench`. For each of eight variants the runner stages only public
headers, libraries, CMake config and sample sources. It archives and extracts
the subset, compares file hashes, checks the actual CMake File API link inputs,
builds the programs and verifies the exact passing CTest set. `matrix.json`
records file and archive bytes, library order, direct imports, binary sections,
map hashes and executable comparisons. Keep each build directory for its maps.
The GUI is linked, not launched by this script. Test it separately with
`CGPUI_EXIT_AFTER_FIRST_FRAME=1`. The control run uses a single copy of
the combined sample sources, not a common SDK include or library directory.

### Content component measurements

2026-12-21, local x86_64 Release, MSVC 19.44.35230 /MD and WSL2 Arch GCC
16.2.1 host-coupled. The Linux run used the local CMake/CTest 4.1.2 pair:
the system CTest 4.5.1 failed even at `--version` with an unresolved Expat
symbol. No system packages were changed. The two runs on each platform
used the same eight workloads, one extracted source tree per prefix. Each
run passed 56 CTests. For repeated programs the archive link order, direct
imports and file sizes matched across prefixes. Linux binaries were also
byte-identical. Windows source paths differ; this is not a reproducible
build claim. The default GUI and observation sizes match the R1 table below.
Separate first-frame and SVG checks passed for base, content and the full
prefix on Windows DX12 and Vulkan and on WSL2 Xvfb/X11 and WSLg Wayland
with software Vulkan. These checks did not exercise physical input.

| Subset | CTests | Windows extracted / ZIP stored (B) | Linux extracted / tar.gz (B) |
|---|---:|---:|---:|
| Base | 1 | 147,090,377 / 147,168,497 | 21,041,140 / 5,008,402 |
| Tools | 4 | 151,991,513 / 152,070,425 | 21,458,466 / 5,108,916 |
| Widgets | 6 | 155,470,486 / 155,550,264 | 21,962,385 / 5,259,318 |
| Tools + widgets | 9 | 160,371,623 / 160,452,193 | 22,379,712 / 5,359,934 |
| Content | 5 | 151,026,817 / 151,106,643 | 21,578,139 / 5,173,276 |
| Tools + content | 8 | 155,927,954 / 156,008,572 | 21,995,466 / 5,272,202 |
| Widgets + content | 10 | 159,406,927 / 159,488,411 | 22,499,385 / 5,425,536 |
| Tools + widgets + content | 13 | 164,308,064 / 164,390,340 | 22,916,712 / 5,524,744 |

The original GNU ld maps showed that layout called `State::pick`, pulling
the input handler and through it runtime scheduling and window input.
[Picking](../src/charts/pick.cpp) now has its own object, as does
[tick formatting](../src/charts/tick_label.cpp) so scale arithmetic need
not bring in floating-point conversion tables. The [map checks](../scripts/ci/sdk_consumer_content.py)
keep event handling out of both headless consumers and require the label
formatter only in the consumer that paints. The chart code still supports
the same input, markets, axes and tooltips. Only the charts archive changed
in the content prefix.

| Same headless workload | Windows before → after (B) | Linux before → after (B) |
|---|---:|---:|
| Raster | 38,912 → 38,912 | 25,816 → 25,816 |
| Markdown | 55,296 → 55,296 | 93,984 → 93,984 |
| Charts + paint | 349,184 → 343,040 | 3,485,448 → 387,848 |
| Notebook, layout without paint | 228,352 → 102,400 | 3,502,416 → 162,096 |

The notebook lost 125,440 B of Windows `.rdata` and 2,503,345 B of Linux
`.text`. Neither program gained a direct import. The content **SDK archive**
instead grew by 19,972 B on Windows and 410 B on Linux. These results do
not measure savings for interactive windows, clean releases or macOS.
Local evidence: `build/devtools/r5/m4-content-{matrix-01,matrix-05,compare-05}.json`
and `build/devtools/r5/m4-linux-05/content-{matrix-04,matrix-05,compare-05}.json`.

These measurements predate fenced-code coloring. The two headless Markdown
consumers now also enforce an explicit set of document and editing objects.
Alignment edits and literal search are model objects. The shared UTF-8 validator
is the only core object allowed in these two consumers. Pulling in the lexer,
code styling, table layout, search fields, panel, workspace or preview fails the link-map
check even if the executable stays the same size. The
[map fixtures](../tests/ci/sdk_content_members_fixture_test.py) exercise both
archive formats; they are not a new size measurement.

2026-12-22 local archive check (round 52): built the five Release libraries
with mcpp, copied the [Markdown](../examples/sdk_consumer/content/markdown.cpp)
and [notebook](../examples/sdk_consumer/content/notebook.cpp) programs into a
separate mcpp workspace, linked against the archives rather than loose objects,
ran both programs and checked the MSVC and GNU ld maps with
[content_members](../scripts/ci/sdk_consumer_content.py). Both programs extracted
the same six Markdown members: `document`, `document_blocks`, `document_lines`,
`editor`, `editor_cursor` and `table`. List recognition stays in the parser and
the local grapheme walk in the editor; neither consumer extracts block commands,
`line_window` or `workspace_projection`. The model allowlist was not widened.

| Local executable | MSVC /MT bytes | Arch WSL2 GCC bytes |
|---|---:|---:|
| Markdown | 243,712 | 1,589,880 |
| Notebook | 301,568 | 1,657,384 |

These binaries used checkout headers and the normal local Release CRT, not
a clean installation or the Windows /MD SDK matrix above. Evidence:
`build/devtools/r5/c5-headless-52/`, `m4-linux-05/c5-headless-52.log`.
After the table boundary fix, the Windows round 55 repeat retained the same
sizes and member sets.

Round 99 repeated both local archive links after the [borrowed grapheme
walker](markdown.md#长字素的跳转与回访). The standalone Markdown sample now
also checks a decomposed accent, CRLF and an indicator pair. Each of the four
maps still contains the six Markdown members above. The only extracted UI
member is now `text_grapheme`, down from three on Windows and five on Linux.
The map check rejects any other UI object for these two headless samples;
chart painting is checked separately.

| Local executable | MSVC /MT bytes | Arch WSL2 GCC bytes |
|---|---:|---:|
| Markdown | 247,808 | 1,553,176 |
| Notebook | 304,640 | 1,620,744 |

The Windows files grew despite fewer UI members. The changes since round 52
also include edits to the parser and the sample, so these are inventory
snapshots, not an isolated size saving. See `build/devtools/r5/c5-headless-99/report.json`
and `build/devtools/r5/m4-linux-05/c5-headless-99.json`. Neither is a release SDK.

Round 144 repeated both links after the table transactions and [prefix
edits](markdown.md#短前缀编辑与冷启动). The member sets still match round 99
exactly: eight for Markdown and twenty for Notebook. MSVC /MT executables
were 249,856 and 307,200 bytes; GCC on Arch WSL2 produced 1,558,280 and
1,625,840 bytes. See `c5-headless-144/report.json` and
`m4-linux-05/c5-headless-144.json` in the same evidence directory.

Round 157 checked the default path after [optional chart packing](charts.md#全景曲线的分条上传).
The headless Markdown and Notebook consumers still extract eight and
twenty members respectively. The [content checker](../scripts/ci/sdk_consumer_content.py)
rejects the atlas object in consumers that do not opt in. MSVC /MT sizes
remained 249,856 and 307,200 bytes; Arch WSL2 GCC sizes were 1,558,144 and
1,625,712 bytes. See `c5-headless-157/report.json` and
`m4-linux-05/c3-headless-157.json`. These are local links, not release archives.

Round 185 repeated both headless runs after [indexed block parsing and
cursor changes](markdown.md#含编辑的长行跳转). The extracted members exactly
matched round 157 on both platforms. Markdown and Notebook measured
249,344 and 307,200 bytes with MSVC /MT, 1,553,800 and 1,621,368 bytes
with GCC on Arch WSL2. See `c5-headless-185/report.json` and
`m4-linux-05/c5-headless-185.json`.

Round 195 moved [sparse line indexing](markdown.md#跳转后首次移动与退格)
out of the editor units. The only additional member was
`cgpui_markdown:line_index` (9 and 21 total). Round 202 repeated both
links after adding the fence command; neither extracted `editor_fence`.
Both rounds measured 249,344 and 307,200 bytes on Windows, 1,558,024
and 1,625,584 on Arch WSL2. See `c5-headless-195/report.json` and
`m4-linux-05/c5-headless-195.json` and the corresponding round 202 files.

Round 248 repeated both local archive links after [link and image
editing](markdown.md#链接与图片编辑). Counts and sizes are unchanged from
round 202 on both systems. The nine and 21 members still exclude
`preview_hit`, `preview_selection` and `workspace_destination`. See
`c5-headless-248/report.json` and `m4-linux-05/c5-headless-248.json`.
The [object checks](../tests/ci/sdk_content_members_fixture_test.py) are
separate from [target order and inventories](../tests/ci/sdk_content_matrix_fixture_test.py).

Rounds 729–730 checked [ATX heading edits](markdown.md#多行标题和段落)
against the same two unmodified headless consumers. In 729 the reusable
line-ending helper shared the line index object. Both Arch WSL2 executables
grew by 168 bytes and both contained the unused function (`nm -CS`), even
though the counts stayed at nine and 21. In 730 the [helper](../src/markdown/editor_line_ending.cpp)
has its own object. Both ELF files match the SHA-256 of round 248 again
(1,558,024 and 1,625,584 bytes). The Windows PE files match round 248
after normalizing linker timestamps (249,344 and 307,200 bytes).
The heading editor, workspace handler, heading parser and line-ending
helper are not selected. See `build/devtools/r5/c5-729/{elf-compare,headless-compare}.log`.
These are local links, not comparisons of whole SDK archives or installers.

Round 733 repeated the two local Windows /MT links with the [inline editing
and decoration changes](studio.md#行内组合格式的链接成本). The input libraries
contain the new objects, but neither consumer selects them. The nine and 21
members, 249,344 and 307,200 bytes, and normalized PE hashes still match
round 730. The [negative fixture](../tests/ci/sdk_content_members_fixture_test.py)
also rejects the new objects in both map formats. See
`build/devtools/r5/c5-733/{archive-members,headless-compare,map-fixture-win}.log`.
No new ELF or packaged SDK result is claimed here.

Round 734 added [multiline formatting](markdown.md#跨行组合格式).
`editor_inline_scope.obj` and `editor_inline_lines.obj` are present in the Windows
Release library but absent from the two local /MT consumer maps. Both executables
ran successfully. Their member lists, sizes and timestamp-normalized PE hashes
match round 733. The fixture rejects either extra member in MSVC and GNU map
syntax; the latter is not a new ELF link. See
`build/devtools/r5/c5-734/{archive-members,headless-build,headless-compare,map-fixture-win}.log`.

Round 735 added [rich font measurement](renderer-planning.md#rich-text-fonts).
The Windows archives contain `workspace_geometry` and `text_rich_measurement`
in Markdown and renderer respectively. Neither appears in the two headless
links. Their members (9 / 21), EXE sizes (249,344 / 307,200 B) and normalized
PE hashes match round 734. Both map formats reject the extra objects in
fixtures. This is not a fresh Linux link or a release package. Evidence:
`build/devtools/r5/c5-735/in-place/{archive-members,headless-build,headless-verified,map-fixture-win}.log`.

Round 736 added [rectangular cell formatting](markdown.md#矩形多格格式化).
The Windows Release archive includes `editor_table_format.obj` and
`editor_table_patch.obj`, but neither appears in the two headless links.
Both executables ran, matching round 735's members (9 / 21), file sizes
(249,344 / 307,200 B) and timestamp-normalized hashes. Both MSVC and GNU
map fixtures reject the extra objects. This does not test an installed SDK.
See `build/devtools/r5/c5-736/{archive-members,headless-build,headless-compare,map-fixture-win}.log`.

Round 737 added [visible-grapheme editing](markdown.md#预览按可见字素编辑).
The Windows Release archive contains `editor_visible`, `editor_visible_text`,
`editor_visible_erase` and `editor_visible_scope`. Both headless consumers ran
without pulling in these objects. Their archive member sets (9 / 21), EXE
sizes (249,344 / 307,200 B) and normalized PE hashes match round 736.
The MSVC and GNU map fixtures also reject these objects; this is not a live
ELF link or a release SDK. See `build/devtools/r5/c5-737/b4/`.

Round 738 added [formatted line breaks](markdown.md#富文本换行). Both
`editor_visible_break.obj` and `editor_visible_fragment.obj` occur in the
Windows Release archive, but neither appears in either headless link map.
The two programs ran with the same members (9 / 21), sizes (249,344 /
307,200 B) and timestamp-normalized PE hashes as round 737. Both GNU and
MSVC map fixtures reject the new objects. These are workspace links, not
an installed SDK. See `build/devtools/r5/c5-738/b4/`.

The round 738 Arch WSL2 Release links also ran (exit 0). Both new objects
were present in the archive and absent from the GNU maps. The Markdown and
notebook consumers retained 9 / 21 members and 1,558,024 / 1,625,584 B.
Executable and map hashes matched the round 730 fix recorded in
`c5-729/final-links-linux.json`, not the larger initial links. See
`build/devtools/r5/c5-738/elf1/report.json`.

Round 739 added [formatted breaks across lines](markdown.md#跨行富文本换行).
The Windows archive contains `editor_visible_lines.obj` exactly once.
Neither headless link pulls it in. Both programs ran with unchanged members,
sizes and timestamp-normalized PE hashes compared with round 738. The GNU
and MSVC fixture maps reject this object, too. See `build/devtools/r5/c5-739/b4/`.

In the round 739 Arch WSL2 Release build, only the Markdown archive
changed among the five input libraries. The two ELF programs executed
successfully. Their sizes, member lists, executable hashes and GNU map
hashes match round 738. The new object and both round 738 objects occur
once each in the archive and not in the maps. See
`build/devtools/r5/c5-739/elf2/report.json`. This measures workspace
consumers, not the size of the installed SDK.

Round 741 added [formatted replacement and deletion across lines](markdown.md#跨行富文本输入与删除).
The Windows Release archive contains one `editor_visible_merge.obj`.
Neither the Markdown nor the notebook headless program pulled it in.
Both ran successfully with the same 9 / 21 members, 249,344 / 307,200 B
and timestamp-normalized PE hashes as round 739. Both GNU and MSVC map
fixtures reject the new object. See `build/devtools/r5/c5-741/b4/` for
the workspace links, distinct from an installed SDK.

Round 742 changed the shared editor grapheme walk to keep Arabic marks with
their base. Only the UI library changed among the five Windows input archives.
The two programs still use 9 / 21 members and 249,344 / 307,200 B, respectively.
Both retain `text_grapheme.obj`, neither retains the rich shaping objects,
and both timestamp-normalized PE hashes **changed**. See the
[window comparison](studio.md#阿拉伯文连写的链接成本) and
`build/devtools/r5/c5-742/b4-final/headless/report.json`.

### Grapheme walk and PE alignment

Round 745 re-linked and ran the same two Windows x64 Release consumers after
adding [cursive marks and hard breaks](markdown.md#四种连写文字与硬换行).
Neither needed `text_model_lines.obj` or a renderer: the UI contribution
is still just `text_grapheme.obj`. The first implementation handled a
leading joiner separately and added 512 B to each executable. The final
[walk](../src/ui/text_grapheme.cpp) processes the first and subsequent
scalars in one loop and checks for an initial hard break after decoding.

| Consumer | Archive members | Round 742 | First implementation | Final |
| --- | ---: | ---: | ---: | ---: |
| Markdown | 9 | 249,344 B | 249,856 B | 249,344 B |
| Notebook | 21 | 307,200 B | 307,712 B | 306,688 B |

Both final `.text` virtual sizes are **176 B larger** than round 742,
down from +336 B. Both fit the original file-aligned code sections.
The notebook's 512 B saving comes from `.pdata`, not smaller machine code:
its virtual size fell from 12,816 to 12,792 B and its raw size from
13,312 to 12,800 B. Imports and member lists stayed the same; both
normalized hashes changed. See `build/devtools/r5/c5-745/sections-b4-scalar.json`
and `b4-scalar/headless/report.json` in that directory. These are
workspace links, not installed SDK packages or desktop sizing results.

### Bidi and headless links

Round 746 added [visual bidi layout](renderer-planning.md#implicit-bidirectional-layout)
to the renderer and Hebrew marks to the editor. The two headless consumers
still use only `text_grapheme.obj` from UI. Neither links the renderer or
its Unicode table. A first version with explicit predicates added **48 B**
to each virtual `.text` section. Both programs crossed the next file
alignment boundary. A [60-byte table of inclusive ranges](../src/core/text_mark_ranges_internal.hpp)
for U+0600–U+08FF replaced the earlier chain of comparisons. The final
code section is 128 B smaller than the first version, 80 B smaller than
round 745. The total `.rdata` section sizes stayed unchanged.

| Windows x64 Release | Round 745 | First version | With ranges | Final virtual `.text` |
| --- | ---: | ---: | ---: | ---: |
| Markdown | 249,344 B | 249,856 B | 249,344 B | 157,612 B |
| Notebook | 306,688 B | 307,200 B | 306,688 B | 206,220 B |

Both ran successfully. The 9 and 21 archive members and direct imports
were unchanged. Evidence: `build/devtools/r5/c5-746/sections-b4-intervals.json`,
`b4-visual/headless/report.json` and `b4-intervals/headless/report.json`.
This is a file-size result, not a runtime speedup or a desktop cost estimate.

Round 748 added [direction control stops](renderer-planning.md#directional-controls-and-isolates).
Looking ahead across a joiner to decode the next character separately
added 176 B of virtual `.text` per consumer and cost 512 B per file. The
[single-pass walk](../src/ui/text_grapheme.cpp) carries one pending join
instead. The next iteration decides whether a control or hard break must
stay independent. This recovered 144 B of code per executable, but that
intermediate build still attached a skin tone to a preceding directional
control. The [Markdown cursor](../src/markdown/editor_cursor.cpp) now
keeps the control independently editable. Matching the UTF-8 modifier
prefix directly avoided a second 512 B step in the notebook's `.pdata`.

| Windows x64 Release, file bytes | Markdown | Notebook |
| --- | ---: | ---: |
| Round 746 | 249,344 | 306,688 |
| Lookahead | 249,856 | 307,200 |
| Single pass, before cursor fix | 249,344 | 306,688 |
| Independent stop before skin tone | 249,856 | 307,712 |
| UTF-8 prefix check | 249,856 | 307,200 |
| Final, shared CRLF check | 249,856 | 307,200 |

Versus round 746, final virtual `.text` sizes are 157,964 / 206,444 B
(+352 / +224 B), `.rdata` changed by 0 / +8 B, and `.pdata` by −12 B
each. Only `.text` grew on disk: **+512 B each**. Both consumers ran,
retained the same 9 / 21 archive members and direct imports, and changed
normalized hashes. Of five input libraries, only UI and Markdown changed.
Neither consumer links the renderer's level resolver or bracket table.
See `build/devtools/r5/c5-748/sections-break.json` and
`b4-{current,walk,modifier,prefix,break}/headless/report.json` there.

Round 752 compared the same two Windows consumers with round 748's
`b4-break`. UI, Markdown and Charts archives changed, but both programs
ran and the normalized PE hashes, direct imports, sizes (249,856 and
307,200 B) and retained member lists (9 and 21) matched. Both kept
`text_grapheme.obj` without the renderer's visual navigation. This is a
source-workspace link check, not a packaged SDK or a test of later UI
changes. See `build/devtools/r5/c5-752/b4/headless/report.json` and the
[desktop comparison](studio.md#双向视觉布局的链接成本).

Round 864 compared the [same Windows Release inputs as the desktop
programs](studio.md#补充区连写与图表标签的链接成本), rounds 850 and 862.
For each version, a separate five-library mcpp configuration supplied
the archive order. We replayed the archive actions on the verified
`/MT /O2` desktop objects after matching their compile commands, then
checked every archive member (784 and 785 objects across the five
libraries). This is not a fresh SDK build or an installed-package test.
Both consumers were built and run against each set:

| Consumer | 850 EXE (B) | 862 EXE (B) | Single-EXE ZIP delta (B) | Loaded members |
|---|---:|---:|---:|---:|
| Markdown | 249,856 | 250,368 | +286 | 9 → 9 |
| Notebook | 307,200 | 307,712 | +323 | 21 → 21 |

Both normalized PE hashes changed. Each `.text` grew by 528 virtual
bytes and 512 file bytes; no other section grew on disk. Direct imports
remained limited to `kernel32.dll`. Both retain `text_grapheme`, neither
loads the DirectWrite renderer. The notebook uses raster chart output,
not the new chart label painter. The [member check](../scripts/ci/sdk_consumer_content.py)
rejects `cgpui_charts:label` in notebook maps even without `paint` or
`tick_label`; the chart painting sample may load it.

### Workspace component measurements

2026-12-21, x86_64 Release; Windows MSVC 19.44.35230 /MD and WSL2 Arch GCC
16.2.1 host-coupled. CTest passed 1/1, 4/4, 6/6 and 9/9 per platform. Windows
DX12 and Vulkan, WSLg X11 and Wayland (software Vulkan) also passed the SVG
and first-frame check on the base and combined prefixes. This is not a clean
release, physical input test or native macOS run.

| Subset | Windows extracted / ZIP stored (B) | Linux extracted / tar.gz (B) |
|---|---:|---:|
| Base | 147,089,455 / 147,167,575 | 21,031,677 / 5,005,926 |
| Tools | 151,990,591 / 152,069,503 | 21,449,003 / 5,106,335 |
| Widgets | 155,469,564 / 155,549,342 | 21,952,922 / 5,257,605 |
| Tools + widgets | 160,370,701 / 160,451,271 | 22,370,249 / 5,357,717 |

The SDK subset grows; the same default executables do not. Across all
prefixes GUI / observation stayed at 1,947,136 / 558,080 B on Windows and
5,314,296 / 3,794,504 B on Linux, with unchanged link lists and direct
imports. Linux outputs were byte-identical. Windows relocated builds
differed in anonymous namespace type names and PE hash fields; with
identical source paths, hashes matched for every repeated executable.
These numbers omit SDK manifests, demos and deployment prerequisites.

| Headless consumer | Windows B | Linux B |
|---|---:|---:|
| Viewport | 26,112 | 22,576 |
| DataGrid | 61,440 | 71,688 |
| Dock | 204,800 | 329,248 |
| Dates | 47,616 | 69,984 |
| Workspace | 259,072 | 422,104 |

Same-program comparison: moving locale lookup out of the editor status
translation unit removed the `labels → field → UI` reference from calendar
layout. Only the Dates library changed in the installed inputs. Previously
Dates / workspace were 179,200 / 380,416 B on Windows and 3,517,096 /
3,680,256 B on Linux. The final layout-only Dates link maps show just
`civil`, `format`, `layout`, `picker` and `selection` from CGPUI. This is
not the size of an interactive picker with editing and painting enabled.

### Comparing SDK matrices

```sh
python scripts/ci/sdk_consumer_compare.py BEFORE/matrix.json AFTER/matrix.json
```

Use the same build directory, compiler, runtime, mcpp, system libraries,
source-path mode and installed sample. Run the matrix again after rebuilding
the library under test. The [comparator](../scripts/ci/sdk_consumer_compare.py)
requires all eight variants for schema 2 and the full CTest and link sets,
checks installed sample files and component dependencies, verifies PE / ELF
section totals, and lists changed files, import changes, file-backed section
deltas and subset sizes. Exit 2 means incompatible or incomplete inputs.
Exit 1 requests review for a new direct import or executable growth greater
than `max(64 KiB, 2% of baseline)`; exit 0 means neither trigger fired.
This does not approve a release baseline or check cold-start performance.
Review changed headers and libraries before attributing any savings.
Legacy schema 1 comparisons require both reports to contain the original
four variants. Comparing schema 1 with schema 2 is rejected.

For the layout change above, Windows removed 130,560 B of `.rdata` and
512 B each of `.text` and `.data` from the standalone calendar. Linux
removed 2,582,976 B of `.text`, among other section changes. Neither
gained direct imports. The widgets **archive** changed by only −482 B
on Windows and **+128 B** on Linux; these are not archive size savings
comparable to the savings in the linked programs.

## Optional offscreen components

The experimental **-offscreen** SDK adds static archives for G1 and S2–S6,
not new links on `cgpui::cgpui`. Public headers alone do not supply those
implementations. From a clean commit, select the group at packaging time:

```powershell
scripts/ci/windows-sdk-package.ps1 -Mode Release -WithOffscreen
```

```sh
scripts/ci/linux-sdk-package.sh release --with-offscreen
```

Request just the targets your program uses. For example, graph recording
needs a mesh pass, but not necessarily a filter or compute producer:

```cmake
find_package(cgpui 0.1 CONFIG REQUIRED COMPONENTS render_graph external_vulkan)
target_link_libraries(app PRIVATE cgpui::render_graph cgpui::external_vulkan)
```

| Components | Public API and optional dependencies |
|---|---|
| `scene_pass`, `scene3d`, `scene_gltf` | `ScenePass`, `scene3d::PreparedModel` and `scene3d::load_gltf`. The model imports the pass; the loader imports both. |
| `image_filter`, `mesh_pass`, `compute` | Independent `ImageFilter`, `MeshPass` and `ComputePass` producers. |
| `render_graph` | `RenderGraph` imports `mesh_pass`. Request `image_filter` or `compute` separately when used. |
| `native_pass`, `native_vulkan`, `external_vulkan` | `make_vulkan_native_pass` and `make_vulkan_external_image` each import `native_pass`, not the other adapter. |
| `native_dx12`, `external_dx12` (Windows only) | `make_dx12_native_pass` and `make_dx12_external_image` have the same independent link contract. |

Rebuild external providers and consumers with the same SDK. The by-value
image results now include a fence or timeline point; the Vulkan request
also carries the reserved producer family. Old binaries are not ABI-compatible.
The [producer queue](external-images.md#独立生产队列) uses the existing backend,
not a second adapter package. Only the combined Vulkan sample tests linkage and
rejects an empty surface before opening a device; it is not a GPU test.

The scene and filter archives carry their fixed shader programs. Supply
application mesh, compute and graph programs separately. The SDK does not
ship a shader compiler. The [installed sample](../examples/sdk_consumer/offscreen/CMakeLists.txt)
is a standalone CMake project, not a fourth switch on the root sample.
Set `SDK` to one extracted prefix and use a fresh build directory:

```sh
cmake -S "$SDK/share/cgpui/sdk_consumer/offscreen" -B check-offscreen -Dcgpui_DIR="$SDK/lib/cmake/cgpui" -DCMAKE_BUILD_TYPE=Release
cmake --build check-offscreen --config Release
ctest --test-dir check-offscreen -C Release --output-on-failure
```

### Reproducing the offscreen comparison

The [local comparison](../scripts/ci/sdk_offscreen_matrix.py) is separate
from the eight-variant `matrix.json` above. It needs Python 3.12+, CMake
and CTest, plus x64 MSVC with Ninja or Linux GCC with GNU Make, ld and
readelf. Start in the checkout. Use a new workspace and a new output
directory outside both the workspace and the checkout. Copy the two build
scripts so the wrapper runs from the generated workspace, not the main one.

```powershell
$w = 'build/sdk-offscreen'
$out = Join-Path $env:TEMP 'cgpui-offscreen-report'
python -B scripts/ci/sdk-package.py workspace --repo-root . --output $w --cxx-runtime toolchain-coupled
New-Item -ItemType Directory -Path "$w/scripts/dev" | Out-Null
Copy-Item scripts/dev/build.ps1,scripts/dev/mcpp-env.ps1 -Destination "$w/scripts/dev"
& "$w/scripts/dev/build.ps1" --release -j 2
if ($LASTEXITCODE -ne 0) { throw 'SDK workspace build failed' }
python -B scripts/ci/sdk_offscreen_matrix.py $w $out --jobs 2
```

```sh
set -e
w=build/sdk-offscreen
python3 -B scripts/ci/sdk-package.py workspace --repo-root . --output "$w" --cxx-runtime host-coupled
mkdir -p "$w/scripts/dev"
cp scripts/dev/build.sh scripts/dev/mcpp-env.sh "$w/scripts/dev/"
bash "$w/scripts/dev/build.sh" --release -j 2
python3 -B scripts/ci/sdk_offscreen_matrix.py "$w" /tmp/cgpui-offscreen-report --jobs 2
```

Build every member as above, or explicitly select every required archive
and `example_workbench` in **one** invocation. Selecting only an executable
can link dependency objects without producing the static archives. The
[artifact check](../scripts/ci/sdk_package_artifacts.py) requires the
current successful result, not just files left on disk. Do not switch
builds before measurement. The driver archives and extracts both subsets,
checks installed files and CMake link inputs, and records the loaded
optional archive members from link maps in `offscreen.json`.

### Local offscreen measurements

Release x86_64, offscreen minus base. Each prefix also passed the root
sample's single observation CTest. The GUI was linked, not launched.
Within each platform both default programs matched across prefixes in
byte count, SHA-256, archive order and direct imports, using the same
sample source paths.

| Local run | Components | Additional CTests | Archive delta (B) | Extracted delta (B) |
|---|---:|---:|---:|---:|
| 704 Windows MSVC 19.44.35230 /MD | 12 | 15/15 | ZIP +5,991,500 | +5,989,376 |
| 703 Arch WSL2 GCC 16.2.1 host-coupled | 10 | 12/12 | tar.gz +177,601 | +681,764 |

The Arch system CTest 4.5.1 failed to start with Expat 2.8.3
(`XML_GetCurrentColumnNumber64` unresolved). The successful run used the
existing isolated CMake/CTest 4.1.2 pair. The [headless cases](../examples/sdk_consumer/offscreen/main.cpp)
exercise construction, validation and ownership. The combined cases link
the graph with both producer libraries and pair the two adapters per
backend. They do not submit GPU work. These are local SDK subset deltas,
not application growth, clean release archives, hardware tests or Metal
validation.

The linked graph-only example was 34,816 B on Windows and 102,352 B on
WSL2. The graph + filter + compute example was 57,856 B and 126,704 B
respectively. These are whole, different programs, not isolated costs of
adding a pass to an application. The two unchanged controls were the GUI
(2,102,784 / 5,526,360 B) and observation (562,176 / 3,819,608 B).

After adding external fence/timeline points, the standalone tests passed
15/15 on Windows and 12/12 on Arch WSL2 again. The new offscreen deltas
were +5,992,080 B ZIP / +5,989,956 B extracted on Windows and +176,754 B
tar.gz / +682,344 B extracted on WSL2. The two default consumers were
byte-identical between prefixes **of each build**, not between revisions.
The [map check](../scripts/ci/sdk_offscreen_matrix.py) now distinguishes
constructing a provider from linking an actual Vulkan renderer: the former
loads no native backend archive members. Calling the renderer factory,
even with an invalid descriptor, grew the Windows factory probe from
17,408 to 577,536 B in a trial. Moving this linkage check to the combined
interop case retained the 17,408 B factory probe (25,104 B on WSL2).
The combined case must load `vulkan_producer` from the backend archive.
This is a difference in the code exercised by the probes, not a reduction
in the size of an application that needs a renderer.

### Windows ZIP download trial

The release archiver stores Windows ZIP entries without compression by
default. For an independent check of a different **download** representation,
point the [local trial](../scripts/ci/sdk_zip_trial.py) at the Windows
comparison directory above, not a checkout or a published SDK:

```powershell
python -B scripts/ci/sdk_zip_trial.py $out "$out-deflate"
```

The second path must be new. The trial verifies the original stored ZIP
against `offscreen.json`, rewrites the same ordered files with DEFLATE
level 9 and decodes every entry before writing `base.zip`,
`offscreen.zip` and `trial.json`. Paths, timestamps, permissions, CRCs and
content hashes must match. No program, static library or symbol is removed.

| Windows local subset | Stored ZIP (B) | DEFLATE-9 (B) | Extracted (B) |
|---|---:|---:|---:|
| Base | 153,108,544 | 25,960,255 | 153,025,594 |
| Offscreen | 159,100,044 | 26,922,749 | 159,014,970 |
| Optional delta | 5,991,500 | 962,494 | 5,989,376 |

Runs 720 and 721 used Python 3.12.11 and zlib 1.3.1 on the **same** run
704 inputs. Both archives reproduced their SHA-256 on the second pass.
Run 722 extracted them with PowerShell `Expand-Archive`, checked the full
installed inventory and rebuilt the CMake samples from the new prefixes:
1 + 1 observation tests and 15 offscreen tests passed. The 83.08% smaller
offscreen ZIP is not a reduction in executable or installed size. This
trial does not change release defaults, test independent clean builds or
promise identical compressed bytes across zlib versions.

### Optional Windows SDK compression

The SDK wrapper now passes `--zip-method` to the [archiver](../scripts/ci/create-release-artifact.py)
only at the packaging step. The normal Phase J application archives remain
stored. Linux and macOS keep their tar.gz format and reject explicit ZIP
options before writing a content manifest. [Streaming ZIP output](../scripts/ci/release_zip.py)
uses 1 MiB chunks instead of reading a whole library into a Python byte
string. Compression changes neither the install list nor the files it names.
The compressed command's JSON output records the Python and build/runtime
zlib versions outside the package. Pin those versions for reproduction.

For a paired measurement, use a trusted local Windows `sdk_offscreen_matrix.py`
directory, including both `Local SDK` installs, both original `local.zip` files
and `offscreen.json`. The destination must be new and outside that directory:

```powershell
python -B scripts/ci/sdk_zip_benchmark.py $out "$out-benchmark" --pairs 4
```

The [benchmark](../scripts/ci/sdk_zip_benchmark.py) validates the installs
and original ZIPs first. It alternates stored-first and compressed-first,
rechecks the stored archive against its original digest, requires identical
repeat digests for both methods, and checks the complete metadata and file
inventory. `benchmark.json` separates writer time from warm Python extraction
to new directories. It excludes inventory checks, hashing and cleanup.
Neither this command nor the older download trial builds or publishes an SDK.

Run 756 re-archived run 704's **installed** trees on Windows with Python
3.12.11 and zlib 1.3.1. Each method reproduced its historical SHA-256 for
both packages (stored: 704; compressed: 720/721) on all four pairs. The
following are wall-clock medians in milliseconds, stored → DEFLATE-9:

| Local SDK | Write ZIP | Extract with Python | Extract with bsdtar | Extract with Expand-Archive |
|---|---:|---:|---:|---:|
| Base, 472 files | 406 → 16,930 | 232 → 458 | compatibility only | compatibility only |
| Offscreen, 486 files | 411 → 17,490 | 241 → 485 | 238 → 298 | 1,046 → 1,147 |

Windows bsdtar 3.8.9 and PowerShell 7.7.0 each extracted both archives
once for base and in four alternating pairs for offscreen. All 20
extractions matched every file's path, size and SHA-256. Their times include
process startup; Python runs in process. Inputs were warm and the host was
shared. In a separate offscreen write, `tracemalloc` observed 3,146,311 B
stored and 3,010,967 B compressed at peak, versus a 93,689,226 B largest
input file. These are Python allocations, not process working set or
native compressor memory.

For offscreen, compression saved 132,177,295 download bytes but added
about 17 seconds of packaging work and took longer to unpack. Use it when
download size matters, not for every local build. Neither the installed
bytes nor the linked application shrank. The wrapper tests exercise argument
selection, output isolation, manifests and SHA-256 sidecars, **not** the
clean Git worktree or independent rebuild. Keep the preset opt-in pending
clean distribution and consumer checks.

## C++ runtime (Windows)

Both Windows packages, the debug one included, are built with the release
DLL CRT (`/MD`, `msvc_runtime` in `manifest.json`). mcpp's CRT model has no
debug axis: `/MTd` and `/MDd` are refused and the standard library module
and the link use the release CRT (mcpp docs, *20 — Toolchains*, "A
free-form CRT word is always a second statement"). A consumer must build
every configuration, Debug too, with the same CRT:

- CMake: `CMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL`. `cgpuiConfig.cmake`
  sets it when the consumer has not and stops with an error on any other
  value (CMake's Debug default is `MultiThreadedDebugDLL`).
- xmake: `set_runtimes("MD")` (the sample reads `msvc_runtime` from the
  manifest).

What a consumer's Debug build loses against a `/MDd` one: the
`_ITERATOR_DEBUG_LEVEL=2` checked iterators of the MSVC STL (it is 0
here), the debug heap (`_malloc_dbg`, guard bytes, fill patterns) and the
`_CrtSetDbgFlag` / `_CrtDumpMemoryLeaks` leak report. CGPUI covers those
classes of bugs by running its test suite under AddressSanitizer
([Getting Started](getting-started.md#7-addresssanitizer)); a consumer
can do the same with `/fsanitize=address`, which works with `/MD`.

## Debug information (Windows)

mcpp compiles `debug = true` with `/Z7` (it refuses `/Zi`), so the debug
package's `.lib` files carry their debug information in each object and
the package ships no `.pdb` files (the xmake package had 7, one per
library). For a static library this is complete: the consumer's linker
copies the information into the consumer's PDB. Checked on the debug
package of `0006db52`: the CMake sample built in Debug links
`sdk_consumer.pdb` (82 MB) whose module list (`llvm-pdbutil dump
--modules`) holds 374 objects of the 7 `cgpui_*.lib`, with line tables for
`src/**/*.cpp` (`dump --l`), functions (`S_GPROC32`
`cgpui::vulkan_image_texture_format`, ...), locals (`S_REGREL32`) and
27,613 `cgpui::` type records. Source paths point at the packaging
worktree (`build/release/ide-workbench/worktree-debug/`); map them to a
checkout in the debugger (Visual Studio: *Debug Source Files*).

## Consuming with xmake

Consumers may use xmake; CGPUI itself builds with mcpp.

`share/cgpui/sdk_consumer/xmake.lua` reads `manifest.json`, so it follows
the package without edits:

```lua
target("app")
    set_kind("binary")
    set_languages("c++23")
    add_files("main.cpp")
    on_load(function (target)
        import("core.base.json")
        local sdk = os.getenv("CGPUI_SDK")
        local manifest = json.loadfile(path.join(sdk, "manifest.json"))
        target:add("includedirs", path.join(sdk, "include"))
        target:add("linkdirs", path.join(sdk, "lib"))
        for _, name in ipairs(manifest.link_names) do
            target:add("links", name)
        end
        local needs_vulkan_sdk = false
        for _, name in ipairs(manifest.system_libraries) do
            target:add("syslinks", name)
            if name == "vulkan-1" then needs_vulkan_sdk = true end
        end
        if manifest.platform == "windows" then
            target:set("runtimes", manifest.msvc_runtime)
            if needs_vulkan_sdk then
                local vulkan_sdk = os.getenv("VULKAN_SDK")
                assert(vulkan_sdk, "legacy SDK links vulkan-1; set VULKAN_SDK")
                target:add("linkdirs", path.join(vulkan_sdk, "Lib"))
            end
        end
    end)
```

The package `README.md` also has a static snippet with the libraries
spelled out. The Vulkan SDK link directory is added only for a legacy manifest
that explicitly requires `vulkan-1`, not merely because the platform is Windows.

## Replaces

`build/native-text/windows/package` (Phase C7 era) was built from a tree
with uncommitted native-text changes
(`source_has_uncommitted_native_text_changes: true`), had no bundled
lunasvg / plutovg, no private headers and no CMake config. Use the
packages above instead.

## Limits

- Builds are parallel: a cold Windows package takes about 2 minutes.
- The Windows debug package is 1.4-5x larger than the xmake one: its
  debug information is in the libraries (`/Z7`), see
  [Debug information](#debug-information-windows).
- Linux packages link the system libraries of the build machine. The
  [version query](../scripts/ci/sdk_linux_packages.py) uses `pacman -Q` on
  Arch. When pacman is absent it uses `dpkg-query` for amd64 development
  packages on Debian/Ubuntu. A missing package reads `not installed`; no
  supported package manager is a packaging error. This inventory does not
  prove runtime compatibility or native release testing on another distro.
- The consumer sample is verified on Windows 11 (NVIDIA) and WSLg (Mesa
  dzn, a non-conformant Vulkan driver); a native Wayland compositor is not
  tested.
- No signing; integrity is the per-file and archive SHA-256.
- Nothing is downloaded: lunasvg and plutovg are vendored, the toolchain
  and system libraries are the build machine's.
