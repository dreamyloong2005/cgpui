# Stacking-axis baseline discrepancy

The pinned [Grid Lanes content alignment reftest](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/grid-lanes/baseline/grid-lanes-grid-item-content-baseline-001.html)
compares floats containing Grid Lanes with [ordinary Grid controls](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/grid-lanes/baseline/grid-lanes-grid-item-content-baseline-001-ref.html).
Twelve of its 24 panels disagree (source lines 55–60 and 73–78).
These are **failures** in the strict run, not accepted differences.

* [Grid 3 §6.5](https://drafts.csswg.org/css-grid-3/#masonry-baseline-alignment)
  says baseline alignment is not supported in the stacking axis.
  The fixtures place each item in a separate track; their block
  directions are parallel to the stacking axis.
* [Box Alignment §5.4](https://drafts.csswg.org/css-align-3/#baseline-align-content)
  specifies that `align-content:baseline` with `self-start` and no
  auto margins is coordinated. In the ordinary Grid reference all three
  `.fb` items are in the same row or column; the smaller items must gain
  used padding. The reference explicitly sets both self-alignments to
  `self-start`, so switching from Grid Lanes changes group membership.

For example, on line 55, Ahem sizes are 15, 30, and 10px with 1px
borders, so their first alphabetic baseline distances from the top are
13, 25, and 9px. All borders start at y=3 in both native trees. The
Grid Lanes items have no shared row: the first black glyphs start at
y=4, 4, 4. Ordinary Grid adds 12, 0, and 16px of padding: the same
glyphs start at y=16, 4, 20. Both frames measure 67×68. The mismatch
is visible even without any assumptions about fractional rasterization.

`grid_lane_content_baseline_test.cpp` checks that changing from shared
tracks to independent stacking removes internal shims. The corresponding
ordinary Grid behavior is covered in `grid_content_baseline_test.cpp`.
The comparison preserves both authored trees, including the last-baseline
declaration that some cascades ignore. A corrected reference or CSSWG
clarification is needed to reconcile these cases.
