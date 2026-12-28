# Reading the Grid 1/2 WPT assessment

Run from the workspace root. Supply `--manifest` if a WPT v9 manifest
for the [pinned tree](grid-conformance.md#pinned-web-platform-tests-gate)
is available. Otherwise omit that argument; the path/type manifest pin
is always checked.

```powershell
python -B scripts/dev/grid_wpt.py --acceptance grid-1-2 --manifest build/grid-wpt/manifest-check/MANIFEST.json
```

Look in `build/grid-wpt/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/`.
Each completed Grid 1/2 assessment, **including a rejected one**, writes
`grid-1-2-<sha256>.zip` beside the report. The digest in the name is
that of the ZIP. The archive contains the unfiltered raw JSON and its
assessment, staged from the same run before either public file is
replaced. Identical ZIPs are reused. The runner prints the archive path;
it does not prune old versions. Use the archive to compare runs.

The runner also replaces `all-report.json` and `all-report.grid-1-2.json`
atomically, one file at a time. A later strict-only run may replace the
raw file, so compare its SHA-256 to the companion's `raw_sha256` before
joining by ID. All original numbers,
JS messages, paint differences and failure flags remain in the raw file.
A filtered replay renumbers cases: use the relative path and source line,
not the original ID. For example:

```powershell
python -B scripts/dev/grid_wpt.py --filter 'alignment/grid-item-mixed-baseline-00?.html'
```

The Grid 1/2 command prints the coverage errors, unadapted files and first
ten blocking checks with their IDs and locations. The default strict
command instead prints a sample of raw failures in inventory order.
For a Grid 1/2 run, the initial mcpp invocation captures the executing
adapter in a private temporary directory. Every subsequent native control
uses that same executable, checking `native_adapter_sha256` before launch.
This avoids mixing different builds if the working tree changes mid-run.
The digest identifies the executable, not fonts or dynamically linked
libraries. A missing capture or changed image fails validation.

Styles for a large set of independent fixtures are read in ordered
[batches](../scripts/dev/grid_wpt_support/cascade_batches.py) of up to
256 documents or 2,048 nodes per Chromium invocation. A larger single
document stays intact. Each batch retains the original Blink flags and
the hidden-tree checks against reading used geometry. A short response
or a browser failure stops the run; the runner does not drop that batch
or substitute earlier values. This only bounds the cascade step, not
the native layout work or the number of checks.

As a regression check, the ordinary reftest cascade (1,134 documents,
25,089 nodes) used 13 batches and the draft cascade (1,838 documents,
40,197 nodes) used 21. Compared with the archived unbatched run, the
parsed raw `files` and ordered `cases` values were equal, including
every failed check. The adapter binary hash changed, so the two ZIPs
and their raw-report hashes are intentionally different.

## Current failure partition

The full Windows run stopped with three blockers. Both the raw and the
Grid 1/2 verdicts are **false**. The counts below partition **300 failed
adapter checks**, not WPT test files or individual JavaScript assertions.
Each check is counted once, even when multiple helper assertions failed.

| Category | Checks | Verification |
| --- | ---: | --- |
| Blocking: mixed horizontal/vertical baseline preferences | 3 | [#6057 and the two placements](grid-mixed-baseline.md); no decision inferred from an open issue |
| Conflict: implicit tracks in resolved values | 120 | [Matching requests](../scripts/dev/grid_wpt_support/track_proof.py) return identical values on both APIs; the ordinary read passes, and the tentative one requires omitting exactly the implicit suffix |
| Conflict: resolved template shorthand | 3 | [Longhands, area strings and geometry](#resolved-template-shorthand) |
| Conflict: percentage item with a natural first line | 2 | [Indefinite flex track and first-line controls](#baseline-cycles-and-safety) |
| Conflict: overflowing reverse-flow baseline group | 3 | [Alignment and minimum sizing](#baseline-cycles-and-safety) |
| Conflict: extra space across spanning tracks | 10 | [Resolved sizes, controls and independent geometry](grid-spanning-contributions.md) |
| Conflict: coordinated content vs. self alignment | 24 | [All borders, margins and Ahem runs](grid-margin-baseline.md) |
| Conflict: fallback of a single baseline participant | 2 | [Outer markers and item offsets](grid-mixed-baseline.md#separate-checklayout-conflict) |
| Conflict: published Grid order vs. editor's draft baseline selection | 3 | [All four host frames, local paint and independent controls](#published-vs-editors-draft-baseline-selection) |
| Conflict: dominant baseline and absolute fit-content | 8 | [Six masks, one system-font layout and one absolute panel](grid-justify-baseline.md) |
| Conflict: fractional offsets vs. fixed reference margins | 3 | [Integer tenths and scaled native controls](grid-float-baseline.md) |
| Conflict: one automatic edge of an overflowing Grid | 7 | Six checkLayout panels and ten numbered subgrid frames, below |
| Conflict: safe overflow with external containing block | 3 | Inset-modified bounds, below |
| Conflict: static baseline uses the subject's edge | 12 | Independent WPT self and container controls, below |
| Conflict: oversized static baseline subjects | 20 | Original bounds, two sizes and both self edges, below |
| Conflict: static baseline on a replaced image | 5 | All texels, original bounds and safe vs. unsafe controls, below |
| Conflict: overflowing auto margins | 2 | Both axes; controls with zero margin, safe alignment and positive free space, below |
| Conflict: cyclic percentage on a canvas | 2 | Replaced-item control, below |
| Content only: extra caption text or completed key input | 2 | [Cross-rendered controls](grid-content-proof.md) |
| Separate Level 3 draft | 66 | Includes three grid-axis [baseline safety checks](#baseline-cycles-and-safety). [Strict comparisons](grid-conformance.md) remain available |

### Resolved template shorthand

[Grid §7.2.6](https://www.w3.org/TR/css-grid-2/#resolved-track-list)
gives used track lists for a generated Grid box.
[CSSOM](https://www.w3.org/TR/cssom-1/#dom-window-getcomputedstyle)
constructs the resolved declaration from longhands;
[shorthand serialization](https://www.w3.org/TR/cssom-1/#serialize-a-css-value)
must preserve those values, as confirmed by
[CSSWG #11382](https://github.com/w3c/csswg-drafts/issues/11382#issuecomment-2880835201).
The [property-index fixture](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/grid-layout-properties.html#L117-L119)
expects the specified shorthand on a resolved read. The specified reads
pass. For 50px Ahem, the two auto columns at line 117 are 150px and
100px. At line 118 the first child wraps; the two area strings need
100px and 50px rows. Line 119 has only one area string but two used
rows, so [§7.4](https://www.w3.org/TR/css-grid-2/#explicit-grid-shorthand)
cannot express the longhands. A successful empty string is distinct from
a failed native query. The [verifier](../scripts/dev/grid_wpt_support/shorthand_proof.py)
requires every geometry and getter control, including a nonempty result
when removing the last child eliminates the implicit row.

### Baseline cycles and safety

[Grid §11.4](https://www.w3.org/TR/css-grid-2/#column-align) tests
whether the **size** of the item depends on an intrinsic track, not
whether the baseline's start offset changes. An indefinite flex track
counts as intrinsic. The item does not receive a
[§12.5 shim](https://www.w3.org/TR/css-grid-2/#algo-baseline-shims).
The [cyclic dependency fixture](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/alignment/grid-self-baseline-not-applied-if-sizing-cyclic-dependency-003.html#L59-L70)
expects participation for natural first lines. In the second panel
the two remaining participants require max(20 + 64, 80) = 84px.
The 50% item starts at 0 and is 42px high, rather than 56 and 43px.
In the third panel its height is 40px but its origin is 0, not 40.
The [verifier](../scripts/dev/grid_wpt_support/cyclic_baseline_proof.py)
requires six full panels and separate percentage, fixed track, auto
height and explicit fallback controls.

For vertical-rl items in a horizontal LTR Grid column, the first
baseline fallback is physical right. [CSS Align §9.3](https://www.w3.org/TR/css-align-3/#align-by-baseline)
positions the **group** using that [safe fallback](https://www.w3.org/TR/css-align-3/#baseline-values).
If it overflows, [§4.4](https://www.w3.org/TR/css-align-3/#overflow-values)
selects flex-start (here physical left). See [CSSWG #1611](https://github.com/w3c/csswg-drafts/issues/1611#issuecomment-380093449).
In the [minimum-contribution fixture](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/layout-algorithm/grid-minimum-contribution-baseline-shim-vertical-rl.html#L58-L75)
the two 50px margin boxes share a line at opposite edges, requiring
100px. The area sizes 75, 75 and 88px match. The
[additional checks](../scripts/dev/grid_wpt_support/baseline_safety_proof.py)
distinguish the safe positions (0, 50) from right alignment (−25, 25)
or (−12, 38) without changing the original negative expectations.

The corresponding Grid Lanes fixtures use the same grid-axis baseline
rule, but do not assert the absolute child's height. The
[draft verifier](../scripts/dev/grid_wpt_support/lanes_baseline_safety.py)
requires the original Grid evidence, both sets of twelve source panels,
and a second set of native direction, track-width and item-size controls
on the Lanes host. These three raw failures are **draft differences**,
not extra Grid 1/2 conflicts. A changed geometry or a missing control
still blocks acceptance.

### Published vs. editor's draft baseline selection

With no alignment group in the edge row, the published
[Grid 1 §10.6](https://www.w3.org/TR/2025/CRD-css-grid-1-20250326/#grid-baselines)
and [Grid 2 §11.6](https://www.w3.org/TR/2025/CRD-css-grid-2-20250326/#grid-baselines)
choose an item in grid order **before** synthesizing a missing baseline.
The [editor's draft](https://drafts.csswg.org/css-grid-2/#grid-baselines)
looks for a natural baseline in the row first. The
[pinned test](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/alignment/grid-container-baseline-item-without-baseline-001.html)
puts an empty 40px item before an Ahem line. Its reference has only the
text in flow. Thus the first baseline measured from the frame top is
5 + 40 = 45px under the TR, vs. 5 + 0.8 × 20 = 21px in the reference.

[CSS Inline §baseline-source](https://www.w3.org/TR/css-inline-3/#baseline-source)
makes the default inline-block a **last** baseline control (21px on
both sides). The explicit first-baseline inline-block, table cell and
inline-flex use the **first** baseline. A difference in the exported
coordinate fails the comparison even when every local pixel matches.
The [evidence check](../scripts/dev/grid_wpt_support/export_order_proof.py)
requires both pinned sources, all four frames and full local paint traces.
Four more native controls vary the border to 7px and empty height to
32px, testing first and last in a one-row and two-row grid. It does not
change the adapter's returned geometry or the raw comparison.

### Scrollable padding edge

[Grid §5.3](https://www.w3.org/TR/css-grid-2/#overflow) includes the grid
in scrollable overflow. [Overflow §2.2](https://www.w3.org/TR/css-overflow-3/#scrollable)
includes in-flow Grid item margin boxes. Under
[Grid §10.1](https://www.w3.org/TR/css-grid-2/#abspos-items) a missing
line is auto; with one real line and a trailing auto, the end is the
padding edge of the scrollable area. The
[CSSWG resolution on #13930](https://github.com/w3c/csswg-drafts/issues/13930)
makes an exception for a **fully auto axis**, which uses the local padding
edges. It does not exempt a single auto end. The rule here is not inferred
from a browser screenshot. In particular, the motivating example in
#13930 uses a Grid with the default visible overflow.

The [geometry verifier](../scripts/dev/grid_wpt_support/scroll_area_proof.py)
uses the pinned HTML, reconstructs each checkLayout attribute and replay
message, and compares every box, edge and both track lists. For each
case a separate native measurement removes the cause of overflow:

- `abspos/grid-positioned-items-within-grid-implicit-track-001.html`:
  the explicit 200px and 300px tracks and two 100px implicit tracks
  on either side give 900px. With 15px padding on both sides this
  puts the far edge at 930, not 830. From lines 3 and 2 the resulting
  widths are 215 and 515 instead of 115 and 415. RTL puts the physical
  left at −100 instead of 0. A 900px-wide content box removes the
  overhang without changing any track or absolute width.
- `grid-definition/grid-auto-repeat-intrinsic-001.html`: for both
  auto-fill and auto-fit the min-content width is 10 + 60 = 70, yet
  the in-flow item is 100px wide. Line 3 exists and line 4 does not.
  Thus `3 / 4` covers [70,100], not [70,70]. By contrast `4 / 5`
  resolves to two auto edges and still covers [0,70]. Reducing the
  in-flow item to 70px restores a zero-width third absolute box.
- `subgrid/abs-pos-002.html`: [the reference verifier](../scripts/dev/grid_wpt_support/subgrid_area_proof.py)
  checks all ten frames. The shared Grid spans 8 × 30px. Two 3px
  borders leave 234px. Its empty edge tracks already account for
  subgrid insets; [§9](https://www.w3.org/TR/css-grid-2/#subgrids)
  ignores content distribution on that axis. The reference instead
  has independent tracks totalling 27 + 7 × 30 = 237px. Only the
  reference's three single-auto ends in frames 1, 2 and 7 (zero-based)
  extend by 3px: 3 × 3 × 17 = 153 different pixels. Shortening only
  the unused final track in those control frames to 27px must reproduce
  the full original test drawing stream, including the glyph masks.

These seven failures and seven related Level 3 comparisons contribute
14 strict failures. The separate controls
neither modify the pinned inputs nor replace the strict results.

### Overflowing auto margins

The pinned [inline](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/alignment/grid-item-auto-margins-overflow-001.html)
and [block](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/alignment/grid-item-auto-margins-overflow-002.html)
tests explicitly require ignoring `unsafe end` when a start margin is
auto. [Grid 1 §10.2](https://www.w3.org/TR/css-grid-1/#auto-margins)
and [Grid 2 §11.2](https://www.w3.org/TR/css-grid-2/#auto-margins)
instead specify zero auto margins **and overflow as specified by box
alignment**. The [2021 change](https://github.com/w3c/csswg-drafts/commit/7b78f0dd7648fc258be1ecdb20ebdf9b6be089e1)
to require start alignment was [reversed during synchronization](https://github.com/w3c/csswg-drafts/commit/b9036bec7d455807563ed68165c7ef974ceacf9e).
This uses the published text, not an inference about CSSWG's intent.

The [control](../scripts/dev/grid_wpt_support/auto_margin_proof.py)
requires the pinned source and reference, every native paint command
and the exact 5,000-pixel mismatch. The 100px green item in the first
50px track ends at 50, so starts at −50, exposing the second red track.
With a zero margin it must stay at −50; with safe end or unsafe start
it must move to 0. With a 20px item and unsafe start the auto margin
must now consume 30px while a zero margin must consume none. All six
layouts per axis require both the native geometry and paint to match.

### Inset-modified bounds

[Grid §10.2](https://www.w3.org/TR/css-grid-2/#abspos-items) gives the
static-position rectangle of a Grid child. Under
[Position §3.5.1](https://www.w3.org/TR/css-position-3/#resolving-insets)
both auto insets are determined **before** overflow alignment.
[Alignment §4.4.1.2](https://www.w3.org/TR/css-align-3/#overflow-values)
then uses the inset-modified containing block (IMCB) and the overflow
limit, not just the static rectangle. These cases have no scroll extension.

- Horizontal safe center in a 25px block: the static center is 15.5px.
  The symmetric IMCB spans [6,25]. The 35px child does not fit even
  in [0,25], hence its top is 0, not the reference's 6.
- Safe start in the 50×25 block: the static content begins at logical
  offsets (7,8). The 50px square covers both shortened intervals. It
  exactly fits the full 50px axis, and overflows the 25px axis. Both
  coordinates are 0 in the outer block. The ordinary start reference
  remains at (7,8) or (−7,8) after reflection in vertical-rl.

[The verifier](../scripts/dev/grid_wpt_support/outer_cb_proof.py)
reconstructs both inputs, drawing lists and strict differences.
[CSSWG #11934](https://github.com/w3c/csswg-drafts/issues/11934) tracks
possible changes. This assessment uses the published text, not a
prediction of the resolution.

### Static baseline fallback

The 37 additional strict failures are all in the floated static-position
panels. [Grid §10.2](https://www.w3.org/TR/css-grid-2/#static-position)
gives a sole subject, not an in-flow baseline group.
[Align §4.2](https://www.w3.org/TR/css-align-3/#baseline-values) uses
`safe self-start` / `safe self-end`. The [resolution on #13539](https://github.com/w3c/csswg-drafts/issues/13539#issuecomment-4556474384)
confirms the subject-relative edges, **not** the overflow algorithm.
For safety this assessment uses the published
[8 October 2026 Align §4.4.1.2](https://www.w3.org/TR/2026/WD-css-align-3-20261008/#auto-safety-position),
which explicitly includes safe alignment. The March 2025 Alignment
draft did not include it there. The [original containing block](https://www.w3.org/TR/css-position-3/#original-cb)
precedes Grid area adjustments. See #11934 above for the open question
about two auto insets. These are differences from this reading of the
published texts, not a CSSWG ruling on the tests.

- [12 self-edge panels](../scripts/dev/grid_wpt_support/static_baseline_proof.py):
  in the positioned RTL Grid, a 6px-wide LTR subject in [74,94]
  falls back to x=74, not x=88. The block reference requires the
  latter. Separate, passing WPT queries for `self-start` and `start`
  reproduce each entire drawing respectively. The verifier checks
  the opposite preference and vertical writing as well. With an external
  containing block the comparison requires both placements to fit the
  viewport. An ordinary self-edge control alone cannot prove safety.
- [20 local overflow panels](../scripts/dev/grid_wpt_support/static_overflow_proof.py):
  the static rectangle and IMCB are both [66,68], and the padding
  box is [65,69]. A 6px box fits neither, so its low edge is 65, or
  69−6=63 if start is on the right. Neither is the reference's 62
  or 66. The assessment requires both original edge controls and 80
  additional native command streams: first and last baseline vs.
  explicit safe self alignment for 6px and 1px subjects.
- [Five image panels](../scripts/dev/grid_wpt_support/static_image_proof.py):
  four use the same local bounds. For the fifth, the two floats fit on
  one line. The second starts 33px after the first. The 16px-high
  image would begin 4px above the viewport, so it moves down to y=0
  (tile y=56, versus y=52). The verifier checks the source and reference
  hashes, PNG, all 32 image runs and five background/border layers.
  Eleven extra commands test safe and unsafe edges and shifting the
  viewport up by exactly 4px. The reference position must then fit.

The adapter gives independent tiles a common paint origin of (64,64),
not a common absolute containing block. It accounts for earlier floats,
body margins and minimum clearance at each clearing break. It does not
simulate intervening line boxes. Replaying the 690 static-position
checks after adjusting the 332 external requests changed no actual or
expected draw commands. None of the added controls counts as a WPT pass.

### Replaced-item control

For the two square canvases, the block size depends on a min-content row
which itself depends on the canvas. [Sizing §5.2.1](https://www.w3.org/TR/css-sizing-3/#intrinsic-contribution)
resolves the cyclic preferred or maximum percentage against zero in
that axis. There is no transferred length floor. The
[control](../scripts/dev/grid_wpt_support/canvas_proof.py) requires a
0px track, **both** zero-height boxes, and no ink. A second native layout
uses the canvas's natural height as a definite row: 100% of 100 or 50% of
200. Both controls must now produce the exact 100px green reference
square. A missing image, a failed request or a blank paint stream alone
cannot explain the discrepancy. See [CSSWG #12133](https://github.com/w3c/csswg-drafts/issues/12133).

These controls test the local interpretation of the cited rules. They
do not certify a browser implementation or cover features absent from
the [native engine](grid-conformance.md).
