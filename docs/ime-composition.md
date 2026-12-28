# IME composition caret and clauses (C8)

`ImeComposition` updates carry the composition caret and per-clause
conversion state. The text input widget draws clause underlines, places the
caret at the composition caret, and IME candidate windows follow that caret.

## Public API

`include/cgpui/core/event_text.hpp`:

- `enum class ImeClauseStyle : std::uint8_t { input, selected_converted, converted, selected_unconverted }`
- `ImePreeditStyleSpan` gains `ImeClauseStyle clause = ImeClauseStyle::input`;
  `byte_offset` / `byte_length` are UTF-8 bytes into `ImeComposition::text`.
- `kImePreeditStyleSpanCapacity` is 16 (was 4). Spans beyond it merge into the
  last span.
- `ImeComposition::preedit_cursor_begin` / `preedit_cursor_end` (existing) are
  the caret range in UTF-8 bytes; both -1 hide the caret.

`include/cgpui/ui/text_composition.hpp` (new leaf):

- `struct TextCompositionClause { std::size_t byte_offset; std::size_t byte_length; ImeClauseStyle style; }`
- `struct TextComposition { std::string text; std::size_t caret_begin, caret_end; bool caret_visible; std::vector<TextCompositionClause> clauses; }`
- `TextComposition text_composition_from_ime(const ImeComposition&)` clamps
  offsets, snaps them to code point boundaries, drops empty clauses and falls
  back to one `input` clause over the whole text.
- `TextComposition text_composition_from_text(std::string)`: caret at the end,
  one input clause.

`TextModel` gains `composition()` and `set_composition(TextComposition)`;
`set_composition_text` keeps working (caret at the end, one input clause).

An IME replacement can arrive as a surrounding deletion followed by a
commit, with or without an earlier preedit. `delete_surrounding_text`
therefore keeps the byte seam even if the temporary result joins two
graphemes. For example, replacing `X` in CR + `X` + LF must insert the new
text **between** CR and LF. The completed insertion, or cancellation of
a preedit with a pending deletion, moves a collapsed caret to the next
valid stop if necessary. The [model regression](../tests/ui/text_composition_seam_test.cpp)
checks both deletion directions, grouped and ungrouped undo, redo, CRLF,
flag pairs and attached Syriac and Adlam marks. This is a callback-order
test, not a physical IME session.

`TextElement` gains `display_text()` and `composition_start_rect(DpiScale)`;
while composing, `caret_rect` returns the composition caret.
`ImeCandidateRect` gains `std::optional<Rect> composition_rect`.

## Composition layout snapshot

[`TextCompositionLayout`](../include/cgpui/ui/text_composition_layout.hpp)
captures a model with an active composition, a font, font size, DPI and
optional wrap width. It measures and wraps the replacement once. Reuse
`start_rect(origin)`, `caret_rect(origin)` and `paint(list, bounds, color)`
after panning; a change of origin does not reflow the text. Rebuild the
snapshot for a new draft, width, font or DPI. The snapshot owns its local
layout and clause offsets, not references to the model or caller's buffers.

For a horizontally clipped paragraph, the optional prefix and suffix
are the **unselected** bytes beyond the local model. They provide
[directional context](renderer-planning.md#horizontal-bidi-windows), not
additional paint or surrounding text. Nonpositive wrap width disables
soft breaks. [Layout tests](../tests/ui/text_composition_layout_test.cpp)
cover repeated painting, hidden carets, reverse selection and wrapped clauses.

## Platforms

| Platform | Caret | Clauses |
| --- | --- | --- |
| Windows (IMM32) | `ImmGetCompositionStringW(GCS_CURSORPOS)`, UTF-16 units converted to UTF-8 bytes; a caret (begin == end); none reported means the end | `GCS_COMPCLAUSE` boundaries, each styled by the `GCS_COMPATTR` byte of its first unit; without clause data, runs of equal attributes; without either, one input clause |
| Linux (Wayland `zwp_text_input_v3`) | `preedit_string` `cursor_begin` / `cursor_end`, already UTF-8 bytes; -1 hides the caret | none in the protocol: one `input` span over the preedit |
| macOS (`NSTextInputClient`) | `setMarkedText:selectedRange:` selected range, UTF-16 units converted to UTF-8 bytes | runs of `NSMarkedClauseSegmentAttributeName`, else of `NSUnderlineStyleAttributeName`; a thick underline is `selected_converted`, other clauses of a segmented or multi-run string `converted`, a single unsegmented run (or a plain string) one `input` clause |

IMM32 attribute mapping: `ATTR_INPUT` and `ATTR_INPUT_ERROR` -> `input`,
`ATTR_TARGET_CONVERTED` -> `selected_converted`, `ATTR_CONVERTED` and
`ATTR_FIXEDCONVERTED` -> `converted`, `ATTR_TARGET_NOTCONVERTED` ->
`selected_unconverted`. UTF-16 offsets inside a surrogate pair map to the
start of the pair. The conversion is
`win32_ime_composition_update` in
`src/platform/win32/win32_ime_composition_detail.cpp`, free of IMM calls;
`src/platform/win32/win32_window_ime_detail.cpp` reads the IMM data.
The IMM context is released before events are dispatched.

macOS: input methods attach clause attributes only for keys the client
lists, so `validAttributesForMarkedText` returns
`NSUnderlineStyleAttributeName` and `NSMarkedClauseSegmentAttributeName`.
The conversion is `macos_append_ime_clauses`
(`src/platform/macos/macos_ime_clauses.mm`), free of window state; clauses
beyond the span capacity merge into the last span, as on Windows.

## Widget rendering

While the model composes, `TextElement::paint` draws through
`src/ui/text_composition_paint.cpp`:

- the display text: model text with the composition in place of the
  selection (layout measures the same text, so it does not wrap mid-compose);
- one underline per clause and wrapped line, from the shaped grapheme
  advances (C7 metrics): x from the clause start to its end minus one device
  pixel (keeps adjacent clauses apart), y at baseline + the face's underline
  position snapped to a device row, height one underline thickness (at least
  one device pixel) for `input` / `converted`, twice that for the selected
  clauses;
- a selection highlight for a non-empty caret range;
- the caret at the composition caret, unless hidden.

## Candidate placement

`ImeTextInputPlacement::rect` is the caret before the composition (the
composition window anchor, `CFS_POINT`) and `candidate_rect` the composition
caret. Windows passes `candidate_rect` to `ImmSetCandidateWindow` with
`CFS_EXCLUDE`; Wayland sends it as `set_cursor_rectangle`. Placement is
re-applied after each event when either rect changes.

With a [dynamic text input](native-text.md#visual-arrows-in-text-inputs),
placement is scoped to its window, focused model and layout scale. Moving
between two visual sides of one UTF-8 offset updates the candidate even
though the surrounding text and byte selection are unchanged. A binding to
a different model cannot use the field's geometry. The preedit caret takes
precedence over the ordinary selection head.

## Tests

- `win32_ime_composition_detail_test` (Windows): synthetic composition
  strings, attributes, clauses and cursor positions, surrogate pairs,
  clamping and the span capacity.
- `text_composition_paint_test`: normalization, underline x ranges and
  thickness at scale 1 and 1.5 against shaped advances, caret position,
  hidden caret, and runtime placement (candidates at the composition caret).
- `wayland_keyboard_test`: the test compositor's preedit gives one `input`
  clause with the v3 cursor.
- `ime_composition_structure_test`, `text_composition_header_cleanliness`.

## Not verified

Real IMEs cannot be driven automatically. Microsoft Pinyin (and any other
Windows IME) clause attributes, caret and candidate placement have not been
observed in a real window; neither has a Wayland input method. Clause
attributes come only from IMM32; TSF-only details (display attributes) are
not read.

macOS (2026-11-22): `macos_ime_clauses_test` converts constructed attributed
strings (plain, a Pinyin-style single underlined run, Japanese-style
segments with a thick selected clause, 20 segments over the capacity) and
sends the Japanese-style string through the content view's
`setMarkedText:selectedRange:replacementRange:`; the app receives two
spans and the caret at byte 9. A real input method was not driven.
