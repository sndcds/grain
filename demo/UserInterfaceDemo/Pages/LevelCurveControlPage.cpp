#include "ContentPage.hpp"
#include "DemoStyles.hpp"

#include <grain/UI/Button.hpp>
#include <grain/UI/CheckBox.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/LevelCurveControl.hpp>
#include <grain/UI/View.hpp>

#include <array>
#include <cstdint>
#include <iomanip>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace Grain::UserInterfaceDemo {
namespace {

class LevelCurveControlPage final : public ContentPage {
  public:
    LevelCurveControlPage()
        : ContentPage(
              "LevelCurveControl",
              "Drag the start, two control points, or end to edit the normalized cubic curve. "
              "Endpoint x coordinates stay fixed. Number keys 1–4 or Space select a point, "
              "arrows nudge it, Shift+arrows use a larger step, Delete resets the point, R resets "
              "the curve, and Escape cancels."
          ) {}

    void prepareForDestruction() override {
        control_ = nullptr;
        feedback_ = nullptr;
        ContentPage::prepareForDestruction();
    }

  private:
    void buildBody(View& parent, const DemoStyles& styles) override {
        auto& heading = parent.addChild<Label>("LIVE LEVEL CURVE EDITOR");
        heading.setStyle(styles.section);

        auto& preview = parent.addChild<View>();
        preview.setStyle(styles.level_curve_control_preview);

        auto& control = preview.addChild<LevelCurveControl>();
        control.setStyle(styles.preview_level_curve_control);
        control.setAccessibilityLabel("Level curve points");
        control.setAccessibilityHint(
            "Drag points to edit. Number keys or Space select, arrows nudge, Delete resets "
            "the selected point, R resets the curve, and Escape cancels."
        );
        control_ = &control;

        auto& feedback = parent.addChild<Label>("");
        feedback.setStyle(styles.status);
        feedback_ = &feedback;

        auto& preset_heading = parent.addChild<Label>("CURVE PRESETS");
        preset_heading.setStyle(styles.section);
        auto& preset_row = parent.addChild<View>();
        preset_row.setStyle(styles.radio_group);
        auto& linear = preset_row.addChild<Button>("Linear");
        auto& smooth = preset_row.addChild<Button>("Smooth");
        auto& reset = preset_row.addChild<Button>("Reset");
        linear.setStyle(styles.preview_button);
        smooth.setStyle(styles.preview_button);
        reset.setStyle(styles.preview_button);

        static_cast<void>(linear.clicked.connect([this] {
            if (control_ != nullptr) {
                static_cast<void>(control_->setLevelCurve(
                    LevelCurve{0.0, 1.0 / 3.0, 1.0 / 3.0, 2.0 / 3.0, 2.0 / 3.0, 1.0}
                ));
            }
        }));
        static_cast<void>(smooth.clicked.connect([this] {
            if (control_ == nullptr) {
                return;
            }
            // This is the existing GradientStop default representation. The
            // preset demonstrates the adapter without changing GradientStop.
            constexpr std::array<std::int32_t, 6> values{0, 5000, 0, 5000, 10000, 10000};
            LevelCurve curve;
            static_cast<void>(curve.setByIntArray(values.data(), 10000));
            static_cast<void>(control_->setLevelCurve(curve));
        }));
        static_cast<void>(reset.clicked.connect([this] {
            if (control_ != nullptr) {
                static_cast<void>(control_->resetLevelCurve());
            }
        }));

        auto& appearance_heading = parent.addChild<Label>("APPEARANCE");
        appearance_heading.setStyle(styles.section);
        auto& appearance_row = parent.addChild<View>();
        appearance_row.setStyle(styles.radio_group);
        auto& lines = appearance_row.addChild<CheckBox>("Control lines");
        auto& points = appearance_row.addChild<CheckBox>("Points");
        auto& thick = appearance_row.addChild<CheckBox>("Thick curve");
        lines.setStyle(styles.preview_toggle);
        points.setStyle(styles.preview_toggle);
        thick.setStyle(styles.preview_toggle);
        lines.setChecked(true);
        points.setChecked(true);
        thick.setChecked(false);

        static_cast<void>(lines.checkedChanged.connect([this](bool checked) {
            if (control_ != nullptr) {
                auto metrics = control_->levelCurveStyle();
                metrics.control_lines_visible = checked;
                static_cast<void>(control_->setLevelCurveStyle(metrics));
            }
        }));
        static_cast<void>(points.checkedChanged.connect([this](bool checked) {
            if (control_ != nullptr) {
                auto metrics = control_->levelCurveStyle();
                metrics.points_visible = checked;
                static_cast<void>(control_->setLevelCurveStyle(metrics));
            }
        }));
        static_cast<void>(thick.checkedChanged.connect([this](bool checked) {
            if (control_ != nullptr) {
                auto metrics = control_->levelCurveStyle();
                metrics.curve_width = checked ? 4.0 : 2.0;
                static_cast<void>(control_->setLevelCurveStyle(metrics));
            }
        }));

        static_cast<void>(control.curveChanged.connect([this] { updateFeedback(); }));
        static_cast<void>(control.selectionChanged.connect([this](std::int32_t) {
            updateFeedback();
        }));

        const std::vector<Component*>
            targets{&control, &linear, &smooth, &reset, &lines, &points, &thick};
        addCommonStateControls(parent, styles, targets);
        updateFeedback();
    }

    void updateFeedback() {
        if (control_ == nullptr || feedback_ == nullptr) {
            return;
        }

        const auto* curve = control_->levelCurve();
        std::ostringstream text;
        text << std::fixed << std::setprecision(2) << "y1 " << curve->y1() << " | x2 "
             << curve->x2() << " | y2 " << curve->y2() << " | x3 " << curve->x3() << " | y3 "
             << curve->y3() << " | y4 " << curve->y4();
        if (const auto selected = control_->selectedPointIndex(); selected >= 0) {
            text << " | Point " << (selected + 1);
        } else {
            text << " | No selected point";
        }
        feedback_->setText(text.str());
    }

    LevelCurveControl* control_ = nullptr;
    Label* feedback_ = nullptr;
};

} // namespace

auto makeLevelCurveControlPage() -> std::unique_ptr<ContentPage> {
    return std::make_unique<LevelCurveControlPage>();
}

} // namespace Grain::UserInterfaceDemo
