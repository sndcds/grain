# ViewportDemo

This is a refactored version of the Grain `ViewportDemo`.

## Modes

- **Triangle**: vector drawing example.
- **Text**: draws 1,000 lines of text, clipping work to the dirty region.
- **Text Editor**: interactive `TextEditorView` with grapheme-aware editing, selection, wrapping, undo/redo and viewport scrolling.
- **OBJ**: selectable placeholder for a future OBJ loader and renderer.

The Text Editor mode hosts a real `TextEditorView` as a child component of `DemoContentView`, so normal component focus and keyboard event routing remain active.

Each mode implements `Grain::DemoMode`, which provides:

- `contentSize()` — virtual content dimensions used by the viewport.
- `draw()` — renders the mode into the content view.

`DemoContentView` owns the active mode. `ViewportDemoWindow` only selects modes
and updates the viewport's content size.

## Adding another mode

1. Add a class deriving from `Grain::DemoMode`.
2. Implement `contentSize()` and `draw()`.
3. Add its `.cpp` file to this directory's `CMakeLists.txt`.
4. Add a menu button and a `setMode(std::make_unique<YourMode>())` callback.

## Build

This directory is intended to replace `demo/ViewportDemo` in the Grain
repository. Its `CMakeLists.txt` links against the existing `Grain` target.

Configure and build the demos from the repository's existing build directory,
or regenerate it after adding this directory:

```bash
cmake -S . -B build
cmake --build build --target ViewportDemo
```

The OBJ entry is only a placeholder; no OBJ parser or 3D renderer is included.
