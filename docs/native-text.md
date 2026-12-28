# Native text

CGPUI shapes text with the platform text stack, measures it with real font
metrics, and rasterizes glyphs by glyph id into the DX12, Vulkan or Metal glyph
atlas.
Paragraph layout, wrapping, caret positions, hit testing and selection all
consume the shaped advances. Applications keep calling `PaintList::fill_text`,
`measure_text` and `shape_text`; the public API is unchanged apart from
additive fields.

The owning public leaves are under `include/cgpui/renderer/text`; existing
`include/cgpui/ui/text_*.hpp` includes remain source-compatible facades.
Shaping, layout and rasterization sources/private headers live together in
`src/renderer/text`. Font descriptors are core values; discovery and the font
database belong to platform. Editable text models and UI interaction remain
in `src/ui`, so lower text modules do not depend on UI authoring headers.

| Platform | Shaping | Fallback | Metrics | Rasterization |
| --- | --- | --- | --- | --- |
| Windows | DirectWrite `IDWriteTextAnalyzer` (`AnalyzeScript`, `AnalyzeBidi`, `GetGlyphs`, `GetGlyphPlacements`) | `IDWriteFontFallback::MapCharacters`; CJK prefers "Microsoft YaHei UI" unless the language is `ja`/`ko` | `IDWriteFontFace::GetMetrics` | `CreateGlyphRunAnalysis` on a one-glyph `DWRITE_GLYPH_RUN` |
| Linux | HarfBuzz `hb_shape` on file-backed faces | fontconfig `FcFontSort` + per-character `FcCharSetHasChar` | FreeType face, OS/2 table | FreeType `FT_Load_Glyph` + `FT_Render_Glyph` grayscale |
| macOS | Core Text `CTLineCreateWithAttributedString` or `CTTypesetterCreateLine` with resolved parity; glyphs, positions, advances and UTF-16 indices from `CTRun` | Core Text's own font cascade (CJK -> PingFang SC) | `CTFontGetAscent` and related | `CTFontDrawGlyphs` into an 8-bit gray `CGBitmapContext` |

## Backend selection

`TextShapingOptions::preferred_backend` defaults to `TextShapingBackend::native`,
which resolves to `directwrite` on Windows, `harfbuzz` on Linux and
`core_text` on macOS. `text_shaping_backend_capabilities()` reports
`directwrite_available`, `harfbuzz_available` and `core_text_available`. A platform without a compiled backend returns the
deterministic fallback with `fallback_reason = backend_unavailable`; a backend
that cannot open a face or shape returns `shaping_failed`. Explicit fallback
chains containing `FontSource::test` faces have no native font file and shape
deterministically with `unsupported_font_source`.

`set_default_text_shaping_backend(TextShapingBackend)` selects what `native`
requests use for the process. Tests that assert fixed half-em advances set
`deterministic_fallback` at the start of `main`; nothing else should need it.

## Fonts

`FontDescriptor` carries `family`, `weight` (CSS 1-999, default 400), `style`
(`normal` / `italic`) and `features` (OpenType tags, e.g.
`font_feature("liga", 0)`). An empty family or a generic name resolves through
`resolve_platform_font_family`:

| Request | Windows | Linux |
| --- | --- | --- |
| `""`, `sans-serif`, `system-ui` | Segoe UI | fontconfig `sans-serif` |
| `monospace`, `ui-monospace` | Cascadia Mono when installed, else Consolas | fontconfig `monospace` |
| `serif` | Times New Roman | fontconfig `serif` |

macOS: `""`, `sans-serif` and `system-ui` resolve to `system-ui`, which
Core Text maps to the system UI font (`CTFontCreateUIFontForLanguage`,
San Francisco); `monospace` to Menlo; `serif` to Times New Roman. CSS
weights map to the Core Text weight trait (400 = 0, 700 = 0.4, AppKit's
`NSFontWeight` values), italic to `kCTFontTraitItalic`, and features to
`kCTFontFeatureSettingsAttribute` OpenType tags.

`default_ui_font_descriptor()` and `default_code_font_descriptor()` return
these defaults; the code descriptor disables `liga` and `calt`. Any monospaced
face (DirectWrite `IsMonospacedFont`, fontconfig `FC_SPACING >= FC_MONO`) also
disables `liga` and `calt` unless `features` sets them explicitly, so `->` and
`!=` stay two cells in code.

## Shaping output

`TextShapeRun` for native backends contains:

- `glyphs` in logical order: font-specific `glyph_id`, `advance` and y-down
  `offset` in logical pixels, the UTF-8 byte range of the glyph's cluster
  (all glyphs of one cluster share it), and `font_fallback_face_index`.
- `font_fallback_faces`: the resolved faces, primary first, each with family,
  weight, style, file `path`, collection `face_index`, `synthetic_bold`,
  `synthetic_oblique` and `monospaced`.
- `font_runs`: contiguous runs per face, each with its `TextFontMetrics`.
- `font_metrics` of the primary face: ascent, descent, line gap, cap height,
  x-height, underline position (below the baseline) and thickness.
- `script_runs`, `missing_glyphs` (glyph id 0 for a visible character) and
  `color_glyphs` (emoji code points).

The shared `NativeShapeBuilder` (`src/renderer/text/text_shaping_native.cpp`) turns the
backend's per-face glyphs into this form for both platforms. Tabs advance to
the next stop of `TextShapingOptions::tab_width_in_spaces` (default 4) space
advances of the primary face, measured from the start of the run, and draw
the space glyph. Other control characters get zero advance.

Itemization: DirectWrite splits by script and resolved bidi level, then by
`MapCharacters` font runs. Linux splits by fontconfig face (marks, ZWJ and
variation selectors stay with their base) and by Unicode script. Right-to-left
runs are shaped right-to-left and stored in logical order.
For [paired punctuation and mirror symbols](renderer-planning.md#paired-brackets-and-mirroring)
and [direction controls](renderer-planning.md#directional-controls-and-isolates),
the native shapers use paragraph parity. A change of weight or style cannot turn a fragment into a new
paragraph. Only the native shaper changes the outline.
For [Arabic, Syriac, N’Ko, Mandaic and Adlam](renderer-planning.md#cursive-scripts-and-hard-breaks),
rich text supplies bounded same-script context across weight or style changes.
The [visual layout pass](renderer-planning.md#implicit-bidirectional-layout)
uses the final paragraph's levels, not the direction of each styled piece.
DirectWrite reports RTL offsets relative to a pen moving left. Inside each
cluster, the origin relative to the increasing paint pen is the remaining
advance after this glyph, minus the preceding advance and the native offset.
Negating the offset alone displaced zero-advance Hebrew marks by a full
letter. HarfBuzz reverses whole clusters back to logical order, preserving
its native order within each cluster.

### Core Text directional items

An isolated `(` can denote a left or a right parenthesis on screen, even
with identical visible bytes and font. The [item cursor](../src/renderer/text/text_coretext_items.cpp)
uses the direction supplied by a window or a styled piece. For a complete
paragraph it asks the shared bidi resolver for spans before splitting into
UTF-16 items. Without a direction override, ordinary text still uses
`CTLineCreateWithAttributedString`. For a resolved span the [macOS shaper](../src/renderer/text/text_shaping_coretext_macos.cpp)
passes a CFNumber (0 or 1) via
[`kCTTypesetterOptionForcedEmbeddingLevel`](https://developer.apple.com/documentation/coretext/kcttypesetteroptionforcedembeddinglevel).
Setting only the paragraph base would let Core Text reinterpret a neutral
piece. CGPUI does not substitute punctuation or insert directional markers.

Both units of a surrogate pair map to the same source byte. Glyphs are
ordered by logical cluster within each item; its end bounds the last
cluster. Controls get their own source ranges even if the typesetter would
omit them. One builder across all items computes tabs from the original
line start. Failure to construct a line or an invalid source index fails
the whole native request, not just a suffix.

Run on a **native macOS** host:

```sh
scripts/dev/test.sh -p tests/renderer text_coretext_
scripts/dev/test.sh -p tests/renderer text_bidi_
```

The [portable test](../tests/renderer/text_coretext_items_test.cpp) checks
item boundaries, source offsets and synthetic cluster assembly only.
The [macOS-only test](../tests/renderer/text_coretext_direction_test.cpp)
requires Core Text without fallback, compares actual glyph and face IDs,
and checks window, preedit, style, control, tab and warm-cache behavior at
three scales. Native verification of this path is pending; the historical
width and raster measurements below predate it.

### DirectWrite collection selection

The Windows shaper [chooses the base font and collection together](../src/renderer/text/text_dwrite_collection_win32.cpp)
once per shaping request. Every item passes that pair to `MapCharacters`;
the item loop no longer asks for the system collection. Generic aliases
still use installed families. This removes a repeated query, not the cost
of shaping, and is not a measured frame-time improvement.

For controlled native tests, a private, stack-bound collection can shadow
matching families on the current thread. Other families use the system
collection. Entry and exit clear the thread's shape cache; during the
scope, measurement and paragraph caches neither return nor store entries
for the temporarily shadowed names. The [scope test](../tests/renderer/text_dwrite_collection_fixture.cpp)
checks nesting, another thread, and restoration with the same family and
different weight files. Do not reuse layouts across scopes or replace a
font file in place: the rasterizer retains faces by file identity.

On Windows 10 or later, run the built `text_cursive_raster_test.exe` with
`--syriac-supplement <local-font-file>` to require a real U+0860 medial
form at three scales. The fixture uses face zero of a caller-supplied,
licensed file. It checks coverage, the selected file and face, and the
[atlas comparison](renderer-planning.md#cursive-scripts-and-hard-breaks).
Missing coverage, identical forms and fallback to another face fail this
mode. No font is installed, downloaded by the test or shipped in the SDK.
This separate probe does not change the five `--require-all` samples.

### Syriac Supplement on Windows

Coverage alone does not imply joining. In one DirectWrite run the three
U+0860 letters all used the isolated form, even with a font that supplied
all three joining forms. The [feature planner](../src/renderer/text/text_dwrite_features_win32.cpp)
uses the Syriac joining types from Unicode 17.0 `ArabicShaping.txt` for
RTL segments containing U+0860–U+086A or Alaph (U+0710). It requests
positional features for Supplement connections and specific Alaph
contexts described below. Selection and placement see
the same UTF-16 ranges. Explicit positional features from the caller take
priority. A leading ZWJ in the preceding analysis item can join the first
letter across transparent Syriac marks; a ZWNJ or line break stops the
lookback. See the [range tests](../tests/renderer/text_dwrite_features_test.cpp).

On a mixed word such as U+0712 U+0712 U+0860, DirectWrite can apply a
final form to the second letter before the medial feature gets to match
it. The [joining buffer](../src/renderer/text/text_dwrite_joining_win32.cpp)
supplies a temporary ZWJ at the conflicting edge of a dual-joining ordinary
letter with connections on both sides, exactly one to the Supplement.
It never splits two ordinary letters or separates a base from its marks.
Selection and placement see the same expanded segment. Only a private
UTF-16 buffer changes; the request, UTF-8 byte offsets, glyph keys and
editable text still refer to the original. A caller-specified positional
feature disables the workaround, including a feature explicitly set to zero.

Alaph joins its predecessor but never its successor. In U+0712 U+0710
U+0860, requesting `med2` alone did not undo the analyzer's final form.
A temporary ZWJ exposed the continuation but incorrectly joined U+0860.
The buffer now inserts **ZWJ then ZWNJ** after Alaph and its marks when
an ordinary joining predecessor and a joining Supplement successor create
this conflict. This lets the analyzer see that Alaph is not word-final
while keeping the successor disconnected. At the end of a sequence,
Alaph following another Alaph or a right-joining Supplement letter
requests `fin2`. Ordinary Dalath/Rish endings retain native `fin3`.

The [validator](../tests/renderer/text_dwrite_joining_test.cpp) requires
each additional control to have its own single-glyph, zero-advance cluster.
No glyph ID identifies it. A mixed cluster, invalid coverage, unsupported
length or shaping failure falls back to the unmodified segment before
any trial glyphs enter the builder. Real joiners in the input survive.
For a right-to-left column containing a real ZWJ, [visual placement](../src/renderer/text/text_visual_glyphs.cpp)
visits distinct shaping clusters in reverse logical order while the
pen advances from the left. It preserves the order of glyphs
within each cluster, including marks, and keeps a single editing column.

The original strict check uses the actual selected face, compares the middle
letter across a bold boundary, and checks ZWJ and ZWNJ separately. Its
result is not evidence of equivalent whole-word shaping, mark placement
or GPU output. DirectWrite can still apply its own positional substitutions
to neighboring letters; U+070F stretch glyphs and dotted circles for
unattached marks also differ between engines.

For a local face with combining marks, positional forms and two-Lamadh
ligatures, run the additional [mixed-word comparison](../tests/renderer/text_syriac_words.cpp):

```powershell
./text_cursive_raster_test.exe --syriac-supplement $font --mixed-words
```

This checks 12 pairs at weights 400 and 700 and scales 1, 1.5 and 2.
The control for each word contains explicit joining characters. Only
the additional controls may be discounted when comparing the clusters.
Both runs must use the requested face and preserve the original byte
ranges, advances, offsets and visual origins. The check includes real
ZWJ and ZWNJ inputs, lamadh ligatures and stacked marks. It compares
shaping and paint metadata; it is not a GPU readback of these words.
The same option also runs [15 Alaph checks](../tests/renderer/text_syriac_alaph.cpp)
at each weight and scale. They require five distinct forms in the actual
face, compare glyph IDs and advances to ordinary control words, and check
that a following U+0860 is not accidentally joined.

**Windows x64, revision 872.** All 72 pair checks passed with a local
Serto Antioch Bible 2.00 face. A separate 32 px, scale-1 run used the
original 619 inputs (576 distinct strings, including the original
repeats) and the same-file HarfBuzz reference. The font is not shipped
with the project.

| Measure | Previous | Mixed shaping only | With RTL placement |
|---|---:|---:|---:|
| Target glyph at the source byte, each weight | 588/588 | 588/588 | 588/588 |
| Whole-word glyph ID multiset, each weight | 477/619 | 555/619 | 555/619 |
| Cluster, ID, advance and origin, regular weight | 327/619 | 393/619 | 408/619 |

The stricter check projects reference glyphs onto the original UTF-8
clusters and compares positions to 0.0001 logical pixel. It retains
zero-width controls. It does not test stacking order, ink or synthesized
bold metrics against a regular face. Of the 211 remaining differences,
64 first fail cluster or ID matching, 55 differ in total advance and
92 differ in control-glyph x alone. None of the previously matching
words regressed.

**Windows x64, revision 874.** The 16 Alaph differences in that same
619-input set now match. Each weight retains 588/588 target glyphs;
whole-word glyph multisets improve from 555 to 571/619, and the regular
weight position check from 408 to 424/619. No previous match was lost.
The 195 remaining differences are 48 cluster or glyph mismatches, 55
total advances and 92 control-only x offsets. The 48 include 30 words
with U+070F and 18 starting with a combining mark. Neither real controls
nor dotted circles were removed to improve the score.

A separate 794-word Alaph comparison at 32 px, scale 1 checks both
weights against the same font. The expected Alaph glyph at its UTF-8
offset matches in 1,143/1,143 occurrences per weight (previously 916).
Whole-word multisets match in 758/794 words per weight (previously 558).
The remaining 36 include leading controls followed by unattached marks.
The two corpora overlap and are not added together.

#### Joining control origins

DirectWrite can represent an independent ZWJ or ZWNJ with the selected
face's space glyph, zero advance and a horizontal offset of one space.
For example, the revision 874 regular-weight recording for U+0712 U+0712
U+200D U+0860 places the control at 27.046875 px instead of the cluster
pen at 19.078125 px. Checking the origin against the **stored** offset
alone cannot detect this.

The [cluster check](../src/renderer/text/text_dwrite_joining_win32.cpp)
requires exactly one control scalar and one zero-advance glyph matching
the current face's nonzero space ID. Only that placeholder's horizontal
offset is cleared. This does not drop real controls, remap clusters,
change mark positions or alter line direction. The
[mixed-word check](../tests/renderer/text_syriac_words.cpp) also compares
control origins directly with the pen. A separate [boundary check](../tests/renderer/text_syriac_boundaries.cpp)
uses leading, trailing and paired ZWNJ around U+0860. It compares the
default paragraph with explicit LTR and RTL, using the same face's
isolated letter for the advance and its space for the placeholder ID.
The control at the logical end must be at the letter width in LTR and
at zero in RTL. The existing corpus keeps its original direction settings.

**Revision 900, offline analysis only.** Replaying the change against the
recorded positions accounts for 60 of the 92 control-only discrepancies.
All 32 remaining inputs start or end with ZWNJ. The original CGPUI call
defaults to an LTR paragraph while the reference shapes one RTL run.
Keep the two configurations separate when retesting. All 55 advance
discrepancies involve U+070F: 53 words differ by one 0.640625 px advance
and two by twice that amount. This is not a general correction factor.
The 48 cluster or glyph failures remain separate, including unattached
marks and abbreviation stretching. These projections do not replace
the last measured score or demonstrate a pixel change.

#### Dotted circles and abbreviation stretching

**Revision 901, offline controls.** The following comparisons use the
revision 874 recording at 32 px and the same local font. HarfBuzz 15.0.0
reproduced every reference row before any settings changed. The reference
shapes a single RTL run, not a paragraph with resolved bidi levels.

* **18 leading marks.** Setting only `HB_BUFFER_FLAG_BOT` (beginning of
  text) adds a dotted circle for the 18 strings beginning with U+0732 and
  changes none of the other 601. Adding `DO_NOT_INSERT_DOTTED_CIRCLE`
  restores the original rows. With BOT the glyph multisets agree at both
  weights, but **none** of the 18 regular-weight positions fully agree.
  For example, in U+0732 U+0860 the recorded circle starts at x = 0,
  versus 18.96875 px in the single RTL run. Compare direction and text
  boundaries separately; deleting the circle is not a placement fix.
* **30 stretch differences.** Disabling only `stch` changes exactly
  these 30 reference rows. In 19 the recorded glyph multiset agrees
  with the disabled reference. In the other 11 the recording has two
  extra zero-advance spaces. At regular weight seven of those 11 also
  have fewer stretch pieces. Even in the other four, matching the
  non-space glyph counts does not imply correct placement.

For example, in U+0860 U+070F U+0712 the left cap is assigned to UTF-8
offset 5 at x = 5.3125 px in the recording and offset 3 at x = −0.078125
px in the reference. Reordering clusters alone cannot change ownership.
Seven of the 30 stretch cases also have a total-advance difference.
They are **not** additional cases in the 55 that first fail the advance
check. Keep both the original score and the separate controls when
retesting; these comparisons are not raster or device evidence.

### DirectWrite fallback allocation cost

The [analysis source](../src/renderer/text/text_dwrite_analysis_win32.cpp)
borrows the UTF-16 paragraph and locale. Only the paragraph itemizer needs
a writable script and level buffer. Previously every `MapCharacters` item
also initialized both buffers for the *whole paragraph*, even when the
item spanned just one character.

The [Windows regression](../tests/renderer/text_dwrite_item_cost_test.cpp)
shapes repetitions of `Alef ( 1 ) a` without spaces, with Segoe UI and a
cleared shape cache. It checks both mirrored glyph IDs and original byte
offsets on every repetition. Release x64, ordinary C++ allocation requests
on the calling thread, summed over each shape call:

| Repeats | Glyphs | Before (B) | After (B) |
| ---: | ---: | ---: | ---: |
| 256 | 1,280 | 13,050,314 | 1,213,898 |
| 1,024 | 5,120 | 193,925,551 | 4,862,383 |

Quadrupling this input increased requested bytes by 14.86× before and
4.01× after. The test allows 6× for allocator rounding. This comparison
includes the direction resolver changes in the same revision. It measures
neither peak memory nor the DirectWrite DLL's heap. Elapsed times are not
an acceptance criterion.

## Layout, caret, hit testing and selection

- `text_line_metrics_for_shape_run` builds the line box from the tallest face
  on the run: ascent and descent plus half of each face's line gap (CSS
  half-leading). `line_height` and `baseline` follow; device values are the
  logical values times the DPI scale. The deterministic fallback keeps
  `line_height = font_size` and the 0.8 baseline.
- `build_text_grapheme_columns` segments graphemes from the text (CRLF,
  combining marks, variation selectors, ZWJ sequences, flag pairs) and assigns
  each shaped cluster's advance to the graphemes it covers. A ligature covering
  several graphemes divides its advance evenly between them; the first owns the
  glyphs.
- Wrapping keeps the existing greedy breaks and hard breaks. An indivisible
  ligature moves to the next line as a unit, even if it is wider than the
  measure. Its individual graphemes remain valid caret stops.
- The [line model](../src/ui/text_model_lines.cpp) treats CR, LF and CRLF as
  hard breaks. Both bytes of a CRLF belong to the preceding line for offset
  queries; End stops before the CR. Vertical navigation preserves a logical
  grapheme column, not a byte count or a pixel x position. A shorter line
  clamps to its end without losing the preferred column. The underlying
  selection API still accepts byte offsets.
- `hit_test_text_position` uses the bounds width and pointer y to choose a
  wrapped line. The two halves of an RTL column map to byte end and byte
  start, respectively. The overload in [text_visual.hpp](../include/cgpui/renderer/text/text_visual.hpp)
  also reports the column under the pointer, so a link does not extend
  halfway into an adjacent letter or lose half its last letter.
- Caret x (`text_caret_rect`), selections and IME clauses traverse the same
  visual columns. A logical selection may produce multiple rectangles on
  one line. Each carries the original logical range clipped to that line.

To reproduce the [cursive glyph comparison](markdown.md#四种连写文字与硬换行)
on Windows, run `scripts/dev/test.ps1 -Renderer both --profile release -p tests/renderer renderer_text_pixel_test`.
The [capture helper](../tests/renderer/renderer_text_cursive_capture.cpp)
checks three tiles per available script at each of three layout scales.
It requires a native control and at least one distinct pair on the host.
Check for all 15 `cursive` rows per backend before claiming all five scripts.
For a strict CPU-side check, run `text_cursive_raster_test --require-all`
from the built test directory. The tests do not require or emulate a
physical display transition.

On Windows the optional U+0860 run is separate from those five samples.
Use the same licensed local font file for the CPU atlas and both captures:

```powershell
./text_cursive_raster_test.exe --syriac-supplement $font
if ($LASTEXITCODE) { throw "atlas comparison failed" }
foreach ($backend in 'dx12','vulkan') {
    $env:CGPUI_RENDERER = $backend
    ./renderer_text_pixel_test.exe --syriac-supplement $font
    if ($LASTEXITCODE) { throw "$backend comparison failed" }
}
```

The [pixel comparison](../tests/renderer/renderer_text_cursive_pixels.cpp)
requires five 96×96 tiles at each scale. The rich and leading-ZWJ tiles
must match the whole-word medial glyph in every channel. The ZWNJ tile
must match the isolated glyph. The ZWNJs separate three otherwise joining
letters. The isolated and medial tiles each need at least 20 ink pixels
(red > 32); the masks must differ at five or more pixels. A missing face
or a skipped row fails this mode. Check the actual
backend, adapter and software flag in each report; even a hardware frame
readback does not measure physical display output.

### Visual arrows in text inputs

For a laid-out, enabled `TextInputElement` the root and additional dynamic
windows use the [same visual stops](renderer-planning.md#caret-affinity-and-visual-movement).
Click or drag to choose the caret side. Left and Right walk screen columns;
Shift keeps the original byte anchor. At a soft wrap, moving to the other
line can change only the caret position. At a direction boundary, the same
x can identify different byte offsets. Without Shift, an existing selection
collapses to its visual outside edge. A hard line break is crossed as a unit.

`TextModel::set_selection(anchor, head, affinity)` records the head's side,
not its pixels. The two-argument form resets that choice: the first matching
line wins at a wrap, and the downstream edge wins inside a line. Edits,
undo, redo and successful logical navigation do not restore visual sides.
Preedit has its own display caret. Cancelling an unmodified preedit reveals
the original choice. Rebuild clients and the library together after the
`TextModel` definition changes.

No arrow binding is required. The default action consumes the key even
at the outer edge. An explicit matching text-edit binding uses the same
movement but preserves raw event forwarding. Root action chords and sequence
prefixes take priority. Modified shortcuts (Ctrl, Alt, Super), custom edits,
unlaid-out or mismatched bindings do not borrow a visual layout. A standalone
model, word and vertical commands still use logical order. Static views
continue to handle their own events.

Use the event's `WindowRuntimeContext` to bind a model, inspect IME
geometry or edit the clipboard selection in an additional window. Numeric
element IDs are local to the window. The clipboard service is shared;
its source and destination fields are not. A synchronous service callback
that changes focus, model, selection or revision invalidates the pending
paste or deletion. An external clipboard write cannot be rolled back.
Explicit model bindings are borrowed: unbind before destroying the model.

See the [root](../tests/ui/text_input_visual_test.cpp),
[key precedence](../tests/ui/text_input_key_priority_test.cpp),
[additional window](../tests/ui/text_input_window_visual_test.cpp) and
[model history](../tests/ui/text_model_affinity_test.cpp) tests. They use
simulated events and deterministic measurements, not a hardware keyboard,
native input method or physical monitor transition.

## Caching

- Shape cache (`include/cgpui/ui/text_shape_cache.hpp`,
  `src/renderer/text/text_shape_cache.cpp`): natively shaped runs are cached per thread,
  keyed by text, full `FontDescriptor` (family, weight, style, features), size,
  DPI scale, backend, direction, script, language and tab width. Lookups use a
  borrowed key view, so a hit does not allocate before the result copy.
  Least-recently-used eviction at 2048 entries by default
  (`set_text_shape_cache_capacity`). `text_shape_cache_statistics()` reports
  entries, lookups, hits, misses and evictions. Editing one line of an editor
  reshapes only that line's string. The deterministic fallback is not cached.
- Font resolution: DirectWrite faces reopened for rasterization are cached by
  file, index and simulations; fontconfig fallback sets are cached per family,
  weight and style; FreeType and HarfBuzz faces are cached per file and index.
- `TextMeasurementCache` and `TextParagraphLayoutCache` keep their existing
  keys; `FontDescriptor` now includes weight, style and features, so those
  caches separate them automatically.

## Rasterization by glyph id

`text_glyph_paint_metadata` gives native glyphs their face identity
(`GlyphAtlasKey::font_face_path`, `font_face_index`, `synthetic_bold`,
`synthetic_oblique`) and `TextGlyphPaint::device_baseline`, the line baseline
below the glyph's device origin. The [shared placement code](../src/renderer/renderer_text_glyph_placement.cpp)
used by the [DX12 / Vulkan quad builder](../src/renderer/planning/glyph_geometry.cpp)
and [Metal encoder](../src/renderer/metal/metal_text.mm) then:

1. clears the cluster text, glyph index and byte range from the atlas key, so
   the key is glyph id + face + font size + DPI scale + subpixel bucket;
2. snaps the pen to a whole device pixel and stores the remainder as one of
   four quarter-pixel buckets (`GlyphAtlasKey::subpixel_x`);
3. snaps the baseline to a whole device row.

[Rich-text foregrounds](renderer-planning.md#rich-text-foregrounds) use the
original cluster offsets, not the normalized cache key. Coloring grayscale
coverage per glyph is not color-emoji rasterization.

`rasterize_text_glyph` dispatches `directwrite` glyphs to
`src/renderer/text/text_glyph_id_raster_win32.cpp` and `harfbuzz` glyphs on Linux to
`src/renderer/text/text_glyph_id_raster_freetype.cpp`. Both return a tight grayscale
bitmap whose bearings are relative to the pen on the baseline. DirectWrite
ClearType coverage is averaged to one channel; the atlas stores coverage only.
Deterministic-fallback glyphs keep the earlier cell-fitted path
(`text_glyph_raster_win32.cpp` lays out the source cluster with DirectWrite on
Windows; other platforms draw placeholders). Windows rejects HarfBuzz glyph ids
with `unsupported_platform`.

## Module ownership

All shaping, metrics, cache and rasterization sources are linked by
`cgpui_renderer` (`packages/renderer/mcpp.toml`) and removed from the
`cgpui_ui` wildcard (`packages/ui/mcpp.toml`). Windows links `dwrite`; Linux
takes `harfbuzz`, `freetype2` and `fontconfig` from pkg-config
(`packages/renderer/build.mcpp`) and defines
`CGPUI_HAS_HARFBUZZ_SHAPING_BACKEND` and `CGPUI_HAS_FREETYPE_GLYPH_RASTERIZER`.
Windows and HarfBuzz/FreeType/fontconfig types stay in `src/ui/*_internal.hpp`;
`native_text_shaping_structure_test` guards line limits, header cleanliness and
which module calls which native API.

## Limits

- Color emoji are not rendered in color. Emoji shape and fall back to a color
  font (Segoe UI Emoji, Noto Color Emoji when installed), and `color_glyphs`
  records them, but the atlas holds grayscale coverage only, so on Windows they
  are expected to draw as monochrome outlines (not visually verified). FreeType renders only outline glyphs
  (`FT_LOAD_NO_BITMAP`), so bitmap-only color fonts produce empty ink on Linux.
- The common layout resolves explicit embeddings, overrides and isolates
  as well as paired brackets. The Unicode scalar tests stop at L2, not
  full UAX #9. Glyph mirroring depends on the native font and backend.
  The default paragraph direction
  remains LTR. Standalone TextModel movement remains logical. The
  [routed field](#visual-arrows-in-text-inputs) and the
  [Markdown workspace](markdown.md#双亲和光标与视觉左右键) use
  [visual movement](renderer-planning.md#caret-affinity-and-visual-movement)
  in ordinary rows and cells.
- Line breaks are still grapheme-level greedy breaks, not UAX #14 word breaks.
- Tab stops are measured from the start of the shaped string, not from the
  wrapped line start.
- Variable-font axes other than fontconfig named instances are not applied;
  DirectWrite uses the face's default instance.
- Rasterization takes the FreeType lock for every glyph on Linux; glyphs are
  cached in the atlas, so this is per new glyph, not per frame.
- macOS: Core Text resolves scripts and fallback fonts within each
  [directional item](#core-text-directional-items); glyphs come back from its runs (visual
  order) and are put back in logical order by cluster. Face identity is
  in-process: `face_index` carries a registry slot in its upper 16 bits
  (`src/renderer/text/text_coretext_fonts_macos.cpp`), because the variable system
  font has every weight in one file. `synthetic_bold` / `synthetic_oblique`
  are not reported; Core Text applies its own synthesis inside the font.
  Color emoji draw as grayscale coverage.

## Measured results (2026-11-18)

| Check | Windows (DirectWrite) | Linux WSL2 Arch (HarfBuzz) |
| --- | --- | --- |
| "Floating panel" at 28 px: shaped width vs platform layout width | 175.355 vs 175.355 px (Segoe UI, `IDWriteTextLayout`) | 199.078 vs 199.078 px (DejaVu Sans, direct `hb_shape`) |
| CJK fallback face for U+4E2D U+6587 | Microsoft YaHei UI | WenQuanYi Zen Hei |
| Code font cell at 16 px | Cascadia Mono, 9.375 px | fontconfig `monospace` (DejaVu Sans Mono), 9.641 px |
| Widest gap between letter ink inside a word, "Floating panel" 28 px, scale 1 / 1.5 | 3 / 5 px | 4 / 7 px |
| Same, deterministic fixed-advance fallback | 11 px | not measured |

`native_text_shaping_test` covers the width comparison (0.5 px tolerance),
font metrics, CJK fallback runs with full-em advances, combining marks as one
cluster, `liga` on/off with Calibri (Windows) / DejaVu Sans (Linux) and hit
testing inside the `ffi` ligature, monospace columns and tab stops, caret and
hit-test round trips, selection across fallback runs, wrapping widths, DPI 1.0 /
1.5 and the shape cache. `native_text_glyph_spacing_test` measures ink gaps
through the production Vulkan quad builder at scale 1 and 1.5 with a 0.2 em
limit. `renderer_text_ink_extent_pixel_test` (Windows, explicitly selected
Vulkan or DX12 via `scripts/dev/test.ps1 -Renderer`) renders "blur", "f",
"W", "j" and italics at 48 px, scale 1 and 1.5, and requires the rendered ink
extent to match the glyph bitmaps on both sides (no clip at the last pen
position or at a negative left bearing).
This common scene now uses the neutral quad builder and checks the actual
selected backend before capture. Its availability does not turn the historical
Windows/Vulkan measurements above into new DX12 validation results.

Real window: `example_backdrop_blur` captured on Windows at 1350 x 900 shows
"CGPUI backdrop blur" and "Floating panel" with natural proportional spacing
(no gaps after l, i, r) and the Chinese line in Microsoft YaHei UI at full
width. The final "r" of the title looks cut at 150 % because its arm ends at
logical x 484, over the black stripe at 480..486; drawing the title in green
shows the arm's ink continuing over the stripe (2026-11-18). The Linux Wayland window was not captured.

## macOS (2026-11-21)

macOS 27.2.1, Apple M4. `native_text_shaping_test` runs on macOS too, with
Helvetica Neue as the proportional and ligature font and a Core Text
reference width (`CTLineGetTypographicBounds` of the same string):

| Check | macOS (Core Text) |
| --- | --- |
| "Floating panel" at 28 px: shaped vs `CTLine` width | 176.316 vs 176.316 px (Helvetica Neue) |
| CJK fallback face for U+4E2D U+6587 | PingFang SC |
| Code font cell at 16 px | Menlo, 9.633 px |

`core_text_glyph_raster_test` rasterizes "H", "g" and a space at 48 px:
ink with bearings relative to the baseline pen ("g" descends below it),
no ink for the space, and the quarter-pixel bucket 2 moves the ink
centroid by 0.35 to 0.65 px. The Metal glyph path uses the same placement
as Vulkan (`src/renderer/renderer_text_glyph_placement.cpp`): native glyphs
are keyed by glyph id and face, the pen snaps to a whole pixel with a
quarter-pixel bucket, the baseline to a whole row, and the quad is offset
by the raster's bearings.
