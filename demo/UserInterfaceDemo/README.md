# UserInterfaceDemo

A programmatic UI example built with the current Grain C++ API. The CMake target and executable are named `user_interface_demo`.

## File structure

```text
UserInterfaceDemo/
├── main.cpp                  Application entry point
├── Demo.hpp/.cpp             Window, sidebar, navigation, Quit, and lifetime
├── DemoStyles.hpp/.cpp       All shared style construction
├── ContentPage.hpp/.cpp      Title, description, body, and state controls
├── PageFactories.hpp         Factories exposed by the page implementation files
└── Pages/
    ├── LabelPage.cpp
    ├── ButtonPage.cpp
    ├── CheckBoxPage.cpp
    ├── TogglePage.cpp
    ├── RadioButtonPage.cpp
    ├── SliderPage.cpp
    ├── AngleDialPage.cpp
    ├── KnobPage.cpp
    ├── GradientControlPage.cpp
    ├── LevelCurveControlPage.cpp
    ├── BezierCurveControlPage.cpp
    └── ProgressIndicatorPage.cpp
```

Each page class is private to its `.cpp` file. Its factory is the only page-specific interface used by the shell.

The Toggle page presents the switch-style `Toggle` separately from the square-indicator `CheckBox`. Its live feedback follows `checkedChanged`, and its accessibility hint documents the legacy orientation: Checked moves the thumb left and Unchecked moves it right. Common Disabled/Hidden controls apply to the switch.

The AngleDial page shows a live angle and step readout, normal/big-step radio presets, and appearance controls for the hue ring, handle size, and indicator color. Its Disabled/Hidden controls apply to the dial.

The Knob page starts with value 35 and offset 20. It demonstrates absolute outer-track dragging, vertical inner-body precision dragging, double-click reset, live value/offset/gap/step feedback, full-gap presets, value-display and track-width controls, indicator color, and common Disabled/Hidden state controls. Its accessibility label is “Knob value” and its hint describes track dragging, vertical precision adjustment, keyboard input, and reset.

The GradientControl page starts with the old four-stop default gradient. It provides stop insertion, selection and dragging instructions, Select All/Flip/Stretch/Distribute/Delete/Reset actions, selected-color presets, single/two-color mode buttons, and a linked 0–32 step Slider with unit normal and big steps. Live feedback reports stop count, selection count, active position, step count, and color mode. Its accessibility label is “Gradient stops”; common Disabled/Hidden controls apply to the gradient and all of its editing controls.

The LevelCurveControl page starts with the legacy standalone curve. It demonstrates fixed-x endpoints, total-displacement dragging, number-key/Space selection, arrow nudging, per-point and whole-curve reset, and Escape cancellation. Linear/Smooth/Reset buttons apply model presets; Smooth imports the existing six-integer GradientStop default without coupling the controls. Live feedback reports all six normalized values and the selected point. Control-line, point, and thick-curve checkboxes demonstrate `LevelCurveControlStyle`, while common Disabled/Hidden controls apply to the editor and its editing controls. Its accessibility label is “Level curve points”.

The BezierCurveControl page uses the legacy four-point example and 0–510 × 190–410 range. It demonstrates point/tangent dragging, segment splitting, marquee selection, the right-click editing menu, Alt-drag and keyboard viewport commands, Legacy/Linear/Smooth/Fit presets, live point/selection/range feedback, and Grid/Keyboard/Thick-curve appearance controls. The page and control share the `BezierValueCurve`; teardown keeps the page alive until the widget hierarchy is destroyed. Common Disabled/Hidden controls apply to the editor and all editing controls.

## Programming model

- `App` owns the portable `Window`; each `View` owns its children. Demo pointers are non-owning observers.
- `DemoColors` defines the classic Mac-inspired palette: black and white for normal presentation, grey for disabled states, and red exclusively for keyboard focus. Helpers in `DemoStyles.cpp` apply every control state and focus color explicitly so widget defaults cannot introduce additional colors.
- The design uses the installed Geneva font, a one-pixel black window frame, a hard sidebar separator, square indicators, compact rounded buttons, and black–white selection inversion. Striped title bars and rectangular scroll-bar thumbs would require renderer changes and are not simulated here.
- `DemoStyles` is a value collection created by the shell. Pages receive it as a const reference, and `setStyle()` copies the selected style into each element.
- `ContentPage` supplies the common title, optional description, body, and Disabled/Hidden controls. Widget pages implement only their specific preview and feedback.
- Page switching follows this order: `prepareForDestruction()` → destroy the old child hierarchy → reset the page object. The page remains alive while its widgets are destroyed.
- The bottom Quit button uses the normal `Button::click()` path and calls `App::quit()`. Native window closing is disabled; startup fails if the backend cannot enforce that policy.
- ProgressIndicator cancellation is completed before its widgets are destroyed. Its native callback also checks a weak lifetime token.

## Add another page

1. Create `Pages/TypePage.cpp` with a private `ContentPage` subclass and a `makeTypePage()` factory.
2. Declare the factory in `PageFactories.hpp` and add the source file to `CMakeLists.txt`.
3. Register the page with `addPage("Type", makeTypePage)` in `Demo.cpp`.
4. Add any reusable values to `DemoStyles.hpp/.cpp`; keep widget-specific state in the page file.

Build from the repository root:

```bash
cmake --build build-demo-release --target user_interface_demo
```
