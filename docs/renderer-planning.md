# Renderer-neutral CPU planning

The renderer package owns CPU planning independently of the selected GPU backend.
New code includes a focused public leaf under `cgpui/renderer/planning/`:

| Leaf | Responsibility |
| --- | --- |
| `image_uploads.hpp` | Image descriptors and upload payload batches |
| `glyph_uploads.hpp` | Atlas upload regions and payload batches |
| `glyph_resources.hpp` | Atlas generation, dirty-range and resource plans |
| `glyph_geometry.hpp` | Glyph-cache consumption and textured glyph quads |
| `draw_geometry.hpp` | Rounded-rectangle, selection and caret geometry reports |
| `command_reports.hpp` | Command batching, submission plans and frame reports |

`cgpui/renderer/planning.hpp` is a declaration-only convenience aggregate. The
implementation is split by the same responsibilities under
`src/renderer/planning/`; private report assembly has its own small modules.
Glyph geometry uses the renderer's text/rasterization service. It does not
allocate GPU resources, import Vulkan headers or depend on UI implementation.

### Vulkan text selections and carets

Batching and geometry are separate. Previously Vulkan recorded typed batches
for selections and carets but never placed them in a buffer consumed by the
draw cursor. [VulkanFrameSolids](../src/renderer/vulkan/vulkan_frame_solids.cpp)
now lowers both to device-space solids **in paint order**, preserving clip,
composition and opacity metadata. It borrows both existing spans for frames
without either decoration. Decorated frames currently allocate temporary
merged rectangles and an order array; this is a correctness fix, not a
frame-time optimization.

Batch keys and diagnostic command indices remain per primitive. Geometry uses
absolute merged slots, including holes for empty geometry, so starting a new
cursor after a backdrop pass cannot accidentally reuse a preceding solid.
The [ordering test](../tests/renderer/vulkan_frame_solids_test.cpp) checks
both indices. A missing range or empty scissor counts as a missing resource,
not an unsupported primitive. [Accounting](../src/renderer/vulkan/vulkan_frame_diagnostic_resources.cpp)
uses the recorder's framebuffer extent and effective clip for geometry and
glyphs. It counts an ordered batch once even if only one atlas run survives.
Submission alone cannot prove visible coverage or final pixel color:
[native text pixels](../tests/renderer/renderer_text_decoration_capture.cpp) check
the selection, caret, clip and overdraw separately at 2×.

### Rich-text foregrounds

[GlyphForeground](../src/renderer/planning/glyph_foreground.cpp) resolves
`TextDraw::rich_text_runs` at the original UTF-8 cluster start, before the
placement code removes positional data from the atlas lookup key. A ligature
is not split. A run overrides the complete RGBA foreground, including alpha;
a gap or an absent foreground keeps `TextDraw::color`. Runs must be ordered,
nonempty, disjoint and within the UTF-8 boundaries of `content`. An invalid
list falls back as a whole. Repeated clusters reuse the last hit; a miss
uses binary search, including when glyphs occur in reverse byte order.

The neutral quads retain uncomposited colors. DX12 and Vulkan multiply
each alpha by the resolved opacity once and retain existing page batches.
Metal calls the same resolver before its vertex composition step. These
colors neither change shaping nor enter atlas keys. See the
[cache and vertex checks](../tests/renderer-neutral/rich_text_foreground_test.cpp)
and [Vulkan opacity check](../tests/renderer/vulkan_nested_opacity_test.cpp).
Backgrounds, decorations and inline images are separate from this foreground path.

### Rich-text fonts

Use [`RichTextAttributes`](../include/cgpui/renderer/text/text_rich_text.hpp)
to set `font_weight` or `font_style`. Omission inherits the paragraph font;
an explicit `font_weight_normal` or `FontStyle::normal` resets that axis.
Later spans override each axis independently. Pass the **same normalized
runs** to `measure_rich_text` for hit testing and to `PaintList::fill_rich_text`
for drawing. The [public example](../examples/api_parity/public_rich_text_examples/main.cpp)
locates an italic link after a bold keyword this way.

The [native measurement path](../src/renderer/text/text_rich_measurement.cpp)
shapes adjacent graphemes with the same effective face together, even across
color or link boundaries. A font change takes effect at the next recognized
grapheme start, never inside a scalar, a combining sequence or a joined emoji.
Shaped pieces reuse the native shape cache. They do not use the single-font
measurement cache. The native builder maps local face slots and UTF-8 offsets
back to the complete label and rebuilds metrics and diagnostics. Tabs always
use the paragraph font's stops. The returned base font is not a per-glyph
face: use the glyph keys or font runs. Both paths [populate the existing
grapheme storage](../src/renderer/text/text_measurement_grapheme.cpp) in place.
The [storage regression](../tests/renderer/text_grapheme_columns_test.cpp)
also checks a multi-glyph cluster and gaps. See the [Windows executable
comparison](studio.md#粗体与斜体字形的链接成本). The deterministic backend keeps plain
metrics and glyphs. A system without the requested face may substitute or
synthesize it. Native [Arabic joining](#arabic-joining-across-font-changes)
uses the surrounding letters even when the effective face changes.

See [measurement](../tests/renderer/text_rich_measurement_test.cpp),
[paint and activation](../tests/ui/paint_rich_font_test.cpp) and
[Markdown frame readback](markdown.md#粗体与斜体字形).

### Arabic joining across font changes

Shaping the three letters in `ب**ب**ب` as three isolated pieces selects
the wrong forms even when each piece uses the right font. The
[rich joining helper](../src/renderer/text/text_rich_joining.cpp) borrows
up to four neighboring grapheme columns on either side of Arabic-script
font boundaries. These are real source bytes, not inserted joiners.
The native backend sees the context and chooses substitutions, advances
and offsets. Only owned glyphs and their faces enter the result. Offsets
remain relative to the original UTF-8 text. Non-joining separators such
as U+200C stop the lookup. At the right edge of a column containing a
zero-width joiner, the last joined base matters: a leading U+200D must
not isolate the following letter from its neighbor.

When a native cluster crosses the right boundary (for example lam-alef),
its leading face owns the whole cluster. If the next face would ligate with
already emitted bytes, it is reshaped without the borrowed left context.
The [editor and renderer](../src/core/text_marks_internal.hpp) also keep
Arabic vowel and recitation marks with the base letter. Direction metadata
uses the first scalar rather than treating a four-byte column as one scalar.

The [regression](../tests/renderer/text_rich_joining_test.cpp) compares
against whole-word native shapes in each face, including glyph keys and
offsets. A 1,024-letter alternating-face case checks shape-cache reuse.
On a hit the helper reads the thread-local run directly. It copies only
owned glyphs and previously unseen faces into the builder. No borrowed
pointer escapes the current piece. On a miss the [native dispatcher](../src/renderer/text/text_shaping_dispatch.cpp)
returns an owned result even with caching disabled. Zero-, one- and
three-entry tests cover disabled caching, eviction and warm hits, then
clear the cache before reading back glyph metadata. Public `shape_text`
still returns an owned value. See [paired CPU measurements](markdown.md#交替样式绘制成本).

These are logical-order shapes. [Visual placement](#implicit-bidirectional-layout)
is a later pass. The context bound is not a guarantee for fonts requiring
longer substitutions or arbitrary cross-font ligatures.

### Cursive scripts and hard breaks

Syriac (including the Supplement letters), N’Ko, Mandaic and Adlam now
use the same bounded context rule as Arabic. Context crosses a style
boundary only within the same script. A [private classifier](../src/renderer/text/text_cursive_internal.hpp)
also supplies the new `TextShapingScript` values for native and deterministic
runs. It does not decide which letters can join. The native shaper and the
resolved font do that. Adlam uses supplementary-plane scalars, but offsets
in the output are still UTF-8 byte offsets.

The [atlas regression](../tests/renderer/text_cursive_raster_test.cpp) shapes
three copies of a letter with just the middle one bold. The middle glyph
must match the same cluster in a fully bold word, including face, style,
source range and glyph ID. At a fixed subpixel phase it compares two
independently rasterized alpha masks byte for byte. A cache primed with
the isolated letter must allocate a different entry for the medial form,
then hit that entry for the whole-word reference. Run the test binary with
`--require-all` to reject skips (including missing fonts, indistinguishable
forms or an unavailable native backend). This checks the CPU-side atlas,
not GPU presentation. See the [Windows samples](markdown.md#四种连写文字与硬换行).

The shared [Prepend classifier](../src/core/text_prepend_internal.hpp) uses
the [Unicode 17.0 grapheme properties](https://www.unicode.org/Public/17.0.0/ucd/auxiliary/GraphemeBreakProperty.txt).
Unlike a combining mark, U+070F binds **forward**. The editor, renderer and
fragmented preedit cursor keep a chain of prefixes with its following
base, except before Control, CR or LF. A restart after a prefix is unsafe;
testing the previous scalar suffices without scanning the entire chain.
Rich text looks past prefixes when choosing the base script on either
side of a style boundary. This implements the GB9b rule within CGPUI's
grapheme subset, not all of Unicode text segmentation.

The [renderer](../src/renderer/text/text_measurement_grapheme.cpp) and
[editor](../src/ui/text_grapheme.cpp) keep a CR, LF or CRLF in a column of
its own. A preceding ZWJ cannot consume it, and a following mark or joined
letter cannot disappear when wrapping skips that column. A joiner consumes
one scalar, not another pair if that scalar is itself a joiner or a regional
indicator. [Column tests](../tests/ui/text_cursive_columns_test.cpp) compare
the two walks on 130,321 strings (19 choices at each of four positions,
including five directional controls). [TextModel line navigation](../src/ui/text_model_lines.cpp)
now uses logical grapheme columns instead of byte counts, preserving the
preferred column across short lines. Offsets supplied to `set_selection`
remain byte offsets; this is not visual bidi navigation.

### Implicit bidirectional layout

[Measurement](../src/renderer/text/text_bidi_levels.cpp) resolves scalars
in paragraph context before projecting levels onto indivisible graphemes. This includes weak numeric
types, separators, [paired brackets](#paired-brackets-and-mirroring) and neutral sequences. The [Unicode 15.1 table](../src/renderer/text/text_bidi_data_internal.hpp)
stores 1,200 class boundaries in 4,800 bytes, including unassigned defaults.
Regenerate with `python scripts/dev/generate_text_bidi.py` or verify offline
with `--source DerivedBidiClass.txt --check`. The generator checks the pinned
file digest and every scalar value. [Unicode license](licenses/Unicode-3.0.txt).
There is no runtime Unicode data file or ICU link dependency.

At a soft wrap the [line pass](../src/renderer/text/text_visual.cpp)
resets trailing whitespace to the base level, then reverses contiguous
spans from the highest level down to level 1. Odd spans visit decreasing
column indices. Decimal digits in level 2 stay left to right. For example,
in `A + Alef + Bet + 12 + Gimel + Dalet + Z` the visual order of logical
columns is `0 6 5 3 4 2 1 7`. The UTF-8 text, glyph vector and source
indices do not move. [Glyph placement](../src/renderer/text/text_visual_glyphs.cpp)
writes logical and device origins into the corresponding source slots.
Decorations request visual pen order, not ink bounds. Ordinary LTR lines
need no visual index array. The UI paint path reuses the measured columns;
the shape-only APIs reconstruct them without reshaping.

[Level and line tests](../tests/renderer/text_bidi_levels_test.cpp) include
Arabic and European numbers, Adlam supplementary characters, CRLF, soft
wraps, attached marks and shared ligature advances. The [UI test](../tests/ui/text_bidi_visual_test.cpp)
compares placement, pointer hits, links, carets and split ranges. Selection
is computed by membership, not the distance between two carets.

### Horizontal bidi windows

[TextBidiWindow](../include/cgpui/renderer/text/text_bidi_window.hpp) resolves
a half-open UTF-8 range against a borrowed paragraph with the default LTR
base. It declines malformed UTF-8, empty, invalid or non-grapheme-aligned ranges, paragraphs
without directional signals and inputs larger than 64 KiB. The size check
precedes the first paragraph scan. A caller can measure its own slice normally
when no window is returned.

The [resolver](../src/renderer/text/text_bidi_window.cpp) builds end offsets
and levels, not glyphs or full measurement columns, for the paragraph.
The result owns just the slice and its levels. It can be measured again with
another font or DPI after the original paragraph goes away. DirectWrite,
HarfBuzz and [Core Text](native-text.md#core-text-directional-items) take
the fixed direction for mirroring. Core Text needs native macOS validation.
Piece parity and the paragraph base are distinct.
L1 has already run at the actual paragraph end. Only a soft break
inside the measurement needs an additional trailing whitespace reset.

[`resolve_display(prefix, display, suffix)`](../src/renderer/text/text_bidi_display.cpp)
accepts three separate UTF-8 views representing the paragraph **after**
a replacement. The same 64 KiB limit applies to their sum. A shared
grapheme cursor rejects cuts through a cluster, including CRLF, joiners and
regional indicator pairs. The resolver reads the parts without concatenating
them, resolves scalar levels across the seams, then projects only the middle
part onto its graphemes. This also handles an isolate whose first strong
letter is outside that part. [Partition tests](../tests/renderer/text_bidi_display_test.cpp)
compare every pair of byte cuts in short fixtures to contiguous resolution.

Use the returned **measurement**, not its shape alone, for hit testing,
visual ranges and `PaintList::fill_measured_text`. Rebuilding from the shape
or looking up the visible bytes in a standalone measurement cache would
lose the paragraph levels. This is a projection of levels, not a crop of
the entire shaped line. [Tests](../tests/renderer/text_bidi_window_test.cpp)
cover controls, paired brackets, digits, marks, whitespace, bounds and
native mirror cache separation. [Markdown](markdown.md#超宽行的方向上下文)
keeps its smaller 3,840-byte display budget.

[TextBidiNavigation](../include/cgpui/renderer/text/text_bidi_navigation.hpp)
indexes one physical line under the same 64 KiB budget. It declines plain
LTR, empty, invalid UTF-8 and CR/LF input. Pass paragraph-relative UTF-8
bytes, **not** offsets into a shaped window. An absent step at a valid
stop is a visual line edge; `contains` distinguishes an invalid byte.
The [index](../src/renderer/text/text_bidi_navigation.cpp) uses the same L2
span traversal and coincident-stop rules as measured navigation. It stores
neither text nor glyphs. Lookup and one step take constant time after
construction; collapsing a selection can scan the visual columns. Only
direction controls are treated as zero advance. Use the actual window
measurement for hit testing, painting and coordinates, not this index.
[Comparisons](../tests/renderer/text_bidi_navigation_test.cpp) cover both
affinities and directions, selections, controls, nested runs and a 65,536-byte
case with 87,382 stops.

### Caret affinity and visual movement

[Hit testing](../include/cgpui/renderer/text/text_hit_testing.hpp) reports
both a UTF-8 byte position and its affinity. Downstream refers to the next
logical grapheme's leading edge, upstream to the preceding grapheme's
trailing edge. A direction boundary may give the same byte two different
x coordinates. At a soft break upstream means the preceding line and
downstream the following line. Rebuild users of `TextHitTestResult` together;
its trailing field is new. The four-argument `text_visual_caret_x` continues
to prefer downstream, except at the logical end of a line.

Use [line-local movement](../include/cgpui/renderer/text/text_visual.hpp)
for a single run of columns, or [wrapped movement](../include/cgpui/renderer/text/text_visual_lines.hpp)
for consecutive lines of the same measurement. Neither interface reshapes text:

```cpp
auto layout = wrap_text_measurement(measurement, bounds.size.width);
auto hit = hit_test_text_position(measurement, bounds, point);
TextVisualCaret at{hit.byte_offset, hit.affinity};
if (auto next = text_visual_step(measurement, layout.lines, at, true)) at = *next;
auto placement = text_visual_location(measurement, layout.lines, at);
```

`placement->caret` is relative to the layout origin when present. An invalid
stop, including the middle of a CRLF, has no placement. Physical right
at the rightmost stop enters the next line on its left, including in RTL.
An empty line is one stop. Adjacent columns can share the same stop, but
different bytes at the same x remain separately editable, including zero-width
direction controls. To collapse a selection, `text_visual_selection_edge`
uses the outer edge of the first or last selected visual column.
See [single-line](../tests/renderer/text_visual_caret_test.cpp) and
[wrapped](../tests/renderer/text_visual_lines_test.cpp) cases. The Markdown
workspace and [routed text inputs](native-text.md#visual-arrows-in-text-inputs)
use visual navigation; the standalone TextModel is still
logical. See [remaining limits](native-text.md#limits).

### Directional controls and isolates

The [explicit pass](../src/renderer/text/text_bidi_explicit.cpp) tracks
embeddings, overrides, isolates and overflow up to explicit level 125.
An FSI takes its direction from the first strong letter outside its nested
isolates, defaulting to LTR. A single scan handles unmatched FSI prefixes.
A matched PDI resumes the outer sequence, even across unclosed embeddings.
Each [sequence](../src/renderer/text/text_bidi_sequence.cpp) uses its own
start/end context from the original explicit levels. Plain paragraphs
without X9 codes or isolates bypass the explicit stack and item list.

X9 removes formatting codes from resolution, not from the document. The
[12 bidi controls](../src/core/text_direction_controls_internal.hpp)
have independent UTF-8 stops and zero advance, including next to marks
and joiners. They can be selected, deleted and restored. When a single
glyph exceeds the line width, [wrapping](../src/renderer/text/text_wrapping.cpp)
keeps surrounding zero-width controls on that line rather than emitting
empty soft lines. This also applies to the glyph-only fallback path.
Numeric separators
followed by a mark are resolved before collapsing the grapheme: in
`Alef 1 - U+0308 1` (without spaces), W1 produces two adjacent separator
types, so W4 cannot join the digits. The four displayed columns have
levels `1 2 1 2`, not `1 2 2 2`.

The [scalar test](../tests/renderer/text_bidi_scalars_test.cpp) runs the
production level resolver and visual iterator with one column per scalar.
It reports X9 omissions as `x` and excludes them from visual indices.
The `auto` vectors explicitly invoke P2/P3; this does **not** change the
existing default shaping request, which selects LTR. Run both pinned
Unicode 15.1 corpora offline with:

```text
python -B scripts/dev/check_text_bidi_scalars.py <path-to-text_bidi_scalars_test> --source <ucd-directory>
```

This [driver](../scripts/dev/check_text_bidi_scalars.py) checks 91,707
character vectors and 770,241 class/base combinations through L2. It does
not exercise glyph outlines, font coverage, line breaking or native input.
The [editor tests](../tests/ui/text_bidi_controls_test.cpp) separately
exercise controls, wrapping, clicks, selections and undo at grapheme stops.

### Paired brackets and mirroring

[BD16 and N0](../src/renderer/text/text_bidi_brackets.cpp) run after W7,
before other neutral characters are resolved. The 63-entry stack records
openings in logical order. A match discards later unmatched openings;
overflow discards that isolating run sequence's pair list. U+232A and U+3009 are
canonical equivalents. EN and AN count as R for N0. A combining mark
attached to either delimiter stays in its column. A tab resets preceding
whitespace only as far back as the previous reset, not back to the start
of the paragraph on every tab.

Pairing and drawing are separate. `<` and `>` can mirror, but they do not
form an N0 pair. The [packed table](../src/renderer/text/text_bracket_data_internal.hpp)
contains 128 bracket entries within 428 mirror mappings (1,712 bytes).
For mixed-direction text containing such characters or controls, the
[shape pass](../src/renderer/text/text_bidi_shaping.cpp) intersects
paragraph direction spans with native font and script items. Before
measurement it stores only grapheme end offsets, or borrows the columns
already built by rich text. DirectWrite, HarfBuzz and Core Text receive the direction,
not rewritten code points. The backend mirrors the glyph once, while
atlas metadata and editing retain the original text. The shape cache
distinguishes a fragment with fixed direction from a standalone paragraph
with identical bytes and base direction.

Offline verification with the original Unicode 15.1 UCD files and the
[renderer test](../tests/renderer/text_bidi_brackets_test.cpp) built by mcpp:

```text
python -B scripts/dev/generate_text_brackets.py --source <ucd-directory> --check
python -B scripts/dev/check_text_bidi.py <path-to-text_bidi_brackets_test> --source <ucd-directory>/BidiCharacterTest.txt
```

Without `--source` these tools fetch the pinned files from unicode.org.
Both modes check SHA-256. The [corpus driver](../scripts/dev/check_text_bidi.py)
compares logical levels and visual UTF-8 offsets through L2. Of 91,707
rows it covers 45,797 fixed LTR and 45,787 fixed RTL rows plus 8 rows
projected onto base columns with attached marks. The 28 automatic-direction
and 87 other explicit-control or BN rows are excluded from that grapheme
test, not from the [scalar test](#directional-controls-and-isolates). This does **not**
test L4 outlines. The [native test](../tests/renderer/text_bidi_mirror_test.cpp)
uses separately shaped characters as references for plain and styled text.

### Rich-text strokes

`PaintList::fill_rich_text` now emits [underline and strikethrough rectangles](../src/ui/paint_text_decorations.cpp)
before the text command, under the same clip, transform and opacity. Callers
inspecting the list should locate the text command by kind, not by assuming
it is first. The [public example](../examples/api_parity/public_rich_text_examples/main.cpp)
does this. Direct low-level `TextDraw` submissions do not synthesize these strokes.

The helper reuses the laid-out glyphs and line baselines. It advances a
pen in visual order, including whitespace, instead of using raster ink bounds or
shaping substrings. Hard breaks omit glyphs, so each line consumes its own
glyph count from the packed paint vector. Each contiguous piece of one
decorated run gets at most two rectangles. Thickness rounds to at least one
device pixel; vertical positions are approximations relative to the baseline,
not per-face typography. The [paint test](../tests/ui/paint_text_decorations_test.cpp)
covers both shapers at 1×, 1.5× and 2×, line breaks, wrapping, colors, metadata,
invalid input and measurement counts. The [Markdown readback](../tests/markdown/inline_edit_pixels.hpp)
compares the same bold text with and without strikethrough. Plain text does not
call this helper; no background or inline-image drawing is implied.

Vulkan consumes these plans and remains responsible for native image allocation,
descriptor binding, synchronization, command recording and presentation. Metal
or another backend can reuse the same CPU plans without linking the Vulkan
package. Existing Metal encoding behavior is not changed by this ownership move.

Historical `vulkan_*` CPU-planner declarations remain available through their
original public type headers. Focused `compat_*.cpp` files in the renderer
package forward them to the neutral implementation; they contain no second
algorithm. New production calls use the neutral names, such as
`plan_image_uploads` and `build_textured_glyph_quads`.

`tests/renderer-neutral` depends only on `cgpui.renderer`. It exercises both
neutral and compatibility entry points, and independently includes
`renderer_frame.hpp` to protect its standalone-header contract. GPU-specific
behavior remains in the backend suites. Architecture guards check the source
ownership and preserve the pre-existing focused-module size limits.
