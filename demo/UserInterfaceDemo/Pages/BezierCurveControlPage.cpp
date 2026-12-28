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
              "arrows scroll; plus/minus zoom; 1–6 set point types; Delete removes; F fits. "
              "Types shows all six monochrome point shapes; generated Left/Right control "
              "lines are debug-only and disabled. Point settings switch a fixed start point and the decay "
              "start point. Command/Control+Z undoes and "
              "Shift+Command/Control+Z redoes up to five steps."
          ) {}

    void prepareForDestruction() override {
        control_ = nullptr;
        feedback_ = nullptr;
        fixed_start_checkbox_ = nullptr;
        fixed_end_checkbox_ = nullptr;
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
            "to select, right-click for editing actions, and Alt-drag to zoom. Command/Control+Z "
            "undoes; Shift+Command/Control+Z or Control+Y redoes. Filled circle: Linear; "
            "diamond: Corner; rotated triangles: Left/Right; open circle: Smooth1; "
            "ringed circle: Smooth2. Generated Left/Right control lines are debug-only and disabled."
        );
        applyRange(control);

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
        auto& secondary_preset_row = parent.addChild<View>();
        secondary_preset_row.setStyle(styles.radio_group);
        auto& types = secondary_preset_row.addChild<Button>("Types");
        auto& fit = secondary_preset_row.addChild<Button>("Fit");
        legacy.setStyle(styles.preview_button);
        linear.setStyle(styles.preview_button);
        smooth.setStyle(styles.preview_button);
        types.setStyle(styles.preview_button);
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
        static_cast<void>(types.clicked.connect([this] { resetPointTypes(); }));
        static_cast<void>(fit.clicked.connect([this] {
            if (control_ != nullptr) {
                static_cast<void>(control_->fitToView());
            }
        }));

        auto& history_heading = parent.addChild<Label>("HISTORY (5 STEPS)");
        history_heading.setStyle(styles.section);
        auto& history_row = parent.addChild<View>();
        history_row.setStyle(styles.radio_group);
        auto& undo = history_row.addChild<Button>("Undo");
        auto& redo = history_row.addChild<Button>("Redo");
        undo.setStyle(styles.preview_button);
        redo.setStyle(styles.preview_button);
        static_cast<void>(undo.clicked.connect([this] {
            if (control_ != nullptr) {
                static_cast<void>(control_->undo());
            }
            updateFeedback();
        }));
        static_cast<void>(redo.clicked.connect([this] {
            if (control_ != nullptr) {
                static_cast<void>(control_->redo());
            }
            updateFeedback();
        }));

        auto& point_settings_heading = parent.addChild<Label>("POINT SETTINGS");
        point_settings_heading.setStyle(styles.section);
        auto& fixed_row = parent.addChild<View>();
        fixed_row.setStyle(styles.radio_group);
        auto& fixed_start = fixed_row.addChild<CheckBox>("Fixed start");
        auto& fixed_end = fixed_row.addChild<CheckBox>("Fixed end");
        fixed_start.setStyle(styles.preview_toggle);
        fixed_end.setStyle(styles.preview_toggle);
        fixed_start_checkbox_ = &fixed_start;
        fixed_end_checkbox_ = &fixed_end;
        fixed_start.setChecked(true);
        fixed_end.setChecked(false);
        static_cast<void>(fixed_start.checkedChanged.connect([this](bool checked) {
            applyPointSettings();
            static_cast<void>(checked);
        }));
        static_cast<void>(fixed_end.checkedChanged.connect([this](bool checked) {
            applyPointSettings();
            static_cast<void>(checked);
        }));

        auto& decay_row = parent.addChild<View>();
        decay_row.setStyle(styles.radio_group);
        auto& decay_none = decay_row.addChild<Button>("Decay none");
        auto& decay_point2 = decay_row.addChild<Button>("Decay point 2");
        auto& decay_point3 = decay_row.addChild<Button>("Decay point 3");
        decay_none.setStyle(styles.preview_button);
        decay_point2.setStyle(styles.preview_button);
        decay_point3.setStyle(styles.preview_button);
        static_cast<void>(decay_none.clicked.connect([this] {
            decay_begin_setting_ = -1;
            applyPointSettings();
        }));
        static_cast<void>(decay_point2.clicked.connect([this] {
            decay_begin_setting_ = 1;
            applyPointSettings();
        }));
        static_cast<void>(decay_point3.clicked.connect([this] {
            decay_begin_setting_ = 2;
            applyPointSettings();
        }));

        auto& range_row = parent.addChild<View>();
        range_row.setStyle(styles.radio_group);
        auto& max_x_510 = range_row.addChild<Button>("Max X 510");
        auto& max_x_255 = range_row.addChild<Button>("Max X 255");
        max_x_510.setStyle(styles.preview_button);
        max_x_255.setStyle(styles.preview_button);
        static_cast<void>(max_x_510.clicked.connect([this] {
            max_x_setting_ = 510.0;
            if (control_ != nullptr) {
                applyRange(*control_);
            }
            updateFeedback();
        }));
        static_cast<void>(max_x_255.clicked.connect([this] {
            max_x_setting_ = 255.0;
            if (control_ != nullptr) {
                applyRange(*control_);
            }
            updateFeedback();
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

        const std::vector<Component*> targets{
            &control,
            &legacy,
            &linear,
            &smooth,
            &types,
            &fit,
            &undo,
            &redo,
            &fixed_start,
            &fixed_end,
            &decay_none,
            &decay_point2,
            &decay_point3,
            &max_x_510,
            &max_x_255,
            &grid,
            &keyboard,
            &thick
        };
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
        applyPointSettings();
    }

    void resetPointTypes() {
        if (curve_ == nullptr) {
            return;
        }
        curve_->clear();
        const auto add = [this](
                             double x,
                             double y,
                             const Vec2d& left,
                             const Vec2d& right,
                             BezierCurveControl::PointType type
                         ) {
            static_cast<void>(curve_->addPoint(x, y, left.x, left.y, right.x, right.y, type));
        };
        add(10.0, 300.0, {0.0, 0.0}, {0.0, 0.0}, BezierCurveControl::PointType::Linear);
        add(100.0, 200.0, {-25.0, 0.0}, {25.0, 0.0}, BezierCurveControl::PointType::Corner);
        add(200.0, 300.0, {-25.0, 0.0}, {25.0, 0.0}, BezierCurveControl::PointType::Left);
        add(300.0, 400.0, {-25.0, 0.0}, {25.0, 0.0}, BezierCurveControl::PointType::Right);
        add(400.0, 200.0, {-40.0, 0.0}, {20.0, 0.0}, BezierCurveControl::PointType::Smooth1);
        add(500.0, 300.0, {-30.0, 20.0}, {30.0, -20.0}, BezierCurveControl::PointType::Smooth2);
        applyPointSettings();
        if (control_ != nullptr) {
            control_->refresh();
            applyRange(*control_);
        }
        updateFeedback();
    }

    void applyRange(BezierCurveControl& control) {
        static_cast<void>(control.setRange(0.0, max_x_setting_, 190.0, 410.0));
        if (curve_ != nullptr) {
            curve_->setLimits(0.0, max_x_setting_, 190.0, 410.0);
        }
    }

    void applyPointSettings() {
        if (curve_ == nullptr || curve_->pointCount() == 0) {
            return;
        }
        const bool fixed_start = fixed_start_checkbox_ != nullptr ? fixed_start_checkbox_->checked() : true;
        const bool fixed_end = fixed_end_checkbox_ != nullptr ? fixed_end_checkbox_->checked() : false;
        if (auto* first = curve_->mutFirstPoint()) {
            static_cast<void>(first->setFixed(fixed_start, fixed_start));
        }
        if (auto* last = curve_->mutLastPoint()) {
            static_cast<void>(last->setHorizontalFixed(fixed_end));
        }
        curve_->setDecayBeginIndex(decay_begin_setting_);
        if (control_ != nullptr) {
            control_->refresh();
        }
        updateFeedback();
    }

    void resetLegacy() {
        resetLegacyCurve();
        if (control_ != nullptr) {
            control_->refresh();
            applyRange(*control_);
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
             << control_->selectedPointsCount() << " | Undo " << control_->undoSteps() << "/5"
             << " | Redo " << control_->redoSteps() << "/5";
        if (const auto selected = control_->selectedPointIndex(); selected >= 0) {
            text << " | Point " << (selected + 1);
        } else {
            text << " | No selection";
        }
        const auto* first = curve != nullptr ? curve->pointAtIndex(0) : nullptr;
        const auto* last = curve != nullptr ? curve->pointAtIndex(curve->pointCount() - 1) : nullptr;
        const bool start_fixed = first != nullptr && first->isXFixed() && first->isYFixed();
        const bool end_fixed = last != nullptr && last->isXFixed();
        const int32_t decay_begin = curve != nullptr ? curve->decayBeginIndex() : -1;
        text << " | Start " << (start_fixed ? "fixed" : "free") << " | End "
             << (end_fixed ? "fixed" : "free") << " | Decay "
             << (decay_begin >= 0 ? std::to_string(decay_begin + 1) : std::string{"none"});
        text << std::fixed << std::setprecision(1) << " | X " << range.min_x_ << "..."
             << range.max_x_ << " | Y " << range.min_y_ << "..." << range.max_y_;
        feedback_->setText(text.str());
    }

    std::shared_ptr<BezierValueCurve> curve_;
    BezierCurveControl* control_ = nullptr;
    Label* feedback_ = nullptr;
    CheckBox* fixed_start_checkbox_ = nullptr;
    CheckBox* fixed_end_checkbox_ = nullptr;
    int32_t decay_begin_setting_ = 1;
    double max_x_setting_ = 510.0;
};

} // namespace

auto makeBezierCurveControlPage() -> std::unique_ptr<ContentPage> {
    return std::make_unique<BezierCurveControlPage>();
}

} // namespace Grain::UserInterfaceDemo
