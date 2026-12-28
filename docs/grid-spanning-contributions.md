# Spanning contributions: CSS Grid vs. the pinned WPT fixtures

The strict gate counts ten mismatches in the three files below. They
are not expected passes or excluded tests. This note explains why removing
the second distribution step would change the specified behavior.

## Distribution order

[Grid Level 2 §12.5.1](https://www.w3.org/TR/2025/CRD-css-grid-2-20250326/#extra-space)
first distributes space among the affected tracks up to their limits. If
space remains and the item spans both kinds of tracks, the algorithm then
distributes to **non-affected** tracks up to their limits. Only after that
does it distribute beyond limits. Which tracks are affected changes with
the phase in [§12.5](https://www.w3.org/TR/2025/CRD-css-grid-2-20250326/#algo-spanning-items).
The [July 2023 edit](https://github.com/w3c/csswg-drafts/commit/0cadf5297d3fd3584ca8a74ac0a86d6f28ab4ca2)
and [CSSWG resolution](https://github.com/w3c/csswg-drafts/issues/3648#issuecomment-1640973359)
apply to both Level 1 and Level 2. The wording does not restrict the added
step to fixed tracks or to base sizes.

## Automatic minimum vs. intrinsic track minimum

The minimum contribution in the first phase is not necessarily a
min-content contribution. [Grid §6.6](https://www.w3.org/TR/css-grid-2/#min-size-auto)
requires a spanned track with an automatic minimum before the item can
receive a content-based automatic minimum. With tracks
`auto min-content min-content` and two 100px runs spanning lines 1–3 and
2–4, respectively, only the first qualifies. Initial base sizes in a
definite 100px grid are therefore 50, 50, 0. The next phase shares the
remaining 50 of the second run between the last two tracks, yielding
**50, 75, 25**. Giving that run an explicit 100px minimum instead yields
**50, 50, 50**. This distinction is tested in both axes separately from
the non-affected-track distribution below.

## Numerical checks

The [columns](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/grid-definition/grid-template-columns-fit-content-001.html)
and [rows](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/grid-definition/grid-template-rows-fit-content-001.html)
examples use 5px gaps and a 30px / 100px min-/max-content contribution.
All sizes below are in CSS pixels, in logical track order, excluding gaps.
The native numbers are from resolved track queries on the same item trees,
not estimates from reftest pixel counts.

| Columns / rows line | Track list | CGPUI | WPT reference |
| --- | --- | --- | --- |
| 162 / 165 | `fit-content(40px) max-content` | 40, 55 | 0, 95 |
| 169 / 172 | `min-content fit-content(40px)` | 55, 40 | 12.5, 40 |
| 182 / 185 | `min-content fit-content(40px)` | 45, 50 | 0, 50 |
| 226 / 229 | `min-content max-content fit-content(30px)` | 15, 60, 15 | 0, 90, 0 |

* **162 / 165**: a single-track item has already set the second track's
  base and limit to 50. During max-content minimum sizing, 45 remain.
  The first track takes 40 before the second exceeds its limit by 5.
* **169 / 172**: each track starts at (30 − 5) / 2 = 12.5. Both growth
  limits become finite in the intrinsic-maximum phase and are marked
  infinitely growable for the next phase. The second grows to 40; the
  non-affected first absorbs the remaining 100 − 5 − 40 − 12.5 = 42.5.
* **182 / 185**: the second track has a 50 minimum even though its
  fit-content argument is 40. Its growth limit cannot increase. The
  infinitely growable first track instead takes 100 − 5 − 50 = 45.
* **226 / 229**: the middle max-content track already has a 60 base
  and limit. The other tracks split the remaining 100 − 10 − 60 = 30.

For [minmax columns, lines 146 and 154](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/layout-algorithm/grid-minmax-spanning-items-columns-001.html#L146-L159),
the two tracks are `minmax(min-content, 50px) minmax(max-content, 140px)`.
The 50 / 170 contributions initially give 25 to each track. Only the
second has a max-content minimum. It takes 115 up to its limit of 140,
leaving 5 for the first. Maximization then reaches **50, 140**, not the
fixture's **50, 145**.

The fit-content references predate the 2023 edit. The later
[WebKit export](https://github.com/web-platform-tests/wpt/pull/63140)
explicitly retained the legacy checkLayout expectations. Skipping
non-affected distribution reproduces all three fixtures' numbers, but
also violates the fixed-range example in the CSSWG resolution. The
independent native tests in `tests/ui/grid_spanning_contribution_test.cpp`
and `tests/ui/grid_track_test.cpp` cover the calculations without changing
the upstream checks. Upstream clarification or corrected references are
still needed to resolve the discrepancy.

## Reproducing the Grid 1/2 evidence

The Grid 1/2 report labels these discrepancies
`non-affected-track-distribution` only after independent checks. This label
does not change the strict WPT results. [The arithmetic module](../scripts/dev/grid_wpt_support/spanning_distribution.py)
uses only the reviewed item tree, track definitions, contributions and gaps.
It derives both the specified track vector and the vector obtained by
omitting the non-affected step. [The probe](../scripts/dev/grid_wpt_support/spanning_proof.py)
checks the upstream fixture and reference digests and runs four native
queries for each candidate:

1. Read the resolved track list on the original item tree. Require exact
   agreement with the calculated Grid 1/2 vector.
2. Repeat the original layout and reproduce the original strict failure.
3. Run a separate control with **only** the track list fixed to the
   calculated Grid 1/2 sizes. Require a byte-identical native stream:
   frame, baseline and all paint commands for the panels; every box and
   used edge for the geometry fixtures. The report records the matching
   stream's SHA-256. This also checks paint for the two columns cases
   where the original comparison stopped at a frame-height difference.
4. For panels, require that substituting the pre-2023 vector alone
   exactly reconstructs the original reference request and run it. For
   **both** streams, independently reconstruct every Ahem line break,
   ink rectangle, panel fill, track marker, frame and baseline. This
   rejects errors shared by the native test and the fixed-size control. For
   geometry, run that control against every original attribute, require
   the full set to pass there, and cross-check both layouts independently
   against calculated rectangles and the original checkLayout failure
   ordinals. An unrelated height or position error is not excused.

The controls are additional queries, not changed fixtures. A failed
probe, unrecognized configuration, missing trace or non-reproducible
difference leaves the original failure unresolved. Re-run the complete
acceptance command in [Grid conformance](grid-conformance.md) to refresh
these proofs. The arithmetic and fail-closed behavior can also be tested
with `python -B tests/ci/grid_wpt_spanning_proof_test.py`.
