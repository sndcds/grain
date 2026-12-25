# Grain UI Manual Verification Checklist

## 1. Purpose

Automated tests cannot fully verify native windowing, system text input, accessibility, or real clipboard integration. Use this checklist during the corresponding plan phases and before the final UI verification pass.

Explicit permission is required before a check changes the real clipboard, system settings, or other user-visible system state.

## 2. Standard demo smoke test

For every affected demo:

- Build the actual demo target.
- Launch it using its absolute executable path.
- Verify that its windows appear and remain usable.
- Exercise the changed behavior, not only application startup.
- Check the console for errors or warnings.
- Close it normally where possible; otherwise stop only the process started for the check.

Current relevant targets include:

- `GUIDemo1`.
- `focus_demo`.
- `popup_demo`.
- `text_field_demo`.
- `component_state_demo`.
- `view_layout_demo`.
- `ViewportDemo`.
- `TextEditorDemo` with a representative UTF-8 text file.

## 3. Focus and keyboard

- Tab and Shift+Tab follow the configured `focusOrder` in both directions.
- Disabled, hidden, and non-focusable elements are skipped.
- Every focused control shows its focus indicator.
- Button activation works with mouse, Enter, and Space.
- Slider arrows, Home/End, and defined step behavior work horizontally and vertically.
- Focus is not trapped after removing or hiding the focused element.

## 4. Popup and menu checks

Phase 4 native sign-off was **confirmed by the user** after the interactive `popup_demo` checklist. The demo process started for that check was stopped. Launching the demo alone remains only a smoke test; repeat these interactive checks after native popup changes:

1. Focus the slider, Tab to the keyboard-accepting popup button, and press Enter. Verify that the popup's Close button receives focus and shows its focus indicator.
2. Tab to the popup slider and change it with the arrow keys. Press Escape and verify that the popup closes and the previously focused parent control regains focus.
3. Open the passive popup. Verify that keyboard input still operates the parent, then press Escape in the parent to dismiss the popup.
4. Open the keyboard menu. Verify Up/Down wrapping, skipping the disabled item and separator, exactly one activation with Enter or Space, and Escape without activation.
5. Click inside the parent outside the popup and then click in another application. Verify dismissal in both cases and verify that the other application keeps the focus it received from the click.
6. Move the window near the screen edges and reopen the popup. Verify opposite-side flipping when space permits and clamping when it does not.

General popup and menu checks:

- The popup appears at the requested anchor and placement.
- Placement flips or adjusts near every screen edge.
- Keyboard focus enters an accepting popup and returns to the previous element on close.
- Up/Down wraps and skips disabled items and separators.
- Enter and Space activate exactly one item.
- Escape and outside click dismiss without activating an item.
- Reopening resets transient hover/active state while preserving model selection where intended.
- Parent-window movement, resizing, hiding, and destruction do not leave a stale popup or callback.

## 5. Text input and editing

Phase 5 native sign-off was **confirmed by the user** after the interactive `text_field_demo` checklist. The demo process started for that check was stopped. Launching the demo alone remains only a smoke test; repeat these interactive checks after native text-input changes:

1. In the grapheme field, move and Shift-select across the combining mark, ZWJ family, and flag. Verify that the cursor and selection never split a cluster.
2. Type several characters consecutively and verify one undo group. Move the cursor, type again, and verify a new group. Exercise Command/Ctrl+Z, Shift+Command/Ctrl+Z, and Ctrl+Y.
3. Verify that the cursor blinks while focused, becomes solid after cursor/edit activity, and stops when focus leaves.
4. Compose with dead keys or another macOS input method. Verify marked-text highlighting and candidate-window positioning. Enter must commit as one undo step, Escape must cancel without a net change, and focus loss must commit.
5. In the password field, verify one bullet per source grapheme, masked selection and mouse hit-testing, and denied copy/cut. Paste remains allowed. Numeric and password modes must remain mutually exclusive.
6. In the numeric field, verify normal step, Shift+big-step, bounds, and numeric commit undo/redo.

This checklist does **not** authorize reading or writing the real system clipboard. Clipboard automation continues to use deterministic doubles; real clipboard verification requires separate explicit permission.

General text-input checks:

- Test ASCII, accented characters, combining marks, emoji sequences, flags, skin tones, and ZWJ families.
- Verify that cursor movement and selection never split a grapheme cluster.
- Test dead keys and marked-text/IME composition, including commit and cancellation.
- Verify wrapped-line upstream/downstream cursor affinity.
- Test read-only, disabled, hidden, and focus-loss behavior during editing and mouse selection.
- Verify password masking, selection, hit-testing, and the documented copy/cut policy.

## 6. Clipboard

Only after explicit permission:

- Copy, cut, and paste plain text through the real application clipboard.
- Verify clipboard failure does not delete the current selection.
- Verify rich text and inline objects survive the supported rich-copy workflow.
- Verify plain-text fallback when rich data is unavailable.
- Restore or preserve the user's previous clipboard contents when practical.

Automated tests must continue to use deterministic clipboard doubles.

Phase 6 non-clipboard native sign-off was **confirmed by the user**. The sign-off demo was stopped with no console output. Real clipboard verification remains deferred and requires separate explicit permission. The automated rich-fragment, clipboard-double, cursor-timer, navigation, zoom, reflow, and auto-scroll tests pass. The completed non-clipboard checklist used `TextEditorDemo` with a representative UTF-8 document:

1. Click into the editor. Verify that the caret blinks while focused, becomes solid after cursor/edit activity, and disappears on focus loss or hiding.
2. With a collapsed cursor, toggle Bold, Italic, StrikeThrough, Underlined, Marker, or Colored and type. Verify that subsequent text inherits the typing attributes. Move the cursor and verify that the attributes reset. Repeat with a selection and verify that only the selected graphemes change.
3. Apply each paragraph alignment with a collapsed cursor and with selections covering complete and partial paragraphs. Verify the documented paragraph range and undo/redo behavior.
4. Exercise Option/Control+Left/Right word navigation and deletion, Command+Left/Right paragraph boundaries, Command+Up/Down and Control+Home/End document boundaries, and Shift selection extension.
5. Change zoom and verify that text, selection, mouse hit-testing, and the caret remain aligned. The demo's configured document width remains fixed by default. Resize across the configured tab stops and verify horizontal scrolling rather than invalid tab-stop positions.
6. Drag a selection beyond the top, bottom, left, and right edges and verify continuous auto-scroll and clean cancellation on release, focus loss, or hiding. Move the caret beyond the visible area with the keyboard and verify that editing scrolls it back into view.

Only with separate explicit real-clipboard permission:

7. Copy and paste formatted text between two editor locations and verify that character and paragraph formatting survive. Cut and verify that clipboard failure or read-only mode leaves the document unchanged.
8. Copy rich text, then replace the system clipboard with external plain text and verify plain-text fallback. Test a document containing inline images separately and verify shared image appearance and lifetime.
9. Preserve or restore the user's previous clipboard contents when practical. Record any future real-clipboard result in `docs/UIPhaseProgress.md`.

## 7. Accessibility

Portable accessibility tests and most Objective-C++ wrapper tests use deterministic roots and notification sinks. Separate real-root automated tests create but do not show native windows and exercise the actual `CocoaView`/`GrainRootView` ownership, layout-flushing, clipping, replacement, and destruction paths. Subprocess regressions cover destructor-first throwing public slots for Button, View, and App-owned Window teardown. Off-main abort paths do not yet have subprocess/death coverage. ASan leak detection is unsupported on the current runtime and is disabled, so no leak-freedom claim is made. Invalid native test wrappers can post AppKit destroyed notifications. These tests do not start VoiceOver, change accessibility settings, access the real clipboard, or provide interactive accessibility-client sign-off. Launch smoke tests are not accessibility sign-off.

Only with explicit permission for an interactive native accessibility check:

1. Open `component_state_demo` and navigate the complete gallery with VoiceOver or the relevant native accessibility client. Verify each control exposes its role, label, value, state, and available actions.
2. Verify normal, hovered, pressed, focused, disabled, selected, empty, read-only, and error examples. Check that hidden controls and hidden editor implementation views are absent from the accessibility tree.
3. Verify Tab and Shift+Tab order matches the visible and configured `focusOrder` chain and that focus changes are announced once.
4. In the password example, transition from numeric mode to secure mode while VoiceOver is observing. Verify that neither the transition nor its notifications disclose the previous plain text or numeric value.
5. In the menu examples, verify that active and selected states are distinct, disabled items cannot be activated, and popup focus entry, exit, and dismissal are announced and usable.
6. Edit text and change Slider values. Verify value and selection changes are announced where appropriate without duplicate announcements from hidden `TextEditor` content.
7. Exercise Viewport scroll actions at both boundaries and verify that unavailable directions are not offered. Check accessibility frames after scrolling and zooming.
8. Record the interactive result and any platform limitations in `docs/UIPhaseProgress.md`. Do not infer native behavior from wrapper tests or launch smoke tests alone.

## 8. Rendering and performance

Phase 7 automated style, font-sharing, invalidation, wrapping, and truncation tests pass. Phase 9 added `component_state_demo` and 11 zero-size rendering tests; all eight demos pass launch smoke tests. Runtime theme switching, Label wrapping/truncation visuals, and the gallery's interactive states still need interactive coverage; launch smoke tests alone did not verify them.

- Check normal, hovered, pressed, focused, disabled, selected, empty, and error states.
- Check clipping, dirty-region redraw, zoom, scrolling, and non-integer window origins.
- Check graphics state does not leak between siblings.
- Run `GrainUIBenchmark` and compare the same scenarios with the recorded baseline.
- Investigate regressions before accepting an optimization.
