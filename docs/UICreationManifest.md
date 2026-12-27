# UI Creation and Ownership Manifest

## 1. Purpose and status

This manifest describes the **current C++ UI implementation**: who creates and owns windows, Views, and components/widgets; when they are destroyed; how widget classes are constructed; and how styling is applied.

It is a map of the existing APIs, not a declarative UI format. Normative lifetime, event, and notification rules remain in [UIConventions.md](UIConventions.md). Where a capability is not currently implemented, that is stated explicitly.

Primary sources:

- [App.hpp](../include/grain/Platform/App.hpp), [App.cpp](../src/Platform/App.cpp)
- [Window.hpp](../include/grain/Platform/Window.hpp), [Window.cpp](../src/Platform/Window.cpp)
- [UIElement.hpp](../include/grain/UI/UIElement.hpp), [View.hpp](../include/grain/UI/View.hpp), [View.cpp](../src/UI/View.cpp)
- [Component.hpp](../include/grain/UI/Component.hpp), [Component.cpp](../src/UI/Component.cpp)
- [LayoutStyle.hpp](../include/grain/UI/LayoutStyle.hpp), [UIStyle.hpp](../include/grain/UI/UIStyle.hpp), [UIStyles.hpp](../include/grain/UI/UIStyles.hpp)

## 2. Ownership at a glance

```text
App (singleton)
└─ owns Platform::App and a map of unique_ptr<Window>
   └─ Window
      ├─ owns Platform::Window (native/backend window)
      └─ owns root View
         └─ View owns direct children as unique_ptr<UIElement>
            ├─ child View → owns its own children
            └─ Component/widget → leaf; no child container

Popup
├─ owns its content View and Platform::Popup backend
└─ borrows its parent Window; the Window must outlive the Popup

Models, controllers, documents, images, and signal targets
└─ have their own documented owners; widgets commonly borrow them
```

The central rule is: **the creator transfers ownership to a portable owner; raw pointers and references returned for use are non-owning.**

## 3. Creation and deletion manifest

| Object | Creation API | Owner | Deletion API / time | Important borrowed values |
|---|---|---|---|---|
| `App` | `App::instance()` | Function-local static singleton | Process/static teardown; no public destroy API | `App&` is borrowed |
| `Platform::App` | `Platform::createApp()` in `App::Impl` | `App::Impl` via `unique_ptr` | `App` teardown | Backend event handler borrows portable `App` |
| Portable `Window` | `App::addWindow(tag, title, rect)` | `App::Impl::windows_`, a map of `unique_ptr<Window>` | Currently App teardown; there is no public `App::removeWindow()` | Returned `Window*` and `getWindow()` results are borrowed |
| `Platform::Window` | Backend `Platform::App::addWindow()` | Portable `Window::Impl` via `unique_ptr` | Portable `Window` destruction | Native callbacks must be detached before backend destruction |
| Default root `View` | Automatically created by `Window::create()` | `Window::Impl::root_view_` | Root replacement or `Window` destruction | `Window::rootView()` returns a borrowed reference |
| Custom root `View` | Caller creates `unique_ptr<View>` and calls `Window::setRootView()` | Ownership transfers to `Window` | Next root replacement or `Window` destruction | Save a raw observer before moving the `unique_ptr`, if needed |
| Child `View` | `parent.addChild<MyView>(args...)` | Direct parent `View` | `removeChild()`, `removeAllChildren()`, or parent destruction | Returned `MyView&` and `parent()` are borrowed |
| Component/widget | `parent.addChild<MyWidget>(args...)` | Direct parent `View` | Same as child View | Returned widget reference is borrowed; never manually `delete` it |
| Popup content | Caller supplies `unique_ptr<View>` to `Popup` | `Popup` | Popup destruction/reset | Parent `Window*` is borrowed |
| `SelectionModel` used by ComboBox/PopUpButton | Application/model owner | Model owner, not the widget | Model owner teardown, after attached controls/popups | Controls and lazy popups borrow the model |

### Window close policy and application quit

`Window::setCloseEnabled(bool)` configures the native close button and close-request policy together. It returns `false` without changing state when the backend cannot support the operation; callers must not assume that an unsupported request succeeded. `Window::closeEnabled()` reports the current backend state. The macOS backend removes or restores `NSWindowStyleMaskClosable` and vetoes native close requests while closing is disabled.

`App::quit()` emits `App::stopping`, clears the portable running flag, and requests platform shutdown. On macOS the backend stops the native event loop rather than calling `terminate:` inside the callback, allowing `App::run()` to return and automatic C++ owners to complete normal teardown before `main()` exits. A Quit button should call this API rather than destroying its own window or emitting element from inside the click callback. Normal hierarchy teardown remains after `App::run()` returns.

### Current window-close limitation

`WindowWillClose` emits `Window::closing`; it does **not** erase the portable window from `App::Impl::windows_`. By default on macOS, the native `NSWindow` can close while its portable `Window` and root hierarchy remain owned by `App`; windows configured with `setCloseEnabled(false)` reject that native close request.

Therefore, do not treat the close notification as portable C++ deletion. Explicit hierarchy teardown is available through:

```cpp
window->setRootView(nullptr);
```

Demos use this after `app.run()` when borrowed models or callbacks must remain alive during hierarchy destruction. A public `App::removeWindow()` lifecycle API is currently absent.

## 4. Window and View lifecycle

### Window creation

```text
App::addWindow()
→ validate nonempty, unique tag
→ Platform::App::addWindow() creates the backend window
→ Window::create() creates the portable Window
→ Window::create() creates a default root View
→ Window::setRootView() attaches that root to the backend
→ App stores the portable Window by tag
→ caller receives a non-owning Window*
```

`App::addWindow()` returns `nullptr` for an empty/duplicate tag or failed window creation. `Window`'s constructor is private; `App` is the portable creation path.

### Root replacement

`Window::setRootView(std::unique_ptr<View>)` transfers root ownership. Before replacement it prepares the old hierarchy for destruction, clears its host-window pointer, attaches the new root, and gives the backend the new native root view.

Only root Views and popup content Views are attached as `Platform::View` in the current flow. Ordinary child Views and components are rendered through the portable hierarchy rather than created as independent native widgets.

### Child creation

`View::addChild<T>()` is the owning creation path for **both** Views and components:

```cpp
auto& row = root.addChild<View>();
auto& button = row.addChild<Button>("Run");
auto& field = row.addChild<TextField>();
```

The template:

1. Creates `std::make_unique<T>(args...)`.
2. Sets the child's non-owning `parent_` pointer.
3. Stores the `unique_ptr` in `View::children_`.
4. Marks accessibility hierarchy and layout dirty.
5. Returns a borrowed `T&`.

There is no separate active `addComponent()` API. Also, `Component(View* view)` merely stores a parent pointer; it does **not** register or transfer the component to that View. Use `addChild()` when the View should own the component.

### Child and hierarchy deletion

- `parent.removeChild(&child)` cancels interaction, prepares accessibility/native teardown, destroys the direct child, and requests layout. The pointer/reference is invalid when the call returns.
- `parent.removeAllChildren()` does the same for ordinary direct children. Implementation-owned children can be protected by the protected `canRemoveChild()` policy; Viewport uses this for its internal clip/content hierarchy.
- Destroying a parent destroys its remaining children recursively through `unique_ptr` ownership.
- Root replacement and Window destruction prepare and destroy the complete root hierarchy before native window teardown.
- Construction, destruction, and native attach/detach are main-thread-only. Violations abort rather than risking off-main native teardown.
- Do not destroy an element or its owner from that element's own emission callback. Defer such teardown to the event loop.

Parent, host-window, focus, hover, mouse-capture, model, and document pointers are non-owning unless an API explicitly says otherwise. Scoped signal connections should be declared so disconnection happens before the captured object dies.

## 5. UIElement, View, Component, and widgets

### Class model

```text
UIElement
├─ View (container)
│  ├─ Viewport
│  │  └─ TextEditor
│  ├─ TextEditorView
│  ├─ ParagraphLayoutView
│  └─ application-defined canvas/container Views
│
└─ Component (leaf widget base)
   ├─ Button
   │  ├─ PopUpButton
   │  ├─ ToggleComponent
   │  │  ├─ CheckBox
   │  │  ├─ Toggle
   │  │  └─ RadioButton
   │  └─ UIMenuItem
   ├─ TextField
   │  ├─ SearchField
   │  └─ ComboBox
   ├─ ValueComponent
   │  ├─ AngleDial
   │  ├─ Knob
   │  └─ Slider
   ├─ Label
   ├─ ProgressIndicator
   ├─ GradientControl
   ├─ LevelCurveControl
   ├─ BezierCurveControl
   ├─ ImageView
   └─ UIMenuSeparator
```

There is **no separate `Widget` base class**. In this codebase, “widget” normally means a `Component` subclass. A composite control that needs child elements derives from `View` or `Viewport` instead; `TextEditor` is an example.

### Common responsibilities

| Layer | What it provides | What it does not do |
|---|---|---|
| `UIElement` | Lifetime identity, borrowed parent/host access, bounds/layout result, coordinate mapping, focus order and focus indication, visibility, accessibility metadata/events, drawing and layout interfaces | Does not own children or implement a particular widget behavior |
| `View` | Owns children, stack layout direction/alignment/gaps, background, event routing, focus/hover/mouse capture, child drawing, native root attachment | Is not a leaf widget and is not focusable by default |
| `Component` | Leaf interaction state, enabled/visible/focus/hover/pressed state, event handler, style and shared font access, padding-aware preferred sizing, invalidation, accessibility state | Has no child-container API and supplies no specific widget behavior by itself |
| `ValueComponent` | Shared `FixValue` value/range/offset/default/step state, fixed-point normalization, value notifications, and common value keyboard behavior | Does not provide drawing, orientation, or widget-specific geometry |
| Derived widget | Its own value/state, intrinsic measurement, drawing, keyboard/mouse behavior, change emitters, accessibility role/value/actions, and style-cache policy | Does not own its parent or the models it borrows |

### What leaf widgets commonly share

A `Component` subclass normally customizes some or all of:

1. **State:** value, text, selection, checked state, range, image, and so on.
2. **Measurement:** `layoutSizing()` sets `layout_result_.intrinsic_size`; the base preferred-sizing path adds padding and applies sizing constraints.
3. **Drawing:** `draw()` renders the current state and visual style.
4. **Input:** `handleEvent()` implements keyboard/mouse behavior and returns whether the event was handled.
5. **Interaction cleanup:** cancellation resets pressed/dragging/composition state as appropriate.
6. **Notification:** state is committed before change emitters run; rejected input and no-ops emit nothing.
7. **Accessibility:** role, label/value/hint, enabled/focused state, and supported actions.
8. **Focus:** interactive components join the Tab chain by default; noninteractive widgets such as Label explicitly opt out. A focusable widget must have meaningful keyboard behavior.
9. **Invalidation:** visual changes request redraw; measurement-affecting changes request layout.
10. **Style cache policy:** widgets with derived measurements can override `visualStyleAffectsLayout()` and `onStyleChanged()`.

`View` draws a focused child's outline after the child's own drawing, using the parent's saved graphics state. This keeps custom widget drawing from leaking graphics state into the focus decoration or siblings.

## 6. Styling manifest

### Style layers

| Type | Contents | Applies to |
|---|---|---|
| `LayoutElementStyle` | Padding, child gap, Fit/Grow/Fixed/Percent sizing with min/max, `FocusStyle` | Shared by Views and components |
| `LayoutViewStyle` | `LayoutElementStyle`, stack direction, child horizontal/vertical alignment, background color | `View` and subclasses |
| `LayoutComponentStyle` | `LayoutElementStyle` plus `ComponentVisualStyle` | `Component` and subclasses |
| `ComponentVisualStyle` | Font, text alignment, wrapping/truncation/maximum lines, state colors, corner radius, border width | Leaf widgets |
| `ControlStateStyle` | Foreground, background, border, and accent colors | Normal, hovered, pressed, disabled, active, and selected states |
| `ToggleStyle` | Track width/height and thumb inset | Toggle switch metrics; colors, border, focus, and padding still come from `LayoutComponentStyle` |
| `LevelCurveControlStyle` | Curve/control-line widths, point radii, hit radius, and visibility flags | LevelCurveControl metrics; colors and padding still come from `LayoutComponentStyle` |
| `BezierCurveControlStyle` | Curve/control widths, point/control/hit radii, keyboard/grid options, selection/grid and six point-type colors | BezierCurveControl editor metrics and colors; component states, border, focus, and padding come from `LayoutComponentStyle` |
| `FontStyle` | Family, size, bold, italic | Shared font description and cache key |

Padding contributes to preferred size. Borders are drawn inside component bounds and do not add layout size. A zero corner radius preserves the widget's automatic radius behavior; it is not a universal “square corners” command.

### Defaults, named styles, and application

1. Widget constructors install their default visual style, for example `defaultButtonVisualStyle()` or `defaultTextFieldVisualStyle()`.
2. `UIStyles` is a named registry of `LayoutViewStyle` and `LayoutComponentStyle` values:

   ```cpp
   UIStyles styles;
   styles.defineViewStyle("row", row_style);
   styles.defineComponentStyle("button", button_style);
   ```

3. `setStyle()` applies a style to an element:

   ```cpp
   auto& button = row.addChild<Button>("Save");
   button.setStyle(styles.componentStyle("button"));
   ```

4. For a local modification, copy the current value, change it, and reapply it:

   ```cpp
   auto updated = button.style();
   updated.visual.hovered.background = {0.85F, 0.90F, 1.0F, 1.0F};
   button.setStyle(updated);
   ```

`UIStyles` is **not a live theme manager**. Applying a style copies its value into the element; editing a named registry entry does not automatically update elements that already received the old value. Reapply the style after changing the entry. There is currently no stylesheet parser or automatic theme propagation.

### State colors and focus decoration

State-style selection belongs to each widget's drawing implementation. For example, Button chooses disabled, pressed, hovered, then normal; other widgets use the states appropriate to their role. `active` and `selected` are available but are not universally used by every widget.

Focus decoration is separate from `ComponentVisualStyle`. `LayoutElementStyle::focus` supplies color, line width, and inset for both Views and components. Focus changes are redraw-only.

### Fonts

- `Component::setStyle()` sanitizes the font description.
- `Component::font()` lazily obtains a `shared_ptr<const Font>` through `FontCache::shared()`.
- `FontCache` holds weak references; components share ownership of the resulting font.
- Font creation tries the requested family, then the configured fallback family, then a system fallback. A widget must still handle a null/invalid font.
- Font changes reset the component's cached `shared_ptr` and require layout because text measurement can change.

### Invalidation rules

| Style change | Current invalidation |
|---|---|
| Padding, child gap, sizing, View direction/alignment | Layout |
| Font | Layout and font-cache reset |
| Label wrapping, truncation, maximum lines | Layout and line-cache rebuild |
| Colors, View background, borders, focus decoration | Redraw only |
| Other component visual fields | Redraw unless the widget's `visualStyleAffectsLayout()` override says otherwise |

`onStyleChanged()` lets a widget rebuild derived data after the new style is installed. Equal styles are no-ops.

## 7. Typical application sequence

```text
App::instance()
→ App::addWindow()
→ Window owns default root View
→ root/addChild creates the portable View/component tree
→ setStyle(), focus order, accessibility metadata, model/signal connections
→ Window::updateLayout()
→ Window::show()
→ App::run()
→ removeChild() or setRootView(nullptr) for explicit early teardown
→ App teardown destroys remaining portable Windows before Platform::App
```

Minimal construction pattern:

```cpp
auto& app = App::instance();
auto* window = app.addWindow("main", "Example", {0, 0, 800, 600});
if (window == nullptr) {
    // Stop before dereferencing the window.
    return;
}

// Prepared LayoutViewStyle/LayoutComponentStyle values:
auto& root = window->rootView();
root.setStyle(root_style);

auto& row = root.addChild<View>();
row.setStyle(row_style);

auto& button = row.addChild<Button>("Run");
button.setStyle(button_style);
button.setFocusOrder(10);

window->updateLayout();
window->show();
app.run();

// Optional explicit teardown while borrowed models/callbacks are still alive:
window->setRootView(nullptr);
```

## 8. Rules to preserve when adding UI code

1. Use `App::addWindow()` for windows and `View::addChild<T>()` for owned Views/widgets.
2. Treat returned pointers/references as borrowed; never manually delete an owned child.
3. Use `removeChild()`, `removeAllChildren()`, or root replacement for destruction; do not bypass preparation and interaction cancellation.
4. Derive leaf widgets from `Component`; derive composite controls from `View`/`Viewport`.
5. Keep borrowed models, documents, images, parent Views, and parent Windows alive for every user.
6. Construct and destroy UI objects on the main thread and defer teardown from emission callbacks.
7. Install default styles in widget constructors and apply named/local styles through `setStyle()`.
8. Distinguish redraw-only from layout-affecting style changes and rebuild widget caches in `onStyleChanged()` when required.
9. Do not assume that closing a native window deletes its portable `Window`, or that editing `UIStyles` updates existing elements automatically.
