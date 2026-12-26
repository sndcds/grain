# Grain UI Engineering Conventions

## 1. Purpose and status

These conventions are normative for the UI completeness plan. They define the contracts that new and refactored UI code must follow. Where the current implementation differs, the corresponding plan phase must bring it into compliance rather than preserving an accidental behavior.

Code formatting and naming follow `docs/CodeStyle.md`.

## 2. Coordinate systems

All UI coordinates use logical pixels and a downward-positive Y axis.

| Space | Origin and use | Contract |
|---|---|---|
| Root/window | The root View's top-left corner | Root event dispatch, component bounds, component hit-testing, and component drawing use this space unless a API explicitly says otherwise. |
| View-local | A View's own top-left corner | `View::onMouseEvent()`, `View::drawContent()`, `View::mousePos()`, and viewport pointer input use this space. Subtract the View's root-space origin when converting from root coordinates. |
| Component | The root/window space used by the current component dispatcher | `Component::contains()` and component mouse events receive root-space positions. Component `draw()` implementations receive root-space bounds. This convention must be documented at the API rather than left implicit. |
| Content-logical | The top-left of a Viewport's unscrolled, unzoomed content | Content layout and document geometry use this space. Scroll and zoom are display transforms, not changes to the document's logical coordinates. |

### Viewport transforms

For a viewport root-space origin `O`, zoom `z`, scroll position `S`, content-logical point `C`, and root-space point `P`:

```text
P = O + z * (C - S)
C = S + (P - O) / z
```

These formulas describe the viewport-local transform. Public convenience conversions and `View::mousePos()` must additionally preserve every ancestor transform by using the same forward/inverse mapping chain as event dispatch.

`Viewport::zoomAt()` accepts a **View-local** pointer position `L`. Its root-space equivalent is `P = O + L`. Zooming must preserve the content-logical point under that pointer whenever the new scroll limits allow it.

The current split between View-local `drawContent()` and root-space child/component drawing is explicit technical debt. New APIs must name their coordinate space, and refactors must not silently change it.

## 3. Text index units and ranges

- UTF-8 `std::string` and `std::string_view` offsets are **byte offsets**. They are appropriate only at storage and platform boundaries.
- General-purpose `String` indexing remains **Unicode code-point indexing**. `TextField` cursor, selection, `textLength()`, editing, clipboard ranges, and hit-testing use **extended grapheme-cluster indices**.
- `TextDocument`, `TextEditorController`, paragraph layout, `TextLayout::offsetForIndex()`, and `drawTextLayoutRange()` use **grapheme-cluster indices**.
- UTF-8 byte offsets are used only at storage/editing boundaries through `GraphemeSegmenter`. Native UTF-16 ranges use `Utf16Map`; input-client replacement ranges snap outward to whole grapheme clusters.
- Selection ranges are half-open: the start is included and the end is excluded.
- Empty selections have equal anchor and focus positions.
- Reversed selections must be normalized only at the operation boundary; the original anchor/focus direction is preserved when selection direction matters.
- Wrapped-line cursor positions additionally require a documented upstream/downstream affinity.
- Conversion between byte, code-point, and grapheme indices must use explicit helpers. Arithmetic must never add or subtract indices expressed in different units.

## 4. Ownership and lifetimes

See [UICreationManifest.md](UICreationManifest.md) for the API-level creation/deletion and styling manifest.

- A `View` owns its children. Parent pointers are non-owning.
- Removing or destroying a child must first cancel its focus, hover, mouse capture, drag state, and relevant callbacks.
- Event dispatch revalidates the target and each ancestor against the current hierarchy after every user callback, before further bubbling or mouse-capture storage. Removed targets are not captured or dereferenced.
- Implementation-owned children may be protected by the protected `canRemoveChild()` policy. Viewport uses it to preserve its clip/content hierarchy through direct removal and `removeAllChildren()` while ordinary caller-owned children remain removable.
- A `Component`'s parent View must outlive the component.
- A `Popup` owns its content View. Its parent Window is non-owning and must outlive the popup. Destroy the popup before its parent Window.
- Menu item icon pointers are non-owning unless an API explicitly transfers or shares ownership. The image must outlive every use of the icon.
- `SelectionModel` references held by popup controls and model-backed menus are non-owning. The model must outlive every control and lazy popup that references it; demo owners tear down their hierarchies before releasing their models.
- Document font caches own their fonts. Returned raw font pointers are non-owning and remain valid only while the owning document/cache and relevant layout remain alive.
- UI components share fonts through `shared_ptr<const Font>`. `FontCache` holds weak references only, sanitizes font descriptions, and is a main-thread facility like the rest of the UI.
- Inline-object images use shared ownership so document copies can share pixel data. Logical object dimensions remain document data.
- Rich editor clipboard content owns its document fragment and shares inline-image ownership with source and destination documents. Production rich data is process-local and is valid only while the system clipboard's plain text matches; otherwise plain-text fallback is required.
- Signal connections that capture a raw `this` pointer must be disconnected before the captured object is destroyed. Prefer scoped connections and declare them so destruction order performs that disconnection automatically.
- Layout and text caches must not retain pointers to documents, fonts, images, or Views after their owner has been reset or destroyed.
- UI element construction, destruction, and native attach/detach are main-thread only; violations abort rather than releasing AppKit state off-main. Owners call `prepareForDestruction()` before child removal, `unique_ptr` reset, or root replacement. `View` and `Window` destruction also prepare live hierarchies, and the base destructor provides an idempotent fallback for standalone main-thread destruction. Explicit owner preparation propagates public destruction-callback exceptions after applicable critical invalidation/detach. Destructor entry contains only those public callback exceptions; critical invalidation, emitter shutdown, and detach failures remain fatal.
- Native accessibility wrappers hold non-owning C++ element pointers plus a stable per-element lifetime identity. Owner pre-delete and root detach synchronously invalidate the affected wrapper subtree while the derived object is still alive, before C++ storage can be reused. Critical adapter invalidation uses a private emitter before public destruction callbacks, so a throwing public slot cannot skip it. Wrapper initialization is all-or-nothing and rejects every connection refused during emitter shutdown. View teardown attempts native detach even when a public callback throws. Root and parent Objective-C references are non-owning; their owner must invalidate the subtree before releasing it.
- Wrapper caches reconcile survivors by pointer and lifetime identity, return immutable child snapshots, and invalidate removed wrappers. Failed rebuilds clear the affected cache rather than exposing stale children. Custom wrappers implement `accessibilityNotifiesWhenDestroyed` and post the AppKit destroyed notification only after their C++ pointers have been cleared.
- Native exposure requires visible ancestry, valid non-hidden metadata, nonthrowing roles across the complete C++ ancestor chain, and a finite nonempty frame. This includes `Ignored` ancestors skipped by native child promotion. Public frames and activation points apply the same policy as child snapshots, metadata, parent/lookup paths, hit-testing, and actions; raw geometry is private to the validated clipping path. Clipped wrappers may remain cached for survivor reuse but are not exposed until geometry recovers. Visible disabled controls remain exposed but reject actions. An `Ignored` root promotes its accessible children; hidden, failed, or geometrically invalid roots suppress the subtree.
- Queued native work shares lifetime state rather than raw C++ pointers. Background change notifications may marshal to the main thread, but background destruction and detachment are unsupported. Off-main wrapper queries fail closed. Flush and lifetime generations prevent older queued work from acting after owner pre-delete or invalidation.
- Producers must be stopped and joined before `prepareForDestruction()` or destruction frees emitter memory. `ThreadSafeEmitter::shutdown()` rejects new emissions/connections and drains already active calls during pre-delete; it cannot make a call on already-freed emitter memory valid. Owners must not call `prepareForDestruction()` from that emitter's own callback; self-shutdown aborts, so defer such destruction to the event loop.

## 5. Validation and error handling

### Programmer-contract violations

Invalid ranges, invalid arguments, and violated precondition contracts should throw `std::out_of_range` or `std::invalid_argument`, consistent with the existing text model. Validate before mutation so a failed call does not leave partial changes. Main-thread construction/destruction/detach violations are the explicit exception: they abort because throwing during teardown could leave C++ and native ownership unclear.

### Runtime and user input

- Reject NaN, infinity, negative values where prohibited, malformed UTF-8, and invalid clipboard data without changing the previous valid state.
- Return `false`, an empty `std::optional`, or another documented status when the API can report rejection.
- Clipboard failure must not cut, delete, or otherwise modify the document.
- Unsupported platform operations must report unavailability through the API's documented status instead of silently claiming success.
- Missing or invalid fonts must use a documented fallback and trigger the required layout/redraw invalidation rather than crashing.

### Notifications

- Do not destroy the emitting element or its owner from that element's own emitter callback. Defer such teardown to the event loop; destroying an emitter during its own emission is unsafe even when a weak token is checked before the call. Removing a different sibling is supported only when the notification path revalidates that sibling's lifetime, as the radio-group operation does.
- Emit change notifications only after a change has committed.
- Emit exactly once per committed logical change.
- Do not emit for rejected input or a no-op.
- If changing a range or step clamps the current value, update the range first and then emit the value notification once with the final value.
- Text and numeric notifications are independent: emit each only when its own value changed.
- Derived TextField controls synchronize auxiliary state in `onTextCommitted()` after text, cursor, selection, and history are committed but before public value/text/accessibility notifications. Model-driven replacements declare their history policy explicitly; notification errors do not roll back an already committed edit and the first error is rethrown after applicable emitters finish.
- Standalone TextField delivery serializes value/text and per-record accessibility emitters: reentrant state edits may commit immediately, but their public notifications wait until the active emitter returns. Distinct edit records retain distinct accessibility deliveries. ComboBox explicitly opts into accessibility coalescing across SelectionModel reconciliation phases so observers see the latest consistent control/model state.
- SelectionModel attached-control synchronization runs in scoped pre-public phases before every public observer group. Internal delivery attempts every attached control before rethrowing the first error. Idle continuations, including model-backed menu activation, run only after FIFO operations and their public notifications drain; scope tokens invalidate pending slots during teardown.
- TextField Return, Escape, and focus-loss resignation batch edit notifications until final cursor/selection cleanup is complete. Valid same-text Clear-policy replacement clears history without a text notification; invalid input and same-text recorded replacements preserve history.
- `titleChanged`, `textChanged`, `editableChanged`, `numberModeChanged`, `orientationChanged`, and `valueChanged` emit once after their corresponding committed change. Rejected input and no-op setters emit nothing.
- TextField input-mode requests made from normalization or notification callbacks are deferred into a per-field FIFO queue. Each request resolves against the latest queued state, the current transition emits before the next begins, and the outermost setter drains the queue before returning or rethrowing the first error.
- Accessibility metadata notifications emit only after the corresponding state is consistent. Hierarchy insertions and removals coalesce on the root after the next layout flush so observers never see partially registered children and `addChild()` never emits before returning. Deferred geometry changes on a standalone component flush after its explicit sizing or positioning call because no root View exists. Visibility and accessibility-hidden changes propagate hierarchy invalidation immediately after the committed state change. Secure-mode flags and masked representations change before any mode or accessibility notification.
- Native notification handlers, targets, and wrappers remain retained for the complete callback. Test sinks use explicit `flushNotifications()` delivery rather than synchronous handler calls. Every handler-mode transition invalidates older scheduled flushes and stops the active generation between deliveries; undelivered coalesced notifications remain pending for a later flush in their original priority order. Pending targets remain retained until a flush or invalidation; manual-handler owners must drain or invalidate them. Invalidation clears pending work and the notification handler to break retain cycles.

## 6. Focus, keyboard, and interaction

- A component that can receive focus must have meaningful keyboard behavior or explicitly opt out.
- Tab and Shift+Tab traverse the root-wide `focusOrder` chain; disabled, hidden, and non-focusable elements are skipped.
- Mouse capture continues until release or explicit cancellation.
- Disabling, hiding, removing, or losing window focus must cancel active drags and pressed states.
- Popup focus must move into the popup when keyboard focus is accepted and return to the previously focused element when the popup closes.

## 7. Layout and rendering

- Sizing is computed bottom-up; allocation and positioning follow the documented layout passes.
- Every public sizing mode and alignment value must have defined behavior.
- Style changes distinguish redraw-only invalidation from layout invalidation. Colors, backgrounds, borders, and focus decoration are redraw-only; fonts, padding, sizing, Label wrapping/truncation/maximum lines, and Slider geometry require layout.
- Label wrapping and truncation operate on extended grapheme clusters. `maximum_lines == 0` means unlimited. Without a truncation policy, excess maximum lines are dropped; an oversized single grapheme is preserved and clipped rather than split.
- Dirty rectangles must be expressed in the coordinate space expected by the receiving function.
- Graphics state must be restored after custom drawing so it cannot leak to siblings.
- Invisible elements do not draw or participate in hit-testing. Their effect on layout space must be explicit and tested.
- `TextEditor` defaults to fixed document width. Opt-in viewport following accounts for margins and reserved scrollbar thickness, does not reflow on zoom, and never invalidates tab stops; insufficient viewport width produces horizontal scrolling.

## 8. Verification

Every behavioral change requires:

1. A regression or feature test at the lowest useful level.
2. A UI integration test when event routing, focus, layout, or rendering is involved.
3. Formatting of touched files and `git diff --check`.
4. The relevant existing test suite and a build of affected targets.
5. A manual native check when windowing, IME, accessibility, or the real clipboard is involved.
6. A warning-enabled native build when platform code changes: configure with `GRAIN_SUPPRESS_WARNINGS=OFF`. The legacy default `ON` is not evidence of a zero-warning build; `GRAIN_WARNINGS_AS_ERRORS=ON` automatically disables suppression.

Real clipboard, accessibility, and other system-state checks require explicit user permission. Automated tests use deterministic doubles.
