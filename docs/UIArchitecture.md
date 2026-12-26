# UI architecture and reliability baseline

## 1. Scope and status

- Baseline: `527379d` on `rebuild/text-editor-core`.
- Purpose: guide a contract-first reliability refactor using the components that exist today.
- This is an evidence map, not a new framework design or an exhaustive correctness review.
- Confirmed test failures are separated from inspection-only risks. Risks require a failing characterization test before behavioral changes.
- No feature work, commit, or push is part of this baseline.
- Section 9 records the first verified reliability increment. Section 2 is the historical baseline before that increment.

## 2. Historical verification baseline

- Focused popup/text suite, seeds `1` and `42`: **4784 assertions in 199 cases passed**.
- Full suite, seed `1`: **1510 cases; 1506 passed**. **76664 assertions; 76659 passed**.
- Established unrelated failures remain:
  - `Vec2 CSV parsing` (two assertions).
  - `LadderFilterNode defines its audio connectors`.
  - `Font invalid name`.
- Confirmed new relevant failure at the historical baseline (fixed in section 9):
  - `SearchField clear uses committed erasure when callbacks reenter` at `tests/UI/SearchFieldTests.cpp:535`.
  - Two committed text edits produce two `textChanged` calls but only one `accessibilityChanged` call; expected two.
  - The failure reproduces in isolation with seeds `1` and `42`.

## 3. Ownership and dependency map

See [UICreationManifest.md](UICreationManifest.md) for the creation/deletion manifest, Component/widget class model, and styling guide.

```text
App
└─ owns Window objects
   └─ Window owns its root View and native Window
      └─ View owns child UIElements; parent/interaction pointers are borrowed
         └─ Viewport owns internal clip/content Views
            └─ TextEditor owns TextEditorController and a TextEditorView child
               └─ TextEditorView owns its TextDocument and ParagraphLayoutView child
                  └─ TextEditorController borrows that document and owns TextDocumentEditor
                     └─ TextDocumentEditor borrows the document and owns edit history

ComboBox / PopUpButton ──borrow──> SelectionModel
ComboBox ──owns lazy──> MenuPopup ──owns──> Popup
Popup ──owns──> content View + Platform::Popup
Popup ──borrows──> parent Window

TextField ──owns──> text/value/selection/IME/history/notification records
ComboBox / SearchField ──inherit──> TextField
TextFieldInputClient ──borrows──> TextField
TextDocumentLayout ──borrows──> TextDocument and owns revision-keyed layout caches
```

Primary references: `src/Platform/App.cpp`, `src/Platform/Window.cpp`, `src/UI/View.cpp`, `src/UI/Viewport.cpp`, `include/grain/UI/TextEditor.hpp`, `include/grain/UI/TextEditorView.hpp`, `include/grain/UI/TextEditorController.hpp`, `include/grain/UI/ComboBox.hpp`, and `include/grain/UI/Popup.hpp`.

## 4. Runtime contracts to preserve

`UIElement` owns local visibility, focus, and focusability state; `hidden()` and `setHidden()` are inverse-visibility conveniences. Component and View retain their specific cancellation and redraw policies through state-change hooks, while the root View coordinates the focused element, hover target, and mouse capture.

1. Views own children; parent, host-window, focus, hover, and capture pointers are non-owning.
2. Root View teardown precedes native Window destruction. UI construction/destruction and native attach/detach are main-thread-only.
3. Only the root stores the focused element. Focus order is stable by `focusOrder()` and then depth-first tree order, with forward/reverse wrapping.
4. Mouse hit-testing uses reverse sibling order. Capture must always refer to a live target.
5. Layout invalidation propagates to the root; sizing is bottom-up and allocation/positioning follows in documented passes.
6. Coordinate conversion must use the complete ancestor transform chain. Scroll and zoom are display transforms, not document-coordinate changes.
7. Removing or destroying an element first cancels focus, hover, capture, drag, and relevant callbacks.
8. Synchronous emitters and native deferred work must not retain raw pointers after owner teardown. Deferred work uses lifetime identity/generations and becomes a no-op after invalidation.

## 5. Control orchestration map

### 5.1 `ComboBox.setText()`

```text
TextField::setText (inherited, non-virtual)
→ replaceTextWithPolicy(Clear)
→ sanitize/defer/capture/reserve
→ assign text and representations; clear marked text/selection
→ commit reservation and attach history policy
→ notifyEditChanged
→ per-record history action → onTextCommitted → value/text/accessibility delivery
→ ComboBox::onTextCommitted
→ exact enabled-label match → selectReconciliation
   or no/ambiguous match → clearReconciliation
```

References: `src/UI/TextField.cpp:825-880`, `src/UI/TextField.cpp:2281-2492`, and `src/UI/ComboBox.cpp:211-280`.

### 5.2 `SelectionModel.select()`

```text
validate/enqueue sequenced operation
→ applySelect against latest snapshot
→ attached-control pre-public synchronization
→ public selectionChanged
→ leading reconciliations and notification barrier
→ control-batch flush → remaining FIFO → idle continuations
→ rethrow first collected error
```

References: `src/UI/SelectionModel.cpp:285-393` and `src/UI/SelectionModel.cpp:395-534`.

### 5.3 Popup show/dismiss

```text
show: validate/defer → commit marked text → fit constraints
    → lazy MenuPopup → PopupInteraction focus setup → backend.show
    → publish visible generation and close arming

dismiss: validate generation/reason → backend hide + focus/interaction cleanup
       → still visible: remain armed, no closed
       → hidden: disarm → closed
```

References: `src/UI/ComboBox.cpp:115-189`, `src/UI/Popup.cpp:125-245`, and `src/UI/PopupInteraction.cpp`.

### 5.4 Structural constraint

Ordering currently depends jointly on SelectionModel's FIFO/barrier, TextField's record queue, and ComboBox's direction/expectation/callback flags. A local change on only one side can alter observable behavior. The first control refactor must therefore remain inside reconciliation/expectation handling; it must not add a hiding `ComboBox::setText()` or another notification framework.

## 6. Text and document foundation

### 6.1 Ownership

- `TextDocument` owns paragraphs, paragraph styles, format, revisions, and font caches. It is one continuous text flow; no page objects are created (`include/grain/Text/TextDocument.hpp`).
- `TextDocumentEditor` borrows a document and owns `TextEditHistory`. Its `EditTransaction` captures affected paragraphs before mutation (`include/grain/Text/TextDocumentEditor.hpp`).
- `TextEditorView` owns the document used by the editor. `TextEditorController` borrows that document, owns a `TextDocumentEditor`, and owns cursor/selection/typing-attribute UI state.
- `TextEditor` owns the controller and a `TextEditorView` child. Document replacement uses a scoped connection.
- `TextDocumentLayout` borrows the document and owns revision-keyed paragraph-layout and height caches (`include/grain/Text/TextDocumentLayout.hpp`).

### 6.2 Invariants

- UTF-8 byte, code-point, grapheme, and native UTF-16 indices are distinct units with explicit conversion helpers.
- Selection ranges are half-open; reversed ranges are normalized only at operation boundaries.
- Document revisions determine structure/style/format/layout invalidation.
- Formatting and inline objects belong to document data; zoom does not reflow fixed-width documents.
- Undo/redo restores document data and controller selection according to one documented transaction policy.
- Paragraph-scoped history snapshots must be benchmarked before optimization; large-paragraph copying is a performance risk, not yet a measured defect.

## 7. Characterization priorities

### P0 — Confirmed notification failure

- Reproduce and fix per-commit accessibility delivery for nested SearchField clear/insert.
- Required contract: distinct committed edits must not collapse into one accessibility notification merely because delivery reentered.
- Evaluate serializing public emitter delivery: state may change reentrantly, but the next public notification waits until the current emitter returns. Validate this against all existing strict-preemption tests before adopting it.
- Do not merely emit duplicate accessibility calls with identical live state.

### P1 — Runtime lifetime and coordinates

- **Capture after reentrant removal:** `dispatchToTarget()` can return a raw handled target after user code removed its subtree; `dispatchMouseEvent()` then stores it as `mouse_capture_target_` (`src/UI/View.cpp:789-853`, `src/UI/View.cpp:1000-1003`). Add a removal-during-mouse-down regression before changing capture ownership.
- **Coordinate bypasses:** `View::mousePos()` and `Viewport::screenToContentPosition()` / `contentToScreenPosition()` use direct bounds subtraction rather than the full ancestor mapping chain (`src/UI/View.cpp:1152-1158`, `src/UI/Viewport.cpp:921-933`). Add nested/transformed ancestor round-trip tests.
- **Viewport internal children:** `clip_view_` and `content_view_` are raw pointers to publicly removable ordinary children (`include/grain/UI/Viewport.hpp:219-221`). Characterize removal and either prevent it or invalidate the pointers safely.

### P2 — Native focus-loss coverage

- Portable routing expects `WindowFocusLost` to cancel interactions, but the reviewed Cocoa delegate installs close/resize callbacks only (`src/Platform/macOS/CocoaWindow.mm:13-53`, `src/Platform/macOS/CocoaWindow.mm:107-132`).
- Add deterministic portable coverage first; perform native window-focus verification only with explicit permission.

### P3 — ComboBox vertical slice

- After P0/P1 contracts are stable, confine the first control refactor to `synchronizeSelectionWithText()`, `handleModelSelection()`, and expectation handling.
- Characterize unique/no/duplicate/disabled/already-selected matches, immediate and model-drain deferred edits, reentrant observers, atomic getters, notification order, and history policy.

## 8. Non-goals for the first refactor

- No new notification framework or distributed atomicity guarantee across arbitrary observers.
- No hiding setter, wholesale TextField rewrite, or simultaneous widget migration.
- No formatting-only or style-only change mixed into behavioral patches.
- No performance optimization without before/after measurements.
- No commit or push unless explicitly requested.

## 9. First reliability increment — implemented and verified

### Notification identity

- Added a failing characterization for reentrant edit ordering: the old sequence was `text → text → accessibility`; the required standalone sequence is `text → accessibility → text → accessibility`.
- Standalone TextField now serializes value/text and per-record accessibility emitters. Reentrant state edits commit immediately, while their public notifications wait for the active emitter to return.
- ComboBox explicitly retains accessibility coalescing across SelectionModel reconciliation phases. This preserved its existing barrier and latest-consistent-state contracts.
- The historical SearchField accessibility failure is fixed without changing its expected count or emitting duplicate notifications with identical state.

### Event lifetime

- Added handled and unhandled reentrant-removal regressions. Before the fix, the test aborted and UBSan reported an invalid-vptr member call at `src/UI/View.cpp:799` on the following captured event.
- `View::dispatchToTarget()` now revalidates the target and every ancestor against the current hierarchy after each user callback and before bubbling or capture storage.

### Coordinate transforms

- Added a scaled-ancestor characterization. The old convenience conversion returned `120,260` where the independent transform chain required `250,540`; its inverse was also incorrect.
- `Viewport::screenToContentPosition()`, `contentToScreenPosition()`, and `View::mousePos()` now use the same forward/inverse ancestor mapping chain as event dispatch.

### Viewport ownership

- Added direct-removal and `removeAllChildren()` regressions for the internal clip/content views. The old direct-removal path failed destructively.
- A protected `canRemoveChild()` policy now preserves implementation-owned children while ordinary caller-owned children remain removable.

### Current verification

- Focused popup/text suite, seeds `1` and `42`: **5029 assertions in 218 cases passed**.
- Expanded ASan/UBSan suite: **5072 assertions in 228 cases passed**, including capture, event routing, hierarchy, and Viewport removal regressions. Leak detection was disabled; no leak-freedom claim is made.
- Full suite, seed `1`: **1514 cases; 1511 passed**. **76697 assertions; 76693 passed**. Only the three established unrelated cases/four assertions remain.
- Touched C++ files were formatted and `git diff --check` passes. `demo/GUIDemo1/LayoutWindow.cpp` is unchanged.

### Next authorized slice

1. Assess whether the remaining one-version-per-edit history retention warrants a separate design; do not broaden snapshot sharing without new measurements.
2. Keep native macOS window-focus-loss verification separate and require explicit permission for interactive native checks.
3. Resume widget feature work only after the architecture and text-foundation increments are verified.

## 10. ComboBox vertical slice — completed

- Consolidated the duplicated select/clear branches in `synchronizeSelectionWithText()` into one optional-match comparison and one expectation scope.
- Simplified `handleModelSelection()` with explicit optional-match paths and centralized model-selection validation in `replaceTextFromModelSelection()`; `handleItemsChanged()` reuses the same helper.
- Preserved the existing edge behavior: rejected selections pop their expectation, clear-operation return values remain intentionally ignored, and exceptions pop the expectation before rethrowing.
- No setter, notification framework, popup, IME, history, or model-drain contract changed.
- Verification after both simplifications: **4555 assertions in 175 cases passed** on seeds `1` and `42`; ASan/UBSan passed **3477 assertions in 84 ComboBox/SelectionModel cases**. The full suite remained at **1514 cases; 1511 passed**, with only the three established unrelated cases/four assertions failing.

## 11. Reuse evaluation — intentional control boundaries preserved

- PopUpButton and ComboBox already share popup arrow geometry/drawing and anchor/fit calculation in `PopupControlUtils.hpp`.
- Their remaining lazy-popup code is superficially similar but not safely interchangeable. PopUpButton shows immediately and uses Button title/accessibility batches; ComboBox defers whole editing actions, commits marked text before focus transfer, wraps public callbacks, and reconciles SelectionModel notifications.
- SearchField inherits TextField's standalone per-record notification delivery and adds only its local nested-action guard. It needs no separate migration.
- Decision: do not extract a common popup/notification orchestration abstraction. The existing small geometry helpers are the genuine reuse boundary; a larger abstraction would couple intentionally different commit and notification semantics.
- The text-foundation measurement and first fast-path increment are recorded in section 12.

## 12. Text foundation measurement and ASCII fast path — verified

- The rebuilt release baseline took **161.889–167.595 ms** for the existing 500-insertion/2048-character benchmark. A scaling harness showed quadratic growth; editor and direct paragraph editing differed by only **1–2%**, identifying full-paragraph UTF-8 validation, decoding, and grapheme resegmentation as the dominant CPU cost rather than history capture.
- Deep history snapshots remained a separate memory risk: 800 insertions into 2048 characters reached **49,184,768 bytes maximum RSS** in the baseline harness.
- Added a printable-ASCII fast path to `GraphemeSegmenter`: valid printable ASCII bytes map directly to one-grapheme-per-byte boundaries. Empty input, malformed UTF-8, controls, CRLF, combining sequences, emoji, and every other input retain the existing validation/UAX #29 path.
- Added an exhaustive characterization covering every printable ASCII byte and every boundary. It passed before and after the optimization.
- After the change, the existing benchmark took **5.555–5.806 ms** with identical checksums. In the scaling harness, 800 insertions into 2048 characters decreased from **277.110 ms to 9.206 ms**; all matrix checksums remained identical.
- Focused text suites passed **1005 assertions in 107 cases** on seeds `1` and `42`. ASan/UBSan passed **1163 assertions in 129 cases** with leak detection disabled. The full suite reported **1515 cases; 1512 passed** and **76795 assertions; 76791 passed**, with only the three established unrelated cases/four assertions failing.
- Remaining risk at that point: history still retained deep paragraph versions. After the fast path, the same 800-insertion case took **9.206 ms with editor history versus 3.876 ms for direct paragraph editing**, and reached **47,284,224 bytes maximum RSS**. Snapshot retention was therefore not claimed as fixed; any further representation change had to preserve undo/redo, formatting, inline objects, aliasing, and moved-from validity.

## 13. GraphemeText snapshot sharing — verified

- Replaced the separately owned UTF-8 string and segmenter with `std::shared_ptr<const State>` containing both. Copies share immutable text/boundaries; every mutation constructs and validates a complete replacement before publishing it, preserving the strong exception guarantee and aliased-input behavior.
- Defaulted noexcept moves can leave a null source; const observers have empty static fallbacks and the source remains reusable through assignment or clear. `Paragraph`, `TextDocumentEditor`, and `TextEditHistory` required no semantic changes.
- Added characterization for copy construction/assignment across assign/insert/erase/replace/clear, failed mutations, aliased replacement, references and grapheme views observed through another copy, and moved-from reuse. Existing formatting, inline-object, paragraph-identity, layout, editor, and undo/redo tests remain unchanged and pass.
- The existing 500-insertion benchmark improved from **5.555–5.806 ms to 4.072–4.220 ms**. For 800 insertions into 2048 characters, editor median decreased from **9.206 ms to 7.173 ms**, undo-all from **0.994 ms to 0.042 ms**, and maximum RSS from **47,284,224 to 29,196,288 bytes**. All benchmark checksums remained identical.
- Final focused suites passed **1221 assertions in 134 cases** on seeds `1` and `42`. Expanded ASan/UBSan passed **1433 assertions in 157 cases** with leak detection disabled. The full suite reported **1519 cases; 1516 passed** and **76843 assertions; 76839 passed**, with only the three established unrelated cases/four assertions failing.
- Limit: every edit still creates a complete replacement string/boundary vector and history retains its versions. Sharing removes duplicate snapshot storage and copying; it does not eliminate retained-version growth or justify a claim of constant-memory history.
