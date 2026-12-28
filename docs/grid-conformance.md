# CSS Grid: implementation and validation

**Status: partial, not W3C conformance.** CGPUI is a native C++ layout
engine. The target here is [CSS Grid Level 1](https://www.w3.org/TR/2025/CRD-css-grid-1-20250326/)
and [Level 2](https://www.w3.org/TR/2025/CRD-css-grid-2-20250326/) (26 March
2025 Candidate Recommendation Drafts). Use [CSS mode](grid-layout.md);
the GPUI-compatible mode deliberately has different initial values.
The strict inventory also lists Level 3 drafts separately. They are not
silently treated as Level 1 or Level 2 passes.

| Level 2 | Native behavior exercised | Outstanding scope or verification |
| --- | --- | --- |
| §§4–6 boxes and items | Block-like and shrink-to-fit inline sizing, anonymous items from text runs, intrinsic size keywords, order-modified placement, z-index, nested stacking and clipping in paint/hit tests, explicit zero sizes, image ratio transfer and auto minima | Host supplies box-tree order. No DOM or full surrounding inline formatting, CSS stacking or scrolling model. Native text and image sizing are not general browser replaced-element sizing. |
| §7 tracks and templates | Explicit/implicit lists, percentages, fractions, intrinsic functions, repeats with min/max constraints, areas, gap math, resolved track lists, typed interpolation | Partial CSSOM-style queries, no full browser or animation runtime. Deferred min/max/clamp length-percentage comparisons are supported; not all CSS math, name lists, CSS units or shorthand serializations are implemented. |
| §8 placement | Four flows, negative lines, named occurrences and spans, area-generated names, overlap, implicit tracks before and after the explicit grid | Not all conflict, invalidation or extreme placement combinations are verified. Resource bounds apply below. |
| §9 subgrids | Either or both axes, inherited names and clipped areas, local name repeats, reversed and orthogonal axes, shared gaps, inset feedback, hypothetical edge items, nested baseline groups on both axes | Mixed writing-mode intrinsic cycles, baseline synthesis and fragmentation across nested grids are not exhaustively implemented or tested. |
| §10 positioned descendants | Explicit zero vs auto offsets, stretching between insets, relative offsets, line-based and external containing blocks, inline anchors, nested Grid and horizontal block static rectangles, padding fallback without creating tracks | No browser viewport, general vertical block flow or complete CSS Positioned Layout static-position / scrollable overflow model. Custom widgets own their descendant layout. |
| §11 alignment | Track distribution, normal/stretch, self alignment, physical left/right in RTL, safe positioning, auto margins, orthogonal first/last baselines, percentage margins and padding | Vertical typography, combined alignment and all Box Alignment fallbacks are not exhaustively covered. |
| §12 sizing | Single- and multi-track intrinsic contributions, staged growth limits, nested cross-axis feedback, flex freezing, fractional sums below one, re-resolution of cyclic percentages, width-dependent rows | Native text minimum uses grapheme advances with whitespace and hyphen breaks, not full CSS Text / Unicode line breaking. Cross-axis dependent measurements, complex spanning items and arbitrary custom widgets need differential testing. |
| §13 fragmentation | Row or orthogonal column breaks, partial first page, gutters across breaks, target-specific force/avoid rules, nested edge propagation, oversized-track splitting, parallel Grid and block flows, atomic line limits, positioned slices, overflow clips and solid background strips | The host must consume the plan. No general paged or multicolumn rendering context, forced breaks inside arbitrary widgets, or fragment-specific text reflow. §13.1 is an informative sample algorithm. |

Outside the pinned checks, `grid_calculation_test` covers percentage-dependent
comparisons in explicit tracks, automatic repeats, gaps, intrinsic sizing,
zoom and interpolation. `grid_item_math_test` covers item sizes and edges.
With `min(25%, 60px) max(10%, 30px) clamp(30px, 50%, 80px)` and a gap
of `clamp(5px, 5%, 12px)`, CGPUI and Chrome 158 both returned 20/30/40
with gap 5, 50/30/80 with gap 10, and 60/40/80 with gap 12, at widths
80, 200 and 400px respectively. These additional probes are not counted
as WPT passes. `grid_css_legacy_test` separately checks grammar, inherited
defaults, serialization and placement of legacy justify-items.
`grid_clamp_bounds_test` checks the optional limits in
[CSS Values §10.2](https://www.w3.org/TR/css-values-4/#comp-func).
CGPUI and Chrome 158 serialize `clamp(none, 2px, 50%)`,
`clamp(10%, 2px, none)` and `clamp(none, 5% + 2em, none)` as
`min(2px, 50%)`, `max(10%, 2px)` and `calc(5% + 2em)`, respectively.
The test also checks deferred track and gap percentages, typed item limits,
repeat counts, invalid middle operands and zoom.
An additional comparison used `grid-template-columns:clamp(A, B, C)`,
varying each operand over `1in`, `-10%`, `20px`, `0%`, `1em`, `3rem`,
`5% + 2px`, `min(10%, 20px)`, `min(2em, 3em)`, `calc(1em + 40%)`
and `0px`, with `none` also allowed for A and C. All 1,584 specified
values matched Chrome 158. Computed strings on a non-Grid box differed
in 150 cases with zero terms, including 24 with an omitted bound.
For example, CGPUI retains `max(96px, 0%)` for `clamp(1in, 0%, none)`;
Chrome returned `calc(96px)`. In a separate layout check on a 100×100px
Grid, the used column sizes matched for all 1,584 cases.
`grid_css_eof_test` covers end-of-input recovery, including numeric
variable substitution. `grid_css_baseline_position_test` checks both
keyword orders and shorthand serialization. `grid_css_precision_test`
distinguishes CSSOM rounding from actual track sizing.
`grid_css_extrema_test` exercises [CSS Values §10.10.1](https://www.w3.org/TR/css-values-4/#calc-simplification):
combine known operands of a variadic minimum or maximum at the first
comparable operand. For `max(60px, 70px, 20%)` both specified and computed
values are `max(70px, 20%)`; Chrome 158 kept all three arguments. Relative
lengths become comparable to absolute lengths only at computed-value time.

`grid_css_hypot_test` covers [CSS Values §10.5](https://www.w3.org/TR/css-values-4/#exponent-funcs)
in line numbers, repeat counts, automatic repeats, tracks, item edges,
gaps and zoom. `hypot(20px, 30%, 60px)` stays unresolved until the
percentage basis is known. At 100px both CGPUI and Chrome 158 give 70px.
The single-component form takes the absolute value of a signed length;
mixed dimensions such as `hypot(2px, 3)` are invalid.

`grid_css_quotient_test` exercises [CSS Values §10.9](https://www.w3.org/TR/css-values-4/#calc-type-checking)
for division by lengths and deferred numbers. In the
[pinned CSS Values examples](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-values/clamp-length-computed.html),
with a 20px em and a 10px rem, the Grid column equivalents of
`clamp(1000px, 1em / 1rem * 1px, none)` and
`clamp(1600px / 1em * 1px, 1em / 1rem * 1px, none)` give 1000px and
80px. These supplemental examples are not part of the Grid inventory.
A percentage divisor can be zero at layout time: `20% / 10%` in a
length calculation cannot always be replaced by 2. Compound dimensions
such as squared lengths and unrestricted infinities remain unsupported.

`grid_css_absolute_math_test` checks [CSS Values §10.6](https://www.w3.org/TR/css-values-4/#sign-funcs)
in repeat counts, placement, track sizing, gaps and zoom. For widths of
40, 100 and 140px with a 16px em, `abs(25% - 1em)` gives 6/9/19px and
`calc(30px + sign(50% - 50px) * 10px)` gives 20/30/40px in both CGPUI
and Chrome 158. The [§10.13](https://www.w3.org/TR/css-values-4/#calc-serialize)
zero-term check retains both units in `calc(20% + 0px)`. Chrome instead
returned `20%` for a computed track on a non-Grid box.
`grid_css_stepped_math_test` covers [§10.3](https://www.w3.org/TR/css-values-4/#round-func)
in Grid lines, repeat counts, explicit and implicit tracks, margins and
gaps. It tests negative steps, ties, mixed units, zoom and a step that
becomes zero only after layout. For `calc(10px + rem(3px, 50% - 50px))`
at 100px the whole calculation becomes zero, not 10px.
The same holds for `calc(10px + mod(35%, 10%))` when the basis is
zero; at a basis of 100px it gives 15px. The nested step cannot be
replaced by 5% before layout.

Separate checks compared the six operations (four rounding strategies,
modulus and remainder) on 15 signed decimal values and eight nonzero
intervals with decimal arithmetic. All 720 specified and 720 computed
margin values agreed. This is **not** browser parity. In a 90-expression
track sample (six values × three intervals × five operations), Chrome 158
differed on 28 specified and 28 computed reads. For example,
`round(down, 1px, 0.1px)` gave 0.9px in Chrome, not 1px. CGPUI
uses round-trippable decimal operands where they fit an exact common
integer scale. It does not round operands to CSSOM display precision:
`round(up, 0.3px, 0.1px)` and `round(up, 0.30000004px, 0.1px)`
produce 0.3px and 0.4px respectively. The underlying inputs remain
single precision; this is not arbitrary-precision arithmetic.

Additional native regressions, **not part of the pinned counts**:

- [§6.2](https://www.w3.org/TR/css-grid-2/#grid-item-sizing):
  `grid_item_fit_test` covers auto fit vs. stretch for blocks, Grid and
  inline-grid, including zero offers, percentage caps, orthogonal children
  and eight nested levels resized between narrow and wide areas.
  `grid_ratio_fit_test` checks non-stretched auto sizes with a preferred
  ratio in horizontal blocks and horizontal/vertical Grids. For a centered
  2:1 block or Grid with 100×20px content in a 40px column, both CGPUI and
  Chrome 158 produced 100×50px at x=−30. With a 70px width cap they
  produced 70×35px. With 100×90px content the automatic block minimum
  raised the height to 90px, but `min-height:0` preserved the 50px transfer.
  In a 60px column, `width:60px`, `width:100%` and `justify-self:stretch`
  each supply the same definite width for a 2:1 item with 90px of
  content. Both an ordinary block and a nested Grid gave row and item
  heights of 90px, 50px with `max-height:50px`, and 30px with
  `min-height:0` or a scrollable vertical axis. Chrome 158 agreed in all
  24 cases. Native tests cover both `scrollable_y` and `overflow:auto`.
  `grid_ratio_normal_test` distinguishes normal block sizing from
  explicit stretch for non-replaced items with a preferred ratio
  ([Sizing §4.4](https://www.w3.org/TR/css-sizing-4/#aspect-ratio-size-transfers)).
  In a 60×40px area, an empty 2:1 box with `max-height:20px` measures
  40×20 under normal alignment and 60×20 under explicit inline stretch.
  With `height:100%` instead, normal alignment gives 80×40. The test
  includes both writing axes, padding, content minima and relayout.
  `grid_ratio_cyclic_test` checks [Grid §12.1](https://www.w3.org/TR/css-grid-2/#algo-overview)
  and [Sizing §5.2.1](https://www.w3.org/TR/css-sizing-3/#cyclic-percentage-contribution).
  With a 40px stretched block size and 100px of unbreakable inline
  content, a 2:1 item's `inline-size:50%` contributes 100px to an
  auto column, not the 80px ratio transfer. Its final inline size is
  50px. The same column with `calc(10px + 0%)` yields a 10px item.
  `grid_ratio_row_fit_test` checks the other pass: a 100px fitted
  inline size drives the same row contribution as a definite 100px
  inline size. A 2:1 box with `place-self:start; block-size:50%`
  in a 60px column contributes 50px to a min-content row. Its final
  block size is 25px. With `block-size:auto`, 70px-tall content
  still grows the automatic row and the item to 70px.
  A separate Chrome 158 differential compared 120 styles of a 2:1
  block and nested Grid with 100×70px content for each of 16 track
  combinations (auto, fixed, minmax(auto, fixed), 1fr on either axis)
  in a 60×40px Grid. All styles matched for fixed tracks on both axes.
  Of 1,920 combinations, 24 still differed in track or item geometry,
  all with normal alignment: 16 with a height cap and 8 with two auto
  or flexible tracks. These browser differences are not WPT checks
  or normative adjudications. `grid_ratio_transfer_axes_test` repeats
  these 24 inputs for blocks and nested Grids, plus 12 controls.
  With a 20px height cap, [§6.6](https://www.w3.org/TR/2025/CRD-css-grid-2-20250326/#min-size-auto)
  caps the content size suggestion at 40px, so the column fits in 60px.
  With two auto tracks, the 70px automatic content floor is not a
  definite minimum that transfers back into the inline axis. The item
  measures 100×70px, versus 140×70px for an explicit `min-height:70px`.
- [§6.5](https://www.w3.org/TR/css-grid-2/#z-order): `grid_css_z_index_test`
  distinguishes an integer (including zero) from auto in parsing,
  serialization and inheritance. `grid_stacking_context_test` and
  `grid_positioned_layers_test` check painting, hit testing and event
  order through ordinary blocks and nested Grids. In a two-row Grid,
  forwarding a subgrid's absolute child to the outer Grid moved its
  rectangle from (80,50) 60×10 to (0,50) 30×10 without changing which
  box was on top. Both CGPUI and Chrome 158 painted the positioned child
  above the overlapping in-flow item. Against a sibling at level 1,
  a level-3 child wins with a relative parent at auto, but not at zero.
  `grid_stacking_clip_test` and `grid_stacking_overflow_test` distinguish
  stacking contexts from containing blocks ([CSS 2 §11.1.1](https://www.w3.org/TR/CSS22/visufx.html#overflow-clipping)).
  In both engines a 10×10 static Grid item at level 2 with hidden overflow
  still exposed its outer-positioned child at (20,20); a relative item did
  not. A forwarded child also retains its positioning Grid's overflow clip.
  With the direct sibling removed, a 40px absolute descendant of a
  clipped 10px item expands a 30px outer Grid's scroll extent to 40px
  only when that outer Grid is the containing block.
  `grid_overflow_padding_test` checks [Overflow §3](https://www.w3.org/TR/css-overflow-3/#overflow-properties)
  with margins and unequal borders, before and after moving the Grid.
  In a 40×30 margin box, 2px margins and top/right/bottom/left borders
  of 3/4/5/6px produce a 26×18 descendant clip at (8,5). The border
  still receives hits on the item itself.
- [§6.6](https://www.w3.org/TR/css-grid-2/#min-size-auto):
  `grid_transfer_minimum_test` checks the fixed track cap on the
  opposite-axis input to a replaced item's transferred minimum. In
  a 10px-wide Grid, a 20px row and an image of ratio 2:1 with
  `height:60px` give a 40px automatic column minimum but a 120×60 image.
  A `min-content` column instead measures 120px. An independent
  Chrome 158 probe with a 100×50 canvas reported 120px in **both**
  cases. Native tests include vertical writing, projection through
  a subgrid, fixed gutters, flexible tracks and explicit minimums.
  In a dual-axis subgrid, a 10px allocation in `minmax(0,1fr)`
  leaves the image's 120px minimum intact; `minmax(5px,20px)` caps
  it at 40px, not 20px. Changing the inherited 1px gap to 3px between
  two 8px maxima gives a 14px minimum for one row and 34px for both.
  `grid_css_overflow_test` and `grid_overflow_axes_test` check
  specified and computed overflow, inheritance across writing modes,
  automatic minima, clipping, hit tests and propagation to the parent.
  With 60×70px contents in a 30×20px box, the outer scroll extents
  for `clip visible` and `visible clip` are 30×70 and 60×20 respectively
  in CGPUI and Chrome 158, for both blocks and nested Grids.
  With `overflow:scroll clip`, the [7 October 2025 TR](https://www.w3.org/TR/2025/WD-css-overflow-3-20251007/#overflow-properties)
  computes the second axis to hidden. The [editor's draft](https://drafts.csswg.org/css-overflow-3/#overflow-properties)
  and Chrome 158 retain clip instead. A 90px child in a 30px-high Grid
  yielded a 30px automatic row in CGPUI without classic gutters and
  105px in Chrome with a 15px horizontal scrollbar.
- §§5.4, 7.2.3 and 7.3: `grid_template_limits_test` distinguishes
  **computing a template** from **limiting the used grid**. In 15,008px,
  `repeat(auto-fill, 4px) [mark] repeat(15000, 1px)` has two 4px
  tracks before `mark`, even though the tail is clipped at layout.
  Line 10,000 of `repeat(10000, [a] 1px [b]) [end]` retains `[b a]`,
  not `[b end]`. For named areas, equal widths and rectangularity
  are checked on the complete strings. Only layout clips the tracks.
- §7.2.3.2: `grid_repeat_precision_test` checks the largest count that
  fits a definite size or maximum, and the smallest that meets a minimum.
  In 54px, `60% repeat(auto-fill,20%)` fits exactly three tracks. Tests
  include both axes, percentage gaps, comparison functions, grouped
  tracks and adjacent representable sizes on either side of a boundary.
  Chrome 158 and CGPUI both counted 3 columns in the 54px case, 25
  for `repeat(auto-fill,4%)` in 27px and 2 for `repeat(auto-fill,40%)`
  with a 20% gap in 34px.
  `grid_repeat_decimal_test` additionally checks exact fits with
  fractional pixels, percentage formulas, gutters and scalar division.
  In 100px, `repeat(auto-fill,calc(100% / 3))` produces three tracks
  and `repeat(auto-fill,round(up,max(100%,1px) * 0.2,10px))` produces
  five. Auto-repeat uses a common denominator before floor or ceil;
  adjacent representable inputs are not made equal by a tolerance.
  The arithmetic is bounded: inputs are floats, small fractions can be
  retained exactly, and large intermediate values fall back to double.
  A local 100px sweep matched decimal counts for 10,971 distinct
  track lists plus 53,892 product and quotient cases. This is separate
  from WPT and does not establish browser parity.
- §7.2.3.3: `grid_interpolation_sections_test` compares fixed repeat
  functions across typed and parsed lists, additive endpoints, names,
  mixed minmax components and a large count without expanding the list.
  `grid_interpolation_order_test` checks [§7.2.5](https://www.w3.org/TR/2025/CRD-css-grid-2-20250326/#computed-tracks):
  typed repeats are matched by insertion position, not storage index.
  Equal positions retain source order. The test compares both axes to
  a parsed control and checks discrete names on the used row lines.
  For the equivalent CSS endpoints, Chrome 158 returned the same
  computed tracks and names at 25%, 50% and 75% on both axes.
  `grid_repeat_interpolation_test` checks both axes: identical numeric
  counts permit component-wise interpolation, but even two `auto-fit`
  or two `auto-fill` keywords make the entire axis discrete. See the
  [CSSWG decision](https://github.com/w3c/csswg-drafts/issues/3503#issuecomment-456901487)
  adopting the [numeric requirement](https://github.com/w3c/csswg-drafts/issues/3503#issuecomment-453674839).
  `grid_css_template_names_test` also checks that oversized legal integer
  repeat counts saturate at the representation limit (not the track
  expansion limit). §7.6: `grid_implicit_interpolation_test` checks
  equal- and unequal-length implicit patterns through actual layout,
  including an incompatible component and an unresolved percentage.
- §§7.2.3–6: `grid_typed_repeat_names_test` compares used line names
  before and after serializing typed templates. Fixed repeats use
  expanded line indices, including shared boundaries and the last
  line. Groups at the same insertion point keep their relative order.
  A single named line in an INT_MAX repeat leaves the rest compact.
  For auto-repeat, use pattern-relative names: the number of copies
  and hence absolute positions after the repeat depend on layout.
- §7.2.6.1: `grid_css_non_grid_test` covers computed rather than used
  track lists on ordinary blocks, `display:none`, `display:contents`
  and other non-Grid elements. It also tests inherited track sizes
  with different font metrics and edits on an existing element tree.
  The WPT adapter preserves the target's display declaration separately
  from the property under test in both native reads and CSSOM replay.
- §§8.3–4: `grid_css_line_numbers_test` covers large named line and
  span integers, including computed math and shorthand inheritance.
  Integer saturation at the representation boundary is separate from
  clipping actual placement to the supported track range.
- §§7.3.2 and 9: `grid_subgrid_area_axes_test` checks that an area
  clipped out of a local subgrid template on one axis still supplies
  names on the other. With only two shared columns, an area declared
  in column three across 20px and 25px rows still names a 45px row
  span. All 24 rectangles agreed with a Chrome 158 probe, including
  the transpose and re-inheritance through another subgrid.
- §8.5: `grid_placement_occupancy_test` checks that a fixed-column
  search skips only rows blocked in the requested columns, including
  when a shift exposes a new obstacle in a large span. The transposed
  and dense flows use the same test. In a separate comparison with
  a cell-by-cell search, 22,001 ordinary Grid rectangles agreed.
  `grid_placement_wrap_test` exercises fully automatic spans, including
  staggered blockers and a sparse cursor starting mid-row. The cursor
  can skip a range of rows only while every candidate is still blocked.
  A separate 24,000-case comparison with cell-by-cell search included
  subgrids, reversed search axes and negative lines.
- §10.1: `grid_position_scroll_area_test` and
  `grid_position_flow_extent_test` distinguish reachable end lines,
  two auto edges, signed shared tracks and final visual overflow.
  `grid_position_collapsed_test` checks [§11.1](https://www.w3.org/TR/css-grid-2/#gutters)
  for absolute items across collapsed auto-fit tracks. With 5px padding,
  four 20px columns and a 5px gap, occupying only columns one and four
  puts the start of column two at x=30 and the preceding end at x=25.
  A span limited to the collapsed columns has zero width. An ordinary
  0px track, in contrast, still has two distinct gutters.
  `grid_position_size_test` checks automatic inline sizing of nested
  absolute Grids, percentage padding, auto margins and ratio transfer
  between definite insets in horizontal and vertical writing.
  `grid_static_block_position_test`, `grid_static_block_align_test` and
  `grid_static_block_direction_test` separate a horizontal block's
  [static rectangle](https://www.w3.org/TR/css-position-3/#staticpos-rect)
  from the absolute containing block. For a 30×20 Grid area at (5,5),
  a 44×0 static rectangle at (38,35) and a centered 50%×50% child,
  CGPUI and Chrome 158 produced (52.5,30) 15×10. With RTL columns,
  a static wrapper spanning x=8–52 and automatic alignment, both
  positioned the child at (37,35). These checks also change direction
  on the wrapper independently of the actual containing block.
  `grid_static_grid_direction_test` checks the same distinction for an
  inner Grid forwarding an absolute child to a 30×40 LTR area. With
  zero insets and a 10×10 child, `place-self:start` gives (0,0);
  `self-start` gives (20,0) for inherited horizontal RTL and (20,30)
  for vertical-rl RTL. Upright text changes the latter to (20,0)
  without changing the inherited computed direction.
- §10.2: `grid_static_baseline_test` and `grid_position_fallback_test`
  check the subject's own fallback edges, independently inherited
  writing modes and the padding-box overflow limit before resolving
  grid lines. The [pinned static-position panels](grid-wpt-assessment.md#static-baseline-fallback)
  retain their strict failures.
- §§11.3–4: `grid_baseline_space_test` checks synthesized percentage
  baselines after fixed minmax growth, distributed gaps, definite
  `minmax(0,1fr)` and inherited insets. `grid_percentage_baseline_test`
  checks natural last baselines, shared insets and nested baseline
  exports after start, center and end distribution. A nested first
  baseline can also depend on the final percentage height: with
  `align-content:end`, a 10px child in a 50%-high Grid in a 100px
  fixed row has a 50px baseline. A 20px peer starts at 30px. With
  an intrinsic auto row this cycle instead triggers fallback. Chrome
  158 placed the peer at 30px in both cases.
  `grid_flex_subject_test` covers self alignment and singleton baseline
  fallback with a CSS Flex item across writing modes and style changes.
  `grid_flex_content_baseline_test` checks the distinct
  [Align §5.4](https://www.w3.org/TR/css-align-3/#baseline-align-content)
  behavior of a Flex container inside a Grid, including end padding,
  vertical progression, percentage padding and exclusion of column
  flexboxes. This is a native test, not a browser comparison; see
  [CSSWG #13421](https://github.com/w3c/csswg-drafts/issues/13421).
  `grid_flex_distribution_test` checks [Align §4.2](https://www.w3.org/TR/css-align-3/#baseline-values)
  for wrapped and reversed flows, including a change to a cyclic row.
  In a 100px fixed row, a self-aligned Flex item of height 50% with
  two 10px lines has its last baseline at 100px with normal content
  distribution, 85px with center, and 70px with start. An adjacent
  baseline participant must follow the final line in all three cases.
  Switching the row to auto in the same 100px Grid excludes the
  percentage-dependent item from sharing, restoring normal distribution.
  `grid_subgrid_baseline_gap_test` checks [§9](https://www.w3.org/TR/css-grid-2/#subgrids)
  across nested subgrids, reversed columns and distributed spacing.
  A cyclic percentage gap contributes zero during intrinsic sizing,
  but baseline placement uses the final gap. With two 100px rows and
  no parent gap, a subgrid's 10% gap leaves two 90px areas. A 50%-high
  empty item in each area aligns its bottom edge with a 20px peer at
  y=45 and y=155 respectively. In a stretched auto row of the same
  size, a 50% minimum leaves a 48px item independent of the track;
  a 50% maximum clamps it to 45px and triggers baseline fallback.
  In a 100px-high Grid with one `minmax(0,1fr)` row and two empty
  baseline-aligned boxes of heights 50% and 20px, the row does not
  depend on the boxes. The native test requires their bottom edges to
  agree at 50px; a Chrome 158 probe instead placed both tops at 0.
  In a vertical column the [axis-compatible synthesis mode](https://www.w3.org/TR/css-align-3/#baseline-export)
  for a vertical subject is horizontal-tb. `grid_baseline_fallback_test`
  checks that a horizontal peer shares its group even for upward inline
  progression. In a 100px column the two baselines meet at y=14 (first)
  or y=94 (last) for both directions in all four vertical/sideways modes.
  `grid_baseline_nested_test` and `grid_baseline_distribution_test` cover
  direction changes, static fallback, a nested container's own alignment
  and the effect of cyclic sizing on normal track distribution.
  `grid_baseline_safety_test` checks group-wide overflow alignment,
  projected edges, and re-synthesis at the allocated inline size. A
  200px max-content item with a 20px minimum in a 100px flexible track
  uses a 100px box; its central baseline is at 50px, not 100px.
- §11.6 and [Box Alignment §9.1](https://www.w3.org/TR/css-align-3/#baseline-export):
  `grid_baseline_flow_test` separates relative and sticky offsets from
  in-flow baseline export, checks both scroll boundaries and compares
  nested Grids against their peers. A Chrome 158 control kept a 61px
  baseline after a 20px relative offset. With a 40px-high scroll
  container the baseline was 40px, excluding its 3px margin.
  `grid_block_baseline_test` checks the first and last contributing
  in-flow descendants through nested blocks, independent child minima,
  the legacy last baseline of a scroll container and a centered CSS Flex
  item exporting its own two lines. Empty and absolute siblings do not
  replace the natural lines. `grid_content_baseline_test` distinguishes
  [published Grid order from the editor's draft](grid-wpt-assessment.md#published-vs-editors-draft-baseline-selection).
  `grid_subgrid_export_test` checks that a group inside a subgrid
  participates in its parent's shared row, including through another
  subgrid and across reversed or orthogonal axes. With an 80px shared
  row, 3px/4px padding and two children 10px and 28px high, an inline
  marker in Chrome 158 and CGPUI's exported baseline both read 31px
  for first alignment, 76px for last. A group in an interior track
  does not override either edge. Reusing an identical height measurement
  must reuse its baselines, not repeat a subtree layout.
  `grid_wpt_overflow_baseline_test` checks the independent inline-flex
  control: the reference uses a native Flex item around a measured line,
  not the font ascent as a substitute for its baseline. In the pinned
  overflow comparison, visible content exports 121px; the scrollable
  cases export 55px (5px border + 50px item), on both sides.
- §§12.5, 12.7: `grid_fraction_range_test` covers large factors, very
  small units, freezing, zero-weight tracks and partial sums below one.
  For two `minmax(20px,.125fr)` tracks spanned by a 100px item and
  a third `1fr` track, both spanned tracks freeze (12.5px < 20px).
  [§12.7.1](https://www.w3.org/TR/css-grid-2/#algo-find-fr) restarts
  with a divisor of one, so the remaining 60px determines the third
  track. The native test requires 20/20/60, not 20/20/20.
  `grid_fraction_gutter_test` checks the residual after subtracting
  gutters and fixed tracks in both axes and intrinsic and spanning
  contributions. With 1,000,000px available, a 999999.9375px track
  and a 0.03125px gap leave exactly 0.03125px for 1fr. Rounding the
  available size immediately after subtracting the gap doubles that share.

- §§7–9: `grid_area_tokens_test`, `grid_resolved_names_test` and
  `grid_name_repeat_test` cover decoded strings, identifier escaping,
  local subgrid name repetitions and their used lists. The placement
  conflict and occupancy tests distinguish unconstrained implicit
  growth from a subgrid's bounded axes. Under [§5.4](https://www.w3.org/TR/css-grid-2/#overlarge-grids),
  [§8.5](https://www.w3.org/TR/css-grid-2/#auto-placement-algo) and
  [§9](https://www.w3.org/TR/css-grid-2/#subgrids), subsequent placement
  accounts for the actual cells covered by a clamped item. In independent
  Chromium probes, a wholly outlying locked item could overlap a later
  item even with a free cell elsewhere. These controls use automatic
  overflow, not the disputed starting index of an explicitly outlying
  placement (see [CSSWG #8494](https://github.com/w3c/csswg-drafts/issues/8494)).
  `grid_limits_test` also checks anchored subgrids. Compute the span
  from local line names before clipping either endpoint. For instance,
  20,000 local lines give a span of 19,999: an end at line 20,000
  reaches line 1, not line 2. The test includes named anchors and
  repeated line counts larger than a signed 32-bit integer.
- [§9](https://www.w3.org/TR/css-grid-2/#subgrids):
  `grid_subgrid_gutter_layers_test` checks that signed half-gutters
  accumulate before clamping intrinsic contributions. With gaps of
  0 → 100 → 0px, two 10px items still size two 10px tracks. An
  intermediate floor would incorrectly produce two 50px tracks.
  Shared outer padding survives a net negative adjustment. Track sizes
  and child origins agreed with Chrome 158 in 144 row and column cases
  including reversed columns, collapsed tracks and half-pixel offsets.
  The test also checks an empty fixed edge: a 10px automatic minimum
  plus 20px padding still requires 30px when a 1px item is added in
  the same track. The hypothetical span must retain both minimum types
  until track sizing resolves the automatic one.
  The separate automatic-lane grouping check is a native draft control,
  not part of the Level 1/2 gate.
- [§12.1](https://www.w3.org/TR/css-grid-2/#algo-overview):
  `grid_logical_feedback_test` uses two overlapping ratio items to
  distinguish column → row → column → row (20 → 40 → 40 → 80) from
  physical width-first iteration. It covers all five writing modes,
  nested sizing, unknown row estimates, percentage padding and an
  eight-level vertical tree. `grid_subgrid_feedback_test` repeats the
  ratio cycle with either or both axes shared, stretched and non-stretched
  standalone rows, and checks the first estimates of parallel and
  rotated subgrids. An earlier allocation must not become the basis
  for a cyclic percentage gap: two 20px items with a shared-axis gap
  of `25%` or `calc(25% + 4px)` contribute 40px or 44px, but their
  final gaps are 10px and 15px. For the two-axis cycle, Chrome 158 stopped at
  20/40 in horizontal-tb and vertical-lr. CGPUI requires the same
  40/80 as direct children (§9), with the row correction applied once.
  `grid_ratio_bounds_test` distinguishes a
  zero-sized area from an explicit zero and from stretch. It covers
  min/max transfers under [CSS Sizing 4 §4.4](https://www.w3.org/TR/css-sizing-4/#aspect-ratio-size-transfers),
  min-content vs. minimum contributions, and percentage calculations
  crossing a dual-axis subgrid during the initial indefinite pass.
  `grid_nested_feedback_test` exercises initial row maxima, spanning
  gutters, constrained growth, percentage heights and stretch. With
  a 100%-high 2:1 leaf, all 28 independent and nested column widths
  agreed with Chrome 158 across seven row patterns, with and without
  a specified height. Another 100 probes combined five middle-Grid
  item styles, five inner tracks and four outer tracks. These compare
  the outer used column width, not every descendant rectangle.
  `grid_inherited_feedback_test` distinguishes an inherited zero-size
  track from an indefinite one in either progression. It also changes
  a projected descendant's padding, margin and ratio in place, checking
  both the first layout and the next one. The probe cache is local to
  a layout; repeated resizes reuse the tree, not old sizes.
- `grid_wrap_feedback_test` checks the wrapped-column case in §12.1.
  Four 15×20px items in a 40px-high area with a 3px column gap require
  a 33px contribution. With a `minmax(0,1fr)` row and a two-axis
  subgrid, [§9](https://www.w3.org/TR/css-grid-2/#subgrids) requires
  treating the descendant like a direct child for sizing. The native
  test therefore requires 33px there too. Chrome 158 returned 15px for
  that combination and 33px with either axis shared alone.
- §13: `grid_fragment_breaks_test` and `grid_fragment_nested_test`
  exercise root rules, zero-size rows, very small fragmentainers and
  boundary propagation through ordinary, shared and orthogonal axes.
  `grid_css_page_break_test` checks [CSS Break §3.4](https://www.w3.org/TR/css-break-3/#page-break-properties):
  legacy page-break syntax shares the longhand cascade, maps
  `always` to `page`, and cannot represent column-specific values.
  `grid_fragment_sides_test` and `grid_fragment_side_flow_test` cover
  [CSS Break §§3.1 and 4.3](https://www.w3.org/TR/css-break-3/#break-between)
  and [page progression](https://www.w3.org/TR/css-page-3/#progression).
  In an LTR spread starting on recto, three 20px rows with
  `break-before:right` on the last two occupy pages 1, 3 and 5.
  The same checks exercise conflicting requests, a partially used
  first page, nested grids with an independent direction and child
  continuations spanning a forced parent cut. The host still owns
  page decorations and handling the very first and last edge requests.
  `grid_fragment_containment_test` and `grid_fragment_size_containment_test`
  distinguish [layout and size containment](https://www.w3.org/TR/css-contain-2/#containment-size).
  Layout containment suppresses forced descendant edge requests, not
  internal track breaks. Size containment also suppresses internal breaks:
  a 45px box with a 5px gutter on 30px pages slices at 30px, not at the
  20px track boundary, retaining the gutter in the graphical slice.
  `grid_fragment_flow_test` and `grid_fragment_parallel_test` check
  that an internal break is not a break between parallel sibling items.
  They also cover parent and child tracks with different boundaries
  and gutters, successive parent breaks and earlier child breaks.
  `grid_fragment_deep_test` covers up to four levels, changing the
  break context on a reused tree, orthogonal axes and nested overflow
  in fixed tracks. `grid_fragment_limits_test` and
  `grid_fragment_position_test` distinguish box caps from track sizes
  and apply a relative offset to every continuation, not to page
  selection. The latter also tests reversed progression.
  `grid_fragment_span_test` checks multiple tracks, suppressed and
  retained gutters, aligned fixed items, reversed clips and a nested
  forced cut in parallel with the other items in a span.
  `grid_fragment_tracks_test` covers resolved percentage and flexible
  tracks, intrinsic growth, oversized tracks, empty tracks and class C
  breaks. `grid_fragment_fraction_test` checks that extracting a page
  does not manufacture negative gaps or a spurious extra page from
  fractional tracks. It includes both progression directions and spans.
  `grid_fragment_resume_test` covers successive forced cuts.
  For example, with three 20px parent tracks and a break after each of
  the first two, a child with 12px and 46px tracks and a 2px gap can
  place the first track on page one and the second on page three.
  The sibling on page two is unaffected. Tests check this both with
  a single subtree clip per piece and with a further nested Grid.
  `grid_fragment_block_edges_test` covers [CSS Break §3.1.1](https://www.w3.org/TR/css-break-3/#break-propagation),
  including a later sibling outside normal flow, a nested page side and
  removal of a propagated request on the retained tree.
  `grid_fragment_blocks_test` and `grid_fragment_slack_test` check
  [parallel flows](https://www.w3.org/TR/css-break-3/#parallel-flows)
  and the difference between a block's own contents and its stretched
  size. With a 170px peer and a 100px column, a forced break between
  30px and 50px children consumes 150px, not 240px. Only a stretched
  item paints the final 20px of extra background.
  `grid_fragment_wrapper_test` checks that the edge requests of a Grid
  inside a block stack reach the correct siblings, but not parallel items.
  `grid_fragment_overflow_test` splits a 210px item in a 50px row across
  80/100/30px of available space, without moving a later fixed row.
  `grid_fragment_zero_test` checks [CSS Break §4.5](https://www.w3.org/TR/css-break-3/#best-breaks)
  at a full-page boundary, including empty runs, explicit breaks, gaps,
  reversed progression and the last supported fragmentainer.
  `grid_fragment_avoid_test` checks a 50px row followed by a 60px
  nested Grid which avoids the row boundary and forces a break after
  20px. At 100px per column the result occupies two columns, not three.
  `grid_fragment_lines_test` distinguishes block boundaries from
  pre-laid-out atomic lines and checks [Rule 3](https://www.w3.org/TR/css-break-3/#unforced-breaks)
  before relaxing avoidance. For four 20px lines in 60px columns, the
  first cut is at 40px. Four independent blocks cut at 60px.
  `grid_fragment_stack_edges_test` protects unfragmented stretch,
  opposite progression, inline edge requests and a forced cut after
  a zero-size prefix. `grid_fragment_avoid_peers_test` checks a
  zero-width or 40% peer both with and without its own avoidance.
  `grid_css_line_limits_test` and `grid_fragment_line_limits_test`
  check the grammar, cascade, inheritance and application of
  [widows and orphans](https://www.w3.org/TR/css-break-3/#widows-orphans).
  For five 20px lines in 80px columns, inherited `widows:3` selects
  40/60px, while a local `widows:1` allows 80/20px.
  `grid_fragment_inline_baseline_test` checks first and last atomic
  inline baselines, margins and updated clips after relayout.
  `grid_fragment_clip_test` and `grid_fragment_clip_edges_test` distinguish
  track overflow from the used Grid size and check negative alignment,
  reversed axes, nested clipping, relative offsets and deferred first
  fragments. A wholly clipped 7,000,000px row cannot exhaust the page budget.
  `grid_fragment_absolute_test` checks [positioning across breaks](https://www.w3.org/TR/css-position-3/#abspos-breaking)
  with named lines, forced cuts, end insets, reversed progression and
  fragmented or unfragmented external containing blocks.
  `grid_fragment_descendant_test` checks that an absolute descendant
  positioned against Grid lines paints separately from its static wrapper.
  A row growing by 30px adds a 30px background strip, not another copy
  of the positioned contents.
  `grid_fragment_export_path_test` follows a named line through three
  static blocks while keeping a local absolute child inside its own
  containing block. `grid_fragment_static_test` checks the hypothetical
  position across forced breaks, a zero-height static rectangle,
  both inline directions and the difference between start and self-start.
  `grid_fragment_positioned_size_test` checks percentage heights, inset
  offsets, automatic margins and percentage limits after track growth,
  then resizes the fragmentainer on the same retained tree.
  `grid_fragment_decoration_test` uses a colored overflow line to check
  that clipping a solid background does not hide, shorten or duplicate
  its children. `grid_fragment_host_test` separates the outer clip,
  the joined Grid background, first-page deferral and invalid lengths.
  `grid_fragment_root_edges_test` checks a trailing padding-only
  fragment, reversed inline-axis borders, partial-page deferral and
  the fragment budget for a 4,294,967,295px end border.
  `grid_fragment_column_policy_test` contrasts a monolithic column
  with graphical page slicing, spanning peers and percentage overflow.
  See [the limits on separate child clips](grid-layout.md#used-tracks-and-fragments).

The declaration parser accepts container and item properties separately.
Area strings follow [CSS Syntax §4.3.5](https://www.w3.org/TR/css-syntax-3/#consume-a-string-token):
EOF ends the token (even after a final backslash), but an unescaped
newline produces a bad string. The resulting area must still be valid.
It handles source order, shorthand resets, `!important`, and per-longhand
defaulting across an explicit ancestor chain. Logical item sizes and
edges share physical values after the local cascade. Following
[CSS Logical §4](https://www.w3.org/TR/css-logical-1/#logical-property-group),
explicit inheritance reads the same-named property on the parent, even
when the child changes writing mode. The `grid_logical_box_test` and
`grid_upright_test` cases also distinguish computed RTL from the used LTR
inline direction required by [Writing Modes §5.1](https://www.w3.org/TR/css-writing-modes-4/#text-orientation)
in vertical upright text. These are normative tests, not browser parity
claims. In separate probes Chrome 158 inherited the mapped physical
margin instead and reversed the vertical columns even with upright text.

The layout also accepts `sideways-lr` and `sideways-rl`, with separate
computed direction, line orientation and physical track progression.
See [writing modes and overflow alignment](grid-layout.md). The tests
exercise all five writing modes on native rectangles, not a general
sideways text renderer. The positioned layout tests distinguish omitted
overflow alignment from explicit `unsafe` when both insets are definite.

For in-flow items, [Grid 1 §10.2](https://www.w3.org/TR/css-grid-1/#auto-margins)
and [Grid 2 §11.2](https://www.w3.org/TR/css-grid-2/#auto-margins)
require overflowing auto margins to resolve to zero and defer to box
alignment. With a 70×60 item centered in a 50×30 area and `margin:auto`,
`grid_auto_margin_overflow_test` therefore requires (−10,−15). A separate
Chrome 158 probe returned (0,0) in LTR and (−20,0) in RTL, even with
explicit `unsafe center`. This separate probe is not part of WPT. The
pinned `grid-item-auto-margins-overflow-001` and `-002` reftests instead
use `unsafe end`; both remain strict failures. See the
[overflow controls](grid-wpt-assessment.md).

An unknown or invalid
declaration rejects the input; it does not implement stylesheet origins,
selectors, custom properties or automatic DOM invalidation. Use
`grid_css_value` and `grid_css_text` for local declaration queries,
`grid_computed_value` or a live `GridComputedStyle` for inherited values,
and `GridUsedTracks::resolved_css()` for used sizes. A layout snapshot also
provides the grid's scroll extent, separate from its border box.

The optional [Level 3 draft](https://drafts.csswg.org/css-grid-3/) profile
and `layout_grid_lanes` support premeasured lane items, intrinsic auto-repeat,
hypothetical placements, fit tolerance, dense backfill and alignment.
Separate entry points cover image sizing, aspect ratios, in-flow box
constraints, nested Grid children sharing the lane tracks, absolute
placement, edge baselines and scroll extents. Ordinary Grid parents can
also measure a lanes subgrid at its assigned breadth. Independent lanes
still require host-supplied content measurements. This
does not implement all nested Grid Lanes, fragmentation or scrolling behavior.

Implementation bounds: 9,999 tracks on each side of the explicit origin
(19,998 total), with outlying placements clipped per §5.4; a 16 MiB
expansion budget for repeated line names in parsed CSS per axis,
bounded math nesting, and at most 65,536 fragment clips per request.
The lane sizing pass also bounds hypothetical expansion (1,048,576
contributions and 16,777,216 track visits); excessive input is rejected.

## Reproduce the checks

Run the native test programs with `scripts/dev/test.ps1 -p tests/ui grid_`
or `scripts/dev/test.sh -p tests/ui grid_`. These exercise public element
bounds, re-layout, painting, hit testing, syntax and used values. The
module guards are in `tests/architecture/framework_fixes_structure_test.cpp`.
The ordinary offline run of `grid_wpt_test` only checks the adapter.

### Supplemental CSS Break checks

These are 79 selected cases from
[css/css-break/grid](https://github.com/web-platform-tests/wpt/tree/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-break/grid)
at the same revision, **outside** the css-grid inventory:

```powershell
python -B scripts/dev/grid_break_suite.py > grid-break-report.json
```

This separate command runs all 16 adapters serially and checks their
inventory and results. It preserves raw cases, identifies tentative
sources, and retains diagnostics for a failing module. It cannot change
the Grid 1/2 verdict. For a single module, use one of:

```powershell
python -B scripts/dev/grid_break_wpt.py
python -B scripts/dev/grid_container_break_wpt.py
python -B scripts/dev/grid_line_break_wpt.py
python -B scripts/dev/grid_avoid_break_wpt.py
python -B scripts/dev/grid_wrap_break_wpt.py
python -B scripts/dev/grid_clip_break_wpt.py
python -B scripts/dev/grid_baseline_break_wpt.py
python -B scripts/dev/grid_positioned_break_wpt.py
python -B scripts/dev/grid_descendant_break_wpt.py
python -B scripts/dev/grid_coincident_break_wpt.py
python -B scripts/dev/grid_rigid_break_wpt.py
python -B scripts/dev/grid_nested_break_wpt.py
python -B scripts/dev/grid_host_break_wpt.py
python -B scripts/dev/grid_margin_break_wpt.py
python -B scripts/dev/grid_parallel_break_wpt.py
python -B scripts/dev/grid_column_break_wpt.py
```

For offline use, pass `--wpt-root <checkout>` with the pinned LF sources,
including `css/reference/ref-filled-green-100px-square.xht` and
`css/reference/ref-filled-green-100px-square-only.html`. To supplement
a sparse checkout, also pass `--fixtures <local-css-break-grid-directory>`
with the test files and `grid-item-oof-013-ref.html`. Each script checks
the SHA-256 of every input, runs its native transcription via mcpp and
emits JSON. Python derives the expected geometry from the HTML, checks
the native rectangles and composites the
[solid backgrounds](grid-layout.md#used-tracks-and-fragments) and
host overlays. Cases with intentional overlap check paint order rather
than just the union of green pixels.

| Script | Native test | Pinned cases |
| --- | --- | --- |
| `grid_break_wpt.py` | `grid_fragment_wpt_test` | Item 001–007, 009, 026, 028–029, 032–034, 040, 042, 044–048: margins, alignment, parallel overflow, break precedence and propagation |
| `grid_container_break_wpt.py` | `grid_container_break_wpt_test` | Container 001–005, 010–011: real clipped Grid backgrounds, host blocks, first-column deferral and outer edges |
| `grid_line_break_wpt.py` | `grid_line_break_wpt_test` | Item 010–013, 015, 019, 021, 023–025, 030–031: two full-width atomic inlines, automatic track growth, source clips and separate background fills |
| `grid_avoid_break_wpt.py` | `grid_avoid_break_wpt_test` | Item 035–038: row avoidance, line-count constraints, a transparent zero-width peer and an oversized preceding row |
| `grid_wrap_break_wpt.py` | `grid_wrap_break_wpt_test` | Item 020, 022: successive line continuations, half-pixel track widths, stretched peers and a fixed trailing row |
| `grid_clip_break_wpt.py` | `grid_clip_break_wpt_test` | Container 006, 008–009, 012–013: clipping, centered overflow, a partially filled first column and column rules |
| `grid_baseline_break_wpt.py` | `grid_baseline_break_wpt_test` | Item 008: first baseline, empty inline-block geometry and clipped paint |
| `grid_positioned_break_wpt.py` | `grid_positioned_break_wpt_test` | Item OOF 001–005, 008–011: direct absolute children, empty tracks, row growth and external containing blocks |
| `grid_descendant_break_wpt.py` | `grid_descendant_break_wpt_test` | Item OOF 006–007, 012–014: absolute descendants of static items, line ranges, gaps, ordered paint and stretched backgrounds |
| `grid_coincident_break_wpt.py` | `grid_coincident_break_wpt_test` | `grid-item-008` and `grid-item-009`: coincident second lines before and after a row grows |
| `grid_rigid_break_wpt.py` | `grid_rigid_break_wpt_test` | Item 014, 016–017: fixed and minmax rows, independent background and content edges |
| `grid_nested_break_wpt.py` | `grid_nested_break_wpt_test` | Item 018, 043: nested continuation growing the root decoration, avoidance and an invisible overflow column |
| `grid_host_break_wpt.py` | `grid_host_break_wpt_test` | Container 007: clipped ancestor outside the auto-height Grid |
| `grid_margin_break_wpt.py` | `grid_margin_break_wpt_test` | Item 027 **tentative**: negative margin of an item and a block inside an item |
| `grid_parallel_break_wpt.py` | `grid_parallel_break_wpt_test` | Infinite expansion and overflow 001: percentage resolution and a following positioned sibling covering red ink |
| `grid_column_break_wpt.py` | `grid_column_break_wpt_test` | Item 039 and skipped fragmentainer: forced overflow column and a size-contained monolith |

The line cases supply one native line box per full-width inline-block;
no forced breaks are added. In 035 and 036 the transparent wrapper is
not painted green: the comparison uses the clipped fills of the two
children. Item 008 checks the actual 60px baseline, not just a green
square. Item OOF (`grid-item-oof-*`) 013 uses its own multicolor
reference; 014 also checks that the area beyond the square stays blank.
On Windows all **47 item-fragmentation, 13 container, 14 item-oof,
2 coincident-line and 3 other overflow cases** matched. The 47 include
027.tentative. They do not include item 041's nested multicolumn layout.
For 039 the host sizes a column to the tallest forced run. The
percentage example uses two balanced columns. For overflow 001 the
adapter projects only the painted strip of the first column, including
the red rectangle under its green sibling. These are explicit host
inputs, not a general column-balancing algorithm.
These checks cover native geometry and paint commands, not browser
screenshots, general inline layout or a native multicolumn host.

### Pinned Web Platform Tests gate

```powershell
python scripts/dev/grid_wpt.py
python scripts/dev/grid_wpt.py --acceptance grid-1-2
python -B -m unittest discover -s tests/ci -p "grid_wpt*_test.py"
```

The first command is the **strict** gate. It exits nonzero for any selected
test without an adapter, unsupported assertion, native mismatch, transport
error, or empty selection. `grid_wpt_test` alone is a transport smoke check;
the Python process compares the results and sets the acceptance exit code.
Use `--extract-only` to inventory without testing. Use
`--filter 'placement/grid-auto-flow-sparse-001.html'` or
`--suite parsing|animation|geometry|harness|reftest|crashtest|visual` to investigate a subset.
A passing subset is **not** a pass for the full tree.

The **Grid 1/2 gate** (second command) runs the same entire selection
and retains every strict failure. It rejects filters, suite subsets and
extraction-only mode. It also checks a fingerprint of the ordered source
locations, assertion kinds and scope flags in addition to the WPT manifest.
A missing assertion in a multi-assertion file or missing replay evidence
blocks acceptance. No WPT expectation or tolerance is updated by this mode.

Each Grid 1/2 run [archives both reports](grid-wpt-assessment.md)
as `grid-1-2-<sha256>.zip`. With the default report path, inspect
`all-report.grid-1-2.json` alongside `all-report.json`.
The companion has the raw file's SHA-256 and separate
arrays of **checks**, not a list of ignored files:

- `blockers`: unexplained mismatches, including tentative ones. A diagnosis
  is not an exemption. Native errors and unsupported cases also block,
  even in draft files. Check `summary.coverage_errors` and `unadapted` too.
- `conflicts`: a specific disagreement with the target text, backed by
  matched inputs and an independent calculation or control. Each result
  refers to a rule, source location and the original zero-based case ID.
- `reference_content`: different prose or completed input, only after
  [paired control renders](grid-content-proof.md) isolate the difference.
- `draft_differences`: actual comparison mismatches in the separate Grid
  Lanes and intrinsic-repeat Level 3 sources. Other tentative proposals
  are **not** assigned to this category.

A file may occur in multiple categories. `summary.grid_1_2.accepted` in the
raw report is the verdict used for the second command's exit status. The
original `clean` and `full_inventory_accepted` remain strict. Either verdict
concerns this pinned native adapter run, not general W3C certification.
See [the proof checks](grid-wpt-assessment.md) for interpretation.

The first run needs Python 3.11+, recent Git with partial-clone support,
mcpp and network access. It fetches [WPT at ecc7414](https://github.com/web-platform-tests/wpt/tree/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid)
and verifies the Grid tree ID plus the Git blob hash of every source,
including CSS and JS helper inputs, PNGs and shared reference files.
For an offline run, reuse the cache or
pass `--wpt-root PATH` pointing to a Git checkout with the pinned objects
and matching LF files. It never checks out files in the main project.
The report defaults to `build/grid-wpt/<revision>/all-report.json`
(or `<suite>-report.json`); override with `--report PATH`. Filtered and
inventory runs use distinct filenames. The JSON field `clean` refers to
the current selection. Only the unfiltered, executed gate can set
`full_inventory_accepted`. Even that flag describes adapter coverage, not
certification of an HTML user agent.

Every run verifies the path/type digest for all 3,991 entries against
the upstream WPT v9 manifest. The independent generator was WPT's own
`tools/manifest` (tree `437411b68f22ab00ff42359d941235123a5b0360`).
For a second check, pass `--manifest PATH/TO/MANIFEST.json` from the
same revision. This also verifies the canonical Grid subtree including
blob IDs, test URLs, match relations and metadata. The rest of a full
manifest is ignored. A mismatched manifest stops the run before selection.
The runner never imports code from the supplied manifest directory.

Chromium is needed for the cascade and upstream JavaScript assertions.
Use `--browser PATH` or `CGPUI_GRID_BROWSER`. The runner checks SHA-256
digests before executing the reviewed WPT helpers and literal programs
in a temporary, script-restricted document. Original assertions operate on
native getter results, never on the browser's own Grid measurements.
Missing source records, mismatched test counts and unexpected accesses
cannot produce a successful gate. Other programs are translated statically.
This is not a WebDriver run of all HTML files.

- **Parsing**: statically read WPT literals, declaration and shorthand
  assertions, round trips, computed strings and used track sizes. Replay
  64 reviewed literal programs with the pinned CSSOM test helpers against
  native setter support, getter and round-trip traces. Also replay 14
  Grid-in-lanes track getter programs, 18 auto-repeat programs and two
  viewport/direction programs on native measurements. The auto-repeat
  programs exercise 20 track reads, one offset and an image aspect ratio
  computed in the original JavaScript from two native rectangle reads. Each group requires its reviewed SHA-256 digest,
  exact test counts and agreement with the independent native comparisons. The
  original 611 acceptance inputs have a separate digest regression test.
  One crash probe builds 100,000 repeat functions; a bounded rejection
  without a crash is a valid outcome for this probe, not a successful layout.
- **Animation**: exercise native interpolation, composition and discrete
  switches at the supplied progress samples. Compare both to the normalized
  WPT strings and to computed property values, rounding decimal components
  to two places as in the pinned helper. No browser animation clock is run.
- **Harness**: replay the original inheritance helper against native
  computed parent/child values. Retained computed styles are also checked
  after removing a native subtree. Selected mutation probes re-layout the
  same Grid and its children, while most other phases use independent
  snapshots. Translate literal assertions, including repeated assignments
  to template longhands. CGPUI replays the assignments; an invalid write
  leaves the previous valid value in place. The adapter validates the static
  helper patterns; it does not interpret arbitrary JavaScript.
  For four implicit-track programs, the runner also executes the pinned
  scripts and `testing-utils.js` on native CSSOM and offset traces. A
  combined JavaScript assertion can stop at the first failed property.
  The independent native checks still compare **both** properties.
- **Geometry**: use a hidden 800×600 CSS cascade document for the restricted
  DOM. Sentinels reject used values for `auto`, percentages and fractional
  tracks. The separate assertion document runs the unmodified
  `testharness.js` and `check-layout-th.js` on CGPUI's metric stream,
  one authored attribute per test. Explicit offset comparisons outside
  checkLayout use their own WPT comparator.
  No browser box measurements go into CGPUI. CGPUI creates the elements,
  sizes tracks, places children, and measures the offsets and dimensions.
  The script compares those to the source `data-*` expectations. Integer
  CSSOM dimensions use the upstream less-than-one-pixel tolerance.
  Fixed-advance Ahem, simple inline boxes and block content are modelled by
  the adapter. Sticky probes supply the original scroll offsets and
  scrollport to the native layout. First-line and first-letter probes
  preserve the wrapper, Grid boundary and item scopes. Two scrollbar
  programs relayout retained trees across nine frames (36 assertions).
  Unavailable fonts, replaced elements, external layout and
  dynamic operations can prevent an assertion from being adapted. Style
  changes labelled `inert-snapshot` are independent native layouts, not
  tests of incremental invalidation. Some tests use specialized hosts
  for inline, table, flex and nested query measurements. They do not
  establish general support for those formatting contexts.
  The positioned-descendant generator is ported from the hash-checked WPT
  helper. Its 32 files cover 3,200 combinations of line pairs, flow
  directions and insets, with 25,600 offset and dimension checks.
- **Reftest**: compare caption-relative diagrams, using the same inert
  cascade front end. Test rectangles come from CGPUI's native paint stream.
  Non-grid references use a separate restricted block/inline painter.
  For a Grid reference, two distinct native requests must render the same
  diagram. Static negative-layer underlays are composed in source order.
  The 800×600 white comparison surface supports opaque fills, square borders,
  Ahem runs and verified PNG pixels. Equal integral outer block margins
  use a common comparison origin after subtracting their effect on
  auto width. For short horizontal and supported sideways labels on
  paired native trees, CGPUI measures and rasterizes the words. The
  runner composites glyph atlas coverage in paint order and compares
  all RGB pixels, checking that every visible word was drawn. Hidden
  text leaves still contribute their native measurements. For single
  paired grids with explicit integral body margins, the host reduces the
  available width and translates both trees before painting overflow.
  For exact half-pixel solid edges in those diagrams, compare all four
  half-pixel cells per pixel with the same original glyph coverage.
  For integral heights and eighth-pixel x edges, the comparator can
  instead partition each pixel into eight horizontal cells. Both paths
  use an exact common lattice, never a tolerance or a retry on mismatch.
  Stacked block pairs retain authored margins and compare native block
  advances before the pixels. Flex reference tracks use a restricted
  single-line translation with an independently sized Grid per track.
  For adjacent block or inline Grid siblings, native item generation
  receives the original intervening text, including collapsible spaces.
  The empty space between adjacent inline boxes must be verified from
  the source. Absolute negative layers remain in the comparison. For
  relative Grid items the native layout, not the reference painter,
  sizes absolute descendants against the final item padding box.
  Supported outer Flex containers use the native single-line stretch
  pass, plus intrinsic minimum probes for selected automatic minima.
  For a horizontal Grid alone in a definite-width vertical block, use
  fit-content inline sizing and the physical width for min/max constraints.
  In vertical-rl the host aligns the native box to the right edge only
  after layout. A percentage-height canvas inside a definite Grid item
  can feed its aspect ratio back into the intrinsic column measurement.
  Fixed flex items can have a negative signed advance. The adapter keeps
  the DOM order and translates each item inside one shared track so the
  reference does not use the lane packing algorithm. Plain lane items
  resolve intrinsic widths, auto margins and definite stacking percentages
  before the host rewraps text at the assigned width.
  Shared-axis children are laid out with their actual assigned tracks;
  a separate opaque wrapper can expose undersized descendants.
  For a flat `background-clip: content-box` root, the test host fills the
  native content rectangle without clipping descendants. For auto-scroll
  diagrams with fixed items, compare the exact frame, client and scroll
  dimensions plus ordered clipped RGBA fills. The lanes side recomputes
  placement after reserving classic 17px / 13px gutters. The match uses
  an independent block spacer or ordinary Grid. This checks scrollbar
  presence and available space, not platform-specific scrollbar artwork.
  Ordinary fractional solid-rectangle edges use a 1× pixel-center
  coverage model, excluding ambiguous boundaries. For floated baseline
  diagrams with Ahem É, compare each float including its frame, matching
  clear breaks and outer margins. The reference independently builds
  inline-block lines and nested float groups. U+00C9 advances one em
  but inks only the 0.8em above the alphabetic baseline. These opaque
  diagrams use a 10× comparison grid to preserve fifth-em and half-pixel
  differences; a second black matte checks white vs transparent coverage.
  This is a stricter subpixel probe, not the browser reftest rasterizer.
  The report includes differing pixel counts and the first difference. This
  does not test a GPU framebuffer, arbitrary fonts or full-page rendering.
  The dynamic single-column table cases compare native paint commands
  (including text) after same-tree reflow against an independent static
  reference, not screenshot pixels.
  For percentage margin and padding updates the adapter recognizes
  two literal assignments and both layout flushes. CGPUI lays out
  the same item three times before comparing its final paint against
  the independent match, including the source's negative-layer underlay.
  The dynamic min-content subgrid fixtures also retain their descendants
  across the width change. For simple auto-fill tests the host resolves
  both percentage minima against the authored containing block sizes;
  native Grid recomputes the track count on the same container.
  For paired subgrid tests that append diagnostics when a track getter
  differs, statically verify the complete loop, selector, literal count
  and report target. Compare each original string with the used tracks
  from the very same native layout as the paint. Each frame also needs
  matching dimensions, inline baseline (where applicable) and independent
  reference paint, including transparent coverage. Missing or extra frames,
  unmatched reads and unsupported text are not passes.
  Numbered subgrid diagrams generate and paint decimal counters, compare
  the complete paint trace and check any paired CSSOM reads. Inline
  strips retain the native strut, spaces, line breaks and baselines.
  Control hosts include a legend-free fieldset and scrollbar checks
  with classic and overlay gutters. The two-page print comparison uses
  the native continuous Grid clip plan against separate reference Grids
  on landscape and portrait paper. It is not a general print engine.
  For Grid Lanes absolute positioning, the static cases compare native
  boundary boxes with independent reference placements after checking
  the text and paint styles. Other hosts compare native paint after
  mutations or container query decisions. These geometry comparisons
  are not screenshot tests. Baseline panels may compare glyph masks,
  including quarter-turn comparisons for homogeneous sideways runs.
  The [keyboard replay](grid-keyboard-replay.md) sends all four key
  operations to a native in-memory WindowRuntime, not to WebDriver.
  Unknown scripts remain unsupported.
- **Visual (supplementary)**: WPT specifies no automated verdict for
  these three documents. For two, compare the native result with a
  separately hash-checked sibling `-ref.html` not linked by `rel=match`.
  For `subgrid/repeat-auto-fill-009.html`, check the five authored
  track-list strings. These are not upstream automatic passes.
- **Crash**: feed supported triggers into native layout, without browser
  normalization. A crash or a missing native result fails the run.
  For `observer-chain-crash.html`, the adapter binds the document's fragment
  references and ownership edges across two SVG viewports and the Grid item.
  Reflow invalidates the paint server, path and hidden text-path run, including
  the cycle back to the item. Two native paint passes check cache reuse before
  a sibling text edit; the final Grid flush checks both raster and text cache
  invalidation. This replays the pinned actions, not browser JavaScript or
  requestAnimationFrame scheduling. Only the single glyph on the horizontal
  segment in `defs` is measured; this is not general SVG text-path rendering.

#### Observed gate result (Windows/MSVC, Chrome 158.0.8127.108)

**Exit 1 — not accepted.** At the pin above the manifest contains
3,991 blobs (3,964 HTML files). Of these, 1,295 are support files,
including 1,267 references. The mention of `testharness.js` in
`test-plan/index.html` is prose, not an executable script. The remaining
sources comprise **2,693 automated tests** and **3 visual tests**.
The native adapters passed **2,586 automated files**; **107 failed**.
All three supplementary visual checks passed. No selected file was
unadapted or had an unsupported assertion. These are **adapter results**,
not an upstream browser run or a conformance percentage.

| Source type | Passed | Failed | Total |
| --- | ---: | ---: | ---: |
| crashtest | 49 | 0 | 49 |
| testharness: geometry | 567 | 8 | 575 |
| testharness: other | 194 | 10 | 204 |
| reftest including one print-reftest | 1,776 | 89 | 1,865 |
| Automated subtotal | 2,586 | 107 | 2,693 |
| Visual supplements | 3 | 0 | 3 |
| Strict selection | 2,589 | 107 | 2,696 |

**Grid 1/2 exit 1**: 3 blockers, all mixed writing-mode baseline
panels. The remaining 297 raw failures comprise 229 conflicts with the
published-text interpretation (including 37 static baseline panels),
two independently isolated content differences and 66 Level 3 differences.
Excluding the Level 3 group, 1,499 files passed and 68 failed strictly.
The full selection has 19,853 passing and 300 failing checks. Of 66,100
metrics in 8,235 geometry cases, 66,062 matched.
Replays overlap the native checks, so their counts are not added again:

| Replay | Passed | Failed |
| --- | ---: | ---: |
| checkLayout | 65,032 | 38 |
| CSSOM and lane getters | 1,627 | 7 |
| implicit-track definition helpers | 156 | 72 |
| viewport | 7 | 0 |
| scrollbars | 36 | 0 |

Two failures are [grid-minmax-spanning-items-columns-001.html, lines 146 and 154](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/layout-algorithm/grid-minmax-spanning-items-columns-001.html#L146-L159).
With 50px min-content and 170px max-content, the tests expect 50px + 145px.
A separate equivalent Chrome probe with those measured contributions also
returned 50px + 145px. CGPUI returns 50px + 140px: starting at 25px each,
the second track grows by 115px to its limit; under the
[§12.5.1 non-affected track step](https://www.w3.org/TR/css-grid-2/#extra-space)
the remaining 5px go to the first track before maximization. The
control confirms this difference; no expected values or tolerances are
overridden and the gate counts both failures. See also the
[CSSWG discussion on distribution](https://github.com/w3c/csswg-drafts/issues/3648#issuecomment-1640973359).
The columns and rows fit-content fixtures have four more failing checks
**each**. See the [spanning distribution calculations](grid-spanning-contributions.md).

Two tentative track-list fixtures omit implicit tracks, in contrast to
[§7.2.6](https://www.w3.org/TR/css-grid-2/#resolved-track-list) and the
non-tentative fixtures; see [CSSWG #4475](https://github.com/w3c/csswg-drafts/issues/4475).
For example, [ordinary line 64](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/grid-definition/grid-template-columns-rows-resolved-values-001.html#L64)
requires `110px` for the first column read; [tentative line 82](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/grid-definition/grid-template-columns-rows-resolved-values-001.tentative.html#L82)
requires `none`. The tentative container is also relatively positioned for
offset reads; this does not affect the in-flow track list. For both grid
and inline-grid the JSON records the peer file, line, ID and accepted
values in `cases[].conflicts_with` only if the effective track writes,
native layout request and property agree but the expected sets are
disjoint. There are 60 such column pairs and 60 row pairs. For every
equivalent query pair, including the ones whose expectations overlap,
the gate also compares the two native getter results (`paired_track_read`).
All 152 pairs produced identical native values in the recorded run.
Returning different native values fails independently of the WPT
assertions. A deterministic getter cannot satisfy both sides of a
disjoint pair. They remain strict failures. The two tentative safe-alignment
fixtures with an external containing block also disagree with the current
overflow-limit fallback. See [CSSWG #11934](https://github.com/w3c/csswg-drafts/issues/11934).
These results are counted rather than reclassified as unsupported.

Only the second `grid-baseline-justify-001` panel still differs: it
involves an absolute child's automatic width. The horizontal context's
alphabetic baseline fixes panels one and three but exposes seven tests
that expect central metrics. The two `grid-container-baseline-001` panels
expect container-relative rather than subject-relative fallback.
See [baseline comparisons](grid-baseline-comparisons.md).

The three mixed-direction `grid-self-baseline-*-007` comparisons differ
in the second diagram. The independent float reference offsets the
second group by a fixed margin. Native baseline alignment puts it 0.6px
away in the horizontal and vertical-rl cases, and 0.1px away in
vertical-lr. These differences are retained even when a lower-resolution
raster might hide them. In the second panel at 5× and 10× zoom with
the pinned Ahem font, Chrome 158 also reports the following fourth-item
test/reference x positions after normalization: 22.6/22 (horizontal),
27.4/27.5 (vertical-lr) and 94.6/94 (vertical-rl).

The [item content/mixed baseline panels](grid-baseline-comparisons.md)
still have 27 differences.
In 24 reverse-margin panels the reference cannot simultaneously align
both the baselines and the corresponding margin edges. Three mixed
writing-mode panels differ in horizontal placement. See
[CSSWG #6057](https://github.com/w3c/csswg-drafts/issues/6057).
The original pin and all failing comparisons are retained even where
[upstream later moved tests](https://github.com/web-platform-tests/wpt/commit/b9e8dc827925cfea3ff810d0d69fddee8c62853d).

The two tentative replaced-element probes expect a cyclic block-axis
percentage not to compress a canvas's min-content contribution.
[CSS Sizing §5.2.1](https://www.w3.org/TR/css-sizing-3/#intrinsic-contribution)
currently specifies resolving cyclic preferred and maximum percentages
against zero in the corresponding axis, without an inline-only restriction.
See [CSSWG #12133](https://github.com/w3c/csswg-drafts/issues/12133).

There are also Level 3 auto-fit differences. The [Level 3 editor's draft](https://drafts.csswg.org/css-grid-3/)
counts unoccupied tracks after explicit placements, using the sum of
automatic spans. Some pinned tests expect fewer tracks to survive.
See [auto-fit counts](grid-lanes-auto-fit.md), [line inheritance](grid-lanes-line-names.md)
and [stacking-axis baselines](grid-lanes-stacking-baseline.md). The runner
keeps the original expectations and compares the complete paint or track
list. It does not waive tentative tests.

In `subgrid/subgrid-item-with-margin-left-auto.html`, the two green
squares agree, but the reference adds “and no red” to the caption.
The strict whole-page comparison includes that text. In
`grid-model/grid-layout-stale-002.html`, the reference lacks the
character inserted after the navigation keys. Both remain failures.

For the fill-reverse negative-margin cases, the [draft placement
algorithm](https://drafts.csswg.org/css-grid-3/#grid-lanes-placement-algorithm)
floors the outer size at zero **before** adding the gap. In
`column-fill-reverse-definite-size-001.html`, the first eleven item
rectangles agree with the reference. The 15px eleventh item with a
−25px margin advances its lane by the 10px gap. The next item then
lands in column one, while the reference places it in column two.
This difference remains a failure, including its row-axis counterpart.

For last-item self-alignment in a definite stacking axis with normal
content distribution, the lane implementation includes remaining space
up to the container end, as exercised by the pinned alignment reftests.
Explicit distribution and auto margins use the occupied range.
`GridLaneLastEdge::occupied_range` also provides the editor's draft
§6.4 end edge for normal distribution. The gate uses one default for
all such cases, including the failing `row-justify-self-rtl-001.html`.
In three `grid-lanes-intrinsic-sizing-cols-006` panels the first item
is 30px tall; the ordinary Grid reference spans rows of 15px and 14.5px
with a 1px gap. A 1× browser screenshot can mask that difference.
Other open draft differences include the percentage-minimum repeat
count and glyph overhang in densely packed labels. No per-file font choice or pixel tolerance is applied.

The independent C++ tests in `tests/ui/grid_wpt_geometry_test.cpp`,
`grid_spec_examples_test.cpp` and `grid_subgrid_test.cpp` also include
hand-adapted examples. They are not executions of the HTML reftests.

### Independent Chromium geometry comparison

```powershell
python scripts/dev/grid_reference.py 'C:/Program Files/Google/Chrome/Application/chrome.exe'
```

The script uses a temporary browser profile and a local generated page.
Seed 23 covers 512 grids of eight empty boxes **per writing mode** with
mixed spans, negative lines, implicit patterns, order, four flows,
direction and track distribution. The browser must recognize each mode.
It does not compare text, subgrids, absolute positioning,
painted pixels or input. The second run scales CSS lengths 64-fold before
normalizing the rectangles to distinguish layout differences from browser
subpixel quantization. The tolerance is 0.04 logical pixels in both reports.

| Windows, Chrome 158.0.8127.108 | Over 0.04px, 1× | Maximum, 1× | Over 0.04px, 64× normalized | Maximum, normalized |
| --- | ---: | ---: | ---: | ---: |
| horizontal-tb | 89 / 4096 | 0.09943 px | 0 / 4096 | 0.00178 px |
| vertical-lr | 161 / 4096 | 0.12784 px | 0 / 4096 | 0.00117 px |
| vertical-rl | 205 / 4096 | 0.12784 px | 0 / 4096 | 0.00132 px |
| sideways-lr | 164 / 4096 | 0.12784 px | 0 / 4096 | 0.00117 px |
| sideways-rl | 205 / 4096 | 0.12784 px | 0 / 4096 | 0.00132 px |
| Total | 824 / 20480 | 0.12784 px | 0 / 20480 | 0.00178 px |

The normalized comparison is the regression gate. The raw differences
remain visible; neither measurement is a compatibility percentage.
Native macOS and Linux runs, other browser engines and an upstream
browser WPT run remain unverified.
