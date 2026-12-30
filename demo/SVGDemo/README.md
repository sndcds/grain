# SVGDemo

Renders SVG documents with the `grain/SVG` module into a scrollable,
zoomable view.

- Menu buttons switch between three embedded sample documents
  (basic shapes, gradients, paths with transforms).
- The SVG is parsed into an element tree (`Grain::SVG`) and drawn through
  `GraphicContext` inside a `Viewport`.
- Alt + mouse wheel zooms at the pointer, the wheel scrolls,
  the slider and +/- buttons control the zoom level.

Run from the repository root so relative paths resolve:

```sh
cmake --build build-demo-release --target SVGDemo

# embedded samples:
./build-demo-release/SVGDemo/SVGDemo

# render an SVG file:
./build-demo-release/SVGDemo/SVGDemo test-data/svg/android.svg
```
