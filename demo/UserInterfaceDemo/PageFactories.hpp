#pragma once

#include <memory>

namespace Grain::UserInterfaceDemo {

class ContentPage;

auto makeLabelPage() -> std::unique_ptr<ContentPage>;
auto makeButtonPage() -> std::unique_ptr<ContentPage>;
auto makeCheckBoxPage() -> std::unique_ptr<ContentPage>;
auto makeTogglePage() -> std::unique_ptr<ContentPage>;
auto makeRadioButtonPage() -> std::unique_ptr<ContentPage>;
auto makeSliderPage() -> std::unique_ptr<ContentPage>;
auto makeAngleDialPage() -> std::unique_ptr<ContentPage>;
auto makeKnobPage() -> std::unique_ptr<ContentPage>;
auto makeGradientControlPage() -> std::unique_ptr<ContentPage>;
auto makeLevelCurveControlPage() -> std::unique_ptr<ContentPage>;
auto makeBezierCurveControlPage() -> std::unique_ptr<ContentPage>;
auto makeProgressIndicatorPage() -> std::unique_ptr<ContentPage>;
auto makePalettePage() -> std::unique_ptr<ContentPage>;

} // namespace Grain::UserInterfaceDemo
