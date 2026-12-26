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

## Button

Public header: `include/grain/UI/Button.hpp`.

- `setSelected()` and `setPrimary()` commit their state before invalidating drawing and emitting accessibility change notifications. `primary()` identifies the standard action; `setDefault()` and `isDefault()` are compatibility aliases for the same state. Accepted no-op setters emit nothing. Selection is also exposed through `AccessibilityInfo::selected`.
- State colors resolve in this priority: Disabled, Pressed, Selected + Hovered, Selected, Hovered, Primary, Normal. Focus is independent and never changes the resolved colors.
- `default_state` (the retained style-field name) and `selected_hovered` provide the Primary and combined Selected + Hovered appearances. A state's empty `border_width` inherits `ComponentVisualStyle::border_width`; an explicit value, including zero, overrides it for that state.
- The focus indicator is a separate rounded outline. Button reduces its corner radius by the focus-outline inset so the ring follows the button geometry instead of drawing a square ring.
- `UIMenuItem` shares the base Button selection state. Its checkmark and selectable behavior remain menu-specific, and nonselectable menu items omit selected accessibility metadata.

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
- `setRange()` rejects non-finite or reversed ranges. Values clamp to the range, and non-finite values map to the minimum. A range change that clamps the value emits one final `valueChanged` followed by accessibility invalidation.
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

## AngleDial

Public header: `include/grain/UI/AngleDial.hpp`.

- `AngleDial` derives from `ValueComponent` and defaults to a 0–360° `FixValue` range with normal step 1 and big step 10. `angle()`/`setAngle()` are convenience aliases for the inherited value API.
- Zero is at the top and positive angles proceed clockwise. A range spanning exactly 360° wraps during dragging; other ranges clamp. Continuous, unquantized drag state preserves sub-detent movement and exact endpoints, including zero-delta moves at the maximum.
- The dial uses the short side of its bounds for circular geometry. Its radial `contains()` override keeps center and rectangular-corner clicks from blocking underlying siblings. Left-button dragging, double-click default reset, interaction cancellation, arrows, Shift+arrows, Page Up/Down, Home/End, and accessibility increment/decrement are supported.
- The portable renderer draws a cached, interpolated `HSVColor` hue-wheel image clipped to the vector ring, plus a radial indicator and a circular handle through the existing `GraphicContext` API. This avoids visible flat angular segments and repeated per-frame segment fills. Padding, track/handle sizes and colors, indicator color, and hue-ring visibility are configurable; `defaultAngleDialVisualStyle()` supplies the defaults.
- Drawing and hit-testing are clipped to the component bounds and its ancestor View clips. In particular, a handle centered on an edge has no interactive or rendered pixels outside those bounds, so the existing bounds-based value invalidation cannot leave stale handle fragments behind. `View::hitTest()` rejects positions outside the current View before testing direct component children, matching the drawing clip even when a child's bounds overflow its parent.

## Knob

Public header: `include/grain/UI/Knob.hpp`.

- `Knob` derives from `ValueComponent` and defaults to a 0–100 `FixValue` range with normal step 1, big step 10, two display-precision digits, and a centered numeric readout. The track has a bottom-centered gap; its half-gap offset is clamped to 1–90°, giving a track span of `360 - 2 * offset` degrees (300° by default).
- Dragging the outer track sets an absolute value using the old flipped-view `atan2` angle and endpoint clamping. An explicit exact-bottom point with positive-zero x maps to 360° and therefore the maximum. Dragging inside the knob body leaves the mouse-down value unchanged and adjusts vertically from total displacement since mouse-down, with 500 pixels representing the full range. Total-origin dragging preserves sub-step movement and immediate reversal. Double-click restores the default without creating a precision drag.
- Geometry starts with the shared style-padding content rectangle, then applies the component's uniform `padding_`. The precision body uses the same radius-clamped track thickness as drawing. One shared region calculation drives `contains()` and drag-mode selection; track hits require a nonzero drawn radial band, while collapsed or undefined-center geometry does not block underlying siblings. Drawing and hit-testing remain clipped to the component bounds.
- The portable renderer uses cubic Bézier arc segments through `GraphicContext::curveTo()`, round track and indicator caps, an offset-to-value indicator, a handle at the current value, and centered text. Base-track arcs are painted only outside the indicator interval, preserving translucent compositing. It needs no Metal-, Core Graphics-, or OpenGL-specific arc API.
- Padding, track size/spacing/angle, display precision, and value-display visibility are configurable. Color setters update normal colors while preserving independently configured disabled colors; `defaultKnobVisualStyle()` supplies dimmed disabled track, indicator, handle, and text defaults.
- Left-button capture uses interaction serials and exceptional-exit cleanup so cancellation, reentrant reset callbacks, and throwing slots cannot leave a stale drag. Arrows, Shift+arrows, Page Up/Down, Home/End, and Alt+Return follow the shared `ValueComponent` behavior. Accessibility increment/decrement is available only while no drag or reset is active, matching the keyboard guards. Interaction entry and every final exit/cancellation path emit `accessibilityChanged` after committing the state, including restoration after a drag that never changes the value.

## GradientControl

Public header: `include/grain/UI/GradientControl.hpp`.

- `GradientControl` derives directly from `Component`, not `ValueComponent`. It owns a `Graphics/Gradient` and a lazy context `MenuPopup`; external color wheels, sliders, and text fields remain adapters rather than child widgets. `resetGradient()` restores the old four-stop default, including its two-colored middle stop, while preserving the current color space and blend mode. Equivalent `setGradient()`/`resetGradient()` replacements return `false` without copying or notifications; selection-only replacements emit only `selectionChanged`.
- Style padding is removed before the old geometry is applied. Stop hit icons are 14×20, selected icons draw at scale 20, the side inset is 8, the bottom stop strip is 21, and the intrinsic content size is 240×48. Geometry and position mapping remain defined for nonzero origins and collapse safely at zero size.
- Plain click selects a stop, clicking an already selected stop preserves a multi-selection, and Shift-click toggles selection without insertion. Clicking empty stop-strip space inserts a stop using the gradient color at that position, with opaque black as the empty-gradient fallback. Dragging starts after more than 2 horizontal pixels and applies total mouse displacement to remembered mouse-down positions, with group clamping and exact origin restoration.
- Mouse emission paths revalidate interaction serials so stale outer events cannot clear or re-remember a newer drag started by a callback. Insertion selection notifications are snapshotted before gradient callbacks, and cleanup preserves the first callback exception. Disabling or hiding cancels interaction and hides the menu without destroying it; menu actions recheck enabled/visible state and attempt to hide before rethrowing an action error.
- Editing wrappers cover selection, selected-range distribution, stretch, position-only flip, deletion, one/two-color mode, selected color, and absolute step counts clamped to 0–32. Distribution moves every stop between the first and last selected indices using index-range intervals, including unselected interior stops; empty, single, and adjacent-only selections are no-ops. Actual edits emit `gradientChanged`; selection-only changes emit `selectionChanged`; accepted no-ops emit nothing. The mutable `gradient()` compatibility accessor does not emit control notifications for direct model edits.
- The portable drawing code uses the existing `GraphicContext` gradient, path, clipping, and text APIs. On macOS, axial `fillGradient()` evaluates an owned gradient copy through `Gradient::lookupColor()` at backend-chosen shading positions, so steps and RGB/Mixbox colors follow the model without temporary display expansion. Discontinuous and subpixel features remain subject to native sampling and antialiasing. The border path is inset by half its stroke width to stay inside the component bounds. Pixel tests cover messages, handles, disabled drawing, clipping, border thickness, off-grid smooth/mixed Mixbox output, and unambiguous columns around discontinuities; exact endpoint, duplicate, and epsilon semantics are covered in Gradient model tests.
- `defaultGradientControlVisualStyle()` supplies foreground, background, border, selection accent, disabled colors, corner radius, and border width. Applications can replace the complete style through `setStyle()`. Accessibility uses `AccessibilityRole::Group`, with Select All and Show Menu actions suppressed during interaction or while hidden.

## Slider and ValueComponent

Public headers: `include/grain/UI/ValueComponent.hpp` and `include/grain/UI/Slider.hpp`.

- `ValueComponent` is the shared `Component` base for fixed-point value controls. It owns `FixValue` value, minimum, maximum, offset, default, normal step, and big step state, and emits `Emitter<FixValue> valueChanged`.
- `setup()`, `setupInt()`, and `setupReal()` configure the complete model. Reversed range endpoints are swapped, offset/default/value are clamped, and negative steps become zero. `setValue()` returns whether the stored value changed; range and step changes emit at most one value notification.
- `FixValue` stores nine decimal places and approximately ±999,999,999. Slider therefore no longer accepts the former arbitrary finite-double range. Real64 adapters are explicit conversion boundaries; non-finite value input maps to the minimum, while invalid range or step input is rejected without partial mutation.
- A zero normal step uses one percent of the range for keyboard input, with a minimum of one raw unit; a zero big step uses ten normal steps. Configured big steps round up to a whole normal detent. Arrow keys use the normal step, Shift+arrow and Page Up/Down use the big step, Home/End select the endpoints, and Alt+Return or a double click restores the default.
- Exact endpoints remain reachable when the range is not divisible by the step; keyboard navigation treats a non-aligned maximum as an additional detent so increment and decrement transitions are symmetric. Raw arithmetic and normalization use wide integer intermediates and raw-domain differences, avoiding overflow and endpoint collapse through `double`. Slider geometry, accessibility conversion, styling, and mouse travel remain independent of the value representation.

## Shared range behavior

- ProgressIndicator uses overflow-safe, double-only normalization and interpolation for extreme finite ranges; no wider `long double` range is assumed.

## Demo

`component_state_demo` includes generated-pixel, empty, and disabled ImageViews; unchecked, checked, hovered, pressed, focused, and disabled CheckBoxes; a three-button RadioButton group; interactive, disabled, and invalid-range ProgressIndicators; interactive, placeholder, read-only, and disabled SearchFields with submit/clear/cancel status feedback; and model-backed PopUpButtons plus editable, read-only, and disabled ComboBoxes with activation feedback. The gallery remains scrollable and zoomable through its existing Viewport toolbar. Its root hierarchy is destroyed after `app.run()` returns while the borrowed demo selection models are still alive.

`user_interface_demo` provides a left sidebar and a factory-driven content page for each UI element. Its implementation is split into `Demo.cpp` for the shell and navigation, `DemoStyles.cpp` for shared styles, `ContentPage.cpp` for common page behavior, and one `Pages/*Page.cpp` file per widget; `demo/UserInterfaceDemo/README.md` documents the structure and lifetime rules. Sidebar buttons use `Percent = 1.0` with a transparent, accessibility-hidden flexible spacer so they occupy the full sidebar content width. The main content area has 20-point padding; other container child gaps remain zero, and control-internal padding remains under each widget's style. The shared `ContentPage` base supplies a title, optional description, and common Disabled/Hidden controls that act on one or many preview components and report actual or mixed state. Initial pages demonstrate Label, Button, CheckBox, RadioButton, Slider, AngleDial, Knob, GradientControl, and ProgressIndicator. Button provides a mouse/keyboard click counter plus Selected and Primary controls for its state-driven style, CheckBox provides checked-state feedback, RadioButton contains independent three-button and two-button parent-View groups with per-group selection feedback, and Slider provides independent horizontal and vertical examples with step 1, drag/keyboard instructions, live value feedback, and shared state controls across both orientations. AngleDial provides an interactive hue-ring dial with live angle/step feedback, normal and big-step presets, hue-ring/handle/indicator appearance controls, and Disabled/Hidden state controls. Knob starts at value 35 with offset 20 and provides outer-track absolute dragging, inner-body vertical precision dragging, double-click reset, live value/offset/gap/step feedback, gap presets, value-display/track-width/indicator controls, and Disabled/Hidden state controls. GradientControl starts with the old four-stop default and provides insertion/selection/dragging instructions, editing buttons, selected-color presets, single/two-color mode controls, a linked 0–32 step Slider with unit normal and big steps, live model feedback, and Disabled/Hidden controls across the editor. ProgressIndicator animates one determinate value from 0 to 100 over four seconds and then loops. Its callback accumulates active elapsed time, so Disabled or Hidden pauses without a jump on resume. A weak lifetime token and idempotent cancellation stop the animation before page content or the complete hierarchy is destroyed. A full-width Quit button follows the flexible spacer at the bottom of the sidebar and calls `App::quit()` through the normal Button activation path. The gallery disables its native window close button and close-request policy through `Window::setCloseEnabled(false)`; it refuses to start if the backend cannot enforce that policy. Further element pages can be added through `addPage()` without changing the window or navigation lifetime model. Switching pages destroys only the previous content subtree, and the complete hierarchy is torn down while the gallery owner and page factories are still alive.
