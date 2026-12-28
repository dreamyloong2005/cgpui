# When the two pages contain different text

The strict WPT comparison remains **failed** in both cases below. The Grid
1/2 report can separately identify a content-only difference. This is a
claim about the layout and paint of the two reviewed native adaptations,
not a claim that either reftest passes in a browser, nor that the Grid
specification decides what text a document should contain.

[content_proof.py](../scripts/dev/grid_wpt_support/content_proof.py) checks
the SHA-256s of the source and reference, reconstructs the reviewed inputs
and reruns the original pair as well as independent controls. The entire
new original-pair result must equal the recorded failure, including both
full-frame hashes, the first differing pixel and the pixel count. Unfamiliar
inputs, missing commands, native errors or a different failure yield no
evidence. No control replaces a source file or the result of a WPT check.

## Subgrid: `reference-caption`

The [test](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/subgrid/subgrid-item-with-margin-left-auto.html)
says “Test passes if there is a filled green square.” The
[reference](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/reference/ref-filled-green-100px-square.xht)
adds “and **no red**” before the period.

- [Grid 2 §9](https://www.w3.org/TR/css-grid-2/#subgrids) governs the
  shared column. The auto margin contributes zero to track sizing and
  there is no remaining inline space for it to absorb
  ([§11.2](https://www.w3.org/TR/css-grid-2/#auto-margins)).
  The 100px column fits two 25px Ahem letters plus a space, but three
  letters and two spaces need 125px. Eight letters occupy four 25px
  lines. The checker verifies the full 100×100 green background and
  all eight green 25×25 commands, including their positions even where
  the ink is invisible against the background.
- Render both the Grid and the independent fixed-size block with each
  of the two complete paragraphs. Both comparisons must have zero
  differing pixels. Under either paragraph the original blocks must
  have the same unrounded position, and exchanging the bodies must
  not change a single glyph command. The checker rejects any overlap
  between the glyph masks and the square.

The Windows replay saw **389** differing pixels for the original pair,
zero in both controls, and the same green square at (8, 55.1679993).
Neither the host-dependent line height nor this count is a threshold.

## Completed input: `completed-input-caption`

In [stale-002](grid-keyboard-replay.md) the unawaited input can finish
after the synchronous changes. The native replay deliberately finishes
all actions. The editing host receives an X at the beginning of the
paragraph, but the static reference still begins with “This”.

The paragraph is a **sibling** of the empty Grid, not a
[Grid item](https://www.w3.org/TR/css-grid-2/#grid-items).
No explicit tracks or items are present, so there is nothing to generate
[implicit tracks](https://www.w3.org/TR/css-grid-2/#implicit-grids).
[Document::flush](../tests/ui/grid_wpt_stale_document.hpp) checks the
unchanged empty track lists, zero children and a 784×0 CSS-pixel Grid
through mutations and input. The proof requires the full `D-FtTxiX`
event trace and only the expected paragraph glyphs on each side.
An independent static document beginning with “XThis” must emit exactly
the same paint command bytes as the edited page, including every glyph
mask. The original reference is also rendered in full and remains
different (3,402 pixels on the Windows replay). This does not infer a
WebDriver screenshot time or assert that CSS Grid specifies editing
semantics.
