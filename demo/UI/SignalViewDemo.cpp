#include <Grain.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <numbers>
#include <vector>

using namespace Grain;

namespace {

constexpr int32_t kSampleRate = 48000;
constexpr int64_t kSampleCount = kSampleRate * 4;

void setGrow(LayoutSizingAxis& axis) {
    axis.type = LayoutSizingType::Grow;
    axis.value = 1.0;
}

void setFixed(LayoutSizingAxis& axis, double value) {
    axis.type = LayoutSizingType::Fixed;
    axis.value = value;
    axis.min_value = value;
    axis.max_value = value;
}

auto makeDemoSignal() -> std::shared_ptr<Signal> {
    auto signal = std::make_shared<Signal>();
    if (signal->configure(2, kSampleRate, kSampleCount, SignalSampleType::Float32)
        != SignalData::kErrNone) {
        return nullptr;
    }

    std::vector<float> samples(static_cast<size_t>(kSampleCount));
    constexpr double pi = std::numbers::pi_v<double>;

    for (int32_t channel = 0; channel < 2; ++channel) {
        for (int64_t index = 0; index < kSampleCount; ++index) {
            const double time = static_cast<double>(index) / static_cast<double>(kSampleRate);
            const double envelope = 0.55 + 0.35 * std::sin(2.0 * pi * 0.5 * time);
            const double fundamental = channel == 0 ? 220.0 : 330.0;
            const double sample = envelope
                * (0.65 * std::sin(2.0 * pi * fundamental * time)
                   + 0.25 * std::sin(2.0 * pi * fundamental * 2.01 * time));
            samples[static_cast<size_t>(index)] = static_cast<float>(std::clamp(sample, -1.0, 1.0));
        }
        if (signal->writeChannel(channel, 0, samples) != Result::Success) {
            return nullptr;
        }
    }

    if (signal->addRegion("Intro", 0, kSampleRate - 1) == nullptr
        || signal->addRegion("Verse", kSampleRate, 2 * kSampleRate - 1) == nullptr
        || signal->addRegion("Chorus", 2 * kSampleRate, kSampleCount - 1) == nullptr) {
        return nullptr;
    }
    return signal;
}

} // namespace

int main() {
    auto signal = makeDemoSignal();
    if (signal == nullptr) {
        return 1;
    }

    auto& app = App::instance();
    auto* window = app.addWindow("signal_view_demo", "Grain SignalView Demo", {0, 0, 1100, 700});
    if (window == nullptr) {
        return 1;
    }

    LayoutViewStyle root_style;
    root_style.direction = LayoutDirection::TopToBottom;
    root_style.element.padding = {16.0, 16.0, 16.0, 16.0};
    root_style.element.child_gap = 8.0;
    setGrow(root_style.element.sizing.width);
    setGrow(root_style.element.sizing.height);
    window->rootView().setStyle(root_style);

    LayoutComponentStyle label_style;
    setGrow(label_style.element.sizing.width);
    setFixed(label_style.element.sizing.height, 20.0);

    window->rootView()
        .addChild<Label>("Drag: select    N: add region    Drag handle: move region    Drag edge: "
                         "resize    L: lock")
        .setStyle(label_style);
    window->rootView()
        .addChild<Label>(
            "Wheel: scroll    Command+wheel: zoom    F: fit    R: zoom region    1/2: channel    "
            "Alt+arrows: move region    Delete: remove region"
        )
        .setStyle(label_style);

    LayoutViewStyle signal_style;
    setGrow(signal_style.element.sizing.width);
    setGrow(signal_style.element.sizing.height);
    signal_style.element.sizing.height.min_value = 240.0;

    auto& signal_view = window->rootView().addChild<SignalView>(signal);
    signal_view.setStyle(signal_style);
    if (!signal_view.selectRegion(signal->regionAt(1))) {
        return 1;
    }

    window->updateLayout();
    window->show();
    app.run();
    return 0;
}
