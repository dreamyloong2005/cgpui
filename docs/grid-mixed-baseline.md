# Orthogonal Grid baseline fallback

[Box Alignment §4.2](https://www.w3.org/TR/css-align-3/#baseline-values)
uses `safe self-start` / `safe self-end` for first / last baseline
**self** alignment. A singleton with space to move therefore follows its
own writing direction, not the Grid's. The
[CSSWG resolution of 27 May 2026](https://github.com/w3c/csswg-drafts/issues/13539)
explicitly confirmed the text over contrary implementation behavior.

## Sharing a baseline

[§9.1](https://www.w3.org/TR/css-align-3/#baseline-export) determines
the axis-compatible writing mode for synthesis. It is not a general
override of the subject's writing mode.
[§9.2](https://www.w3.org/TR/css-align-3/#baseline-terms) requires
compatible baseline preferences and [§9.3](https://www.w3.org/TR/css-align-3/#align-by-baseline)
positions each group according to its members' fallback alignments
resolved to physical directions.

The [11 March 2025 text cited by Grid 2](https://www.w3.org/TR/2025/WD-css-align-3-20250311/#baseline-terms),
the [8 October 2026 TR](https://www.w3.org/TR/2026/WD-css-align-3-20261008/)
and [editor's draft](https://drafts.csswg.org/css-align-3/#baseline-terms)
do not explicitly settle [CSSWG #6057](https://github.com/w3c/csswg-drafts/issues/6057):
does an orthogonal item inherit the context's baseline alignment preference?
CGPUI uses the compatible direction for synthesis and grouping when the
item shares a baseline. With no peer, it now uses the subject's own
fallback direction. A shared group can have a zero shim, which is not
equivalent to having no peer. This is an implementation interpretation,
**not** an exception to WPT.

There is a material difference between the historical and current text.
In [CSSWG #721](https://github.com/w3c/csswg-drafts/issues/721) the
editors discussed borrowing the container's writing mode for an
orthogonal subject in a row. The [associated change](https://github.com/w3c/csswg-drafts/commit/32792998144d31de4470a783893f1f960b038e6c)
supports the shared-row interpretation historically; it does not
resolve #6057 against today's grouping text.
The [2017 grouping rule](https://github.com/w3c/csswg-drafts/commit/e1b0f2dcdc13c67718a4ea55964a60ebc434bfdb)
explicitly assigned a direction for grouping. The
[subsequent edit](https://github.com/w3c/csswg-drafts/commit/c4b3f7c75eb3af4d622bf5edbd402eb6b3a90fce)
limited the assumption to synthesis, and the
[reorganization](https://github.com/w3c/csswg-drafts/commit/8a45041b80996080238ab2e9fe942d5d778751dd)
moved it out of grouping. [CSSWG #7775](https://github.com/w3c/csswg-drafts/issues/7775)
addresses the other synthesis branch: the context's block flow is
parallel to the alignment context axis. A Grid row's axis is its
inline axis, so that resolution does not settle the case below.

For a **column** of a horizontal Grid, that other branch applies.
The [#7775 resolution](https://github.com/w3c/csswg-drafts/issues/7775#issuecomment-1269125819)
explicitly chooses a group, yet the [implementing edit](https://github.com/w3c/csswg-drafts/pull/8342/files)
changes only the assumed writing mode for synthesis. Vertical-lr and
vertical-rl have the [same physical line-under edge](https://www.w3.org/TR/css-writing-modes-4/#logical-to-physical).
Choosing between them would not by itself change the synthesized
alphabetic baseline. It changes which peers can share that baseline.
For instance, place a 40px RTL horizontal box and a 20px LTR horizontal
box in a 100px column. Both synthesize at their physical left border,
but the former assumes vertical-rl and the latter vertical-lr. If both
request first baseline, their origins are 60px and 0px. If the second
requests last baseline they share a group at x=60px. Reversing the
container direction does not reverse either item's own direction.
`grid_baseline_nested_test` checks the four preferences in both containers.

In the [mixed panels](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/alignment/grid-item-mixed-baseline-001.html#L103)
the 10px horizontal R/S span uses `align-content` in its own block axis;
the [reference](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/alignment/grid-item-mixed-baseline-001-ref.html)
instead uses `align-self` in the vertical Grid's block axis. The horizontal
position must agree without transplanting the reference's padding.
For vertical-rl the LTR first-baseline span falls back to physical left.
This fixes six of the nine previously differing panels across three files.

For vertical-lr the source's RTL last-baseline span's self-end is left.
The reference requests last baseline self alignment. If the orthogonal
item shares the vertical last-baseline group, it must put its synthesized
left edge at the other subjects' last baseline; if it is not in that
group it would instead fall back to physical left. The track is 82px
(5px margin + 15px padding + 2px border + 60px text), or a fixed 100px.
The group's baseline is 1px border + 24px Ahem ascent from the right.
With the 2px frame the two interpretations give x=59 or 77 versus x=2.
The [diagnostic](../scripts/dev/grid_wpt_support/mixed_baseline_proof.py)
reproduces every source and reference command and the 528-pixel difference
between the two placements. The source and reference differ exactly in
the third span. [CSSWG #7645](https://github.com/w3c/csswg-drafts/issues/7645)
clarifies that a group's physical fallback directions should agree.
It does not assign a baseline preference to an orthogonal participant,
the question in #6057. No explicit CSSWG resolution grants a choice of
either behavior here. The three cases therefore remain blockers, not proven
conflicts.

### Isolating the difference in native layout

After an exact match of both original traces, the full Grid 1/2 run
[replays](../scripts/dev/grid_wpt_support/mixed_baseline_controls.py)
each side with just the R/S self alignment and direction varied. The
captured adapter produces the same x coordinates on both sides:

| Panel | RTL self-end | LTR self-end | RTL last baseline | LTR last baseline |
| --- | ---: | ---: | ---: | ---: |
| 001 | 2 | 72 | 59 | 59 |
| 002 and 003 | 2 | 90 | 77 | 77 |

Three further reference controls per panel keep R/S unchanged. Switching
only A/B or only M/N to `align-self:self-end` leaves R/S at x=59 or 77.
Both peers are independently 25px from the right edge to their last
baseline: 1 + 24 for A/B and 1 + 12 + 12 for M/N, including the latter's
reference padding. Switching **both** peers to self-end returns R/S
to x=2. These probes isolate group membership rather than changing
the preference of the subject itself. See `native_controls.reference_peers`.

In the next two passing vertical-rl reference panels, switching LTR
R/S from self-start to last baseline moves x from 46 to 53 and 63,
respectively. Each probe checks the entire command list: only the x
coordinates of the fill, four border strokes and two glyphs may shift,
all by the same amount. The report records `diagnosis.native_controls`
or `diagnosis.control_error` on the original blocker. Neither outcome
changes its status or decides the grouping rule.

### Why not group by the physical fallback edge?

A useful control is the [vertical-rl row of grid-self-baseline-004](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/alignment/self-baseline/grid-self-baseline-004.html#L54).
Compare it with the [vertical-lr mixed reference](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/alignment/grid-item-mixed-baseline-002-ref.html#L105).
Both rows have a definite size. In both cases the row runs from top to
bottom, the synthesized alphabetic baseline is the left border, the
horizontal subject's fallback edge is **left**, and the natural vertical
participants' fallback edge is **right**.

| Panel | Preference | Horizontal subject | Shared x | Separate x | Match requires |
| --- | --- | --- | ---: | ---: | --- |
| mixed-002, reference | last | RTL | 77 | 2 | separate |
| self-baseline-004 | first | LTR | 92 | 44 | shared |

Coordinates use each native comparison surface's own origin. In the
second row of the table the largest synthetic participant is 64px wide
before padding and borders. The right-side distance is 64 + 20 + 6;
the row begins at 32 and is 150px wide. Thus 32 + 150 − 90 = 92,
versus 32 + 12 = 44 for a left fallback. Both the pinned independent
reference and the native result put the two horizontal left borders
at 92. Splitting groups by the physical fallback edge breaks that match.
Neither a cyclic track size nor overflow explains the difference.
Inherited default alignment via `align-self:auto` vs. explicit self
alignment does not supply a grouping rule either.

An isolated native build changed just the orthogonal **row** grouping
test to compare each subject's inline progression with the Grid's block
progression. Of 2,931 baseline-related layout and resolved queries (and
2,050 associated references), 26 response pairs changed. All three
mixed failures became matches, but **19 previously matching checks
failed** and four changed without altering their verdict. Six regressions
were the next two vertical-rl panels in each of the same files. In these
rows the horizontal LTR subject prefers first baseline, the natural
vertical subjects prefer last, and their physical fallback edges agree
on the left. Merging the groups shifts R/S by 7px or 17px on the
reference side only. The experiment was not applied to the engine.

A separate isolated build partitioned each row by whether its participants'
actual block axes were parallel to the Grid's block axis. This forbids
sharing between orthogonal and parallel items even when their physical
fallback edges agree. Of the same 2,931 requests, 59 response pairs
changed. The three mixed failures became matches, two other failures
changed but still failed, and **54 previously matching checks failed**,
including all four panels of
[the synthesized-baseline checkLayout test](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/alignment/grid-column-axis-self-baseline-synthesized-001.html).
Neither experiment changes the CSS or the verdicts used for acceptance.

Unlike the mutually exclusive track queries, these are **different**
inputs, not proof of incompatible WPT assertions. They show why just
switching to physical-edge grouping is insufficient. The subsequent
[upstream move](https://github.com/web-platform-tests/wpt/commit/b9e8dc827925cfea3ff810d0d69fddee8c62853d)
to CSS Align's baseline directory does not remove any checks from this
pinned run.

Searching the pinned native requests, including nested reference Grids,
found this combination (vertical-lr Grid, horizontal RTL participant
and last baseline) only on the three reference sides here. The
[CSS Align absolute-position control](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-align/abspos/align-self-vlr-ltr-htb.html#L92-L104)
also distinguishes last baseline from self-end, but an out-of-flow
subject has no in-flow peers. It cannot settle the grouping rule.

### A three-way reduction without fonts

The following isolates the unresolved grouping decision from the
separate singleton fallback question. It needs neither Ahem nor support
for baseline **content** alignment. Measure the left border of the last
item relative to the Grid's left border.

```html
<style>
  section { display:grid; grid:100px / repeat(3,20px); width:100px; height:60px;
            writing-mode:vertical-lr; text-orientation:sideways }
  i { width:40px; height:20px; align-self:last baseline }
  i:first-child { align-self:baseline; margin-left:20px }
  i:last-child { width:10px; writing-mode:horizontal-tb; direction:rtl }
</style>
<section><i></i><i></i><i></i></section>
<script>
  const g = document.querySelector("section");
  const x = node => node.getBoundingClientRect().left;
  document.body.append(x(g.lastElementChild) - x(g));
</script>
```

The first two boxes synthesize their alphabetic baselines at x=20
and x=60. A separate RTL subject falls back to self-end (x=0).
Grouping it by its physical fallback edge would put it in the first
group (x=20). Grouping by its assumed vertical-lr mode puts it in the
last group (x=60). Both CGPUI and Chrome 158 returned 60. Changing the
subject to first baseline returned 20 in both engines.

Changing **only the second item** to `align-self:self-end` keeps its
border at 60 but removes the last-baseline peer. The RTL last-baseline
subject then returned 0 in CGPUI vs. 90 in Chrome. Explicit self-end
returned 0 in both. That difference tests [#13539](https://github.com/w3c/csswg-drafts/issues/13539),
not which group the subject joins. The
[native control](../tests/ui/grid_baseline_orthogonal_groups_test.cpp)
switches both peers independently and tests both directions on the
same retained tree. It records CGPUI's interpretation without deciding
the three WPT comparisons.

### What browser results can establish

The `hr lb` pairing already appears in the [May 2016 test patch](https://bugzilla.mozilla.org/attachment.cgi?id=8755945).
In March 2020 [CSSWG #4675](https://github.com/w3c/csswg-drafts/issues/4675)
confirmed that boxes without a baseline can participate using a
synthesized one. That does not specify **which group** they join.
Gecko later [included orthogonal items](https://github.com/mozilla-firefox/firefox/commit/0710a5fce2b97f2592d7a6f04a0a017cb41008d4)
and [recorded 001 as an expected failure](https://github.com/mozilla-firefox/firefox/commit/01dc03ef7ac14a539b58d582b881fe562982e618).

The [Gecko grouping change](https://github.com/mozilla-firefox/firefox/commit/012409a37fc0456f0a80516c7a4900e5a87fabb7)
in `nsGridContainerFrame.cpp` uses the axis-compatible mode returned by
`DetermineWritingModeForBaselineSynthesis` when choosing the first or
last sharing group. This supports the same interpretation as CGPUI for
the mixed rows. It does not change the published wording. [#6057](https://github.com/w3c/csswg-drafts/issues/6057)
proposes extending the assumption to grouping but remains open.

At [the pinned WPT revision](https://wpt.fyi/api/runs?sha=ecc74141f7&max-count=15),
the [three browser runs](https://wpt.fyi/api/search?run_ids=5124387163078656,5092595320225792,6012904227471360&q=grid-item-mixed-baseline)
report failures on 001–003 for Chrome 162 and Edge 161. Firefox 164.0a1
failed 001 but passed 002 and 003. These are whole-page results, not
measurements of the R/S span.

In particular, [wptrunner defaults to 800×600](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/tools/wptrunner/wptrunner/executors/base.py#L654).
In [002](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/alignment/grid-item-mixed-baseline-002.html#L64-L105)
and [003](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/alignment/grid-item-mixed-baseline-003.html#L66-L107),
four cleared groups of floats each occupy at least 106px (100px row,
4px borders, 2px margins), and the fifth at least 132px. The first
differing pixel is at panel-local y=106, hence page y ≥ 4×106 + 132 +
1 + 106 = 663. A default screenshot cannot verify that difference.
This bound does not apply to 001's auto rows. The native comparison
keeps the complete panels and all three failures; neither the test's
history nor the browser results settle #6057.

To check visibility directly after the pinned run, use the separate
[Chromium diagnostic](../scripts/dev/grid_mixed_baseline.py):

```powershell
python -B scripts/dev/grid_mixed_baseline.py 'C:/Program Files/Google/Chrome/Application/chrome.exe'
```

It checks both source hashes as a pair and embeds the revision's Ahem font
after verifying its digest (use `--ahem path/to/Ahem.ttf` for offline use).
It measures the original six documents in 800×600 frames, not the adapter's
layout. No WPT checkout file is changed. The browser can report coordinates
outside the viewport, which cannot be seen in a 600px-high screenshot.

| Chrome 158.0.8127.108 | R/S source x | Reference x | Page y on both | In viewport |
| --- | ---: | ---: | ---: | --- |
| 001 | 2 | 59 | 573 | yes |
| 002 | 2 | 77 | 663 | no |
| 003 | 2 | 77 | 663 | no |

The 12×22px R/S border box starts at panel-local y=106 throughout.
Chromium returned false for `CSS.supports("align-content", "last baseline")`
and computed `normal` for that property. Its agreement on the R/S
x coordinates neither demonstrates correct content alignment nor proves
the reference is wrong. These measurements never enter the native gate.

## Separate checkLayout conflict

The pinned [container export test](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/alignment/grid-container-baseline-001.html#L124)
asks for x=75 on the lone 75px horizontal-tb LTR participant of a 150px
vertical-rl row. This is the container's start (150−75), not the subject's
self-start (0). Its synthesized sideways alphabetic baseline is at its left
border. [Grid §11.6](https://www.w3.org/TR/css-grid-2/#grid-baselines)
exports that baseline, so both surrounding marker boxes also have x=0.
The [proof](../scripts/dev/grid_wpt_support/fallback_baseline_proof.py)
reconstructs both affected wrappers, their seven boxes and used edges
from the pinned source, verifies the three original offset assertions
and their replay failures per wrapper, and requires all three discrepancies
to equal exactly the fallback-edge difference. The single unpaired item
does not require any assumption about grouping with orthogonal peers.
