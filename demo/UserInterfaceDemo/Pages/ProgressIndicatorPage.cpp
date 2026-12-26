#include "PageFactories.hpp"

#include "ContentPage.hpp"
#include "DemoStyles.hpp"

#include <grain/Animation/Animation.hpp>
#include <grain/Animation/AnimationDriver.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/ProgressIndicator.hpp>
#include <grain/UI/View.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>

namespace Grain::UserInterfaceDemo {
namespace {

constexpr double kProgressAnimationDuration = 4.0;

struct ProgressAnimationState {
    double elapsed_seconds = 0.0;
    double last_progress = 0.0;
};

auto progressValueForElapsed(double elapsed_seconds) -> double {
    if (!std::isfinite(elapsed_seconds) || elapsed_seconds <= 0.0) {
        return 0.0;
    }
    const double wrapped = std::fmod(elapsed_seconds, kProgressAnimationDuration);
    return static_cast<double>(std::lround((wrapped / kProgressAnimationDuration) * 100.0));
}

auto advanceProgressAnimation(ProgressAnimationState& state, double progress, bool active)
    -> double {
    if (!std::isfinite(progress)) {
        return progressValueForElapsed(state.elapsed_seconds);
    }

    const double delta = std::max(0.0, progress - state.last_progress);
    state.last_progress = std::max(state.last_progress, progress);
    if (active) {
        state.elapsed_seconds += delta;
    }
    return progressValueForElapsed(state.elapsed_seconds);
}

auto progressValueText(double value) -> std::string {
    return "Progress: " + std::to_string(std::lround(value)) + "%";
}

void connectProgressFeedback(ProgressIndicator& indicator, Label& feedback) {
    feedback.setText(progressValueText(indicator.value()));
    static_cast<void>(indicator.valueChanged.connect([&feedback](double value) {
        feedback.setText(progressValueText(value));
    }));
}

class ProgressIndicatorPage final : public ContentPage {
  public:
    ProgressIndicatorPage()
        : ContentPage(
              "ProgressIndicator",
              "Shows determinate progress from 0 to 100. The demo animation loops every four "
              "seconds and pauses while the indicator is Disabled or Hidden."
          ) {}

    ~ProgressIndicatorPage() override {
        stopAnimation();
    }

    void prepareForDestruction() override {
        stopAnimation();
    }

  private:
    void buildBody(View& parent, const DemoStyles& styles) override {
        auto& heading = parent.addChild<Label>("ANIMATED PROGRESS");
        heading.setStyle(styles.section);

        auto& preview = parent.addChild<View>();
        preview.setStyle(styles.progress_preview);

        auto& indicator = preview.addChild<ProgressIndicator>(0.0, 100.0, 0.0);
        indicator.setStyle(styles.preview_progress);
        indicator_ = &indicator;

        auto& feedback = parent.addChild<Label>("");
        feedback.setStyle(styles.status);
        connectProgressFeedback(indicator, feedback);

        addCommonStateControls(parent, styles, indicator);

        auto& note = parent.addChild<Label>(
            "The value loops from 0 to 100. Disabled or Hidden pauses advancement; switching "
            "pages stops the animation before destroying the indicator."
        );
        note.setStyle(styles.description);

        startAnimation();
    }

    void startAnimation() {
        if (animation_ != nullptr || indicator_ == nullptr) {
            return;
        }

        animation_state_ = {};
        indicator_->setValue(0.0);

        auto& driver = AnimationDriver::instance();
        animation_lifetime_ = std::make_shared<char>(0);
        const std::weak_ptr<char> weak_lifetime = animation_lifetime_;
        animation_ = driver.animateContinuous(0.0, [this, weak_lifetime](Animation& animation) {
            if (weak_lifetime.expired() || indicator_ == nullptr) {
                animation.cancel();
                return;
            }

            const bool active = indicator_->enabled() && indicator_->visible();
            const double value =
                advanceProgressAnimation(animation_state_, animation.progress(), active);
            if (value != indicator_->value()) {
                indicator_->setValue(value);
            }
        });

        if (animation_ == nullptr) {
            animation_lifetime_.reset();
            indicator_ = nullptr;
            return;
        }
        driver.start();
    }

    void stopAnimation() {
        animation_lifetime_.reset();
        if (animation_ != nullptr) {
            AnimationDriver::cancel(*animation_);
            animation_ = nullptr;
        }
        indicator_ = nullptr;
        animation_state_ = {};
    }

    ProgressIndicator* indicator_ = nullptr;
    Animation* animation_ = nullptr;
    std::shared_ptr<char> animation_lifetime_;
    ProgressAnimationState animation_state_;
};

} // namespace

auto makeProgressIndicatorPage() -> std::unique_ptr<ContentPage> {
    return std::make_unique<ProgressIndicatorPage>();
}

} // namespace Grain::UserInterfaceDemo
