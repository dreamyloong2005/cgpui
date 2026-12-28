# Using the macOS Phase J SDK

The SDK supports only Apple Silicon (arm64). There is no Intel or Universal build.
Extract the entire archive, including the top-level package directory. Current packages
use manifest schema 4 (commit, toolchain and dependency provenance, as on
Windows and Linux) and self-contained public headers under `include/`;
they neither require nor ship private `src/ui/` headers. Packaging rejects a
stale `src/` directory from an older SDK, so use a fresh output directory.
Rebuild consumers and libraries together after the opaque runtime-state ABI change.
Use a C++23-capable Xcode toolchain, libc++, and the architecture named in
`manifest.json`. The SDK is built with a macOS 26.0 deployment target.
When redistributing the renderer, include `metadata/licenses/Unicode-3.0.txt`
with the software or its documentation for the embedded Unicode bidi data.
**Native verification is pending for the current SDK and its optional variants.**
The 2026-11-25 run on macOS 27.2.1 (arm64) covered the default release at
`8ffac12d`, not the R2 components. See `docs/macos-validation.md` in the checkout.

## Choose a variant

The default archive is `cgpui-macos-arm64-release.tar.gz`. Its CMake sample
registers the `observation` test. Each optional group adds the listed components
and tests. Enable a sample option only if the archive includes its group;
the options default to OFF. Check `components` in `manifest.json` if unsure.

| Package flag | Suffix | CMake sample option | Individual component tests | Combined test |
|---|---|---|---|---|
| `--with-tools` | `-tools` | `-DCGPUI_SDK_TEST_TOOLS=ON` | `devtools`, `ui_testing` | `tools` |
| `--with-widgets` | `-widgets` | `-DCGPUI_SDK_TEST_WIDGETS=ON` | `dock`, `dates`, `viewport`, `data_grid` | `workspace` |
| `--with-content` | `-content` | `-DCGPUI_SDK_TEST_CONTENT=ON` | `charts`, `markdown`, `raster` | `notebook` |

For example, content alone gives five headless CTest cases. The full
`-tools-widgets-content` variant gives **13** (1 + 3 + 5 + 4). The graphical
`sdk_consumer` smoke run is separate. Applications request components by
name, not by sample option. For example, `find_package(cgpui 0.1 CONFIG REQUIRED COMPONENTS data_grid)`
imports `cgpui::data_grid` with its viewport prerequisite. Similarly,
`cgpui::charts` brings in `cgpui::raster`; `cgpui::markdown` needs neither.

## Build the included consumer

Use a fresh directory outside the checkout. For an optional variant, append
its suffix to the extracted directory name below and pass the matching
options from the table to the configure command.

```sh
sdk="$PWD/cgpui-macos-arm64-release"  # extracted package
cmake -S "$sdk/share/cgpui/sdk_consumer" -B consumer-build -G "Unix Makefiles" \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_DEPLOYMENT_TARGET=26.0 \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -Dcgpui_DIR="$sdk/lib/cmake/cgpui"
cmake --build consumer-build
ctest --test-dir consumer-build --no-tests=error --output-on-failure
CGPUI_EXIT_AFTER_FIRST_FRAME=1 ./consumer-build/sdk_consumer
```

The smoke run requires a graphical session with Metal. It checks an SVG pixel
before opening a Cocoa window and prints `sdk_consumer: first frame presented`
from the frame callback. Your own CMake project can use
`find_package(cgpui 0.1 REQUIRED CONFIG)` and link `cgpui::cgpui`. The
imported target supplies the headers, static archives (including LunaSVG and
plutovg) and Apple frameworks. For other build systems the link order and
framework names are in `manifest.json`; `release-manifest.json` lists file
sizes, modes and SHA-256 digests.

For the base smoke run only, copy `share/cgpui/sdk_consumer` into a working directory, change
into it, export `CGPUI_SDK` pointing at the extracted package, and run
`xmake f -m release --target_minver=26.0 && xmake`. Run the smoke with
`CGPUI_EXIT_AFTER_FIRST_FRAME=1 xmake run sdk_consumer`.

## Build and verify a release from source

Use a clean committed checkout, a native arm64 shell, mcpp, Python 3.12+,
CMake/CTest and a graphical Metal session. From the repository root:

```sh
export MACOSX_DEPLOYMENT_TARGET=26.0
bash scripts/ci/macos-phase-j-release.sh arm64
bash scripts/ci/macos-phase-j-release.sh arm64 --with-tools --with-widgets --with-content
```

Pass any subset of the flags once each, in any order. Suffixes always follow
the table order. For suffix `<s>` (empty for the default), the output is:

```text
build/phase-j-release/macos-arm64<s>/
  package/
  artifacts/cgpui-macos-arm64-release<s>.tar.gz
  artifacts/cgpui-macos-arm64-release<s>.tar.gz.sha256
  artifacts/release-manifest.json
```

An optional output directory goes immediately after `arm64`, before any
flags. It must be a subdirectory of `build/` without symlinks. The script
appends the suffix to that path and **replaces the resulting directory**.
It verifies the archive and builds the consumer from a fresh extraction
outside the checkout. In the manual Phase J desktop workflow, enable
`verify_optional_sdk` to check the full variant alongside the default.
The option is off by default; only the default SDK artifacts are uploaded.
