# Opposite first-baseline groups and reference float margins

Three second diagrams in `alignment/self-baseline` are **strict WPT
failures**. The Grid geometry and the manually offset floats disagree
in CSS pixels before rasterization.

| Grid case | Group widths (px) | Required second-group inset | Reference float margin | Grid minus reference x | Differing 10× cells |
| --- | ---: | ---: | ---: | ---: | ---: |
| [horiz](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/alignment/self-baseline/grid-self-baseline-horiz-007-ref.html#L47) | 112.6, 102 | 10.6 left | 10 left | +0.6 | 47,760 |
| [vertical-lr](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/alignment/self-baseline/grid-self-baseline-vertical-lr-007-ref.html#L46) | 117.4, 102 | 15.4 left | 15.5 left | −0.1 | 7,960 |
| [vertical-rl](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/alignment/self-baseline/grid-self-baseline-vertical-rl-007-ref.html#L46) | 117.4, 102 | 15.4 right | 16 right | +0.6 | 47,760 |

## Derivation

All four items share one Grid column in the horizontal test or one row
in the vertical tests. Their block flows are parallel in pairs, but the
pairs have opposite block directions. Both pairs request first baseline.
They therefore form **two** sharing groups
([CSS Align §6.4](https://www.w3.org/TR/css-align-3/#baseline-align-self)
and [§9.2](https://www.w3.org/TR/css-align-3/#baseline-sharing-group)).
The text runs along the vertical lines in both groups. This does not
require a synthesized orthogonal baseline for the shared axis.

With `text-orientation:sideways`, the alignment baseline is alphabetic
([Writing Modes §4.2](https://www.w3.org/TR/css-writing-modes-4/#dominant-baseline)).
The [Ahem É](../tests/ui/grid_wpt_ahem_ink.hpp) has a full advance and
ink from the baseline to 0.8 em above. After the clockwise turn its
uninked fifth is on the left. For font size *e* and physical padding
*pl*, *pr*, the distances from the common baseline to the left and
right **margin** edges are:

- *L* = 12 + 4 + *pl* + 0.2 *e*
- *R* = 6 + 5 + *pr* + 0.8 *e*

The [Grid 2 §12.5 baseline shims](https://www.w3.org/TR/css-grid-2/#algo-baseline-shims)
make the group contribution `max(L) + max(R)`, **not** the largest
individual box. In the horizontal variant the two 24/32px items yield
maxima of 52.4 and 60.2px. Reversing which padding is enlarged in the
vertical variants gives 50.8 and 66.6px. The other pair (48/64px) needs
36.8 + 65.2 = 102px in all variants.

The larger group determines the auto track. With start content alignment
there is no extra track stretch. [CSS Align §9.3](https://www.w3.org/TR/css-align-3/#align-by-baseline)
retains each aligned group and uses the resolved
[first-baseline fallback](https://www.w3.org/TR/css-align-3/#baseline-values):
safe self-start. Thus the second group touches the opposite track edge.
The reference floats use the parent block-start edge instead, so
their required inset is the width difference shown above. In every
first diagram the unmodified first group needs only 70px, and the
second group needs 102px. No extra float margin is necessary there.

## What the automatic check verifies

[float_baseline_proof.py](../scripts/dev/grid_wpt_support/float_baseline_proof.py)
pins the six documents and three linked stylesheets, extracts each
reference margin, and reconstructs the native inputs. It computes the
Grid and the two inline-block lines separately in integer tenths of a
CSS pixel. It compares **all 21 ordered commands** per side (background,
sixteen border rectangles, four glyphs), including their colors and the
first passing diagram. The original 10× coverage, failure count and first
different cell must all reproduce.

A second native measurement scales the input lengths, not the resulting
pixels, by ten. Every returned coordinate must then equal the integer
derivation exactly, without rounding or an epsilon. No diagram is shifted
to make the comparison pass. Neither the input WPT margin nor any raw
failure is changed. The evidence concerns the hand-authored geometry,
not author intent or browser screenshot policy.
