# Workbench widgets (C9)

Splitter, tab strip, tree view, tooltip and popover / context menu for an
IDE workbench. Headers: `include/cgpui/ui/{splitter,tab_strip,tree_view,
tooltip,popover_menu,anchored,widget_tree,workbench_theme}.hpp`, aggregate
`workbench_widgets.hpp`. Sources: `src/ui/workbench/` (model / layout /
input / paint split per widget), compiled by `packages/ui`; tests in
`tests/ui/mcpp.toml` and `tests/architecture/mcpp.toml`.

## Integration model

Every widget is an app-owned object with the same four calls:

| Call | When | Does |
|---|---|---|
| `layout(bounds, scale, ...)` | in `View::render` | geometry in window logical px, edges on device pixels |
| `append_elements(builder, parent)` | in `View::render` | routing / focus / accessibility nodes |
| `handle_event(event, context)` | in `View::handle_event` | input; returns `EventResult` |
| `paint(paint_list, theme)` | in `View::paint` | draws with `WorkbenchTheme` |

`WidgetTreeBuilder` builds the window element tree from `WidgetNode`s
(role, name, value, `AccessibilityPatternState`, bounds, focusable,
hit-testable, z order, cursor). `install(context)` sets it with
`WindowRuntimeContext::set_element_tree` for the context's window (root or
additional window; render returns an empty element), applies node cursors
and a pending focus request. Every window runtime routes pointer events by
hit test, sets the cursor of the hit node, focuses a focusable node on a
left press and publishes the tree to the platform accessibility tree. Nodes marked *stable* get their ids
first, so a container keeps its id when rows, tabs or menu items change;
keyboard focus, pointer capture and cursors key on those ids.
Widgets give node bounds in window coordinates; the builder stores each
node's offset from its parent node and the element layer places it back
(`ElementTree::layout_root` accumulates parent origins, as GPUI's layout
bounds are absolute). `ElementTree::hit_test_root` routes the hit: tree
children before parents, higher z order first, later siblings first.

When a layout change renumbers stable nodes, wrap the **same mounted
widget's** append calls in `builder.preserve_focus([&] { ... });`. For
example, maximizing a Dock pane removes other tab strips ahead of a date
field. The [focus helper](../src/ui/workbench/widget_focus.cpp) matches the
previous focus against the retained `id_out` slots in just this callback.
`install` uses the matching slot's **new** ID. An explicit request inside the
callback wins. Missing, ambiguous, unstable, disabled or non-focusable
matches leave the host's fallback unchanged. Request a fallback (e.g.
the Dock tab strip) before the callback if the field may disappear.

Only append nodes in the callback; call `install` once afterwards. Keep
the output slots alive through installation, one per control. Do not
reuse slots from a different window, a detached widget or an older
mount. This is for a continuous mount, not identity across windows or
pointer capture transfer. See the [two-window test](../tests/ui/widget_focus_rebind_test.cpp).

Widget nodes never consume events, so every event reaches the view. The app
forwards in this order: popover menu (modal while open), tooltip, its own
title-bar controls, splitter, tabs, tree. See `examples/workbench/main.cpp`.

Widgets report changes through one handler each and never change app-owned
data: the splitter reports fractions, the tab strip reports select / close /
reorder, the tree reports expansion, selection, activation, child requests and
context-menu requests, the menu reports the activated item id.

## Splitter

```cpp
Splitter(SplitterOptions options, std::vector<SplitterPaneOptions> panes);
void layout(Rect bounds, DpiScale scale);
Rect pane_rect(std::size_t pane) const;
std::span<const float> fractions() const;            // persisted by the app
void set_fractions(std::span<const float> fractions); // restore
void set_collapsed(std::size_t pane, bool collapsed);
void on_change(SplitterChangeHandler handler);        // SplitterChange{fractions, divider, source, finished}
bool move_divider(std::size_t divider, float delta, SplitterChangeSource source, bool finished = true);
```

- `SplitterAxis::horizontal` (panes left to right) or `vertical`, two or
  more panes, `min_size` / `max_size` / `collapsible` per pane.
- Divider line `divider_thickness` (1 logical px, at least one device pixel)
  with a centered hit area of `hit_thickness` (8 px), resize cursor via the
  node cursor, pointer capture on the divider node during a drag, and a
  window-sized shield node while dragging so the cursor stays.
- A collapsible pane dragged below half its minimum collapses; dragging back
  expands it. Double-click restores the default fractions.
- Keyboard on a focused divider: arrows +-16 px, Shift+arrows +-64 px,
  Home / End to the limits, Enter toggles the adjacent collapsible pane.
- Drags report `finished = false` per move and `finished = true` on release.
- Accessibility: each divider is a focusable `separator` with a 0..100 range
  value.

## Tab strip

```cpp
void set_tabs(std::vector<TabItem> tabs);  // TabItem{id, title, dirty, closable}
void set_selected(std::optional<TabId> tab);
void on_event(TabStripEventHandler handler); // select / close / reorder(from, to)
void layout(Rect bounds, DpiScale scale, const WorkbenchTheme& theme);
```

- Tab width = padding + measured title + close slot, clamped to
  72..240 px. Titles are measured once with `measure_text` (native shaping,
  C7) and re-measured only when titles, font or scale change.
- Overflow: the strip scrolls horizontally (wheel: 40 px per notch, precise
  deltas in px) and scrolls the selected tab into view. There is no overflow
  menu.
- Dirty slot: a dot in the close position; on hover it becomes the close
  button. Left click selects on press; the close button closes on release;
  middle click (press and release on the same tab) closes.
- Drag to reorder within one strip: 5 px threshold, insertion marker, the
  dragged tab follows the pointer with a shadow; release reports
  `reorder(from, to)`. Dragging tabs to another strip or window is out of
  scope.
- Keyboard on the focused strip: Left / Right / Home / End select. Ctrl+Tab
  and Ctrl+Shift+Tab belong to the app key bindings / actions.
- Accessibility: `tab_list` (focusable) with `tab` children (`selected`,
  value "modified" when dirty) and a `button` "Close <title>" per tab.

## Tree view

```cpp
void set_roots(std::vector<TreeItem> roots);                   // TreeItem{id, label, has_children}
void set_children(TreeItemId parent, std::vector<TreeItem> children);
void expand(TreeItemId); void collapse(TreeItemId);
void select(TreeItemId, TreeSelectMode mode = TreeSelectMode::replace); // replace / toggle / extend
std::vector<TreeItemId> selection() const;
UniformListVisibleRange visible_range() const;
void on_event(TreeViewEventHandler handler);
```

- Virtualized: rows are a flattened id list rebuilt only when expansion or
  children change; only `visible_range()` (a `UniformListVisibleRange`,
  viewport rows plus `overscan` = 4) gets nodes and paint. With 100 000
  children the tree produces 24 row nodes at the top and 28 in the middle.
- Lazy children: expanding an unloaded item reports `children_requested`;
  the app answers with `set_children` now or later.
- Stable identity: items are keyed by `TreeItemId`; `set_children` keeps
  nodes whose id survives (expansion, loaded children, selection) and drops
  removed subtrees from selection and focus.
- Pointer: click selects; Ctrl+click toggles; Shift+click extends from the
  anchor; the twisty or a double-click toggles expansion; double-click on a
  leaf activates; right-click selects (keeping a multi-selection) and reports
  `context_menu_requested` with the position. Pointer events carry no
  modifiers, so the tree tracks Shift / Ctrl from keyboard events.
- Keyboard: Up / Down (Shift extends), Page Up / Down, Home / End, Left
  collapses or goes to the parent, Right expands or goes to the first child,
  Enter activates, Ctrl+Space toggles, Apps or Shift+F10 requests the
  context menu. Type-to-select: typed text forms a prefix matched ASCII
  case-insensitively; it resets after `type_ahead_timeout_ms` (1000) through a
  runtime timer that only holds a weak reference.
- Indentation guides are optional (`indent_guides`).
- Accessibility: `tree` (focusable) with `tree_item` children carrying
  `level` (1-based), `expanded` (items with children) and `selected`.

## Tooltip

```cpp
Tooltip(TooltipOptions options = {});  // delay_ms 500, fade_ms 120, position pointer | anchor
void set_target(TooltipTargetId id, Rect bounds, std::string_view text);
void layout(Size viewport, DpiScale scale, const WorkbenchTheme& theme);
```

- Shows after `delay_ms` over a target (runtime timer; tests drive it with
  `TestApp::advance_time`). Hides on leave, press, scroll (until the pointer
  leaves the target), Escape (consumed only while visible), pointer exit and
  window blur.
- Position: below the pointer, or below the target element; flips above when
  there is no room and shifts horizontally to stay 4 px inside the window.
- The fade uses `start_animation`; it is skipped when
  `WorkbenchTheme::reduced_motion` is set (from
  `SystemAppearance::client_area_animation_enabled`, C2).
- Single line, clipped at `max_width` (360 px); no wrapping.
- Accessibility: a non-focusable `tooltip` node while visible.

## Popover / context menu

```cpp
void open_at(Point position, std::vector<MenuItem> items, const WindowRuntimeContext&);
void open_beside(Rect anchor, AnchoredSide side, std::vector<MenuItem> items, const WindowRuntimeContext&);
void close(PopoverCloseReason reason, const WindowRuntimeContext&);
void on_activate(MenuActivateHandler handler);  // item id
void on_close(PopoverCloseHandler handler);     // activated / escape / outside_click / focus_lost / app
// MenuItem::action(id, label, accelerator, enabled), separator(), submenu(label, children)
```

- Overlay layer (GPUI `deferred` + `anchored`): the menu root node is always
  in the tree (stable id); while open it covers the window at z 1000, takes
  keyboard focus and every pointer hit, and the menu paints last. A press
  outside every level closes it (`outside_click`) and is consumed.
- Placement (`anchored.hpp`, GPUI names): `anchored_bounds` puts an
  `AnchorCorner` on a point with `AnchoredFitMode::switch_anchor` (flip the
  corner per overflowing axis, then shift) or `snap_to_window`;
  `anchored_bounds_beside` opens on an `AnchoredSide` of a rect and flips to
  the opposite side. Submenus open to the right of their item and flip left.
- Focus: opening saves the focused element and focuses the menu node;
  closing restores the saved element (or releases focus).
- Keyboard: Up / Down / Home / End skip separators and disabled items and
  wrap; Right or Enter opens a submenu; Left or Escape closes a submenu;
  Escape on the top level closes; Enter / Space activate; Tab closes. All
  keys are consumed while open. Hover highlights and opens submenus at once;
  activation happens on a left release after a press inside the menu.
- Accelerator column: labels and accelerators are measured with
  `measure_text`; the column starts after the widest label + 32 px and
  accelerators are right-aligned in it.
- Surface: C5 `draw_box_shadow` (24 px blur, 8 px offset, radius 8) and
  optional C6 `draw_backdrop_blur` (`PopoverMenuOptions::backdrop_blur`).
  Without blur the surface is opaque (alpha forced to 1, also for a
  translucent `workbench.menu` override); with blur it uses at most 0.78.
- Accessibility: `menu` (focusable) with `menu_item` children (`enabled`,
  value = accelerator, `selected` = highlighted, `expanded` on submenu items)
  and `separator`; an open submenu is a `menu` child of its item.
- Limitation: in-window menus cannot extend outside the window.
- Native context menu: `PopoverMenuOptions::prefer_native_menu` makes
  `open_at` call `PlatformWindow::show_context_menu` first
  (`src/ui/workbench/popover_menu_native.cpp`). Where it is shown (macOS
  `NSMenu popUpMenuPositioningItem:atLocation:inView:`, which can extend
  outside the window and uses the system look, keyboard navigation and
  VoiceOver; Win32 `TrackPopupMenuEx`), the chosen item goes to the
  activate handler; elsewhere (`supported = false`: Wayland, X11) the
  in-window menu opens as before. The native menu shows no accelerator text (`MenuItem::accelerator`
  is a display string, not a key), no theme or blur, and runs modally: the
  call returns when the menu closes, and timers and rendering wait until
  then. `example_workbench` uses it with `CGPUI_WORKBENCH_NATIVE_MENU=1`.

## Popup windows

Where both the platform and the active renderer support popup windows
(`popup_windows_supported`), `Tooltip` and
`PopoverMenu` draw into them instead of the in-window overlay, so they can
extend outside the window. Windows with Vulkan retains its independent
popup path when the platform and renderer support it; macOS with Metal
retains popup support. Wayland and X11 currently lack platform support and
use the overlay. DX12 popup support is planned, not implemented yet.
`TooltipOptions::popup_window`
and `PopoverMenuOptions::popup_window` (both `true`) choose it; without
popups, or when creation, renderer initialization or placement actually
fails, the overlay is used as before. Windows/Vulkan is not preemptively
forced to the overlay; the existing explicit widget opt-out remains valid.

- `src/ui/workbench/widget_popup.cpp` (`WidgetPopup`): one popup window per
  tooltip and per open menu level, opened with `open_popup`
  (`include/cgpui/ui/runtime_popups.hpp`). The window is the surface plus a
  shadow margin (16 px tooltip, 40 px menu) and is placed by the platform
  against the screen's work area (flip, then shift). Widgets keep their
  geometry in root-window coordinates, so hit testing, keyboard handling
  and accessibility nodes are the same code as the overlay; the popup view
  paints the widget translated by the popup's origin.
- Menus: level 0 opens at the point or anchor, submenus beside their item,
  each in its own popup. Pointer input in a popup is handed to the root
  window after the current event, so the root view's `PopoverMenu`
  handles it with the root context. The overlay node still covers the
  root window while the menu is open, so outside clicks close it. Popup
  panels are opaque (no in-app blur behind a separate window), but their
  rounded edges and shadow margins require a transparent window surface.
- Tooltips: the popup is pointer-transparent
  (`WindowPopupOptions::pointer_transparent`), so it never takes hover
  from the target under it. On Win32 such a popup is layered and
  transparent (`WS_EX_LAYERED | WS_EX_TRANSPARENT`), which passes the
  pointer to the window below on any thread.
- Windows/Vulkan implementation: popups have no redirection surface; the
  Vulkan interop renderer draws into a shared D3D11 texture, synchronized
  with a keyed mutex and copied into a DirectComposition composition
  swapchain (premultiplied alpha). The copy/synchronization is per frame, and
  each popup opens its own Vulkan, D3D11 and DComp devices (65 to 132 ms
  per popup renderer on Intel and 99 to 485 ms on NVIDIA in the pixel
  tests). This is the existing independent application-runtime popup path,
  not a reason to force overlay fallback. Device sharing is not implemented;
  these setup and per-frame costs remain optimization work. The platform
  probe alone is insufficient: the runtime also requires renderer support
  and successful popup creation. See
  `docs/superpowers/plans/2026-11-22-popup-windows-windows-linux-follow-up.md`
  (Progress).
- Closing is deferred (the popup's view may be handling the click that
  closes it) and destroys the native window right away. Popup redraws are
  deferred too: widgets request them from the root window's layout, and a
  nested frame inside the root frame overflowed the stack.
- Observed 2026-11-22 (macOS 27.2.1, 1x): `example_workbench` context menu
  in a popup below the window's bottom edge over the desktop; a click on
  Rename in the popup sets "Last menu action: edit.rename"; the Open With
  submenu in a second popup; the agent button tooltip extending past the
  window's right edge.
- Tests: `workbench_popup_windows_test` (fake popup platform: placement,
  root paints nothing, click in the popup activates the item, the popup
  window closes). Policy acceptance also covers menu and tooltip overlay
  fallback after genuine capability refusal or actual creation, renderer
  initialization or placement failure with the default popup preference,
  plus cleanup of partial popups. Win32 low-level regression:
  `win32_popup_window_test` and `win32_popup_pixel_test`. Not observed on
  screen on Windows. Linux:
  `docs/superpowers/plans/2026-11-22-popup-windows-windows-linux-follow-up.md`.

Applications do not choose native/composition presentation modes. The
runtime combines platform and renderer capabilities; the implementation
policy and DX12 follow-up are in
`docs/superpowers/plans/2026-11-22-popup-presentation-policy-revision.md`.

## Theming

`workbench_theme(SystemAppearance, const Theme* overrides)` picks light or
dark defaults from the system mode (C2), the accent color when the system
reports one (else `#0078D4`), black / white high-contrast colors with a 2 px
focus ring, and `reduced_motion`. Any color can be overridden with a theme
token `workbench.<field>`: surface, surface_alt, text, text_muted,
text_disabled, accent, accent_text, border, divider, hover, selection,
selection_inactive, focus_ring, tab_strip, tab_active, dirty, indent_guide,
tooltip, tooltip_text, menu, menu_border, menu_highlight,
menu_highlight_text, shadow. Focus rings: divider accent band, outline on the
selected tab, outline on the focused tree row.

## Accessibility mapping

New `AccessibilityRole` values: `tab_list`, `tab`, `tree`, `tree_item`,
`menu`, `separator`, `tooltip`. New `AccessibilityPatternState` fields:
`expanded`, `selected`, `level` (mirrored in `PlatformAccessibility*`).

| Role | UIA control type | AT-SPI role |
|---|---|---|
| tab_list / tab | Tab / TabItem | page tab list (38) / page tab (37) |
| tree / tree_item | Tree / TreeItem | tree (65) / tree item (91) |
| menu / menu_item | Menu / MenuItem | menu (33) / menu item (35) |
| separator | Separator | separator (50) |
| tooltip | ToolTip | tool tip (64) |

AT-SPI exposes `expandable` + `expanded` / `collapsed` and `selectable` +
`selected` states. UIA exposes `UIA_LevelPropertyId`, the ExpandCollapse
pattern on nodes with `expanded` (tree items with children, submenu items)
and the SelectionItem pattern on nodes with `selected` (tree items, tabs,
menu items), with the matching availability and state properties
(`src/platform/win32/win32_uia_item_patterns*.cpp`, a tear-off of the
provider). The selection container is the parent node (tree, tab list).
Expand / Collapse / Select / AddToSelection / RemoveFromSelection arrive as
`AccessibilityActionKind::expand` / `collapse` / `select` /
`add_to_selection` / `remove_from_selection` on the node; `WidgetNode::on_action`
handles them: tree rows expand, collapse and change the selection, tabs
report `select`. The AT-SPI backend implements only the Accessible and
Component interfaces, so these actions have no AT-SPI equivalent yet.

## Allocation

Steady state: widget layout, hit testing (`ElementTree::hit_test_root` walks z
levels without sorting), input and paint do not allocate; text is measured when it
changes. Each render builds a new element tree (`WidgetTreeBuilder`
allocates nodes and accessibility strings), which is the framework render
model. `PaintList::fill_text` copies the string per paint command.

## Limits

- Text in tabs, tree rows, tooltips and menus is single-line and clipped,
  with no ellipsis.
- Without popup windows (Wayland, X11), menus cannot leave the window.
- No cross-strip or cross-window tab drag.
- The tree keys rows by id and assumes each id appears once; moving an item
  to another parent with the same id is not supported.

## Screenshot observations (Windows, 150%, 1280 x 800 logical)

Captured with `D:\Dev\shots\shot.ps1` and `shot_workbench.ps1` (real
`SetCursorPos` / `mouse_event` input) from `example_workbench`.

- `c9_workbench.jpg` (dark, system mode): client title bar 36 px with title,
  panel-toggle icon and minimize / maximize / close. Three panes at about
  20 / 55 / 25 %: explorer with a tree of 300+ rows (12 folders x 25 files),
  indent guides and triangle twisties; editor with six tabs, `main.cpp`
  selected with an accent top line and a close glyph, `workbench.hpp` showing
  the dirty dot; agent panel with three message cards. Text is sharp
  (Segoe UI, monospace editor), dividers are 2 device pixels.
- `c9_workbench_menu.jpg`: right-click on a tree row selects it and opens the
  context menu at the pointer: soft shadow below and right, rounded surface,
  separators, a disabled "Delete", right-aligned accelerators
  (Ctrl+N, Shift+Alt+R, Shift+Alt+C, F2, Del) in one column, a submenu arrow.
  The first capture showed editor text faintly through the menu (theme menu
  alpha 0.96); `c9_workbench_menu_opaque.jpg` (re-captured after the fix)
  shows an opaque surface.
- `c9_workbench_tooltip_light.jpg` (light, forced): hovering the title-bar
  panel button shows "Toggle agent panel (Ctrl+Alt+B)" below the pointer,
  shifted left to stay inside the window; light theme colors throughout.

## Not verified

- Splitter drag, tab drag and keyboard focus rings in a real window (covered
  by behavior tests only); the resize cursor in a real window (tested
  through a TestApp window's hit test).
- Narrator / Accessibility Insights and Orca reading the new roles.
- Backdrop blur under the menu (`CGPUI_WORKBENCH_BLUR=1`) and Mica.
- Wayland: built and tested headless on Linux; no Wayland window captured.
- High contrast and accent colors from the real system setting.
