# Content baselines: coordinated margin edges

The pinned [source](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/alignment/grid-item-content-baseline-001.html#L94)
and [reference](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/alignment/grid-item-content-baseline-001-ref.html#L93)
use different alignment methods. The source asks for content alignment.
The reference uses self alignment with explicit padding; its invalid
`self-stretch` declarations do not override baseline self alignment.

## Independent geometry

* [Grid 2 §12.5](https://www.w3.org/TR/css-grid-2/#algo-content) accounts
  for both kinds of baseline shim in intrinsic track sizing. A shim for
  sizing is not an instruction to put the extra space outside the border
  during final content alignment.
* [Box Alignment §5.4](https://www.w3.org/TR/css-align-3/#baseline-align-content)
  requires a coordinated self-alignment preference: the item's start
  (last baseline: end) **margin** edge must align with the corresponding
  edge of its containing block. These subjects have no auto margins.
  They share a single track with matching block flow and preference, even
  when their block flow is opposite to that of the Grid. No synthesized
  orthogonal baseline is needed in the axis being checked.
* [Writing Modes §4.2](https://www.w3.org/TR/css-writing-modes-4/#dominant-baseline)
  selects the alphabetic baseline for sideways Ahem. Measured from the
  right the distance within a line is 4/5 em; from the left it is 1/5 em.
  Add margin, border and padding on the aligned side. Subtract each
  resulting distance from their maximum. This gives the minimum shim
  required by [Box Alignment §9.3](https://www.w3.org/TR/css-align-3/#align-by-baseline).
  In the source it belongs inside the border, in the reference outside it.

For example, the first-baseline vertical-rl subjects at line 94 align their
**right** edges. The 3px left margin is not on that side. For font sizes
20/30/10px the distances including the border are 17/25/9px: the required
shims are 8/0/16px. The reference adds just 5px on the first span, forcing
its right edge 3px inwards when the text baselines align. Both tracks are
62px wide. The aligned glyphs agree but the first span's right border ends
at x=65 in the source and x=62 in the reference. This accounts for all 86
differing pixels, not an allowed tolerance.

At line 98 of `grid-item-content-baseline-002.html`, the reference
uses first baseline in vertical-rl children of a vertical-lr Grid.
The three lines are 37, 32 and 32px from the right margin edge.
Before applying safety the external shims are 0, 5 and 5px and the
group needs 105px. In a 100px row the
[safe group fallback](https://www.w3.org/TR/css-align-3/#baseline-values)
moves all three boxes 5px right: the net insets are −5, 0 and 0px.
This changes the reference, not the coordinated content edges of the
source. The 750-pixel mismatch is still a failure. Additional native
controls check both sides at 100, 104, 105 and 106px and verify that
removing the margin restores equality at 100px.

## What the automated proof checks

[margin_baseline_proof.py](../scripts/dev/grid_wpt_support/margin_baseline_proof.py)
checks the paired source digest, reads both panel lines and reconstructs
both native inputs independently. It predicts the auto or 100px track,
every border, background (including content clipping), and Ahem square
in paint order. It requires exact equality to **both** native command
streams and to the reported pixel difference, and at least one reference
margin edge must be displaced. This comparison is local to each float,
like the underlying native adapter. It does not measure the page's float
placement in a browser.

At the pinned revision, the four files have 24 such conflicts and 24
matching reverse-flow controls without a margin. No failing ID or pixel
count is an input to the calculation. Unexpected inputs, missing results
or any unexplained paint command yield no evidence. The WPT comparison
itself still fails and is retained unchanged.
