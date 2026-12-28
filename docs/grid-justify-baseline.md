# Inline-axis first baseline: natural lines and absolutely positioned boxes

The pinned [Grid test](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/alignment/grid-baseline-justify-001.html)
and its [inline-block reference](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/alignment/references/grid-baseline-justify-001-ref.html)
contain four panels. They need separate checks. In particular, the second
panel's absolute-position discrepancy does **not** exempt the two in-flow
panels from first-baseline alignment.

## Panels one and three: which baseline?

The column's alignment context is established by the **grid container**,
not by the individual vertical line boxes
([CSS Align §9.2](https://www.w3.org/TR/css-align-3/#baseline-sharing-group)).
[Section 9.3](https://www.w3.org/TR/css-align-3/#align-by-baseline)
uses that context's dominant baseline by default. The initial
`dominant-baseline: auto` applies to grid containers and is alphabetic in
horizontal writing modes per
[CSS Inline §4.1](https://www.w3.org/TR/2024/WD-css-inline-3-20241218/#dominant-baseline-property).
The vertical line has a natural set of baselines. Its own default for
aligning inline content is central, but this does not itself make the
container's requested baseline central. The axis-compatible writing-mode
rule in [CSS Align §9.1](https://www.w3.org/TR/css-align-3/#baseline-export)
concerns **synthesis**, not choosing which natural baseline to use.

For these Ahem lines the alphabetic baseline is four fifths of an em
from the right. The first three runs have 20, 40 and 10px em sizes,
10px borders, and 3, 1 and 1 lines. A shared first baseline thus requires
right offsets of 16, 0 and 24px. The widest aligned extent is
`16 + 10 + 3 × 20 + 10 = 96`px. Using the central baseline instead
would give offsets of 10, 0 and 15px and a 90px extent. No exception
is granted for this difference.

## Panel two: an independent conflict

In the test at line 89 the grid has a fixed 96 × 80px content box, a
3px border and **only absolute children**. All four have
`justify-self: baseline`. In the reference they do not have this
declaration. Their `auto` behaves as `normal` for actual absolute
positioning ([CSS Align §6.1](https://www.w3.org/TR/css-align-3/#justify-self-property)).

The first three children have a definite right inset and auto left
inset. Their shrink-to-fit widths and right positions agree in both
documents. The fourth, a single 10px Ahem NBSP in vertical-rl, has
`left: 0; right: 0; bottom: 0; height: 10px`, with 10px borders at
left and right.

* [Position §4.1](https://www.w3.org/TR/css-position-3/#abspos-auto-size)
  gives this non-replaced `normal` reference child a stretch-fit outer
  width of 96px. In contrast, the test's `baseline` gives it a
  fit-content width, i.e. `10 + 10 + 10 = 30`px including borders.
* [Position §5](https://www.w3.org/TR/css-position-3/#abspos-alignment)
  uses self-alignment for two definite opposing insets and no auto
  margins. Without a shared alignment context,
  [CSS Align §4.2](https://www.w3.org/TR/css-align-3/#baseline-values)
  requires **safe self-start**. In vertical-rl, the subject's horizontal
  start is right; 30px fits, so the item stays right-aligned.
* Measured from the panel's outer corner, the fourth border box is
  `(69, 73, 30, 10)` in the test and `(3, 73, 96, 10)` in the
  reference. Both right strips begin at x=89. The left strips begin at
  x=69 and x=3. Two disjoint 10 × 10px strips differ, starting at
  (3, 73). This is a strict WPT **failure**.

[The verification code](../scripts/dev/grid_wpt_support/justify_baseline_proof.py)
checks both source digests, the extracted input, all frame edges,
all 17 paint rectangles on each side, and the strict failure record.
The previous left-aligned 30px result also differed by 200 pixels,
but its first difference was at (23, 73). It fails this independent
check. In an isolated 96px-wide Chromium comparison, `baseline` likewise
produced a left-aligned 30px box, unlike explicit `safe self-start`.
The browser is not the acceptance oracle.

Run `python -B tests/ci/grid_wpt_justify_baseline_proof_test.py` for the
positive and negative controls. Re-run the full command in
[Grid conformance](grid-conformance.md) for the native WPT evidence.

## The seven opposing controls

The horizontal grid's alphabetic baseline also applies to two groups
of tests whose expectations instead match **central** natural baselines.
The Grid 1/2 verifier checks that counterfactual as well; it does not
simply disregard failures in those files. The cited Inline and Alignment
documents are W3C Working Drafts referenced for Grid's delegated behavior,
not evidence of a published WPT correction.

### Six masks with vertical-lr Ahem runs

In [changes-grid-area-size-007](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/alignment/self-baseline/grid-self-baseline-changes-grid-area-size-007.html)
through -012 the two items in the first column share a first baseline.
For `vertical-lr`, lines advance to the right and the line-under edge is
left. The Ahem alphabetic baseline is 0.2em from this edge. An empty
item synthesizes from the left border edge. The second row has a 20px
run, so the first item needs a shim of 4 − 2 = 2px (text) or 4 − 0 = 4px
(empty). Substituting a central baseline **for natural text runs** gives
the masks' 5px or 10px shims instead.

With 50px rows, the 10px run `XX XXXX XX` wraps to three lines,
while `XX X` in the next column fits in one. Thus the first track is
32px, or 44px when its first item is the empty 40px square. The next
track is 10px. For -008 the distributed space is (100 − 32 − 10) / 3.
For -011 the gutter is 20px. The reference is a single 100px green square.

| File suffix | 007 | 008 | 009 | 010 | 011 | 012 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Differing native pixels | 150 | 130 | 240 | 150 | 210 | 240 |
| Red pixels under the central-text control | 0 | 0 | 0 | 0 | 0 | 0 |

[The mask verifier](../scripts/dev/grid_wpt_support/dominant_baseline_proof.py)
checks the pinned sources, all authored red and native green commands,
the reference, native float coordinates, any sampled coordinates,
independently counted red pixels and first difference. The control
replaces no original command or expectation.

### Two baseline-sharing groups in a system font

[grid-justify-baseline-002](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/alignment/grid-justify-baseline-002.html)
uses the default font, **not Ahem**. In each group a 20px first-baseline
run with two lines has 20px padding plus a 20px margin at its starting
side. It pairs with 30px and 16px opposite-flow last-baseline participants.
Their lines have the same orientation. Let `u(e)` be the distance from the
left of a line box to its alphabetic baseline. With CSS line-height equal
to the em size, it is
`e/2 − (font baseline − natural line height/2)`. A space's glyph advance
does not determine this distance.

The group's shared baseline is `140 + u(20)` on the right and
`40 + u(20)` on the left. The peer border boxes therefore start at
`140 + u(20) − e − u(e)` and `40 + u(20) − u(e)`, respectively.
Using `u(e) = e/2` gives exactly the WPT offsets 120, 105, 126, 20,
35, 42. Using the isolated native font metrics in the Windows run gave
120, 109, 124, 20, 39, 40 after offset rounding. These latter numbers
are system-dependent, not fixed expected values.

[The text verifier](../scripts/dev/grid_wpt_support/dominant_baseline_labels.py)
queries the default face directly for the two runs at all three sizes
using [a layout-independent metric probe](../tests/ui/grid_wpt_font_metrics.hpp).
It reconstructs all seven rectangles, margins, padding and offsets.
Both comparisons must match the full geometry and all original
checkLayout outcomes, including the exact failed assertion indices.
Run `python -B tests/ci/grid_wpt_dominant_baseline_proof_test.py` for
the controls.
