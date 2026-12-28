# Grid Lanes: inherited row names in an RTL subgrid

The pinned [row-line-names-008 test][test] and [reference][ref] disagree
with CGPUI in panels **12, 15 and 16** (one-based). Keep all three failures
visible in the WPT gate. The reference appears to reverse the inherited
**row** names when only the **inline** direction changes.

## How to resolve the lines

- [Grid 3 §3.2](https://www.w3.org/TR/css-grid-3/#subgrids) uses regular
  subgrid rules for the grid axis. The exception for auto-placed subgrids
  does not apply: all three start at parent row line 2 with a definite span.
- [Grid 2 §9](https://www.w3.org/TR/css-grid-2/#subgrids) assigns explicit
  names to corresponding lines, **in addition to** local names. Line
  numbering follows the subgrid's writing mode. [§8.3](https://www.w3.org/TR/css-grid-2/#line-placement)
  associates `grid-row-start` with block-start, including when defining
  the [absolute containing block](https://www.w3.org/TR/css-grid-2/#abspos-items).
- The test's `.vr` rule sets only `direction: rtl`. [Writing Modes 4 §2.1](https://www.w3.org/TR/css-writing-modes-4/#direction)
  changes the inline base direction. Both boxes still use
  [horizontal-tb](https://www.w3.org/TR/css-writing-modes-4/#block-flow);
  block-start remains the top edge. Parent row line *p* thus maps to
  local line *p* − 1 within these spans, for both LTR and RTL.

| Panel | Parent lines named `a` within the span | Local `a` declaration | Placement | Resolved rows | Reference |
| --- | --- | --- | --- | --- | --- |
| 12 | 2, 3, 4, 5 | 1 | `a -1` | `4 / auto` | `6 / auto` |
| 15 | 4 | 5 | `a / span a` | `3 / 5` | `5 / 7` |
| 16 | 4 | 5 | `a / a 2` | `3 / 5` | `5 / 7` |

The matching LTR controls (panels 4, 7 and 8) have identical row inputs.
In native paint, each RTL silver box starts at the same vertical offset
as its LTR control: 90px, 60px and 60px from the subgrid's top, respectively.
The RTL reference instead gives the first box zero height and starts the
last two at 120px. The [column counterpart][columns] really does reverse
the inline axis and also has an extra parent `[a]` on line 2 in its last
two panels. It is not a row-placement oracle.

## Implementation comparison

An independent headless Chrome 158 check with experimental features enabled
matched the reference's vertical offsets. [Blink][blink] passes one
`direction` comparison to both axes when [merging explicit names][merge].
By contrast, [Gecko's source][gecko] compares the inline and block starts
separately for the two line maps. This is source evidence, not a Firefox
test result. CGPUI's [shared_axis](../src/ui/element_grid_subgrid_axis.cpp)
checks the direction of the shared physical axis before
[inheriting names](../src/ui/element_grid_subgrid_names.cpp).

The [native regression](../tests/ui/grid_lane_subgrid_test.cpp) uses
unequal tracks and tests both directions plus a mirrored column control.
Browser measurements are **not** inputs to either command:

```powershell
pwsh -NoProfile -File scripts/dev/test.ps1 -p tests/ui grid_lane_subgrid_test grid_lane_inheritance_test
python -B scripts/dev/grid_wpt.py --filter 'grid-lanes/subgrid/grid-subgridded-to-grid-lanes/line-names/row-line-names-008.html'
```

[test]: https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/grid-lanes/subgrid/grid-subgridded-to-grid-lanes/line-names/row-line-names-008.html#L124-L155
[ref]: https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/grid-lanes/subgrid/grid-subgridded-to-grid-lanes/line-names/row-line-names-008-ref.html#L120-L151
[columns]: https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/grid-lanes/subgrid/grid-subgridded-to-grid-lanes/line-names/column-line-names-008.html#L158-L169
[blink]: https://github.com/chromium/chromium/blob/cb5b97749aa09dd85cc76f252218d21e040bbb3b/third_party/blink/renderer/core/layout/grid/grid_line_resolver.cc#L328-L358
[merge]: https://github.com/chromium/chromium/blob/cb5b97749aa09dd85cc76f252218d21e040bbb3b/third_party/blink/renderer/core/layout/grid/grid_line_resolver.cc#L70-L106
[gecko]: https://github.com/mozilla/gecko-dev/blob/649a103198d8e0c703ee32836ecc790dc7413c0f/layout/generic/nsGridContainerFrame.cpp#L5305-L5346
