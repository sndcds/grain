# Grain UI Completeness Plan

## 1. Purpose

This plan covers the completeness audit of Grain's public UI framework classes. It includes correctness fixes, missing API behavior, keyboard and focus support, text editing, popup behavior, styling, performance, accessibility, tests, demos, and possible new widget types.

Initial audit baseline: `54dc9b7` (`textfield refactoring`). Revalidate the working tree and test baseline before starting each phase.

### Status terminology

- **Core complete:** the minimal current role is implemented, but the component is not necessarily production-ready.
- **Mostly complete:** the core behavior works, but concrete bugs, APIs, features, or tests are missing.
- **Incomplete:** public no-op/stub behavior or major advertised interaction/platform behavior is missing.

### Dependency order

`Baseline → correctness → API/layout foundation → keyboard/popups → text input/editor → styling → performance → accessibility/coverage → new widgets → final cleanup`

Each phase should leave the project buildable and independently verifiable. Tests, demos, documentation, formatting of touched files, and error handling are part of every phase.

## 2. Cross-cutting requirements

- Add regression tests before or together with every bug fix.
- Do not introduce new test failures; track the established unrelated baseline failures separately.
- Every focusable component must have meaningful keyboard behavior or explicitly opt out of focus.
- No public method may silently pretend to perform an unsupported operation.
- Use one documented index unit for each text API; do not mix UTF-8 byte, code-point, and grapheme-cluster indices.
- Document coordinate spaces, ownership, object lifetimes, notifications, and error behavior.
- Follow `docs/CodeStyle.md`; format touched files during each phase and perform a repository-wide UI style pass at the end.
- Use deterministic clipboard doubles in automated tests. Do not overwrite the user's real clipboard without explicit permission.
- Measure performance before optimizing and compare against the same benchmark afterward.
- Do not commit or push unless explicitly requested.

---

## Phase 0 — Establish the baseline and conventions

Before changing behavior:

- Record the current test baseline, keeping these known unrelated failures separate:
  - `Font invalid name`.
  - `LadderFilterNode defines its audio connectors`.
  - `Vec2 CSV parsing` with two assertions.
- Define the UI coordinate systems:
  - Root/window coordinates.
  - View-local coordinates.
  - Component coordinates.
  - Viewport content-logical coordinates.
- Define ownership and lifetime rules for views, components, fonts, images, popup parents, and signal connections.
- Define a consistent error policy for invalid sizes, NaN/infinity, invalid UTF-8, missing fonts, clipboard failures, and unsupported platform operations.
- Establish naming, formatting, `nodiscard`, const-correctness, and notification conventions based on `docs/CodeStyle.md`.
- Create repeatable benchmark scenarios for nested layouts, large documents, formatting runs, inline objects, and scrolling.
- Create a manual demo checklist for behavior that requires native windows, focus, IME, accessibility, or clipboard integration.

**Done when:** the baseline is documented, benchmarks are repeatable, conventions are written down, and regression tests exist for the known correctness bugs.

---

## Phase 1 — Fix existing correctness bugs

### 1.1 Viewport

- Correct screen/content coordinate conversions in `src/UI/Viewport.cpp`.
- Include scroll position, zoom, and non-zero viewport origins.
- Make `zoomAt()` use the same documented coordinate convention.
- Add round-trip tests with scrolling, zooming, and offset origins.

### 1.2 View hit-testing

- Prevent invisible Views from being returned as event targets in `src/UI/View.cpp`.
- Verify focus, hover, and mouse capture are cancelled correctly.
- Add regression tests for hidden parent and child Views.

### 1.3 Slider

- Emit `valueChanged` when `setRange()` clamps the current value.
- Make handle drawing and hit-testing agree for non-square handles.
- Define notification behavior for range, step, and orientation changes.

### 1.4 Menu items

- Render `UIMenuItem::active_`.
- Initialize the active `MenuPopup` item when shown.
- Ensure disabled items and separators are skipped.
- Keep mouse hover and keyboard active state synchronized.

**Done when:** every fixed bug has a regression test and the existing UI tests still pass.

---

## Phase 2 — Remove misleading and dead APIs

- Remove the unused, declaration-only `src/UI/ParagraphView.hpp` stub.
- Remove unused TextField state such as loupe flags, `var_ptr_`, and unused padding/state members.
- Remove or properly implement `TextField::setReceiverComponent()`; it must not remain a silent no-op.
- Audit legacy `Component` state such as `receiver_component_`, generic `editable_`, and `number_mode_`.
- Temporarily deprecate or remove unsupported TextField password APIs until password mode is fully implemented in Phase 5.
- Audit other public setters that currently accept values but have no effect.
- Remove obsolete commented-out implementations and unused debug output encountered during the cleanup.

**Done when:** no public UI method silently pretends to perform an unsupported operation, and dead UI state has either a documented purpose or has been removed.

---

## Phase 3 — Complete the View and layout foundation

### 3.1 Layout sizing

- Implement `Fixed` using `LayoutSizingAxis::value`.
- Implement `Percent`, including rounding and min/max constraints.
- Implement child horizontal and vertical alignment.
- Redistribute unused grow space after min/max clamping.
- Add validation for negative, non-finite, and contradictory constraints.

### 3.2 Dynamic View hierarchy

- Add child removal, replacement, and optionally reparenting APIs.
- Clean up focus, hover, mouse capture, and connections when children are removed.
- Define destruction and callback lifetime rules.

### 3.3 Layout tests

- Cover every sizing mode, nested grow behavior, alignment, percentages, rounding, zero-sized views, and dynamic child removal.
- Add tests proving that invisible Views retain their documented layout behavior while being excluded from drawing and interaction.

**Done when:** every public layout enum and alignment field has defined, tested behavior.

---

## Phase 4 — Complete keyboard, focus, and popup behavior

### 4.1 Basic widgets

- Add Enter/Space activation to `Button`.
- Add arrows, Home/End, and defined step behavior to `Slider`.
- Ensure every focusable component either has meaningful keyboard interaction or explicitly opts out of focus.
- Verify Tab and Shift+Tab behavior remains consistent with `focusOrder`.

### 4.2 Popup

- Implement `accepts_keyboard_focus` on macOS.
- Move focus into the popup when shown and restore it when hidden.
- Complete Escape and outside-click dismissal.
- Add screen-edge collision detection and placement flipping.
- Define behavior on unsupported platforms instead of failing silently.

### 4.3 MenuPopup

- Complete initial selection, Up/Down wrapping, Enter/Space activation, and Escape.
- Keep mouse hover and keyboard active state synchronized.
- Add dynamic item updating if menus are expected to change while alive.

### 4.4 Verification

- Use a fake platform-popup interface for automated tests.
- Add a manual macOS demo for native focus and dismissal behavior.
- Keep the deferred GUIDemo1 context-menu handler unchanged unless separately authorized.

**Done when:** keyboard-only users can operate every button, slider, popup, and menu, and native popup focus behavior has been manually verified.

---

## Phase 5 — Finish `TextField`

### 5.1 Grapheme-correct editing

- Use the shared grapheme segmentation code.
- Migrate cursor movement, selection, deletion, mouse hit-testing, and rendering to one consistent index unit.
- Do not mix UTF-8 code-point and grapheme-cluster indices.
- Provide explicit conversion helpers at API boundaries where UTF-8 offsets are required.
- Test combining marks, emoji sequences, flags, skin tones, and ZWJ families.

### 5.2 Editing behavior

- Add grouped undo/redo for typing, deletion, replacement, paste, and numeric commits.
- Add focus-sensitive cursor blinking.
- Add IME/marked-text integration where supported.
- Preserve existing single-line sanitization and numeric candidate validation.

### 5.3 Password mode

- Implement masked drawing, cursor positioning, selection, and mouse hit-testing.
- Define copy/cut policy explicitly.
- Ensure placeholder and numeric modes remain unaffected.

### 5.4 Regression coverage

- Preserve all existing plain-text, numeric, selection, and clipboard tests.
- Continue using clipboard doubles unless real clipboard access is explicitly authorized.
- Add tests for invalid UTF-8, clipboard failure, read-only/disabled states, and interaction cancellation.

**Done when:** TextField has no no-op APIs and handles grapheme clusters correctly throughout editing, selection, hit-testing, and rendering.

---

## Phase 6 — Complete the rich `TextEditor`

### 6.1 Editing modes

- Add read-only/editable behavior.
- Add typing attributes for a collapsed cursor.
- Preserve current selection-based formatting and paragraph alignment.

### 6.2 Clipboard

- Introduce a document-fragment representation containing text, formatting, paragraph styles, and inline objects.
- Support rich internal copy/paste with a plain-text fallback.
- Define image ownership and lifetime for copied inline objects.
- Add native rich pasteboard formats only where the platform supports them.

### 6.3 Cursor and navigation

- Make cursor visibility focus-sensitive and add blinking.
- Complete word movement/deletion, document boundaries, and Command/Ctrl shortcut handling.
- Define whether document width is fixed or follows viewport resizing.
- If responsive reflow is desired, connect viewport width changes to document layout explicitly.

### 6.4 UI tests

- Cover editing, navigation, selection, clipboard, undo/redo, formatting, auto-scroll, zoom, and layout synchronization.
- Keep underlying `TextDocumentEditor` tests separate from UI controller/view wiring tests.

**Done when:** rich content survives editing and clipboard workflows, and the UI wiring has direct automated coverage.

---

## Phase 7 — Introduce shared styling and finish basic widget APIs

- Add shared font, color, background, border, and control-state styles.
- Replace duplicated hardcoded fonts and colors in Button, Label, Slider, TextField, View, and menus.
- Replace raw static font allocations with clearly owned/shared font management and an invalid-font fallback.
- Add Label font, alignment, wrapping, and truncation policies.
- Ensure style setters distinguish between redraw-only invalidation and full layout invalidation.
- Standardize change notifications across all widgets.
- Keep focus-indicator styling compatible with the shared theme.

**Done when:** a theme can change the appearance of all standard widgets without modifying component implementations, and style changes invalidate exactly the required layout/redraw work.

---

## Phase 8 — Performance work

### 8.1 Layout

- Introduce dirty-subtree layout where safe.
- Cache font and text measurements.
- Preserve correct bottom-up sizing and grow distribution.

### 8.2 Paragraph layout

- Avoid eagerly laying out every paragraph merely to report content size.
- Index formatting runs and inline objects instead of repeatedly scanning them for every visible line.
- Improve incremental rebuilding after edits.
- Retain correct hit-testing and cursor navigation while introducing lazy layout.

### 8.3 Rendering

- Review dirty-rectangle propagation, clipping, cursor timers, and redraw coalescing.

### 8.4 Measurement

- Compare against the Phase 0 benchmarks.
- Record before/after results and investigate any correctness or performance regression.

**Done when:** measured improvements are documented and all correctness tests remain green.

---

## Phase 9 — Accessibility, tests, and demos

- Add accessibility roles, labels, values, actions, and focus information for every widget.
- Verify VoiceOver or the relevant native accessibility client on supported platforms.
- Add direct tests for `UIMenuItem`, `MenuPopup`, `Popup`, `ParagraphLayoutView`, and `TextEditorView`.
- Expand Button, Slider, Viewport, and TextEditor behavioral tests.
- Add positive Button click tests and Slider value/range/step/orientation/drag tests.
- Add error-path tests for invalid input, missing fonts, clipboard failures, zero sizes, and lifecycle cancellation.
- Give every component a demo showing normal, hovered, pressed, focused, disabled, selected, empty, and error states where applicable.
- Manually verify native clipboard, IME, popup, and accessibility integration with explicit user permission where system state is affected.

**Done when:** every public component has direct tests, a demo, keyboard behavior, and accessibility coverage.

**Approved exception:** automated/native Phase 9 work is complete. The user explicitly deferred interactive VoiceOver/native-client verification and approved starting Phase 10; see `docs/UIPhaseProgress.md`. This is not interactive accessibility sign-off.

---

## Phase 10 — Add missing widget types

Implement these only after the foundation is stable:

1. `ImageView`, `CheckBox`, `RadioButton`, and `ProgressIndicator`.
2. `SearchField` and `ComboBox`/`PopUpButton`, using the completed TextField and Popup.
3. `ColorWell`/`ColorPicker`.
4. `SplitView` and `TabView`.
5. `ListView`, `TableView`, and `OutlineView`, using Viewport virtualization and a shared selection model.

**Progress:** item 1 is complete and independently reviewed. `SearchField` in item 2 is complete and independently accepted. `ComboBox`/`PopUpButton` implementation, demo, documentation, and focused tests are complete; independent review and final group verification are in progress. Items 3–5 remain pending. Composite radio arrow-key navigation and indeterminate/vertical progress are explicit deferrals recorded in `docs/UIWidgetCatalog.md`.

These are widget-catalog additions, not fixes for existing components. Each new widget must include:

- A documented public API.
- Rendering and layout behavior.
- Keyboard interaction and focus order.
- Shared styling.
- Error handling and lifetime rules.
- Automated tests.
- A demo.
- Accessibility support.
- Documentation.

**Done when:** each widget independently satisfies the same definition of done as the existing framework components.

---

## Phase 11 — Final code-style and verification pass

- Run clang-format across all UI sources and headers.
- Normalize indentation, naming, include order, const-correctness, and `nodiscard` according to `docs/CodeStyle.md`.
- Remove unused includes, debug output, dead members, and commented-out implementations.
- Document coordinate systems, index units, ownership, notifications, and error behavior.
- Update component documentation and demos to match the final APIs.
- Rebuild the library, tests, and all demos.
- Run focused tests, the full suite, formatting checks, `git diff --check`, and demo smoke tests.
- Keep the three established unrelated baseline failures explicitly separated from new results.
- Stop only processes started for verification and leave no background demo processes running.

**Done when:** the tree is consistently formatted, fully rebuilt, and has no new warnings, test failures, or unverified demo targets.

---

## 3. Recommended execution sequence

1. **Stability milestone:** Phases 0–2.
2. **Framework foundation milestone:** Phases 3–4.
3. **Text milestone:** Phases 5–6.
4. **Polish milestone:** Phases 7–9.
5. **Widget catalog milestone:** Phase 10, with one independently verifiable change per widget or closely related widget group.
6. **Final cleanup milestone:** Phase 11.

The best first executable chunk is **Phase 1**, starting with the Viewport and View regression tests. New widget development should not begin before the layout, popup, text, styling, and performance foundations are stable.
