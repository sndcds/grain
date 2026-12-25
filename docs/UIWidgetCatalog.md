# UI widget catalog

This catalog records the public behavior of Phase 10 widgets as they are implemented. All UI construction, mutation, and destruction follow the main-thread and ownership rules in `docs/UIConventions.md`.

## Common component rules

- `style_.element.padding` is included by `Component::layoutPreferredSizing()` and removed by the shared `controlContentRect()` drawing/geometry path. Measure and draw therefore use the same content rectangle.
- Invalid enum values and negative or non-finite geometry are rejected before mutation. Accepted no-op setters emit nothing.
- State is committed before change notifications. Button activation calls the virtual `onClick()` hook before `clicked` observers, so derived controls never expose stale state to a click slot. Button attempts both the hook and `clicked` before rethrowing the first callback exception.
- Do not destroy an emitting element or its owner from that element's own callback; defer such teardown to the event loop. Radio-group notifications revalidate weak lifetime tokens before each sibling emission, so removing a different sibling is supported.
- Indicator geometry changes defer accessibility hierarchy notification until the root's post-layout flush. A standalone component instead flushes its own pending notification after an explicit `layoutPreferredSizing()` or `layoutPositioning()` call; setters alone remain silent. Value, title, selection, and focus changes use independent native notification flags, so coalesced changes do not suppress one another. Native delivery is generation-scoped: invalidation cancels remaining work, and a handler transition preserves undelivered notifications for a later flush without changing delivery mode mid-batch.
- `setCanGetFocus(false)` removes a component from the Tab chain; it does not make the component transparent to View hit-testing.
- Read-only TextField focus does not select all or show a cursor. Derived text controls can override `onTextCommitted()` to synchronize auxiliary state after an edit is committed but before its public notifications; `replaceTextWithPolicy()` makes clear-history versus recorded-replacement behavior explicit. Return, Escape, and focus-loss resignation batch notifications until final cursor/selection cleanup, and valid same-text Clear-policy input resets history silently.

## ImageView

Public header: `include/grain/UI/ImageView.hpp`.

- Owns `std::shared_ptr<const Image>`, matching inline-document image ownership. Replacing the image invalidates layout and emits `imageChanged` after the new pointer is installed.
- Empty or unusable images have zero intrinsic size, draw nothing, and use `AccessibilityRole::Ignored` with hidden metadata. A usable image uses `AccessibilityRole::Image`.
- `FitMode` and `Alignment` are the existing geometry types. `imageRect()` uses `RectLayoutd::fitRect()` and `alignedRect()` in component-local coordinates. Cover and Center may extend beyond the content rectangle and are clipped during drawing.
- `setAlpha()` rejects non-finite input and clamps finite input to `0...1`. Fit mode, alignment, and alpha changes are redraw-only and have their own change emitters.
- Image pixels are treated as immutable while attached. Replace the image object for pixel changes. Borrowed `Image::wrap()` buffers must outlive every ImageView and drawing use.

## ToggleComponent, CheckBox, and RadioButton

Public headers: `include/grain/UI/ToggleComponent.hpp`, `CheckBox.hpp`, and `RadioButton.hpp`.

- `ToggleComponent` derives from Button and reuses its mouse capture, Enter/CarriageReturn/Space-on-release behavior, shortcut rejection, disabled handling, focus-loss cancellation, title measurement, and `clicked` emitter.
- The base owns checked state, indicator size/gap, shared indicator/title geometry, and `checkedChanged`. Indicator metrics invalidate layout; checked and title changes update accessibility after the new state is visible.
- `CheckBox` toggles on each enabled activation and exposes `AccessibilityRole::CheckBox` plus optional selected metadata.
- `RadioButton` selects rather than toggles off and exposes `AccessibilityRole::RadioButton`. Radio buttons in the same parent View form a group. Selecting one clears checked siblings after all group states are committed, then emits change notifications; observers therefore never see an intermediate group state. Different parent Views are independent groups.
- Nested radio selections and clicks enter a thread-local FIFO queue. Deferred activation rechecks `enabled()` and runs the virtual `onClick()` policy before `clicked`. Derived overrides may call the base hook or replace it through public `setChecked()`; either path commits selection and group/accessibility notifications first. Requests made by notification or `clicked` callbacks remain FIFO-deferred, and requests whose targets were removed are skipped. Group notification delivery attempts the remaining observers before rethrowing the first callback exception.
- Each standalone radio button is a Tab stop. Arrow-key composite group navigation is not part of this increment; Enter/CarriageReturn/Space activates the focused button.

## ProgressIndicator

Public header: `include/grain/UI/ProgressIndicator.hpp`.

- The current increment is determinate and horizontal. It is non-focusable and exposes no mouse or accessibility actions.
- `setRange()` rejects non-finite or reversed ranges. Values clamp to the range; non-finite values map to the minimum, matching Slider. A range change that clamps the value emits one final `valueChanged` followed by accessibility invalidation.
- `normalizedValue()` is clamped to `0...1`; `min == max` produces `0`.
- Accessibility uses `AccessibilityRole::ProgressIndicator` and `AccessibilityNumericValue{value, min, max, 0}`.
- Intrinsic content size is `120×8`, before component padding. Indeterminate animation and vertical orientation are not part of this increment.

## SearchField

Public header: `include/grain/UI/SearchField.hpp`.

- Derives from `TextField` and keeps one Tab stop, grapheme editing, selection, deterministic clipboard seams, IME input, and undo/redo. It starts empty with placeholder and accessibility label `Search`, and uses `defaultSearchFieldVisualStyle()`.
- TextField padding is applied once through shared measurement/content geometry; its default preferred metrics are unchanged. Plain search mode reserves fixed 18-pixel search and 20-pixel clear accessory cells, including while the clear icon is hidden. IME candidate geometry uses the same reduced rectangle and shared alignment/scroll resolver, refreshes after same-bounds padding and layout-rounding changes, and uses a bounds-only fallback for zero-area content.
- `submit()` commits and selects all once, then emits `searchSubmitted`. Read-only submission is allowed; disabled, composing, numeric-mode, and password-mode submission is rejected. Return and CarriageReturn use this same path.
- `clear()` is an undoable edit, not `setText("")`. After preconditions pass, it commits marked text before erasing, then emits `searchCleared` from the explicit committed-erasure result, never from final text length. Reentrant callbacks and numeric normalization therefore cannot suppress the notification after removal. The clear icon and accessibility Clear action use this path and never emit `searchCancelled`.
- `cancel()` cancels composition without a search notification. Outside composition it delegates to TextField Escape, preserves ordinary query text, removes selection, and then emits `searchCancelled`. Focus loss, disable, hide, removal, and interaction cancellation only reset accessory tracking.
- Nested search actions are rejected while another search action is active. Applicable value, text, and accessibility notifications are all attempted before the first callback exception is rethrown; `searchCleared` is still attempted after a completed removal. Numeric/password mode requests made from normalization or notification callbacks use the documented per-field FIFO queue, preserving ordered one-time `numberModeChanged` delivery and draining cleanup before the first error is rethrown.
- Plain mode exposes `AccessibilityRole::SearchField`, native `NSAccessibilitySearchFieldSubrole`, and Press/Clear/Cancel actions. Numeric and password modes restore the base TextField role, geometry, metadata, and actions. Native Clear and Cancel are exposed as custom actions.

## SelectionModel and model-backed MenuPopup

Public headers: `include/grain/UI/SelectionModel.hpp` and `include/grain/UI/MenuPopup.hpp`.

- `SelectionModel` supplies stable nonzero IDs, optional exclusive selection, validated snapshots, and selection preservation across insert/remove/reorder operations. Separators have ID zero. Removing or disabling the selected item clears selection. Accepted no-ops and FIFO-deferred nested mutations return `true`; rejected input returns `false` without partial mutation.
- The model is non-owning when referenced by a control or popup and must outlive every user. Getters expose committed state only. Nested mutations drain in FIFO order and notification delivery rethrows the first callback error after applicable work finishes.
- Attached controls synchronize through scoped private pre-public selection/items phases, not ordinary public emitter slots. Every control reaches the new snapshot before any public observer group, internal slots are all attempted before the first error is rethrown, and idle continuations run after FIFO/public delivery. Disconnecting a control invalidates its pending synchronizer slots.
- Legacy `MenuPopup` keeps its independent `Selectable` toggling and legacy `selected`-before-hide ordering. The opt-in `SelectionModel` constructor adds dynamic snapshot rebuilding, exclusive selected-state synchronization, selected-item initial activation, stable-ID `activateItem()`, `activated`/`closed` emitters, and exactly-once close reasons. Model activation resolves IDs by tag in the rebuilt menu snapshot and completes at model idle, so deferred selection/public notifications precede `activated` and Activation close.
- Model-backed content uses `Viewport`. Preferred-size fitting reapplies after dynamic changes, while the full logical content remains scrollable. Up/Down navigation scrolls the active row into view; Escape, activation, outside click, and programmatic dismissal carry distinct close reasons and presentation generations.

## PopUpButton

Public header: `include/grain/UI/PopUpButton.hpp`.

- Derives from `Button` and borrows a `SelectionModel`. The constructor title is the empty-selection placeholder; otherwise the title follows the enabled selected item's label, including dynamic relabeling, selection removal, and disablement.
- The model-backed menu is created lazily through `hostWindow()`. Anchors use `mapRectToRoot()` exactly once, including nested/transformed hierarchies, and fitting is constrained by window content bounds and the shared popup side-space policy. Non-finite anchors, negative sizes, and overflowed right/bottom edges are rejected before factory/backend calls. Layout/options changes require a hidden popup and reset the lazy instance. A protected factory seam accepts deterministic popup backends in tests.
- Mouse and Enter/CarriageReturn/Space retain Button activation. Up/Down opens the menu and suppresses repeated opening; a visible menu owns its composite arrow/activation/Escape navigation. Focus loss, interaction cancellation, and disablement dismiss the popup. `activated` precedes Activation dismissal and `popupClosed`; stale or duplicate native closes are ignored.
- A shared 20-pixel accessory cell reserves title geometry and draws the same arrow used by ComboBox. Intrinsic width includes that cell. The role is `AccessibilityRole::PopUpButton`, mapped to `NSAccessibilityPopUpButtonRole`; Show Menu and Dismiss are explicit native custom actions rather than uncertain AppKit selectors.

## ComboBox

Public header: `include/grain/UI/ComboBox.hpp`.

- Derives from `TextField` and borrows a `SelectionModel`. Free text and selected ID are distinct. After every committed text edit, enabled items are matched by full case-sensitive label: exactly one match selects its stable ID; zero or duplicate-label matches produce custom text with no selection. Disabled items and separators do not match.
- Typing, replacement, paste, public `setText()`, undo/redo, and IME commits all pass through the protected `TextField::onTextCommitted()` hook. It runs after text/cursor/selection/history commit and before value/text/accessibility observers, so observers never see half of a text/selection update. Applicable notifications are still attempted before the first exception is rethrown.
- Public `setText()` keeps TextField's clear-history policy, including silent history reset for valid same-text input. Initial model synchronization also clears history. Model-driven item selection replaces the label as one recorded replacement, making item activation undoable; undo/redo restores text and then reapplies the same exact-label rule. Selection-only model changes do not fabricate text-history entries when the label is unchanged.
- Expected text-driven selection notifications are distinguished from later external/reentrant model requests. Item snapshot changes invalidate those expectations and current label uniqueness is revalidated before suppression. `SelectionModel`'s FIFO order is preserved, nested edits are not suppressed by an outer model-driven write, and the latest committed request determines final text and selection.
- Editable closed fields retain TextField arrows, Home/End, selection, clipboard shortcuts, Return, and IME behavior; Alt+Down opens the menu. The accessory arrow supports mouse activation without changing the text cursor. Noneditable mode is button-like for mouse, Enter/CarriageReturn/Space, and arrow activation, with no editing, selection, automatic focus select-all, or visible cursor. Cleanup precedes editability/accessibility notifications, and public cursor/selection mutators reject new read-only state while explicit removal remains available. Any editability transition dismisses a visible popup.
- Showing requires a host window and commits active IME composition before menu focus moves. A hostless show leaves composition untouched. Opening and closing without an edit preserves opener focus, cursor, and selection. The lazy menu uses the same root mapping, fit constraints, close generations, and factory seam as PopUpButton.
- The role is `AccessibilityRole::ComboBox`, mapped to `NSAccessibilityComboBoxRole`. Hidden enabled controls expose Show Menu; visible controls expose Dismiss. Select All is available only in editable mode, and noneditable hidden controls additionally expose Press. Show Menu and Dismiss are explicit native custom actions.

## Shared range behavior

- ProgressIndicator and Slider use overflow-safe, double-only normalization and interpolation for extreme finite ranges; no wider `long double` range is assumed. Slider keyboard adjustment uses bounded addition and step rounding uses a halved difference plus `std::fma`, clamping at the minimum and maximum instead of overflowing or jumping to the opposite boundary. If a step quotient exceeds double's exact integer range, the clamped value is retained rather than fabricating unavailable precision.

## Demo

`component_state_demo` includes generated-pixel, empty, and disabled ImageViews; unchecked, checked, hovered, pressed, focused, and disabled CheckBoxes; a three-button RadioButton group; interactive, disabled, and invalid-range ProgressIndicators; interactive, placeholder, read-only, and disabled SearchFields with submit/clear/cancel status feedback; and model-backed PopUpButtons plus editable, read-only, and disabled ComboBoxes with activation feedback. The gallery remains scrollable and zoomable through its existing Viewport toolbar. Its root hierarchy is destroyed after `app.run()` returns while the borrowed demo selection models are still alive.
