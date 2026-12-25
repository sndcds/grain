# Grain UI Plan Progress

## Phase 0 — Complete

- Recorded the full-suite baseline in `docs/UIBaseline.md`: 1128/1131 test cases passed, with only the three established unrelated failures.
- Added engineering contracts in `docs/UIConventions.md` and the native checklist in `docs/UIManualVerification.md`.
- Added `GrainUIBenchmark` with repeatable nested-layout, large-document, formatting-run, inline-object, and scrolling scenarios.
- Added regression tests for every Phase 1 bug and confirmed that they failed before the fixes.

## Phase 1 — Complete

### Fixes

- Viewport coordinate conversion now includes viewport origin, scroll position, and zoom. `zoomAt()` explicitly uses View-local pointer coordinates.
- Invisible Views and their subtrees are excluded from hit-testing.
- Slider range clamping emits `valueChanged` exactly once; no-op and invalid ranges do not emit. Non-square handles use their full configured dimensions.
- `UIMenuItem` renders its active state.
- `MenuPopupView` initializes the first navigable item on reset and shares active state between mouse hover and keyboard navigation.
- Moved `MenuPopupView` into the internal `src/UI/MenuPopupView.hpp` header for direct testing without a native Window.

### Verification

- Focused Phase 1 tests: **96 assertions in 19 test cases passed**.
- Full suite: **1140/1143 test cases passed**; **70246/70250 assertions passed**. The only failures remain the three established unrelated baseline cases/four assertions. Exit code `42` is expected from that baseline.
- Built `Grain`, `GrainTests`, `GrainUIBenchmark`, `GUIDemo1`, `focus_demo`, `view_layout_demo`, `ViewportDemo`, and `TextEditorDemo`.
- All five demo smoke tests ran for three seconds without console output or early exits.
- Benchmark checksums are unchanged. Median timings after Phase 1:

| Scenario | Phase 0 ms | Phase 1 ms |
|---|---:|---:|
| 100 nested layout passes | 3.280 | 3.265 |
| Large document content size | 279.033 | 287.178 |
| Formatting runs content size | 54.515 | 55.500 |
| Inline objects content size | 54.012 | 55.326 |
| 200,000 scroll operations | 3.229 | 3.282 |

The document timings are normal run-to-run variation; no performance optimization is claimed in this phase.

## Phase 2 — Complete

- Removed the unused `src/UI/ParagraphView.hpp` stub.
- Removed dead TextField state, the no-op receiver API, unused Component receiver state, and obsolete style placeholders.
- Removed the non-functional password API; Phase 5 will reintroduce it with real masking, selection, and hit-testing behavior.
- Confirmed that no removed API had in-repository callers.
- Rebuilt the library, tests, demos, and benchmark target. Full-suite result remains **1140/1143 cases and 70246/70250 assertions**, with only the established baseline failures.
- `GUIDemo1` and `focus_demo` passed repeated three-second smoke tests without console output.

## Phase 3 — Complete

- Added shared axis validation and implemented Fixed and Percent sizing, independent main/cross-axis alignment, deterministic constraint normalization, and iterative grow-space redistribution.
- Zero grow weights retain preferred size; invalid and contradictory constraints follow the documented deterministic policy in `LayoutStyle.hpp`.
- Added `View::removeChild()` and `View::removeAllChildren()` with focus, hover, capture, and drag cleanup before destruction.
- Added fast paths for default Start-aligned, non-flexible layout to avoid unnecessary general-path work.
- New layout tests: **40 assertions in 9 cases**. New hierarchy tests: **18 assertions in 2 cases**. Combined focused run: **461 assertions in 49 cases**.
- Full suite: **1151/1154 cases and 70304/70308 assertions**, with only the established baseline failures.
- Release and demo targets build; `GUIDemo1`, `view_layout_demo`, and `ViewportDemo` passed smoke tests.
- Latest isolated benchmark medians: nested layout **3.733 ms**, large document **292.561 ms**, formatting **55.912 ms**, inline objects **54.758 ms**, scrolling **4.639 ms**. Checksums are unchanged. Nested layout and scrolling remain slower than Phase 0 and are explicit Phase 8 optimization targets; no performance win is claimed.

## Phase 4 — Complete

### Implemented

- Button supports Enter, CarriageReturn, and Space activation on key release, with key-repeat consumption, shortcut rejection, mouse/keyboard ownership, disabled handling, and focus-loss cancellation.
- Slider supports arrow keys, Home/End, and PageUp/PageDown. Page keys use ten normal steps; a zero step defaults to one percent of the range. Shortcut, disabled, dragging, and boundary behavior are defined and tested.
- `MenuPopupView` is one composite focus stop. Items are not independent Tab stops; Up/Down wrapping, activation, Escape, mouse hover, and keyboard active state share one interaction model.
- Added internal `PopupInteraction` so production and fake-platform tests share the same popup focus entry, reset, and cancellation logic.
- Added pure C++ popup geometry with opposite-side flipping when the opposite side fits, followed by visible-screen clamping. Oversized, invalid-screen, and non-finite size/offset behavior is explicit.
- `CocoaPopup` now applies `accepts_keyboard_focus`, captures and restores the previous key window/first responder, handles Escape, refreshes local and global outside-click monitors on each presentation, and avoids stealing focus back after a click in another application.
- Unsupported platforms return no platform popup. `Popup::isSupported()` and `MenuPopup::isSupported()` expose that condition; showing an unsupported popup is a documented no-op.
- Added `popup_demo` for interactive native verification. The deferred `GUIDemo1` context-menu handler was not modified.

### Automated verification

- Focused Phase 4 run: **209 assertions in 28 test cases passed**.
- This includes seven popup-geometry cases and three fake-platform `PopupInteraction` cases.
- Full suite: **1171/1174 test cases passed** and **70458/70462 assertions passed**. Exit code `42` remains solely from the three established unrelated baseline failures/four assertions.
- `git diff --check` passes.

### Demo verification

- Rebuilt release `Grain`, `GUIDemo1`, `focus_demo`, `view_layout_demo`, `ViewportDemo`, `TextEditorDemo`, and `popup_demo`.
- All six demos remained running for three seconds without console output and were stopped with code `143`.
- The user subsequently confirmed the interactive `popup_demo` checklist in `docs/UIManualVerification.md`, including native focus entry/restoration, passive mode, menu keyboard behavior, dismissal, and screen-edge placement. The demo process started for that sign-off was stopped. Launch smoke tests alone were not treated as native verification.

## Phase 5 — Complete

### Implemented

- Migrated TextField cursor, selection, editing, clipboard, word selection, rendering, and mouse hit-testing to extended grapheme-cluster indices. Added cached `GraphemeSegmenter` boundaries and candidate-based cursor placement for insertions that merge clusters.
- Added reusable `Utf16Map` and migrated `CoreTextLayout` from hand-written UTF-8 decoding/code-point indices to shared UTF-16 mapping and grapheme-boundary indices.
- Added snapshot undo/redo with contiguous typing/deletion grouping, distinct replacement/paste/numeric commits, redo-branch clearing, external setter baselines, read-only guards, and Command/Ctrl+Z, Shift+Command/Ctrl+Z, and Ctrl+Y.
- Reintroduced password mode with one bullet per source grapheme, masked measurement/drawing/hit-testing, undo restoration, numeric-mode exclusion, and an explicit policy that denies copy/cut but allows paste.
- Added focus-sensitive cursor blinking with activity reset and a deterministic clock/scheduler test seam. Production callbacks use weak lifetime tokens.
- Added internal `TextFieldInputClient` for UTF-16 range conversion, grapheme snapping, marked-text replacement, silent cancellation, single-entry commit, substring/range queries, and candidate-window geometry.
- Added macOS `NSTextInputClient` forwarding in `GrainRootView`, including dead-key/IME input, editing selectors, focus-loss commit, Escape cancellation, interaction-cancellation rollback, and preservation of existing Command/Option shortcuts.
- Added `text_field_demo` for interactive native verification.

### Automated verification

- Focused TextField/IME/UTF-16 run: **509 assertions in 45 test cases passed**.
- Full suite: **1199/1202 test cases passed** and **70755/70759 assertions passed**. Exit code `42` remains solely from the three established unrelated baseline failures/four assertions.
- `git diff --check` passes. Automated clipboard tests continue to use deterministic doubles; no real clipboard was read or written.

### Demo verification

- Rebuilt release `Grain`, `GUIDemo1`, `focus_demo`, `text_field_demo`, `popup_demo`, `view_layout_demo`, `ViewportDemo`, and `TextEditorDemo`.
- All seven demos remained running for three seconds without console output and were stopped with code `143`.
- The user subsequently confirmed the interactive `text_field_demo` checklist in `docs/UIManualVerification.md`, including grapheme navigation, undo grouping, native dead-key/IME commit and cancellation, candidate-window placement, real cursor blinking, password behavior, and numeric editing. The demo process started for that sign-off was stopped. Launch smoke tests alone were not treated as native verification, and no real clipboard access was performed.

## Phase 6 — Complete

### Implemented

- Added read-only/editing enforcement and collapsed-cursor typing attributes while preserving selection formatting and paragraph alignment.
- Reused `TextDocument` and `Paragraph` as the rich fragment representation. Range extraction preserves character formatting, paragraph styles and overrides, line endings, and inline objects. Rich insertion remaps styles, shares inline-image ownership, and records one undo transaction.
- Fixed paragraph insertion to remap formatting and inline-object anchors through original UTF-8 byte offsets and actual joined grapheme boundaries. Insertions that merge clusters no longer corrupt rich metadata.
- Added injectable rich clipboard coordination with plain-text fallback and mismatch/failure atomicity. Production rich data is process-local and is used only while the system clipboard's plain text matches; automated tests use deterministic doubles.
- Added focus-sensitive cursor blinking, Unicode word movement/deletion, document boundaries, Command/Control shortcuts, caret scrolling, and deterministic drag auto-scroll coverage.
- Added explicit `WidthMode::Fixed` and `WidthMode::FollowViewport` policies. Fixed remains the default to preserve existing document formats. Opt-in reflow accounts for margins and scrollbar thickness, does not reflow on zoom, and preserves tab stops by enforcing a minimum width with horizontal scrolling when necessary.

### Automated verification

- Focused Phase 6 run: **897 assertions in 102 test cases passed**.
- Full suite: **1222/1225 test cases passed** and **71010/71014 assertions passed**. Exit code `42` remains solely from the three established unrelated baseline failures/four assertions.
- Phase 6 files were formatted with `clang-format`; `git diff --check` passes.
- Release `Grain` and all seven demos built successfully. All seven passed final three-second launch smoke tests without console output and were stopped with code `143`.
- The user subsequently confirmed the interactive non-clipboard `TextEditorDemo` checklist: caret blinking and focus loss, typing attributes, selection formatting and alignment, navigation, zoom hit-testing, fixed-width behavior, caret scrolling, and drag auto-scroll. The sign-off demo was stopped with no console output. No real clipboard was read or written; real clipboard verification remains explicitly untested and deferred to a separately authorized native check.

## Phase 7 — Complete

### Implemented

- Added shared `FontStyle`, `ControlStateStyle`, and `ComponentVisualStyle` values with default factories for Label, Button, menu items/separators, TextField, and Slider. `LayoutViewStyle` now owns its background color and existing `FocusStyle` remains compatible with the shared theme path.
- Replaced raw static font allocations with lazy `shared_ptr<const Font>` ownership and a weak `FontCache`. Equivalent sanitized font descriptions share allocations; invalid sizes/families use documented fallbacks.
- Migrated Button, Label, Slider, TextField, View, and menu rendering to shared state colors, backgrounds, borders, accents, and fonts without intentionally redesigning their defaults.
- Style setters now compare old and new values. Color, background, border, and focus changes are redraw-only; font, padding, sizing, wrapping, truncation, maximum-line, and Slider geometry changes invalidate layout.
- Added portable Label alignment, word/grapheme wrapping, head/middle/tail truncation, maximum-line policies, visible-line inspection, and UTF-8 validation. Oversized graphemes remain intact and are clipped by the View.
- Added consistent committed-change notifications for titles, label text, editability, numeric mode, and Slider orientation, with no-op suppression.

### Verification

- Focused Phase 7 run: **148 assertions in 21 unique test cases passed**.
- Full suite: **1238/1241 test cases passed** and **71141/71145 assertions passed**. Exit code `42` remains solely from the three established unrelated baseline failures/four assertions.
- Phase 7 files were formatted with `clang-format`; `git diff --check` passes.
- Release `Grain` and all seven demos built successfully. All seven passed final three-second launch smoke tests without console output and were stopped with code `143`.
- No performance improvement is claimed in this phase. Layout, paragraph, scrolling, and rendering optimization remain Phase 8 work. Interactive themed wrapping/truncation checks belong in the Phase 9 component demos; launch smoke tests alone did not verify those visuals.

## Phase 8 — Complete

### Implemented

- Added bounded, mutex-protected Font measurement caches with explicit-byte keys, eviction coverage, and serialization with `Font::set()`.
- Added dirty-subtree sizing while preserving forced direct `LayoutEngine::layout()` and full allocation/grow/positioning passes. Reentrant invalidation and exception retry are covered.
- Added Accurate and Lazy paragraph content-size policies, a defined content-size callback, explicit Accurate failure handling, formatting/inline-object indexes, and identity-based incremental layout reuse across structural edits.
- Added the childless Viewport positioning fast path and shared rectangle/point transforms for drawing, redraw invalidation, hit-testing, and mouse dispatch.
- Added idle animation shutdown, atomic Cocoa running state, and shared lifetime state for queued main-queue ticks.

### Verification

- Final full suite: **1261/1264 test cases passed** and **71308/71312 assertions passed**. Exit code `42` remains solely from the three established unrelated baseline failures/four assertions.
- Final isolated medians against the fresh Phase 8 baseline: large document **323.963 → 18.956 ms**, formatting **63.902 → 4.073 ms**, inline objects **64.458 → 2.418 ms**, and scrolling **5.407 → 2.920 ms**. Original checksums are unchanged.
- Dedicated isolated comparisons measured structural edit round-trips **167.020 → 1.903 ms** and dirty nested layout **4.593 → 2.857 ms**, also with unchanged checksums. Formatting/inline redraw indexing showed no reliable win and no improvement is claimed there.
- Independent review findings were addressed with focused regressions, including reentrant invalidation, callback definition, Accurate failure, animation lifetime, Font null-input locking, and zoomed Button input.
- Release `Grain` and all seven demos built successfully. Every demo passed a three-second launch smoke test with an empty log and was stopped with status `143`.
- Full measurements, logs, and interpretation are recorded in `docs/UIPhase8Results.md`. Launch smoke tests do not certify native behavior; queued display-link destruction was not ASan/interactively verified, and real clipboard access remains untested and unauthorized.
- Phase files were formatted with `clang-format`; `git diff --check` passes.

## Phase 9 — Complete (interactive accessibility deferred)

### Implemented

- Added portable accessibility roles, labels, hints, values, actions, focus/selection/editable state, numeric and scroll metadata, hidden-subtree pruning, `Ignored` promotion, owner-aware active descendants, and root-coalesced hierarchy notifications.
- Added direct component/accessibility coverage, zero-size draw guards, and `component_state_demo` with normal, disabled, selected, empty, read-only, and error examples where applicable.
- Added stable native wrapper identity, explicit Cocoa ownership, main-thread teardown, critical adapter invalidation independent of public callbacks, all-or-nothing wrapper connection initialization, deterministic notification flushing, and active-emission draining.
- Unified fail-closed exposure across the complete C++ ancestor chain, including promoted `Ignored` ancestors. Metadata/role failures, hidden ancestry, invalid geometry, public frames, activation points, lookup, hit-testing, and actions now follow one policy.
- Explicit owner teardown preserves public callback exception propagation after critical invalidation/detach. Destructor entry contains only public callback exceptions; critical teardown failures remain fatal. Subprocess tests cover destructor-first Button, View, and App-owned Window destruction.
- Added warning-configuration and sanitizer propagation fixes needed for reliable test builds.

### Verification

- Final accessibility suite: **629 assertions in 52 test cases passed**. Final native suite: **361 assertions in 34 test cases passed**.
- Final full suite: **1329/1332 test cases passed** and **71987/71991 assertions passed**. Exit code `42` remains solely from the three established unrelated baseline failures/four assertions.
- ASan/UBSan accessibility and full-suite runs produced no sanitizer report and the same baseline-only result. Dedicated TSan passed all **361 assertions in 34 native cases** without a report.
- The final warning-enabled build had no touched-file diagnostics and only the seven established Vec2/Vec3/Size warnings. Release `Grain` and all eight demos built successfully.
- All eight final three-second demo smoke tests remained running, produced empty logs, and were stopped with status `143`. Launch smoke tests are not interactive native sign-off.
- Independent portable and native reviews completed with no remaining blocker/high correctness issue. The final native review explicitly confirmed the original lifetime/exposure findings and the destructor-first finding closed.
- Phase files were formatted with `clang-format`; `git diff --check` passes. `demo/GUIDemo1/LayoutWindow.cpp` and its deferred context-menu handler were not modified.

### Approved limitation

- The user explicitly approved deferring interactive VoiceOver/native-accessibility-client verification and starting Phase 10. This is an approved exception to the original Phase 9 checklist, **not completed interactive verification**. No accessibility settings or real clipboard were accessed.
- Off-main abort paths still lack subprocess/death coverage. ASan leak detection is unsupported on this runtime and was disabled; no leak-freedom claim is made. No Phase 9 performance improvement is claimed.

## Phase 10 — First widget group complete

### Implemented

- Added `ImageView`, `CheckBox`, `RadioButton`, and determinate horizontal `ProgressIndicator`, with shared padding/range math, shared visual styles, public documentation, automated tests, native accessibility roles/values, and `component_state_demo` examples.
- Reused Button activation in `ToggleComponent`; radio groups commit group state before notifications, preserve virtual `onClick()` policies (including replacement overrides), defer nested requests, collect callback errors, and revalidate sibling/activation-target lifetimes.
- Indicator geometry notifications flush after root layout or explicit standalone component layout. Native coalesced notifications use independent property flags and generation-scoped delivery across handler transitions and invalidation.
- Slider and ProgressIndicator now use double-only overflow-safe range operations; no wider `long double` range is assumed. Extreme step quotients and keyboard products have deterministic bounded fallbacks.

### Verification

- Final focused run: **869 assertions in 87 test cases passed**. Final full suite: **1366/1369 test cases** and **72376/72380 assertions passed**. Exit code `42` remains solely from the three established unrelated baseline cases/four assertions.
- ASan/UBSan produced no sanitizer report in the focused run or the same baseline-only full suite. Dedicated TSan passed **411 assertions in 35 native cases**. Leak detection remained disabled; no leak-freedom claim is made.
- Independent reviews iterated through five turns. The final review found no blocker/high/medium issue; its three low coverage gaps were then closed with hook-exception, notification-exception, and activation-target-expiry regressions. The resulting radio suite passed **124 assertions in 15 cases**, normally and under ASan/UBSan.
- The warning-enabled build has no new diagnostics beyond the seven established Vec2/Vec3/Size warnings. Release `Grain` and all eight demos built successfully. All eight three-second launch smoke tests remained running with empty logs and were stopped with status `143`; `TextEditorDemo` received `docs/UIWidgetCatalog.md` as its required input. These launch checks are not interactive native accessibility sign-off.
- Phase files were formatted with `clang-format`; `git diff --check` passes. `demo/GUIDemo1/LayoutWindow.cpp` and its deferred context-menu handler were not modified.

### Remaining Phase 10 work

- Composite radio arrow-key/roving navigation and indeterminate/vertical progress remain explicitly deferred.
- `SearchField` is now complete as recorded below. Next widget group: `ComboBox`/`PopUpButton`, followed by color controls, containers, and collections as ordered in `docs/UICompletenessPlan.md`.

## Phase 10 — SearchField complete

### Implemented

- Added `SearchField` with shared TextField grapheme editing, selection, clipboard seams, IME, undo/redo, one focus stop, fixed search/clear accessory geometry, distinct submit/clear/cancel actions, native search-field accessibility, tests, documentation, and interactive `component_state_demo` examples.
- Clear uses an explicit committed-erasure result and preserves undo history and first-error ordering across composition commit, reentrant editing, normalization, and notification failures. Clear and cancel remain distinct.
- Unified TextField value/text/accessibility notification delivery so every applicable emitter is attempted before the first exception is rethrown. Numeric-mode entry clears mode-incompatible history before normalization and finishes transition cleanup after callback errors.
- Serialized reentrant numeric/password mode requests through a per-field FIFO queue, preserving sequential setter semantics and ordered one-time `numberModeChanged` delivery. The outermost setter drains all requests before returning or rethrowing the first error.
- Shared TextField alignment/scroll resolution between drawing and IME candidate geometry. Candidate queries now follow same-bounds padding changes, layout-engine rounding, mode transitions, and zero-area fallback without stale content or offset state.

### Verification

- Independent review iterated through four turns. The final review accepted SearchField with no blocker/high/medium finding; its two remaining low coverage gaps were then closed with outer/nested no-op and multiple-failing-queued-transition regressions.
- Final focused suite: **1278 assertions in 107 test cases passed** with seeds `1` and `42`. Final full suite: **1392/1395 test cases** and **72713/72717 assertions passed**. Exit code `42` remains solely from the three established unrelated baseline cases/four assertions.
- ASan/UBSan focused and full runs produced no sanitizer report and matched those results. Dedicated TSan passed **431 assertions in 36 native cases**. Leak detection remained disabled; no leak-freedom claim is made.
- The final warning-enabled clean build succeeded and emitted no diagnostics directly in the touched SearchField/TextField sources or tests. A full clean also exposes unrelated legacy/external/test warnings elsewhere in the tree; the earlier seven Vec2/Vec3/Size locations are an incremental inventory, not a claim about the entire clean build.
- Release `Grain` and all eight demos built successfully. All eight three-second launch smoke tests remained running with empty logs and were stopped with status `143` (PIDs `75895`–`75902`); `TextEditorDemo` received `docs/UIWidgetCatalog.md` as its required input. These launch checks are not interactive native accessibility sign-off.
- Phase files were formatted with `clang-format`; `git diff --check` passes. `demo/GUIDemo1/LayoutWindow.cpp` and its deferred context-menu handler were not modified.

### Remaining Phase 10 work

- Next widget group: `ComboBox`/`PopUpButton`, including host-window/root-bounds association, exactly-once popup close reasons, dynamic `MenuPopup` items/selection, and popup prerequisite tests.
- Then color controls, containers, and collections as ordered in `docs/UICompletenessPlan.md`. Composite radio arrow-key navigation and indeterminate/vertical progress remain explicit deferrals.

## Phase 10 — Popup controls implemented (final review pending)

### Implemented

- Added stable-ID `SelectionModel`, opt-in model-backed `MenuPopup` behavior, dynamic fitting/scrolling, root-mapped popup anchors, and generation-scoped exactly-once close reasons while preserving the legacy menu path.
- Added `PopUpButton` and `ComboBox` with lazy fake-backend-testable menus, shared arrow geometry/drawing, keyboard and focus policies, native roles, and explicit Show Menu/Dismiss custom accessibility actions.
- Added the protected TextField committed-edit hook and explicit clear/recorded-replacement history policies. ComboBox typing, paste, setText, IME, item activation, and undo/redo share exact case-sensitive enabled-label synchronization; reentrant model/text requests preserve FIFO order and atomic observer state.
- Read-only TextField focus no longer selects all or displays a cursor. `component_state_demo` includes both new controls and destroys its root before releasing borrowed demo models.

### Current verification

- `PopUpButton`: **165 assertions in 5 test cases passed**.
- `ComboBox`, including three reentrancy sections: **267 assertions in 9 test cases passed**.
- Shared `[TextField]` suite after the commit-hook/read-only changes: **705 assertions in 60 test cases passed**.
- Combined popup/text focused suite: **1531 assertions in 116 test cases passed**.
- Independent review, full-suite, sanitizer, warning-enabled, release/demo, and final smoke verification are still pending. No interactive VoiceOver, native-client, real-clipboard, or leak-freedom claim is made.

### Remaining Phase 10 work

- Complete the independent popup-control review and final verification, then proceed to color controls, containers, and collections as ordered in `docs/UICompletenessPlan.md`.

## Phase 10 — Popup controls bounded closing checkpoint

**Status: preserved uncommitted, not independently accepted, and not marked complete.** This section supersedes the older pending counts above.

- At the user's direction, the open-ended review loop was stopped. The turn-14 independent review was interrupted before a final report; no acceptance is inferred from it. No further review cycle was started.
- The current formatted tree passes the focused popup/text suite with **4784 assertions in 199 test cases** on seeds `1` and `42`. The strict focus-resignation case passes **70 assertions in 1 test case**.
- ASan/UBSan passes the same **4784 assertions in 199 cases** with `detect_leaks=0`. This is not a leak-freedom claim.
- `git diff --check` passes, and the protected `demo/GUIDemo1/LayoutWindow.cpp` diff is empty.
- Regressions cover expired continuation destruction, complete numeric/IME rollback, representation-failure rollback, history-before-hook ordering, undo/redo index restoration, no-op normalization history invalidation, hook ordering under reentrancy, and popup rollback focus/retry behavior.
- Full-suite, TSan, warning-enabled, release/demo, and interactive native verification were **not** rerun for this bounded checkpoint. Earlier results do not verify the current tree.

### Explicitly remaining limitations

- Exceptional allocation failure after partial public FIFO delivery, and atomicity across multiple independently delivered records in one compound operation, are not exhaustively proven. Further allocator/reentrancy hardening is deferred by the user's bounded-closing decision.
- Independent acceptance and the final verification matrix remain outstanding. No commit or push was made.
