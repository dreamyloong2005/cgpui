# Grid layout

Include `cgpui/prelude.hpp`. CGPUI provides two entry points to the same
native layout engine. Neither requires a CSS interpreter or a browser.

- `cgpui::div().css_grid()` starts with `GridTemplate::css()`. It uses
  normal item alignment, the content-based minimum for a single flexible
  track, and fills a finite available inline size when no size is specified.
- `cgpui::grid()` and `cgpui::div().grid()` preserve the original GPUI-style
  behavior: stretch items, use zero-minimum fractional tracks and size the
  grid to content if no dimensions are supplied.

```cpp
using T = cgpui::GridTrack;
auto layout = cgpui::div().css_grid()
    .size(640, 360).column_gap(12).row_gap(8)
    .grid_cols({T::px(160), T::minmax(T::px(0), T::fr())})
    .grid_rows({T::px(40), T::fr(), T::px(32)})
    .grid_areas({"head head", "nav body", "foot foot"})
    .child(cgpui::div().grid_area("body").bg(cgpui::rgb(55, 85, 95)))
    .child(cgpui::div().grid_area("head").bg(cgpui::rgb(30, 48, 70)))
    .child(cgpui::div().grid_area("nav").bg(cgpui::rgb(40, 65, 90)))
    .child(cgpui::div().grid_area("foot").bg(cgpui::rgb(30, 48, 70)))
    .build();
```

The [widget catalog](../examples/api_parity/public_window_examples_widget_catalog/main.cpp)
demonstrates five named regions. Use `grid_template(options)` to replace
all grid options at once, then chain individual overrides. Start with
`auto options = cgpui::GridTemplate::css();` for CSS defaults; aggregate
initialization alone uses the compatibility defaults.

## CSS declarations

Use the declaration parser for styles supplied as strings. Parsing a
container starts in CSS mode. Placement declarations apply to one child:

```cpp
using namespace cgpui;
auto layout = parse_grid_template(R"(
    display: grid;
    grid-template: "header header" 40px "nav body" 1fr / 12rem minmax(0, 1fr);
    gap: 8px 12px;
)", {.rem = 16});
auto body = parse_grid_placement("grid-area: body; align-self: stretch");
if (layout && body) {
  auto root = div().grid_template(*layout).size(640, 360)
      .child(div().grid_placement(*body)).build();
  const auto& node = dynamic_cast<const GridElement&>(*root);
  auto used = node.layout_grid({});
  auto columns = used.columns.resolved_css(); // "192px 436px"
}
```

Both parsers take a semicolon-separated declaration list, not selectors
or a stylesheet. They return `Result<T>`; check `error().message` for the
UTF-8 byte offset of a rejected value. Set definite container dimensions
on the native element builder. Placement accepts order, z-index,
place-self, writing mode, direction, aspect ratio, margin, padding and break
properties. CSS margin and padding overrides apply to styled grid items
and use the grid area's inline size as the percentage basis on every side.
Item `width`, `height`, `min-width`, `min-height`, `max-width` and
`max-height` accept lengths, percentages and math expressions. These
are content sizes; `GridPlacement::limits.width` and `.height` override
the native preferred size. An absent value is different from an authored
zero. The percentage bases are the corresponding physical dimensions of
the grid area. Item minima also accept `min-content`, `max-content`,
`fit-content` and `stretch`. With a definite area, the latter two use
the available margin-box size, clamped between the intrinsic sizes for
`fit-content`. When measuring a track before that area exists, `stretch`
does not force a floor, and `fit-content` preserves separate min-content
and max-content contributions. For example, a 5px preferred width with
a `fit-content` minimum and 60px/90px intrinsic sizes contributes 60px to
a `min-content` track and 90px to a `max-content` track.

For a non-stretched auto item, the area supplies **available space**, not
a maximum. With `justify-self:center` a nested Grid containing one fixed
100px column sits at x = −30 in a 40px area. `min-width:0` does not turn
the preferred fit-content width into stretch. `max-width:70px` gives
x = −15 and width = 70; `safe center` without the maximum gives x = 0
and width = 100. A child Grid calculates its fit in its own track pass;
a native vertical block stack contributes the widest in-flow child.

For items, `parse_grid_placement` maps `inline-size`, `block-size` and their
`min-`/`max-` variants to physical sizes. The `margin`, `padding` and `inset`
families accept logical longhands and one- or two-value axis shorthands
(e.g. `margin-inline: auto 8px; inset-block-start: -2px`). Set the item's
positioning mode on the native builder. Supply the parent's
`inherited_writing_mode`, `inherited_text_orientation` and `inherited_rtl`
in `GridCssContext` when parsing a standalone block. The item's final
writing mode and direction determine
the mapping even if declared last. Physical and logical declarations
compete by priority and source order. Typed placement serialization
returns physical longhands; reparse the source if the writing context changes.

[Writing Modes §5.1](https://www.w3.org/TR/css-writing-modes-4/#text-orientation)
distinguishes computed from used direction. A vertical grid with
`text-orientation:upright; direction:rtl` lays columns out top-to-bottom.
`GridTemplate::rtl` is still true for inheritance and serialization, while
`GridTemplate::used_rtl()` and the layout snapshot report false. A descendant
returning to horizontal writing inherits the computed RTL direction.

Both `sideways-rl` and `sideways-lr` use horizontal typography on a
vertical line. The latter has line-left at the bottom and line-under at
the right, so LTR starts at the bottom and its alphabetic baseline is
synthesized at the right border. Use `GridTemplate::axis_reversed(true)`
for the physical progression of columns and `axis_reversed(false)` for
rows. Neither is a substitute for the computed `direction`. Axis
progression also determines inherited track order, fragment clips,
absolute containing blocks and scrollable overflow. These layout rules
do not rotate a widget's own text or drawing commands.

A nested Grid or CSS Flex box supplies its own current writing mode,
direction and text orientation to self alignment and baseline fallback.
Explicit values on its outer `GridPlacement` take precedence. Reversing
a flex line does not reverse the box's own start edge. Native row/column
stacks without a CSS Flex style still use the inherited defaults.

The specified style remains in `style_state().base`; `style()` exposes
the box used for layout and paint.

Set a preferred physical content-box ratio with `GridPlacement::aspect_ratio`
on a non-replaced Grid as well as on an item. With one definite dimension,
the other automatic dimension receives the transferred size. For an
intrinsically sized standalone Grid the inline size can be measured first;
the resulting block size then participates in repeat expansion. Percentage
heights inside a column subgrid can change the parent columns on the
post-row-sizing pass. CSS Grid sizes columns first, then rows, including
vertical and sideways writing (columns then measure physical height).
A change in contributions can trigger one more pass per axis. The initial
inline-size query uses the definite maximum
of each spanned row; a span crossing an unknown row stays indefinite.
Only a definite container with fixed tracks distributes spare space
between those tracks during this estimate. A subgrid passes the same
estimate to descendants on its shared axis, even when rotated. On a
feedback pass, independent rows use the previous column allocations,
not the initial estimates or the full parent area. Grids with height-dependent
contents can transfer the fitted area through the child's percentage
height or stretch. For example, with a 120px parent row, a 50%-high
Grid item, a single 50% row in that Grid and a 100%-high 2:1 leaf, the
leaf contributes 60px to the outer max-content column. The 30px leaf
height is relative to the **inner** row, not the parent area. A CSS
Flex item that wraps along the physical height uses the row allocation
to determine its line count. A non-stretched item with automatic height
does not receive a forced height just because its area is definite.
For a preferred aspect ratio, definite min/max constraints transfer
between content-box axes without overriding a conflicting explicit size.
When both sizes are automatic and neither axis stretches, an ordinary
horizontal block or independent Grid can fit its intrinsic inline range
before transferring through the ratio. An explicit maximum can shrink
that range; the grid area's available space alone cannot. A visible
non-scrollable item's automatic block minimum can preserve taller content.
This also applies with a definite preferred width, a percentage against
a definite area or an explicit inline stretch. For example, a
60px-wide 2:1 block with 90px of content can be 90px tall. Explicit
`min-height:0` or a scrollable block axis permits a 30px height.

For a replaced item, [Grid §6.6](https://www.w3.org/TR/css-grid-2/#min-size-auto)
can limit the **input** to a transferred minimum. In a fixed 20px row
and an auto column, a 2:1 image specified at 60px tall may overflow at
120×60 but requires only a 40px automatic column minimum. This does
not turn a `min-content` column into a 40px track. A `fit-content()`
argument is not a fixed track maximum for this rule. A subgrid preserves
the ancestor's sizing function separately from the fitted pixels: a
10px allocation in `minmax(0,1fr)` does not imply a 10px upper bound.

Use [`GridCssContext`](../include/cgpui/ui/grid_css_context.hpp) for
font-relative units, viewport dimensions and one-based sibling functions.
Pass actual font metrics in logical px: `cap`, `lh`, `ic` and their root
counterparts join `em`, `rem`, `ex`, `rex`, `ch` and `rch`. The defaults
are sample metrics, not font discovery. Omitted ideograph advances use
one local or root em. The default viewport is the large viewport; set
`small_viewport` and `dynamic_viewport` for distinct `sv*` and `dv*`
dimensions. Set `query_width` and `query_height` independently for the
nearest eligible container on each axis (zero is a real dimension).
An axis with no eligible container uses the small viewport. The logical
`vi`, `vb`, `cqi` and `cqb` units follow the box's writing mode regardless
of declaration order. Supply `inherited_writing_mode` for the conversion
context of a standalone declaration list; ancestor queries propagate it.
Relative lengths are converted during parsing; reparse after changes
to the context. Percentages in linear expressions such as
`calc(50% - 8px)` resolve during layout. Comparisons (`min`, `max`, `clamp`)
can depend on the eventual percentage basis too. For example, a track of
`min(25%, 60px)` takes 20px, 50px and 60px in grids of width 80px, 200px
and 400px. Tracks, gaps, item sizes, padding, margins and insets keep that
dependency through parsing. An indefinite percentage track is initially
treated as auto, not evaluated at an arbitrary width. Cyclic gaps instead
resolve the percentage against zero when computing intrinsic contributions.

For these non-linear lengths a nonempty [`GridCalculation`](../include/cgpui/ui/grid_calculation.hpp)
supersedes the corresponding linear pixel/percentage fields. The same
parsed template can be reused at a different size. Zoom scales absolute
terms, while interpolation combines the functions before evaluating them.
The parser also supports `abs()` and `sign()`. For example,
`calc(30px + sign(50% - 50px) * 10px)` produces 20px, 30px or 40px
according to whether its basis is below, equal to or above 100px.
The sign is dimensionless, so zoom does not scale the multiplier.
The stepped functions `round()`, `mod()` and `rem()` can likewise use
the final percentage basis. `round(25%, 10px)` rounds 25px up to 30px
in a 100px Grid. The default strategy breaks ties toward positive
infinity. Other strategies are `up`, `down` and `to-zero`. The interval
can be omitted for a number such as `repeat(round(2.5), 10px)`, not
for a length. `mod(-18px, 5px)` is 2px; `rem(-18px, 5px)` is −3px
before any property-specific range restriction.
Division requires a resolved nonzero scalar. Not all CSS Values functions
or dimensional products are supported.

Use `grid_css_value(css, "grid-template-columns", context, false)` for a
specified value, or pass `true` for a computed value **without layout**.
For example, `margin-inline-start: 2em; direction: rtl` leaves the specified
`margin-right` empty but computes it to `32px` with the default font metrics.
For an element that does not generate a Grid box, this computed value
is also the resolved track list. For instance, with `em = 10`,
`display:block; grid-template-columns:repeat(2, 2em) 10%` gives
`repeat(2, 20px) 10%`, not three used pixel tracks. Such declaration
blocks are valid for CSSOM queries and inheritance, not for building
a Grid via `parse_grid_template`. A Grid box instead exposes used
tracks via its layout result's `resolved_css()`.
`grid_css_text(css)` preserves priorities and the relative order of
interleaved logical and physical declarations when composing shorthands.
Use `serialize_grid_css` on a typed template or placement for normalized
declarations, not specified values. [CSSOM number serialization](https://www.w3.org/TR/cssom-1/#serialize-a-css-component-value)
uses fixed notation with at most six digits after the decimal point.
For example, a `1e-7fr` track serializes as `0fr`, but still receives
space during layout. Keep the typed value, not its CSS text, for reuse.

As in [CSS Syntax](https://www.w3.org/TR/css-syntax-3/#consume-simple-block),
end of input terminates comments and closes pending functions and brackets.
Thus `repeat(2, 10px` is complete at EOF; `repeat(2, 10px]` is invalid.
A semicolon inside such a function does not start a new declaration.

`interpolate_grid(a, b, progress)` blends
compatible dimensions, fractions, minmax components, repeat lists and gaps;
incompatible components switch at 0.5. A typed `GridTrack::repeat` and a
parsed fixed repeat of the same count and pattern length can combine
without expanding their tracks. For inserted groups, `GridRepeat::before`
determines the order; ties retain their order in the vector. The discrete
line names come from the selected endpoint. An automatic repeat makes the entire
axis discrete even when both use the same repeat keyword.
An ordinary suffix is not the same list
component as an explicit `repeat(1, ...)`. Equal-length `grid-auto-columns`
and `grid-auto-rows` patterns combine per item. Unequal lengths switch
the whole affected pattern at 0.5. Apply the returned template when
building a frame. Use `add_grid` for additive endpoints and
`interpolate_grid_placement` for item values. These do not run an animation clock.

For ancestor-aware computed values, pass one declaration block and unit
context per element, from the root down. Ancestor declarations are parsed
independently: `!important` does not transfer to the child, and lengths
inherited from the parent retain the parent's resolved units.

```cpp
const cgpui::GridCssRule path[]{
    {"grid-auto-rows:2em;direction:rtl", {.em=12}},
    {"grid-auto-rows:inherit", {.em=16}},
};
auto rows = cgpui::grid_computed_value(path, "grid-auto-rows"); // "24px"
```

For a reconciled `ElementTree`, include `cgpui/ui/grid_tree_style.hpp`,
associate declarations with `set_grid_style(tree, id, rule)` and retain
`GridComputedStyle(tree, id)`. Its `value(property)` follows style updates,
but returns an empty string after removal. This is a declaration query,
not automatic restyling of live widgets. Call `GridElement::set_grid_template`
and lay out again to change the tracks without replacing the children.

Custom wrapping elements can implement `GridIntrinsicMeasurement` from
`cgpui/ui/grid_intrinsic.hpp`. Their ordinary layout supplies max-content.
The optional vertical minimum requests a second width measurement after
row sizing; a baseline callback can supply first and last offsets on each
physical axis. A widget with a baseline set can override
`grid_alignment_baseline` to supply alphabetic and central metrics
separately. By default this forwards to the original `grid_baseline`
callback. The Grid establishing a baseline-sharing group supplies the
dominant baseline: horizontal or sideways contexts use alphabetic;
vertical mixed or upright contexts use central. A subgrid uses its
ancestor's context on shared axes only. A lone baseline-aligned item
falls back to its own safe start (first) or safe end (last), not the
container's writing direction. Rebuild custom widget binaries after
this interface change.
`GridElement::block_baseline(last)` gives a host the first or last baseline
after layout, measured from the top (left in vertical writing) of the
margin box. The offset uses in-flow placement, before relative or sticky
movement. For a block-axis scroll container, the baseline is evaluated
at the initial scroll position and clamped to the nearest border edge if
outside the box. An empty result asks the host to synthesize the baseline.
Ordinary blocks supply their first/last contributing in-flow child's
line, skipping empty siblings. A block-axis scrolling block uses its
block-end margin edge for the default last baseline, subject to the
border clamp. Nested CSS Flex and Grid containers export their own
block-axis baselines. A subgrid also passes through alignment groups on
its shared axes. A group in the parent's first or last occupied row
takes priority even when all its members are inside that subgrid.
In CSS mode, if the first/last occupied row has no alignment group, the
first/last item in grid order supplies the baseline. An empty item with
no line still contributes its synthesized border baseline. To try the
editor's draft instead, set `GridTemplate::baseline_fallback` to
`GridBaselineFallback::prefer_natural` before building the Grid. This
skips items without lines until the whole edge row has been examined.
That is also the default of the GPUI-compatible builder. The switch
is a host layout policy, not a serialized CSS property.

Use `GridPlacement::content_baseline` (`first` or `last`) for a styled
item participating through its content: the alignment shim moves the
content inside the box, not the margin edge. This is distinct from
`GridAlign::baseline` and `last_baseline` on the item itself.
For a nested Grid, the template's own writing mode, direction, text
orientation and baseline content alignment are also used when aligning
it in its parent. There is no need to copy them into the placement.
Explicit item overrides win. Used padding is recomputed at layout time
and is never written back into the authored style.
A CSS Flex row or reversed row can also supply `FlexStyle::align_content`
to its parent Grid. For example, a 10px line sharing a first baseline
with a 30px box at its bottom gets 20px of additional block-start
padding. A column flexbox's cross axis is not its block axis, so it
doesn't participate in this form of content alignment.

[Baseline positions](https://www.w3.org/TR/css-align-3/#baseline-values)
accept both word orders. CSS output uses `baseline` or `last baseline`.
In the ambiguous `place-self:baseline last baseline` and `place-items`
equivalent, the parser preserves the canonical split: first on the
align axis, last on the justify axis.

The engine keeps `GridDistribution::normal` distinct from explicit
`stretch`. In a Grid or CSS Flex box that is itself a baseline-aligned
Grid item, the matching physical axis's normal or baseline content
distribution resolves to start (first) or safe end (last) before the
outer self alignment. This uses logical start and end even when the
Flex main axis is reversed.
When a sizing cycle forces positional fallback, normal distribution
is not overridden by the excluded baseline preference.
For ordinary Grids normal still stretches auto tracks.

The [group fallback](https://www.w3.org/TR/css-align-3/#align-by-baseline)
keeps participating lines together. For example, if two 20px boxes
have last baselines 4px and 18px from the top, a 25px row cannot fit
the 34px group. The boxes start at 14px and 0px, both baselines at
18px. Clipping their origins independently would lose the alignment.
Each spanning item is tested against its own area, including distributed
gutters. A coordinated content edge cannot supply negative padding.

For a percentage item in an intrinsic track the cycle test applies to
the item's size, even if its first line is at a fixed offset. Percentage
minimum/maximum limits that do not change the size in the unshimmed
area still allow an intrinsic shim. Independent tracks use the final
allocation, including reductions in a shared subgrid axis.

For effective CSS zoom use `cgpui/ui/grid_zoom.hpp`.
`zoom_grid_template(t, factor)` scales absolute track and gap terms;
fractions and percentage coefficients retain their meaning.
`unzoom_grid_tracks(used, factor)` returns the unscaled CSSOM track list.
The host must scale the input constraints, box dimensions and content
measurements by the same factor. These helpers do not zoom a widget tree.

## Draft Grid Lanes

`cgpui/ui/grid_lanes.hpp` exposes the draft algorithm for premeasured
items, separately from ordinary Grid. Use `GridCssProfile::lanes` to
parse the expanded auto-repeat grammar. For a non-lanes element in the
same draft syntax use `GridCssProfile::non_lanes`. Regular Grid syntax
remains the default.

```cpp
using namespace cgpui;
auto t = parse_grid_template("display:grid-lanes;grid-template-columns:repeat(auto-fill,max-content)",
                             {.profile = GridCssProfile::lanes});
GridLaneItem items[]{{{}, 30, 30, 30, 12}, {{}, 30, 30, 30, 16}};
if (t) {
  auto lanes = layout_grid_lanes(*t, items, {.available = 100});
  // Three 30px tracks; areas are returned in input order.
}
```

In the draft grammar, explicit `display:grid-lanes` or
`display:inline-grid-lanes` selects the lanes context. `grid-lanes`,
`grid-lanes-direction`, `grid-lanes-pack` and `fit-tolerance` set
`GridTemplate::lanes`. Normal direction uses rows only when there is a
row list but no column list. A normal tolerance resolves to one em. A
typed template without lane style uses the host's orientation, tolerance
and packing options. Use the lanes functions, not ordinary Grid layout.

The host supplies outer min/max contributions, stacking sizes and optional
grid-axis baseline distances. For content-dependent sizing set
`GridLaneOptions::intrinsic` instead of supplying a definite `available`.
`minimum` and `maximum` constrain the grid-axis content box and repeat
count; a minimum wins over a conflicting maximum. `stacking_extent` is the
other content dimension, used for reversal, alignment and percentage gaps.
The layout's `stacking_size` is the occupied range, not the box height.
Each area's `stacking_size` is the used size after alignment. For
premeasured items set `stacking_maximum` only on auto-sized stretchable
items (the maximum outer size, or the largest finite float if unbounded).
Stretch never changes the pre-alignment packing order or gap.
For self-alignment with normal stacking-axis content distribution,
`GridLaneOptions::last_edge` defaults to `GridLaneLastEdge::content_box`.
Use `occupied_range` for the editor's draft §6.4 end edge. This choice
does not change the packed sizes or the order of occupants.
This API returns logical areas, not painted widgets. Additional entry points:

- `grid_lane_ratio.hpp`: `layout_grid_lane_ratio` handles a preferred
  content-box ratio for shrink-wrapped non-replaced lanes. Resolve external
  percentages before supplying options and the stacking minimum.
- `grid_lane_container_baseline.hpp`: `grid_lane_stacking_baselines` takes
  natural and synthesized local baselines in input order. Only first/last
  occupants participate. The result is relative to logical stacking-start.
- `grid_lane_item.hpp`: `layout_grid_lane_boxes` computes used sizes for
  undecorated, non-replaced content with independent physical measurements.
- `grid_lane_image.hpp`: `layout_grid_lane_images` measures percentage-sized
  images with one automatic size. A grid-axis percentage resolves against the
  assigned lanes. A stacking-axis percentage needs a definite
  `stacking_extent` and can affect intrinsic track contributions.
- `grid_lane_subgrid.hpp`: `layout_grid_lane_subgrids` measures descendant
  contributions on a shared grid axis and returns the child layouts.
  Pass the same input item index in each request. The host must still
  provide stacking sizes; automatically placed subgrids do not inherit
  parent line names.
- `grid_lane_inheritance.hpp`: `layout_inherited_grid_lanes` shares a
  parent's assigned tracks with another lanes container, including logical
  reversal, gutter differences and physical insets. Recompute with updated
  insets after any change to reserved scrollbar space.
  For a Grid Lanes child of an ordinary Grid, pass the child's entry from
  `GridLayout::subgrids` to `layout_subgridded_grid_lanes`. Its shared-axis
  snapshot includes the signed track sizes, gap and placement names needed
  for packing; the serialized track list alone is insufficient.
  Alternatively, add a `GridElement` with explicit `display:grid-lanes`
  and a shared axis to an ordinary Grid. It measures children at the
  chosen track breadth while packing, feeds its stacking extent to the
  parent and positions its own descendants. This path requires an actual
  inherited axis; use the separate lane APIs for independent lanes.
- `grid_lane_geometry.hpp`: `grid_lane_margin_box` maps item geometry to
  physical content coordinates. `place_grid_lane_item` lays out and places
  a premeasured element at those coordinates with an optional offset.
  Pass nonnegative outer dimensions for placement. A sufficiently negative
  margin on a fixed-size item reduces its packing advance to the gap alone;
  its border box still paints and receives hits at its actual size, measured
  from the stacking start edge (including reversed flows).
  `grid_lane_containing_block` resolves an
  absolute descendant's containing block. `place_grid_lane_absolute`
  also lays out the item, accepting a content offset and an optional
  static anchor. Fixed positioning requires a supplied external containing
  block. `grid_lane_scroll_size`
  computes the scroll extent from the layout, padding and supplied boxes.
- `grid_lane_scrollport.hpp`: `layout_grid_lane_scrollport` handles two-axis
  `overflow:auto` for a definite content box with fixed, premeasured items.
  Provide physical padding and scrollbar sizes (`width` for the vertical
  scrollbar, `height` for the horizontal one; zero for overlays). Each call
  starts without reservations, recomputes tracks and placement after each
  required gutter, and returns the client and scroll sizes including padding.
  Wrapping, stretch remeasurement and descendant overflow need a host pass.

For undecorated lane boxes, preferred sizes include `min-content`,
`max-content`, `fit-content` and `stretch`. Physical auto margins absorb
positive free space before alignment. Relative insets affect the returned
margin box without changing packing. Percentages use the assigned lane
on the grid axis and the stacking extent on the other axis.

For a styled CSS Grid item, `layout_bounds()` retains the margin box.
Backgrounds, borders and the item's own hit area use its border box.
The default hidden-overflow clip for its contents uses the padding
box, excluding the borders. Descendants are already positioned from the
content edge. Negative margins can extend the visible box beyond the
layout rectangle.

## Host text and positioning

`grid_text.hpp` supplies `grid_anonymous_text` for contiguous text runs
and `grid_text_first_height` for a single-font first line. Pass
`GridTextScope` entries from the outer block down to the text's owner.
A grid container stops first-line and first-letter propagation; an item
can establish its own pseudo styles. To mix direct text and element
children, include `cgpui/ui/grid_content.hpp`:

```cpp
std::vector<cgpui::GridContent> content;
content.emplace_back("first ");
content.emplace_back("word");
content.emplace_back(std::make_unique<cgpui::StyledElement>(cgpui::Style{}));
content.emplace_back("last");
auto children = cgpui::make_grid_items(std::move(content)).value();
cgpui::GridElement box(cgpui::GridTemplate::css(), {}, std::move(children));
```

This creates three items in order: a label containing “first word”, the
existing element, and a label containing “last”. The host expands
`display:contents` and suppresses `display:none` first. Under normal
white-space processing adjacent text is joined before collapsing;
whitespace-only runs disappear. An optional `GridTextFactory` replaces
the default label. Its output must be non-null and in flow; generated
items get automatic placement rather than the factory's grid lines.

For sticky items set `GridPlacement::sticky` using `GridStickyPosition`
from `grid_position_offsets.hpp`. Supply the scrollport and optional
movement bounds in grid margin-box coordinates and relayout after a
scroll. Percentage sticky insets use the scrollport. For a relative
descendant in a block host, `grid_relative_offset` takes the final
containing-block size.

## Track sizing

`grid_cols(3)` or `grid_rows(3)` creates three fractional tracks. For mixed
tracks use `GridTrack::px(100)`, `percent(25)`, `auto_size()`, `fr(2)`,
`min_content()`, `max_content()`, `fit_content(240)`, `fit_percent(40)`,
or `minmax(minimum, maximum)`. Use a non-flexible minimum. Percentages are
in 0–100 units, not fractions. Fixed tracks may overflow; `overflow_hidden()`
clips paint and hit testing. The engine measures rows after resolving widths.

```cpp
using T = cgpui::GridTrack;
auto cards = cgpui::div().css_grid()
    .grid_cols({T::auto_fit(T::minmax(T::px(160), T::fr()))})
    .grid_auto_rows({T::auto_size()})
    .grid_auto_flow(cgpui::GridAutoFlow::row_dense)
    .gap(12)
    .child(cgpui::div().h(80))
    .child(cgpui::div().h(100))
    .build();
```

- `repeat(n, track)`, `auto_fill(track)` and `auto_fit(track)` repeat one
  track. The repetition count uses the definite size, then a definite
  maximum (round down), then a definite minimum (round up), otherwise
  one copy. Only `auto_fit` collapses empty tracks and gutters.
- For groups use `GridTemplate::column_repeats` or `row_repeats`. Each
  `GridRepeat` inserts its pattern before a zero-based base-track index.
  Supply `count` or `mode = GridTrack::Repeat::fill` / `fit`. Adjacent
  pattern copies share a line. Use only one automatic repeat per axis.
- `grid_auto_cols({...})` and `grid_auto_rows({...})` supply cyclic sizes
  for implicit tracks. Before the explicit grid the pattern runs backward.
- Use `column_gap` and `row_gap` for logical pixels, or the template's
  `column_gap_percent` and `row_gap_percent` for percentages.
- Use `min-content`, `max-content` or `fit-content` with `inline-size` and
  `block-size`, or set `GridTemplate::inline_sizing` and `block_sizing`
  independently. On the block axis, the `min-content` and `max-content`
  keywords behave like `auto`. `display: inline-grid` selects shrink-to-fit
  sizing; CGPUI does not supply a browser inline formatting context.
  Logical `min-inline-size`, `max-inline-size`, `min-block-size` and
  `max-block-size` take intrinsic keywords or their initial values.
  Use native style limits for absolute container bounds. A maximum on
  an auto-sized block limits its box, not the individual intrinsic rows.
- In CSS mode `min_w(0)` suppresses a content-based automatic minimum,
  while `w(0)` specifies an actual zero width. The corresponding height
  setters work the same way.

## Placement and alignment

[`justify-items: legacy`](https://www.w3.org/TR/css-align-3/#propdef-justify-items)
takes the parent’s computed legacy position if one exists; otherwise it
computes to `normal`. The same applies to the initial value. Both
`legacy right` and `right legacy` declare the position. For independently
parsed templates pass `parent.computed_justify_items()` through
`GridCssContext::inherited_justify_items`; ancestor-based computed queries
already carry the context. Legacy does not apply to `align-items` or
individual self alignment.

Use `col_start(2).col_end(4)` for columns 2 and 3. Negative indices count
from the final explicit line, 0 is automatic, and endpoints are exclusive.
Use `col_span(2)`, `row_span(3)`, `col_span_full()` or `row_span_full()`.
Line names live in `column_names` and `row_names`, one list per expanded
line. Select occurrences with `col_start("panel", 2)`, `row_end("edge", -1)`
or `col_span("stop", 2)`. An area also defines *name*-start and *name*-end
lines. Use `valid_grid_areas(rows)` to reject a malformed matrix before
building it. A nonrectangular area declaration is ignored. Dots denote holes.

`GridAutoFlow` offers `row`, `column`, `row_dense`, `column_dense`.
Explicitly placed children may overlap. `grid_order(n)` changes placement
and paint/hit ordering within a stacking level and phase, not source order.
At level zero a positioned child or an explicit `z_index(0)` paints above
ordinary in-flow items. Hit testing and events use the reverse paint order.
Use `Element::set_grid_placement` for already built widgets.

`GridPlacement::z_index` is an optional integer. CSS `auto` leaves the
native layer and z-index in effect; an integer overrides them. In
particular, `z-index:0` isolates a Grid item's descendants even for a
static item. A later builder `.z_index(n)` replaces the CSS override.
With the default native style, a relative item with `z-index:auto` is
positioned but does **not** isolate its descendants. A descendant at
level 3 can then paint above a sibling of the item at level 1. For ties,
the descendant participates at the outer item's order-modified position;
the inner Grid's order values do not reorder the outer siblings.

By default an absolute child is positioned against the grid area. With
both lines auto in an axis, use the local padding edges. With one real
line and a trailing auto, use the padding edge of the scrollable area
including the Grid and its in-flow margin boxes. For two 80px columns
in a 100px container, `grid-column:2 / auto` therefore gives a containing
block 80px wide, even if there are no in-flow children. Transforms,
relative shifts, overflow of descendants and absolute siblings can
increase final scrollable overflow but do not feed back into that area.
See [§10.1 and the WPT differences](grid-wpt-assessment.md#scrollable-padding-edge).

When a different box
establishes the containing block, pass `GridPlacement::external_containing_block`
relative to the grid's margin box. Percentages reference that box; two
auto insets on an axis use the grid content box for static alignment.
For example, if the static content spans x = 20–50 in a 200px containing
block, the available inline size for an auto-width child in LTR is 180px
at start, 50px at end and 70px at center. An explicit `width:50%` instead
resolves to 100px in all three cases. With explicit insets, intrinsic
limits and `stretch` use the remaining available space, but percentages
still refer to the original area. For a 150px-wide containing block and
two 40px insets, `min-width:stretch` gives 70px and `min-width:100%`
gives 150px. A nested absolute Grid uses its own inline fit-content
size when both insets are auto, including in vertical writing. Its
placement does not establish shared tracks. For an ordinary non-replaced
box between definite insets, normal alignment stretches the auto size
before distributing auto margins. With both sizes automatic, all insets
definite and a preferred aspect ratio, the inline size drives the block
size instead of independently stretching both.

With two definite insets and no auto margins, a non-normal default
position has [automatic overflow protection](https://www.w3.org/TR/css-align-3/#overflow-values).
In an 80px container with left and right insets of 10px and 30px,
a 65px-wide item with `justify-self:center` starts at 0px, not −2.5px.
`unsafe center` preserves −2.5px. In the typed API use
`GridPlacement::unsafe_justify_self` or `unsafe_align_self` to distinguish
explicit unsafe from an omitted modifier. Builder setters clear the
previous modifier on the axis they replace. With exactly one automatic inset,
[Position §5](https://www.w3.org/TR/css-position-3/#abspos-alignment)
instead uses the stronger inset. The static position is resolved separately.

An absolute child has no peers for baseline alignment. With two auto
insets, the static position therefore resolves `baseline` to
`safe self-start` and `last baseline` to `safe self-end`, including
when inherited through the Grid's item defaults. A 10px LTR subject in
a 30px RTL Grid starts at x=0 or x=20 respectively. This is different
from choosing the Grid's own start and end. Overflow safety is applied
after measurement. The grid lines can narrow the alignment area, but not
the [original containing block](https://www.w3.org/TR/css-position-3/#original-containing-block)
used to limit overflow. For a 2px track at x=30 within a 62px padding
box, a 6px LTR subject can still end-align at x=26. In a scroll
container the reachable side follows the original containing block's
direction, even when an inner Grid or block provides the static position
in the opposite direction.

A custom styled item can implement `GridPositioningHost` from
`cgpui/ui/grid_positioning_host.hpp` to expose a direct absolute child's
local static position. The ancestor grid resolves the child's grid lines
after layout without adding any implicit tracks. Return `std::nullopt`
to keep the item's own positioning instead.
For a nested CSS Grid or subgrid, call `set_static_grid_item(true)`
when its direct absolute children use the enclosing Grid as their
positioning context. Axes with both insets auto still use the nested
content box for static alignment. A positioned, sticky, transformed or
independent nested grid keeps its own context. The default is local
positioning. With both insets definite, `start` and `end` follow the
containing Grid. `self-start` and `self-end` use the child's writing
mode, direction and text orientation, inherited from the inner Grid
unless overridden. Shared track breadths are nonnegative, but an inset larger
than an edge track does not move the adjacent lines.

For horizontal CSS grids (LTR or RTL), use `.relative()` or set
`GridPlacement::relative_container` on a plain `StyledElement` to
establish the containing block for positioned descendants. They use
its final padding box, even through static block wrappers. In the absence
of a nearer containing block, the Grid resolves an absolute descendant's
lines and percentage sizes. An ordinary block with both insets auto on
an axis supplies the static position instead: its full content width
and zero height at the hypothetical in-flow position. This follows the
block's direction, even if it differs from the containing Grid. With
two definite insets, `start` follows the containing block and
`self-start` follows the subject.

An intervening static item's `overflow:hidden` clips ordinary contents
but not an absolute child positioned against an ancestor Grid. Raising
the item's z-index does not make it that child's containing block. A
relative item does establish one, so its clip applies. This distinction
applies to painting, hit tests and propagated scroll extents. Fixed boxes need an explicit external
viewport. Vertical block flow, custom widgets, transformed boxes and
independent nested layout contexts must supply their own descendant layout.

Use `justify_items` / `align_items` and item-level `justify_self` /
`align_self` with `GridAlign`. `grid_auto_margins({.left = true})` takes
the free space on the left. Use `justify_content` and `align_content`
with `GridDistribution` to distribute remaining track space. `rtl` and
`writing_mode` in the template control the logical grid axes.

## Subgrid

```cpp
auto aligned = cgpui::grid().w(360).grid_cols(3).column_gap(12)
    .child(cgpui::grid().subgrid_cols().col_span_full()
        .child(cgpui::div().h(24))
        .child(cgpui::div().col_span(2).h(24)))
    .build();
```

Use `subgrid_cols()`, `subgrid_rows()` or both on a grid item. The
shared axis inherits the parent's spanned tracks, line names and gaps.
Local names are additive. A different gap centers local gutters over
parent gutters. Descendants can contribute to the shared track sizes.
Out-of-range placements are confined to the shared range. A locked
item placed beyond a shared axis does not grow the automatic wrap
boundary. Later items see the cells occupied after clamping, including
when a dense search restarts at the first track. A same-line in-flow
placement drops the end line before computing the automatic span.
For local name repeats, fixed repetitions on either side of an
`auto-fill` reserve their lines before expansion. Each empty `[]` also
uses a line; adjacent sets in a name repeat are not merged.
Area-generated line names are clipped to the overlap on each shared
axis. For example, a columns-only subgrid in a later row can still use
the parent area's column names. This also applies to local area strings:
an area completely outside the shared columns can still name rows,
including rows shared with a further descendant.
Explicit and area-generated names are
available for placement but inherited names are not serialized as local.

## Containment, scrolling and host boxes

The Grid parser and `serialize_grid_css(GridTemplate)` preserve `contain`
and `container-type` independently. In particular, saving and reparsing
`grid-template-rows:subgrid; contain:layout` keeps the declared subgrid
but does not re-enable sharing. `grid_css_value` returns specified keyword
lists in canonical order; computed queries shorten `layout style paint`
to `content` and `size layout style paint` to `strict`. Neither longhand
inherits by default. Supported container types are `normal`, `inline-size`
and `size`.
Size containment measures the affected dimensions and their intrinsic
limits as if the grid had no children, then lays out the actual items.
Layout or paint containment, or a size query container, establishes an
independent formatting context. The declared `subgrid` flag remains set;
`GridTemplate::shares_axis(true)` checks column eligibility before the host
assigns parent tracks. Paint containment also clips descendant painting,
hit testing and propagated overflow. Hidden overflow alone does not turn
off subgrid participation. CGPUI does not evaluate CSS container queries.

`parse_grid_template` and `parse_grid_placement` accept `overflow`,
`overflow-x/y` and the logical `overflow-inline/block` longhands.
An explicit placement pair overrides a nested Grid's template pair;
if neither sets overflow, the host's `Style::overflow` applies.
[`GridOverflowAxes`](../include/cgpui/ui/grid_overflow.hpp) stores the
specified physical pair. With a scrollable opposite axis, `computed()`
converts `visible` to `auto` and `clip` to `hidden` per the
[published Overflow 3 text](https://www.w3.org/TR/2025/WD-css-overflow-3-20251007/#overflow-properties).
Alone, `overflow:clip visible` clips x only and preserves the automatic
minimum. The existing `scrollable_x/y` flags override the per-axis sizing
and baseline policy for host-provided boxes, not their paint clip.
CSS declarations do not allocate platform scrollbars or handle scrolling
input. For classic gutters and scrolling, pass the computed scrollable
pair to the host APIs below.

- `grid_scrollport.hpp`: `layout_grid_scrollport` computes an ordinary Grid
  layout with automatic, forced or hidden scrollbars. Supply gutter sizes
  and a signed physical scroll offset. Use the returned client rectangle
  and clamped offset for clipping and translation; the host paints the
  stationary frame and scrollbar chrome.
- `grid_subgrid_scroll.hpp`: `reserve_subgrid_scrollbars` folds the resolved
  scrollbar space into the child edges before projection. Pass the original
  style and the previous overflow decision on each automatic pass.
- `grid_fieldset.hpp`: `GridFieldsetElement` supplies the anonymous Grid
  content box of a fieldset without a rendered legend. Supply the resolved
  outer style; this is not a complete browser form control.
- `image_source.hpp`: `ImageSource::with_intrinsic_size` accepts optional
  natural dimensions and ratio independently of the renderer's texture.
  An omitted natural dimension is different from an explicit zero.

## Used tracks and fragments

`GridElement::layout_grid(input)` performs layout and returns an owned
snapshot. Use ordinary `layout(input)` when no snapshot is needed.
Track sizes and offsets follow logical order. `resolved_css()` includes
implicit tracks and collapses adjacent line-name sets; for a subgrid
it returns only local line names, with empty sets for unnamed lines.
It serializes CSS identifiers with escapes. To query the corresponding
shorthands call `snapshot.resolved_template_css(source)` or
`snapshot.resolved_grid_css(source)` with the original `GridTemplate`.
Both combine the **resolved** lists, including implicit tracks. The
result can be a successful empty string if no single shorthand preserves
all longhands, e.g. a template with area strings and extra implicit rows.
The original typed template, a computed-value query, and queries on a
default-constructed `GridLayout{}` retain the declared repeats.
Area rows serialize with one space per separator and one dot per null
cell, independent of whitespace or dot runs in the input.
Read `snapshot.subgrids` for shared axes in their parent context rather
than laying out the child as a standalone root.

For paginated hosts, set `grid_breaks({.before = GridBreak::force})`,
`grid_breaks({.avoid_inside = true})`, or parse equivalent break properties.
The legacy `page-break-before`, `page-break-after` and `page-break-inside`
declarations share priority and source order with their modern longhands.
In particular, `page-break-before:always` means `break-before:page`, not
`break-before:always`: it does not force a column break. Reading a
legacy property returns an empty string for an unrepresentable value.

`snapshot.fragments(page_extent)` returns content clips, block offsets and
remaining extents in logical pixels. `row_breaks.front()` and `.back()`
are the break requests propagated to the host. For a partially occupied
page use `snapshot.fragments(page_extent, first_extent, host, columns_axis)`.
`first_extent` is the remaining space, in [0, page_extent]. A leading
empty clip asks the host to defer the grid to the next fragmentainer.
Gutters at a break are skipped, not painted at the top of the next page.
Use `GridFragmentainer::page`, `column` or `region` to resolve targeted
breaks. `break_points(host, columns_axis)` returns those effective
requests. `container_breaks` holds the Grid's own requests. `item_breaks`
retains authored keywords and propagated edges from nested Grids and
plain blocks. A plain block propagates its first in-flow child's
`break-before` and last in-flow child's `break-after`, recursively.
An absolutely positioned sibling does not count. When a plain wrapper
contains a Grid, its placed first and last tracks can contribute edge
requests, subject to containment and the relevant break axis. These requests are
combined at layout time, not copied into the item's authored style.
A first-track before request and a last-track after request propagate
to the corresponding outer boundaries. Propagated entries specify a
`GridBreakAxis` so orthogonal children affect the correct physical axis.
The default axis is rows; select columns for an orthogonal host. The application is
responsible for clipping and translating the continuous layout; this
does not independently reflow child text in each page.

Layout containment stops forced edge breaks from propagating out of
the Grid but permits forced breaks between its tracks. Full size
containment (`contain:size`, `contain:strict` or `container-type:size`)
instead makes the Grid monolithic. Its own outer breaks still apply;
descendants cannot request breaks. A monolithic root moves to a fresh
page if necessary. If even that page is too small, the host gets
graphical slices with continuous track positions and intact gutters.
Nested monolithic Grids are opaque items. Inline-size containment alone
does not make a Grid monolithic.

In a page context, `left`, `right`, `recto` and `verso` may require **two**
breaks. The extra page has a zero-length clip and consumes no source
content. The default sequence starts on recto (right for left-to-right
progression, left for right-to-left). Include
[`grid_page_sequence.hpp`](../include/cgpui/ui/grid_page_sequence.hpp)
and use `grid_page_fragments(snapshot, 100, 60, sequence)` to supply the
host's actual spread. For example,
`GridPageSequence sequence{.first_recto=false, .recto_left=true};`
starts on verso, a right page in a right-to-left document.
`grid_page_sides(snapshot)` gives the winning side or `automatic` at each
line. The enclosing host handles the two outer edge requests. Set
`GridFragmentContext::sequence` to use the same spread for parallel
item flows. A skipped page in one flow does not force a sibling to skip it.

For breaks **inside** nested Grids or horizontal block stacks, include
`cgpui/ui/grid_fragment_flow.hpp` and call
`layout_grid_fragment_flow(root, input, {100, 60, GridFragmentainer::page})`.
This example gives a full page 100px and 60px remaining on the first page.
The result contains the continuous snapshot plus per-item `slices`.
Starting at the root, follow `child_index`, then each index in
`descendants`. Use `paint_grid_fragment_slice(root, slice, list)` from
[`grid_fragment_paint.hpp`](../include/cgpui/ui/grid_fragment_paint.hpp)
before changing the tree or laying it out again. It clips the source
in continuous root coordinates and excludes positioned descendants
with their own slices. A `decoration_box` can also change just the
wrapper's border box for this slice. Calling the wrapper's `paint()`
directly can paint exported children twice or grow the background
into an overflow-only fragment. The host translates the clip's logical start to
`offset` on `page_index`, orders the layers, paints intermediate Grid
decorations and handles extra background fills. Check both the layout
and paint `Result`s. A forced break does not split
parallel siblings. An automatic row can grow to accommodate a continuation;
a fixed row retains its height and the continuation can overflow it.
A fixed or maximum item size also limits growth of an automatic row.
Use `content_extent` and `overflow_extent` to distinguish consumed space
from parallel overflow. These are flow measurements, not visual bounds.
Relative positioning shifts every fragment's destination `offset` and
source clip, including through nested Grids, without changing page
selection. A sticky item needs a scrollport and a directly fixed child
needs a page host; the planner rejects both.

To paint the root box, first call
`paint_grid_fragment_background(root, flow, context, page_index, list)`
with the same context. It paints only the joined background and other
box decorations under the page clip, never the children. Translate the
logical page start (page index times the effective page size measured
from the original start edge) to the destination. A deferred first
page or a page containing only descendant overflow has no root ink.
This helper does not paint intermediate Grids or repeat decorations.
The plan charges the root's used border and padding once. The logical
start edges precede the first track and the end edges may occupy a page
with no child slices. Iterate `page_count`, not just the child pages.
For example, with 100px pages a 100px row followed by 10px of bottom
padding needs a second page for the final 10px of background. Root
margins remain a host responsibility.

For a clipping ancestor outside the Grid, set `context.clip_extent`
to the available length from the initial destination, not a page count.
It clips the destination slices and fills and limits `overflow_extent`
and `page_count`. It does **not** set the Grid's height. For example,
a 510px Grid inside a 300px clipping block still has 510px of continuous
content, but generates only three 100px columns. Pass a finite nonnegative
length or leave the field unset for unbounded visible overflow.

The flow API follows direct, in-flow Grid children recursively. They
must share the progression and have undecorated block edges. A Grid's
tracks can overflow its used size. For example, a 300px row centered
in a 200px Grid starts at −50px in the first fragment, not on an
earlier page. On 100px pages it reaches page three if visible.
`overflow-y:clip` in horizontal writing trims it to two pages without
resizing the source row. Clipping uses the Grid's padding edges on
the affected axes, including for nested Grids, shifted slices and
their extra fills. This does not implement scrolling.

A built-in horizontal `div()` stack uses
its laid-out block boundaries, including those inside plain wrappers.
When all in-flow children are atomic inlines (`.flex_item({.inline_block=true})`),
the host supplies one child per line. Use `.grid_breaks({.widows=3, .orphans=1})`
or parse these properties with `parse_grid_placement`. Both are inherited
positive line counts, initially 2: `orphans` sets the minimum before
the cut and `widows` the minimum after it. The planner can relax
these minima before discarding an avoided break. They do not apply to
ordinary sibling blocks. An empty atomic inline can supply a baseline
at its bottom margin edge instead of the enclosing item's bottom.
This does not lay out mixed inline content or rewrap text.
The stack stays the paint source. A Grid behind a wrapper contributes
its outer requests, not its internal row cuts. Other widgets and Flex
items are opaque. Pagination uses the
continuous track sizes, including percentages and fractions; it does
not resolve them against the page size. Leading and trailing alignment
space provide class C break opportunities. A track larger than a full
page can split across pages. An oversized intrinsic track with plain
block items can start in the remaining space instead of deferring
to another equally short fragmentainer. Forced breaks and matching
avoidance still take precedence. Before dropping an avoided row boundary
the planner checks whether a break inside a single-row item fits alongside
its peers. A zero-size track that fits on a full page stays on that page
at `offset == page_extent`, unless a break is required before it.
An item may span several tracks. Its logical end can overflow the area:
the excess fragments in parallel and does not move the next fixed row.
An unbroken span keeps its internal gutters. At a cut the gutter disappears; a
stretched opaque box skips that strip, while a fixed-size item keeps
its entire source. A nested continuation can grow the last track in
its span if that track has an intrinsic minimum or an auto or flexible
maximum on an indefinite axis. A fixed or inherited final track allows overflow.
This is a policy, not a unique fragmentation algorithm required by §13.
In a column host, an oversized track occupied entirely by size-contained
single-track blocks covering its length can overflow in one piece.
The next row resumes in the next column, even if an overflowing slice
is taller than one column. A spanning or breakable peer prevents this
shortcut. In paged media these boxes are sliced graphically.
At a forced parent cut, the nested Grid uses the last allowed track
boundary that fits, unless an earlier forced child break intervenes.
The child keeps its own gutter geometry. If no break fits before a
forced parent cut, an intact first run or later continuation can move
past that cut without moving previously placed fragments or siblings.
Projection can still fail if it needs a break inside an indivisible
child track on a full intervening page. Check the returned `Result`
rather than assuming arbitrary clipping.

Direct absolutely positioned children do not size the tracks or force
breaks in normal flow. The planner uses the final line positions after
breaks and track growth, reapplies alignment on the fragmented axis,
then slices the positioned box independently. An empty track can cross
a page boundary without pushing the box to the next page. A host-supplied
`GridPlacement::external_containing_block` normally fragments too. Set
`context.external_unfragmented = true` on the `GridFragmentContext` when
that block is outside the fragmentation context: its subject gets one clip
which may extend beyond the page. This flag applies to all such external
boxes in the request.

In horizontal CSS Grids, an absolute descendant also gets independent
slices through a chain of plain static blocks. The Grid must supply its
containing block. The traversal stops at a new containing block, a
transform, a custom widget or a nested Grid. With both insets automatic
in the fragmented axis, the hypothetical position moves with the
wrapper's flow. For example, if a break pushes a preceding 20px block
to the next page, the static rectangle after it is now 20px into that
page. The positioned box can extend beyond the wrapper. An explicit
inset instead uses the final Grid lines. A wrapper's inherited direction
still matters for `self-start` and `self-end`.

An empty plain absolute box can change size after a break. Percentages
in preferred sizes and min/max limits use the final area **before**
subtracting insets. Stretch uses the remaining space. For example,
when a 70px area grows to 100px, `top:10px;height:50%` yields 50px of
background: 35px from the continuous source plus a 15px fill. This
does not relayout positioned contents, ratios or intrinsic size keywords.

For a plain single-row stack, the extent of its in-flow children can
exceed its own used height. This existing overflow runs in parallel:
for instance a 200% child of an 80px stretched block can reach 160px,
but it must not repeatedly increase the percentage basis. A negative
start margin of an item or its first in-flow block can put the first
clip above the start of its own page, not on the preceding page.

When a break leaves free space or a single growable track gets taller,
`background_fills` describes
extra **solid background only** strips for plain blocks. For each strip,
use `slices[fill.slice_index]` to identify the item and its cross-axis
bounds. Paint the same background at `fill.offset` for `fill.extent` on
`fill.page_index` in that item's painting order. Do not paint the children
again. For instance, a 30px block followed by a 50px block forcing the
next 100px column needs a 70px fill after the first clip. An empty
stretched peer with an 80px source needs 20px in that column and 50px
in the next. A fixed-height 80px peer needs no extra paint.
For a 200px stretched box in a fixed row with 50px, 100px and 100px
lines, the first column gets a 50px background fill. The second ends
the background. The third still paints the complete last line unless
the item's overflow is clipped. The same rule cuts the background 25px
into that last line for a 225px box. This is
not a general implementation of fragmented borders, images or margins.

See [specification coverage and validation](grid-conformance.md) before
relying on browser-equivalent behavior.
