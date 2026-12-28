# Grid Lanes auto-fit conformance note

## Decision

CGPUI follows the current Grid Lanes draft for this heuristic. [Grid 3 3.3.1](https://www.w3.org/TR/css-grid-3/#repeat-auto-fit)
says that all explicitly occupied tracks are occupied, then “with the sum of the
spans of all auto-placed items as N, all unoccupied tracks up to the Nth such
track are considered occupied.” It does not say “the first N physical tracks.”

## Evidence

- grid-lanes/track-sizing/auto-repeat/column-auto-repeat-019.html and its row
  analogue exercise explicit placements mixed with auto spans. For columns,
  CGPUI keeps **five** 100px tracks: explicitly placed items occupy two
  and auto spans reserve three more. The pinned WPT expects **three**
  100px tracks followed by seven zeros. Its prefix already includes the
  explicitly occupied tracks.
- column-subgrid-auto-fit-002.html and row-subgrid-auto-fit-002.html expect
  `100px 0px 0px`. CGPUI reports `100px 100px 0px`: the explicitly
  occupied first track does not consume the automatic item's budget.
- Chromium's grid_lanes_layout_algorithm.cc comments implement the physical-prefix
  heuristic. This is interoperability evidence, not the normative oracle.
- CSSWG issue [#12485](https://github.com/w3c/csswg-drafts/issues/12485) records the
  2025 resolution not to stretch/collapse tracks during intrinsic repetition
  counting. CSS Grid 3 commit
  [6bb8ba3](https://github.com/w3c/csswg-drafts/commit/6bb8ba3932ba7fa) is the source
  of the current “do not collapse during hypothetical sizing” wording.

## Native regression probes

tests/ui/grid_lane_repeat_test.cpp covers both axes, mixed explicit/automatic
occupancy, overlapping placements and reversed traversal. The sizing tests
in tests/ui/grid_lane_repeat_sizing_test.cpp include §12.5.1 distribution to
non-affected tracks. Both are registered in tests/ui/mcpp.toml.

The runner still reports pinned browser-comparison differences honestly. No failing
WPT is reclassified as passed or hidden by the adapter.
