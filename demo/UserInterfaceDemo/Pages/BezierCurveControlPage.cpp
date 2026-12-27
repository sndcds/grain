#include "PageFactories.hpp"

#include "ContentPage.hpp"
#include "DemoStyles.hpp"

#include <grain/UI/BezierCurveControl.hpp>
#include <grain/UI/Button.hpp>
#include <grain/UI/CheckBox.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/View.hpp>

#include <iomanip>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace Grain::UserInterfaceDemo {
namespace {

class BezierCurveControlPage final : public ContentPage {
  public:
    BezierCurveControlPage()
        : ContentPage(
              "BezierCurveControl",
              "Drag points or selected tangents, click a segment to split it, and drag empty "
              "space for marquee selection. Right-click opens editing actions. Alt-drag zooms; "
              "arrows scroll; plus/minus zoom; 1–6 set point types; Delete removes; F fits."
          ) {}

    void prepareForDestruction() override {
        control_ = nullptr;
        feedback_ = nullptr;
        curve_.reset();
        ContentPage::prepareForDestruction();
    }

  private:
    void buildBody(View& parent, const DemoStyles& styles) override {
        curve_ = std::make_shared<BezierValueCurve>();
        resetLegacyCurve();

        auto& heading = parent.addChild<Label>("LIVE BEZIER CURVE EDITOR");
        heading.setStyle(styles.section);
        auto& preview = parent.addChild<View>();
        preview.setStyle(styles.bezier_curve_control_preview);
        auto& control = preview.addChild<BezierCurveControl>(curve_);
        control_ = &control;
        control.setStyle(styles.preview_bezier_curve_control);
        control.setAccessibilityLabel("Bezier curve points");
        control.setAccessibilityHint(
            "Drag points or selected tangents. Click a segment to split it, drag empty space "
            "to select, right-click for editing actions, and Alt-drag to zoom."
        );
        static_cast<void>(control.setRange(0.0, 510.0, 190.0, 410.0));

        auto& feedback = parent.addChild<Label>("");
        feedback.setStyle(styles.status);
        feedback_ = &feedback;

        auto& preset_heading = parent.addChild<Label>("CURVE PRESETS");
        preset_heading.setStyle(styles.section);
        auto& preset_row = parent.addChild<View>();
        preset_row.setStyle(styles.radio_group);
        auto& legacy = preset_row.addChild<Button>("Legacy");
        auto& linear = preset_row.addChild<Button>("Linear");
        auto& smooth = preset_row.addChild<Button>("Smooth");
        auto& fit = preset_row.addChild<Button>("Fit");
        legacy.setStyle(styles.preview_button);
        linear.setStyle(styles.preview_button);
        smooth.setStyle(styles.preview_button);
        fit.setStyle(styles.preview_button);

        static_cast<void>(legacy.clicked.connect([this] { resetLegacy(); }));
        static_cast<void>(linear.clicked.connect([this] {
            resetLegacy();
            if (control_ != nullptr) {
                static_cast<void>(control_->selectAllPoints());
                static_cast<void>(
                    control_->setPointTypeOfSelectedPoints(BezierCurveControl::PointType::Linear)
                );
                static_cast<void>(control_->deselectAllPoints());
            }
        }));
        static_cast<void>(smooth.clicked.connect([this] {
            if (control_ != nullptr) {
                static_cast<void>(control_->selectAllPoints());
                static_cast<void>(
                    control_->setPointTypeOfSelectedPoints(BezierCurveControl::PointType::Smooth2)
                );
                static_cast<void>(control_->deselectAllPoints());
            }
        }));
        static_cast<void>(fit.clicked.connect([this] {
            if (control_ != nullptr) {
                static_cast<void>(control_->fitToView());
            }
        }));

        auto& appearance_heading = parent.addChild<Label>("APPEARANCE");
        appearance_heading.setStyle(styles.section);
        auto& appearance_row = parent.addChild<View>();
        appearance_row.setStyle(styles.radio_group);
        auto& grid = appearance_row.addChild<CheckBox>("Grid");
        auto& keyboard = appearance_row.addChild<CheckBox>("Keyboard");
        auto& thick = appearance_row.addChild<CheckBox>("Thick curve");
        grid.setStyle(styles.preview_toggle);
        keyboard.setStyle(styles.preview_toggle);
        thick.setStyle(styles.preview_toggle);
        grid.setChecked(true);
        keyboard.setChecked(false);
        thick.setChecked(false);

        static_cast<void>(grid.checkedChanged.connect([this](bool checked) {
            if (control_ != nullptr) {
                auto metrics = control_->bezierCurveStyle();
                metrics.grid_visible = checked;
                static_cast<void>(control_->setBezierCurveStyle(metrics));
            }
        }));
        static_cast<void>(keyboard.checkedChanged.connect([this](bool checked) {
            if (control_ != nullptr) {
                control_->setShowKeyboard(checked);
            }
        }));
        static_cast<void>(thick.checkedChanged.connect([this](bool checked) {
            if (control_ != nullptr) {
                auto metrics = control_->bezierCurveStyle();
                metrics.curve_width = checked ? 4.0 : 1.4;
                static_cast<void>(control_->setBezierCurveStyle(metrics));
            }
        }));

        static_cast<void>(control.curveChanged.connect([this] { updateFeedback(); }));
        static_cast<void>(control.selectionChanged.connect([this] { updateFeedback(); }));
        static_cast<void>(control.viewportChanged.connect([this] { updateFeedback(); }));

        const std::vector<Component*>
            targets{&control, &legacy, &linear, &smooth, &fit, &grid, &keyboard, &thick};
        addCommonStateControls(parent, styles, targets);
        updateFeedback();
    }

    void resetLegacyCurve() {
        if (curve_ == nullptr) {
            return;
        }
        curve_->clear();
        static_cast<void>(
            curve_->addPoint(10.0, 300.0, 0.0, 0.0, 0.0, 0.0, BezierCurveControl::PointType::Linear)
        );
        static_cast<void>(
            curve_
                ->addPoint(100.0, 200.0, 0.0, 0.0, 0.0, 0.0, BezierCurveControl::PointType::Linear)
        );
        static_cast<void>(curve_->addPoint(
            400.0,
            400.0,
            -50.0,
            20.0,
            50.0,
            -20.0,
            BezierCurveControl::PointType::Smooth2
        ));
        static_cast<void>(
            curve_
                ->addPoint(500.0, 300.0, 0.0, 0.0, 0.0, 0.0, BezierCurveControl::PointType::Linear)
        );
    }

    void resetLegacy() {
        resetLegacyCurve();
        if (control_ != nullptr) {
            control_->refresh();
            static_cast<void>(control_->setRange(0.0, 510.0, 190.0, 410.0));
        }
        updateFeedback();
    }

    void updateFeedback() {
        if (control_ == nullptr || feedback_ == nullptr) {
            return;
        }
        const auto& curve = control_->bezierValueCurve();
        const auto& range = control_->range();
        std::ostringstream text;
        text << "Points " << (curve != nullptr ? curve->pointCount() : 0) << " | Selected "
             << control_->selectedPointsCount();
        if (const auto selected = control_->selectedPointIndex(); selected >= 0) {
            text << " | Point " << (selected + 1);
        } else {
            text << " | No selection";
        }
        text << std::fixed << std::setprecision(1) << " | X " << range.min_x_ << "..."
             << range.max_x_ << " | Y " << range.min_y_ << "..." << range.max_y_;
        feedback_->setText(text.str());
    }

    std::shared_ptr<BezierValueCurve> curve_;
    BezierCurveControl* control_ = nullptr;
    Label* feedback_ = nullptr;
};

} // namespace

auto makeBezierCurveControlPage() -> std::unique_ptr<ContentPage> {
    return std::make_unique<BezierCurveControlPage>();
}

} // namespace Grain::UserInterfaceDemo
