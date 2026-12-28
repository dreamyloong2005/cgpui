# Baseline comparison notes

This note records strict WPT comparisons that differ from their hand-authored
reference. They remain failures; no pixel tolerance or source-only bypass is
used.

## grid-baseline-justify-001

The [test](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/alignment/grid-baseline-justify-001.html)
has four panels. The horizontal Grid now selects the alphabetic baseline
of each vertical line. This fixes panels one and three. In panel two
the fourth absolute child uses a 30px fit-content width and falls back
to its own right edge, unlike the stretched 96px reference box.
The right borders now coincide; the left borders do not. Panel four
matches. See [the independent calculation](grid-justify-baseline.md),
including the seven other checks whose expectations use a central
baseline instead. For orthogonal subgrids, the shared axis uses the
ancestor's alignment context and the independent axis keeps its own.
This distinction is covered by `grid_subgrid_baseline_context_test`.

## grid-item-content-baseline-*

The four alignment/grid-item-content-baseline-00{1..4}.html files contain
24 differing panels. In reverse-margin panels (pbe/pbs), the ordinary Grid
source and reference do not describe the same coordinated margin edge. The
source asks for content-baseline alignment while the reference hard-codes
padding values; those values cannot simultaneously match both the baseline and
the opposite margin edge. The native result follows CSS Align section 5.4
coordinated self-alignment rules, so paint differs even when the outer frame
has the same size.

See the [independent margin calculation](grid-margin-baseline.md) for
the geometry of both sides and the exact conditions for recognizing
this conflict in the Grid 1/2 assessment.

* WPT source:
  [grid-item-content-baseline-001.html](https://github.com/web-platform-tests/wpt/blob/master/css/css-grid/alignment/grid-item-content-baseline-001.html)
* CSS Align section 5.4:
  [Baseline Content-Alignment](https://drafts.csswg.org/css-align-3/#baseline-align-content)
* CSS Align section 9.3:
  [Aligning Boxes by Baseline](https://drafts.csswg.org/css-align-3/#align-by-baseline)

## grid-item-mixed-baseline-*

The three alignment/grid-item-mixed-baseline-00{1..3}.html files now have
one differing panel each. The six vertical-rl mismatches were fixed by
resolving a singleton's fallback using its own writing direction.
The [orthogonal baseline analysis](grid-mixed-baseline.md) explains
the remaining vertical-lr group ambiguity (CSSWG #6057), and separately
the conflicting grid-container-baseline-001 offset assertions (#13539).

* WPT source:
  [grid-item-mixed-baseline-001.html](https://github.com/web-platform-tests/wpt/blob/master/css/css-grid/alignment/grid-item-mixed-baseline-001.html)
* CSS Align section 4.2:
  [first/last baseline values](https://drafts.csswg.org/css-align-3/#baseline-values)
* CSS Align section 9.2:
  [baseline-sharing groups](https://drafts.csswg.org/css-align-3/#baseline-sharing-group)

## grid-self-baseline-*-007

The three alignment/self-baseline/grid-self-baseline-{horiz,vertical-lr,vertical-rl}-007.html
comparisons differ only in the second diagram. The references use manually
chosen margins on the second orthogonal group (10px, 15.5px, and 16px); these
values are rounded independently of the baseline metrics. CGPUI computes the
native Ahem ascent/advance and places the second group approximately 0.6px,
0.1px, and 0.6px differently. Those fractions are observable in the strict
native mask comparison, so the result remains a failure. The reference is not
a normative used-value oracle. See the [10× integer check](grid-float-baseline.md).

* WPT source:
  [grid-self-baseline-horiz-007.html](https://github.com/web-platform-tests/wpt/blob/master/css/css-grid/alignment/self-baseline/grid-self-baseline-horiz-007.html)
* CSS Align section 6.4:
  [Baseline Self-Alignment](https://drafts.csswg.org/css-align-3/#baseline-align-self)
* CSS Align section 9.3:
  [baseline positioning](https://drafts.csswg.org/css-align-3/#align-by-baseline)

## Scope

These notes concern ordinary CSS Grid and Box Alignment tests, not the CSS
Grid Level 3 Grid-Lanes draft. The strict runner still executes every panel and
reports differences in its JSON gate. A future WPT/reference correction or a
CSSWG resolution can be applied without changing native comparison policy.
