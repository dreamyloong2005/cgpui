# Examples

## Canonical Targets

`scripts/ci/example-targets.txt` is the build/run inventory for the 21 public
C++ example targets (`[targets.<name>]` in `examples/api_parity/mcpp.toml`).
Build and run one with:

```bash
mcpp run -p examples/api_parity api_parity_hello_world
```

All examples use public headers. Architecture guards reject private `src/`,
runtime-internal, renderer-internal, and platform-internal includes.

## Official GPUI Mapping

`docs/gpui-official-example-matrix.json` maps every example in the pinned GPUI
revision to one or more canonical CGPUI targets. It records Windows, Wayland,
X11, and macOS compile/smoke status plus focused pixel and input evidence.

Some mappings are intentional C++ adaptations:

- `move_entity_between_windows`: runtime-owned entities and explicit shared
  state handles.
- `pattern`: the public SVG source/raster pipeline.
- `grid_layout`: the widget catalog uses a [native Grid](grid-layout.md)
  with a full-width header and footer, sidebars and a spanning center.
- `mouse_pressure`: pointer movement, buttons, capture, and drag; no native
  pressure claim.

## Desktop Demo

`hello_window` is the native application smoke target. Environment-driven
first-frame, resize, close, and complete interaction modes are documented in
[Getting Started](getting-started.md).

The optional [Frame Inspector](frame-inspector.md) opens two Component Lab
progress windows and a separate snapshot viewer. Run
`mcpp run --release -p examples/inspector lab_inspector` on a desktop.
For [live colors and spacing](live-reload.md), append
`-- --live <absolute-path-to-progress.live.json>`. File watching is opt-in.
For [temporary parameter editing](frame-inspector.md#i4-临时参数编辑), use
`-- --edit --live <absolute-path-to-progress.live.json>` and press F4 in the inspector.
See [Custom effects](custom-effects.md) to package the Progress shader for
DX12 and Vulkan, run `lab_effect`, or pass `--effect <path-to-package>`
alongside `--live` to preview shader parameters in both windows.
For [live Slang source edits](live-effects.md) on Windows, run
`./scripts/dev/preview_effect.ps1`. Use F5 to refresh the snapshot and F6
to cycle through the selected node's attributed paint commands.

The optional [Dock workspace](dock.md) starts with three panes and six
editable tabs. Run `mcpp run --release -p examples/dock lab_dock`. Drag a
tab to split or merge, or use Ctrl+F to float it and Ctrl+M to return it.
Win32 and X11 have injected cross-window drop coverage. Wayland uses the
move command; the Cocoa adapter still needs native validation.

The grid, ledger, ledger workbench, date, Markdown, PDF and Studio examples
opt in to [lazy text clipboard setup](../include/cgpui/app/text_clipboard.hpp).
Include `cgpui/app/text_clipboard.hpp` and call `cgpui::enable_text_clipboard(options)`
before `app.run(..., options)`. The service is created on first use, shared by
the runtime's windows, and can be overridden in an existing setup callback.
An application can instead supply its own factory. No clipboard is installed
automatically for other apps. The default Wayland factory currently provides
a local fallback, not desktop selection ownership. The separate
[private X11 check](pdf.md#独立剪贴板验证) uses two clients, not the session display.

The optional [DataGrid](data-grid.md) displays a generated million rows by
1,000 columns without allocating a billion cells. Run
`mcpp run --release -p examples/data_grid lab_data_grid`. Use Ctrl+End to
jump to the last cell, click a header to sort, and P to toggle frozen panes.
For an independent file-backed grid, run
`mcpp run --release -p examples/data_grid lab_grid_ledger -- --create-ledger sample.ledger`
once, then omit `--create-ledger` to reopen it. F2 edits a loaded cell,
Enter applies, and Ctrl+Z undoes a batch. Edits are session-only.
The creator refuses to overwrite an existing file.

The [date picker example](dates.md) has an English single-date field and a
Chinese range calendar. Run `mcpp run --release -p examples/dates lab_dates`.
Today is fixed at February 28, 2024. Press Enter, Right, Enter to include
leap day. Tab moves between fields and calendars; Esc cancels a draft.

The [ledger workbench](ledger-workbench.md) combines all three optional
components. Run
`mcpp run --release -p examples/ledger_workbench lab_ledger_workbench -- --create-ledger sample.ledger --layout sample.layout`
once, then omit `--create-ledger`. Select February 28–29 to filter the
4096-row ledger to 16 records. Ctrl+F floats the selected panel and Ctrl+M
merges it back. Ctrl+S saves the layout, not edits or the date filter.

The [Charts examples](charts.md) are separate consumers of the optional charts
package. Run `mcpp run --release -p examples/charts lab_charts` for a million
samples with a spike and a gap. Use L/A/B/S to change marks and Space to append.
Run `mcpp run --release -p examples/charts lab_market` for linked candlesticks,
an overview brush and a five-row table. Space toggles streaming; M toggles OHLC.

The [Markdown editor](markdown.md) shows source and preview side by side.
`mcpp run --release -p examples/markdown lab_markdown` opens a generated
10,000-block document. Append `-- INPUT.md NEW_COPY.md` for a local UTF-8
file. Ctrl+S writes a **new** copy only; it never overwrites an existing file.
F6 changes panes. Ctrl+Enter toggles a task or inserts a table row.
In Preview, Enter continues a list or quote and exits an empty item.
Shift+Enter inserts a plain line break.

The [offline map](maps.md) needs no API key or network. Run
`mcpp run --release -p examples/maps lab_maps` to explore the fictional
archipelago across the antimeridian. Drag to pan, use the wheel to zoom
and Home to reset. A trusted XYZ PNG directory (`--tiles DIR`) or stored ZIP
(`--archive FILE`) requires an explicit `--attribution CREDIT`.

The separate [vector map](maps.md#本地矢量瓦片) reads uncompressed MVT v2.
Create a fresh sample directory with
`python -B scripts/dev/vector_map_fixture.py build/maps/survey`, then run
`mcpp run --release -p examples/maps_vector lab_maps_vector -- build/maps/survey --attribution "Synthetic MVT survey"`.
Try PgUp and Home, or append `--night` to compare the two styles.
Neither viewer makes network requests.

The [PDF reader](pdf.md) uses an external, explicitly selected PDFium
library. Run `mcpp run --release -p examples/pdf lab_pdf -- --create-fixture atlas.pdf`
to create a **new** 300-page sample without loading PDFium. Set
`CGPUI_PDFIUM` to the trusted library's absolute path, then pass the
file instead of `--create-fixture atlas.pdf` to open it.

The optional [media player](media.md) uses Media Foundation and XAudio2 on
Windows. On [Linux](media.md#linux-本地播放) it reads DIB and
[Motion JPEG AVI](media.md#motion-jpeg-avi), uses libsndfile for audio files such as WAV and FLAC, and needs
a PulseAudio-compatible server for files with sound. The [macOS preview](media.md#macos-本地播放)
uses the same AVI readers, AudioToolbox for local PCM16 WAV/AIFF/CAF and Core Audio
for playback. Native Mac verification is pending. Generate the samples
in a new directory with `python -B scripts/dev/media_fixture.py --output sync-fixture`,
then run
`mcpp run --release -p examples/media lab_media -- sync-fixture/sync.avi examples/media/sync.srt`
or pass just `sync-fixture/sync.wav` for audio only. It opens paused. Press Space
to play, M to mute, O to reopen the current audio output, R to change speed
(also changes pitch), C to toggle the optional
subtitles, F to toggle fullscreen, or drag the playhead and release to seek.
Click the fullscreen picture to reveal the controls. For [output selection](media.md#指定音频输出)
put `--outputs` before the file name; in windowed mode use D or click the footer
to cycle through available endpoints and back to the system default. The list
updates even while paused. A missing selected device stays pinned: press O
to retry it, or D to return to the default. Tests that use the default audio
output require explicit opt-in and run muted.

The [3D viewport](scene3d.md) shows a panel intersecting a lit cube. Run
`mcpp run --release -p examples/scene3d lab_scene3d`. Drag to orbit, scroll
to zoom, click to select and press Home to reset. R swaps the draw order;
M opens the view menu for opacity, clipping and viewport resizing.
The separate [static model viewer](scene3d.md#本地静态模型) accepts a
restricted GLB or glTF plus one explicit binary file. To try both formats
offline, run `python -B scripts/dev/scene_fixture.py sailboat` in a directory
where `sailboat` does not exist. Then run
`mcpp run --release -p examples/scene_gltf lab_scene_model -- sailboat/boat.glb`.
Drop `regatta.glb` or drop `regatta.gltf` and `regatta.bin` together to
switch to patterned sails. Then try `nested.glb` or the `nested.gltf` and
`nested.bin` pair. The sails use local coordinates under a transformed
parent, but the boat should look the same and clicking the jib should
still select mesh 3. R retries the last source, Esc cancels loading.
The current model stays visible until a replacement is ready.

The [Studio workbench](studio.md) combines eight panels with Dock. Run
`mcpp run --release -p examples/studio lab_studio` and press Ctrl+3 through
Ctrl+8 to switch layouts without replacing the models. PDF and muted video
(Windows or Linux) use optional local files; the other panels work without
them. For the video pane, set `CGPUI_MEDIA_FILE` to the generated `sync.avi`.
Unlike the standalone player, Studio on Linux does not use libsndfile.

## Example Matrices

- Windows: `scripts/ci/windows-example-smoke.ps1`
- Wayland: `scripts/ci/linux-example-smoke.sh`
- X11: `scripts/ci/linux-x11-example-smoke.sh`
- Isolated Xvfb wrapper: `scripts/ci/linux-x11-xvfb-example-smoke.sh`
- macOS: `scripts/ci/macos-example-smoke.sh`

The scripts build targets serially, run noninteractive public entrypoints, and
execute registered/native smoke modes. The macOS example and native smoke tests run on
arm64 only. See [macOS validation](macos-validation.md) for
historical local/hosted results and revalidation requirements.
