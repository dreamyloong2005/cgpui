# Grid model: keyboard and editing reftests

Run `python -B scripts/dev/grid_wpt.py --filter 'grid-model/grid-layout-stale-00*.html'`.
The two tests and both references are SHA-256 checked. The adapter
translates the reviewed programs; it does not execute the WebDriver
JavaScript in CGPUI. The native replay uses an in-memory platform window
and the ordinary `WindowRuntime` keyboard, focus and text-input paths.
The same Grid is laid out before mutation, after mutation and after
each key pair. Comparisons include the paragraph glyph masks; treating
the captions as identical would hide a real difference here.

- [001](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/grid-model/grid-layout-stale-001.html):
  The unavailable embed is absolutely positioned and has the default
  replaced-object size. The newly appended empty inline is a sibling,
  not a child of the Grid. Its delay has no effect without an animation
  name. Neither box is a sequential focus stop. All eight tab pairs
  and the X pair reach the body. The reference already has the sibling.
- [002](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/grid-model/grid-layout-stale-002.html):
  Neither `Actions.send()` promise is awaited. The synchronous switch to
  document editing and the `InsertHTML` call run before the queued keys.
  The host models only the no-selection case in which insertion is
  rejected. An existing selection is not treated as a no-op. The body
  becomes the editing host, not the nested plaintext-only span. The
  X key inserts a character at the beginning of the paragraph, unlike
  the [static reference](https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-grid/grid-model/reference/grid-layout-stale-002-ref.html).
  This remains a **failed** comparison.

A separate Windows probe with Chrome 158.0.8127.108 and ChromeDriver
158.0.8127.107 used the same markup and synchronous edits, replacing
the action queue with WebDriver keyDown/keyUp calls after navigation.
It observed zero selection ranges and `execCommand` returning false,
then body-targeted events and a paragraph starting with `XThis`. This
checks the **completed-input** sequence, not screenshot timing in a
browser WPT runner. Neither test waits for asynchronous input before
allowing a screenshot. Taking the image early or skipping input is
not a substitute for exercising the edit. These restricted hosts are
not implementations of arbitrary contenteditable, plug-ins or HTML
editing commands.
