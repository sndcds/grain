#include <grain/UI/BezierCurveControl.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers.hpp>

#include <grain/Platform/App.hpp>
#include <grain/Platform/Platform.hpp>
#include <grain/Platform/Window.hpp>
#include <grain/UI/View.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#if defined(__APPLE__) && defined(__MACH__)
#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Image/Image.hpp>
#endif

using namespace Grain;

namespace {

auto makeLinearCurve(std::initializer_list<Vec2d> points) -> std::shared_ptr<BezierValueCurve> {
    auto curve = std::make_shared<BezierValueCurve>();
    for (const auto& point : points) {
        static_cast<void>(curve->addLinearPoint(point.x, point.y));
    }
    return curve;
}

auto keyEvent(KeyCode key, KeyModifiers modifiers = KeyModifiers::None, char32_t character = U'\0')
    -> Event {
    Event event;
    event.type_ = EventType::KeyDown;
    event.key_ = key;
    event.modifiers_ = modifiers;
    event.character_ = character;
    return event;
}

auto mouseEvent(
    EventType type,
    Vec2d position,
    MouseButton button = MouseButton::Left,
    KeyModifiers modifiers = KeyModifiers::None
) -> Event {
    Event event;
    event.type_ = type;
    event.mouse_pos_ = position;
    event.mouse_button_ = button;
    event.modifiers_ = modifiers;
    return event;
}

void requirePoint(const Vec2d& actual, const Vec2d& expected, double margin = 1.0e-7) {
    CHECK(actual.x == Catch::Approx(expected.x).margin(margin));
    CHECK(actual.y == Catch::Approx(expected.y).margin(margin));
}

void requireRange(const Boundsd& actual, double min_x, double max_x, double min_y, double max_y) {
    CHECK(actual.min_x_ == Catch::Approx(min_x));
    CHECK(actual.max_x_ == Catch::Approx(max_x));
    CHECK(actual.min_y_ == Catch::Approx(min_y));
    CHECK(actual.max_y_ == Catch::Approx(max_y));
}

class InspectableBezierCurveControl final : public BezierCurveControl {
  public:
    [[nodiscard]] auto intrinsicSize() const -> Sized {
        return layout_result_.intrinsic_size;
    }
};

struct PopupLifetime {
    int destructions = 0;
};

class FakePlatformPopup final : public Platform::Popup {
  public:
    explicit FakePlatformPopup(std::shared_ptr<PopupLifetime> lifetime)
        : lifetime_(std::move(lifetime)) {}

    ~FakePlatformPopup() override {
        ++lifetime_->destructions;
    }

    void show(
        Platform::Window& parent,
        Platform::View* content,
        const Rectd& anchor,
        const Sized& size,
        const PopupOptions& options
    ) override {
        ++show_count;
        parent_ = &parent;
        content_ = content;
        anchor_ = anchor;
        size_ = size;
        options_ = options;
        if (!visible_) {
            ++presentation_generation_;
        }
        visible_ = true;
        if (show_callback) {
            show_callback();
        }
    }

    void hide() override {
        ++hide_count;
        if (!fail_hide) {
            visible_ = false;
        }
        if (hide_callback) {
            hide_callback();
        }
    }

    void reposition(const Rectd& anchor) override {
        anchor_ = anchor;
    }

    void resize(const Sized& size) override {
        size_ = size;
    }

    auto isVisible() const -> bool override {
        return visible_;
    }

    auto setDismissalHandler(DismissalHandler handler) -> bool override {
        dismissal_handler_ = std::move(handler);
        return true;
    }

    void simulateNativeDismiss(PopupCloseReason reason, std::uint64_t generation) {
        if (generation == presentation_generation_) {
            visible_ = false;
        }
        if (dismissal_handler_) {
            dismissal_handler_(reason, generation);
        }
    }

    auto presentationGeneration() const -> std::uint64_t override {
        return presentation_generation_;
    }

    int show_count = 0;
    int hide_count = 0;
    bool visible_ = false;
    bool fail_hide = false;
    std::uint64_t presentation_generation_ = 0;
    Platform::Window* parent_ = nullptr;
    Platform::View* content_ = nullptr;
    Rectd anchor_{};
    Sized size_{};
    PopupOptions options_{};
    DismissalHandler dismissal_handler_;
    std::function<void()> show_callback;
    std::function<void()> hide_callback;

  private:
    std::shared_ptr<PopupLifetime> lifetime_;
};

class MenuTestBezierCurveControl final : public BezierCurveControl {
  public:
    MenuTestBezierCurveControl(
        std::shared_ptr<BezierValueCurve> curve,
        std::shared_ptr<PopupLifetime> lifetime
    )
        : BezierCurveControl(std::move(curve)), lifetime_(std::move(lifetime)) {}

    int factory_calls = 0;
    MenuPopup* menu = nullptr;
    FakePlatformPopup* fake = nullptr;
    std::function<void()> on_show;
    std::function<void()> on_hide;

  protected:
    auto makeContextMenu(
        Window& parent,
        std::vector<PopupItem> items,
        const Rectd& anchor,
        const Sized& size,
        const MenuPopupLayout& layout,
        const PopupOptions& options
    ) -> std::unique_ptr<MenuPopup> override {
        ++factory_calls;
        auto backend = std::make_unique<FakePlatformPopup>(lifetime_);
        fake = backend.get();
        fake->show_callback = on_show;
        fake->hide_callback = on_hide;
        auto result = std::make_unique<
            MenuPopup>(parent, std::move(items), anchor, size, layout, options, std::move(backend));
        menu = result.get();
        return result;
    }

  private:
    std::shared_ptr<PopupLifetime> lifetime_;
};

auto makeMenuWindow(const std::string& tag) -> Window* {
    auto& app = App::instance();
    REQUIRE(app.getWindow(tag) == nullptr);
    Window* window = app.addWindow(tag, "Grain Bezier Menu Test", Recti{40, 60, 320, 240});
    REQUIRE(window != nullptr);
    return window;
}

#if defined(__APPLE__) && defined(__MACH__)
auto rgbPixel(const Image& image, Vec2d point) -> std::array<int, 3> {
    const auto x = static_cast<std::uint32_t>(
        std::clamp(static_cast<int>(std::lround(point.x)), 0, static_cast<int>(image.width()) - 1)
    );
    const auto y = static_cast<std::uint32_t>(
        std::clamp(static_cast<int>(std::lround(point.y)), 0, static_cast<int>(image.height()) - 1)
    );
    return {
        image.pixel<std::uint8_t>(x, y, 0),
        image.pixel<std::uint8_t>(x, y, 1),
        image.pixel<std::uint8_t>(x, y, 2)
    };
}

void requireColor(const std::array<int, 3>& actual, const std::array<int, 3>& expected) {
    CHECK(std::abs(actual[0] - expected[0]) < 45);
    CHECK(std::abs(actual[1] - expected[1]) < 45);
    CHECK(std::abs(actual[2] - expected[2]) < 45);
}
#endif

} // namespace

TEST_CASE(
    "BezierCurveControl defaults shared ownership and finite geometry",
    "[BezierCurveControl]"
) {
    InspectableBezierCurveControl control;
    control.layoutSizing();
    CHECK(control.intrinsicSize().width == Catch::Approx(320.0));
    CHECK(control.intrinsicSize().height == Catch::Approx(200.0));
    CHECK(control.canGetFocus());
    CHECK(control.accessibilityRole() == AccessibilityRole::Group);
    CHECK(control.bezierValueCurve() == nullptr);
    CHECK(control.selectedPointsCount() == 0);
    CHECK(control.selectedPointIndex() == -1);
    CHECK_FALSE(control.interactionActive());
    requireRange(control.range(), -0.2, 1.2, -0.2, 1.2);

    control.layoutPositioning(Rectd{10.0, 20.0, 140.0, 140.0});
    requirePoint(control.posToView({0.0, 0.0}), {30.0, 140.0});
    requirePoint(control.posToView({1.0, 1.0}), {130.0, 40.0});
    requirePoint(control.posFromView({30.0, 140.0}), {0.0, 0.0});
    requirePoint(control.deltaFromView({14.0, -14.0}), {0.14, 0.14});

    int curve_changes = 0;
    auto connection = control.curveChanged.connect([&] { ++curve_changes; });
    auto curve = makeLinearCurve({{0.0, 0.0}, {0.5, 0.5}, {1.0, 1.0}});
    CHECK(control.setBezierValueCurve(curve));
    CHECK(control.bezierValueCurve() == curve);
    CHECK(curve_changes == 1);
    CHECK_FALSE(control.setBezierValueCurve(curve));
    requirePoint(control.pointPosition(1), {80.0, 90.0});

    BezierCurveControl::Part part = BezierCurveControl::Part::None;
    CHECK(control.pointIndexAtPos(control.pointPosition(1), &part) == 1);
    CHECK(part == BezierCurveControl::Part::Point);
    CHECK(control.setBezierValueCurve(nullptr));
    CHECK(curve_changes == 2);
    CHECK(control.bezierValueCurve() == nullptr);

    control.layoutPositioning(Rectd{1e308, 0.0, 1e308, 140.0});
    CHECK(control.curveRect() == Rectd{});
    requirePoint(control.posToView({0.0, 0.0}), {});
    requirePoint(control.posFromView({0.0, 0.0}), {});
}

TEST_CASE(
    "BezierCurveControl style and range changes are sanitized and no-op aware",
    "[BezierCurveControl][Style]"
) {
    BezierCurveControl control;
    auto metrics = control.bezierCurveStyle();
    metrics.curve_width = std::numeric_limits<double>::quiet_NaN();
    metrics.control_line_width = -2.0;
    metrics.point_radius = std::numeric_limits<double>::infinity();
    metrics.keyboard_height = -1.0;
    metrics.grid_visible = false;
    CHECK(control.setBezierCurveStyle(metrics));
    CHECK(control.bezierCurveStyle().curve_width == 0.0);
    CHECK(control.bezierCurveStyle().control_line_width == 0.0);
    CHECK(control.bezierCurveStyle().point_radius == 0.0);
    CHECK(control.bezierCurveStyle().keyboard_height == 0.0);
    CHECK_FALSE(control.bezierCurveStyle().grid_visible);
    CHECK_FALSE(control.setBezierCurveStyle(metrics));

    control.setShowKeyboard(true);
    CHECK(control.showKeyboard());
    control.setShowKeyboard(false);
    CHECK_FALSE(control.showKeyboard());

    CHECK(control.setRange(1.0, -1.0, 2.0, -2.0));
    requireRange(control.range(), -1.0, 1.0, -2.0, 2.0);
    int viewport_changes = 0;
    auto connection = control.viewportChanged.connect([&] { ++viewport_changes; });
    CHECK_FALSE(control.setRange(-1.0, 1.0, -2.0, 2.0));
    CHECK(control.zoomIn());
    requireRange(control.range(), -0.5, 0.5, -1.0, 1.0);
    CHECK(control.zoomOut());
    requireRange(control.range(), -1.0, 1.0, -2.0, 2.0);
    CHECK(control.scrollBy({0.5, -1.0}));
    requireRange(control.range(), -0.5, 1.5, -3.0, 1.0);
    CHECK(viewport_changes == 3);

    CHECK_FALSE(control.setRange(0.0, 0.0, -1.0, 1.0));
    CHECK_FALSE(control.setRange(std::numeric_limits<double>::quiet_NaN(), 1.0, -1.0, 1.0));
    CHECK_FALSE(control.scrollBy({std::numeric_limits<double>::infinity(), 0.0}));
    CHECK(viewport_changes == 3);
}

TEST_CASE(
    "BezierCurveControl fit and public editing emit actual changes",
    "[BezierCurveControl][Editing]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 2.0}, {2.0, 0.0}});
    BezierCurveControl control{curve};
    CHECK(control.fitToView());
    requireRange(control.range(), -0.2, 2.2, -0.2, 2.2);

    static_cast<void>(curve->mutPointAtIndex(1)->select());
    CHECK(control.fitToView());
    requireRange(control.range(), 0.99, 1.01, 1.99, 2.01);

    int curve_changes = 0;
    int selection_changes = 0;
    auto curve_connection = control.curveChanged.connect([&] { ++curve_changes; });
    auto selection_connection = control.selectionChanged.connect([&] { ++selection_changes; });
    CHECK(control.selectAllPoints());
    CHECK(control.selectedPointsCount() == 3);
    CHECK(selection_changes == 1);
    CHECK_FALSE(control.selectAllPoints());
    CHECK(selection_changes == 1);

    CHECK(control.setPointTypeOfSelectedPoints(BezierCurveControl::PointType::Smooth1));
    CHECK(curve_changes == 1);
    for (const auto& point : curve->points()) {
        CHECK(point.pointType() == BezierCurveControl::PointType::Smooth1);
    }
    CHECK_FALSE(control.setPointTypeOfSelectedPoints(BezierCurveControl::PointType::Smooth1));
    CHECK(curve_changes == 1);

    CHECK(control.alignSelectedPoints(Alignment::No));
    CHECK(curve_changes == 2);
    for (const auto& point : curve->points()) {
        CHECK(point.pos().y == Catch::Approx(0.0));
    }
    CHECK_FALSE(control.alignSelectedPoints(Alignment::No));
    CHECK(curve_changes == 2);
    CHECK_FALSE(control.flipVertical());
    CHECK(curve_changes == 2);

    CHECK(control.removeSelectedPoints() == 3);
    CHECK(curve->pointCount() == 0);
    CHECK(control.removeSelectedPoints() == 0);
    CHECK_FALSE(control.clearCurve());
}

TEST_CASE(
    "BezierCurveControl point dragging survives x crossing and exact restoration",
    "[BezierCurveControl][Mouse]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {0.5, 0.5}, {1.0, 0.0}});
    BezierCurveControl control{curve};
    control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
    int curve_changes = 0;
    auto connection = control.curveChanged.connect([&] { ++curve_changes; });

    const Vec2d origin = control.pointPosition(0);
    requirePoint(origin, {20.0, 120.0});
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
    CHECK(control.interactionActive());
    CHECK(control.selectedPointIndex() == 0);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseMove, {250.0, 120.0})));
    CHECK(control.interactionActive());
    CHECK(control.handleEvent(mouseEvent(EventType::MouseMove, origin)));
    CHECK(control.interactionActive());
    CHECK(curve_changes == 2);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseMove, origin)));
    CHECK(curve_changes == 2);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, origin)));
    CHECK_FALSE(control.interactionActive());

    REQUIRE(curve->pointCount() == 3);
    requirePoint(curve->pointAtIndex(0)->pos(), {0.0, 0.0});
    requirePoint(curve->pointAtIndex(1)->pos(), {0.5, 0.5});
    requirePoint(curve->pointAtIndex(2)->pos(), {1.0, 0.0});

    const Vec2d second_origin = control.pointPosition(1);
    CHECK(control.handleEvent(mouseEvent(
        EventType::MouseButtonDown,
        second_origin,
        MouseButton::Left,
        KeyModifiers::Shift
    )));
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, second_origin)));
    CHECK(control.selectedPointsCount() == 2);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonDown, second_origin)));
    CHECK(control.handleEvent(mouseEvent(EventType::MouseMove, second_origin + Vec2d{10.0, 10.0})));
    requirePoint(curve->pointAtIndex(0)->pos(), {0.1, -0.1});
    requirePoint(curve->pointAtIndex(1)->pos(), {0.6, 0.4});
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, second_origin)));
}

TEST_CASE(
    "BezierCurveControl tangent dragging preserves smooth coupling",
    "[BezierCurveControl][Mouse][Tangent]"
) {
    auto curve = std::make_shared<BezierValueCurve>();
    static_cast<void>(
        curve->addPoint(0.0, 0.0, -0.2, -0.2, 0.2, 0.2, BezierCurveControl::PointType::Smooth1)
    );
    static_cast<void>(
        curve->addPoint(1.0, 0.0, -0.2, 0.2, 0.2, -0.2, BezierCurveControl::PointType::Smooth1)
    );
    BezierCurveControl control{curve};
    control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});

    const Vec2d anchor = control.pointPosition(0);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonDown, anchor)));
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, anchor)));
    REQUIRE(curve->pointAtIndex(0)->isSelected());

    BezierCurveControl::Part part = BezierCurveControl::Part::None;
    Vec2d origin = control.posToView(curve->pointAtIndex(0)->rightPos());
    REQUIRE(control.pointIndexAtPos(origin, &part) == 0);
    REQUIRE(part == BezierCurveControl::Part::Right);
    const double opposite_length = curve->pointAtIndex(0)->left().length();
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
    CHECK(control.handleEvent(mouseEvent(EventType::MouseMove, {50.0, 80.0})));
    requirePoint(curve->pointAtIndex(0)->right(), {0.3, 0.4});
    CHECK(curve->pointAtIndex(0)->left().length() == Catch::Approx(opposite_length));
    CHECK(
        curve->pointAtIndex(0)->left().normalized().dot(
            curve->pointAtIndex(0)->right().normalized()
        )
        == Catch::Approx(-1.0)
    );
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, {50.0, 80.0})));

    CHECK(control.setPointTypeOfSelectedPoints(BezierCurveControl::PointType::Smooth2));
    control.refresh();
    origin = control.posToView(curve->pointAtIndex(0)->rightPos());
    const Vec2d old_right = curve->pointAtIndex(0)->right();
    REQUIRE(control.pointIndexAtPos(origin, &part) == 0);
    REQUIRE(part == BezierCurveControl::Part::Right);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
    CHECK(control.handleEvent(mouseEvent(EventType::MouseMove, origin + Vec2d{10.0, -10.0})));
    requirePoint(curve->pointAtIndex(0)->right(), old_right + Vec2d{0.1, 0.1});
    requirePoint(curve->pointAtIndex(0)->left(), -curve->pointAtIndex(0)->right());
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, origin)));
}

TEST_CASE(
    "BezierCurveControl marquee replacement and linear splitting use view geometry",
    "[BezierCurveControl][Mouse]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {0.5, 0.5}, {1.0, 0.0}});
    BezierCurveControl control{curve};
    control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
    const Vec2d first_origin = control.pointPosition(0);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonDown, first_origin)));
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, first_origin)));
    REQUIRE(control.selectedPointIndex() == 0);

    int selection_changes = 0;
    auto connection = control.selectionChanged.connect([&] { ++selection_changes; });
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonDown, {50.0, 50.0})));
    CHECK(selection_changes == 1);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseMove, {90.0, 90.0})));
    CHECK(control.selectionRect().width == Catch::Approx(40.0));
    CHECK(control.selectionRect().height == Catch::Approx(40.0));
    CHECK(control.selectedPointsCount() == 1);
    CHECK(control.selectedPointIndex() == 1);
    CHECK(selection_changes == 2);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, {90.0, 90.0})));
    CHECK(control.selectedPointIndex() == 1);

    auto linear = makeLinearCurve({{0.0, 0.0}, {1.0, 0.0}});
    BezierCurveControl split_control{linear};
    split_control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
    int curve_changes = 0;
    auto curve_connection = split_control.curveChanged.connect([&] { ++curve_changes; });
    CHECK(split_control.handleEvent(mouseEvent(EventType::MouseButtonDown, {70.0, 120.0})));
    REQUIRE(linear->pointCount() == 3);
    requirePoint(linear->pointAtIndex(1)->pos(), {0.5, 0.0});
    CHECK(linear->pointAtIndex(1)->isSelected());
    CHECK(curve_changes == 1);
    CHECK_FALSE(split_control.interactionActive());
}

TEST_CASE(
    "BezierCurveControl keyboard accessibility and disabled input",
    "[BezierCurveControl][Keyboard][Accessibility]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {0.5, 0.5}, {1.0, 0.0}});
    BezierCurveControl control{curve};
    control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});

    CHECK(control.handleEvent(keyEvent(KeyCode::A, KeyModifiers::Command)));
    CHECK(control.selectedPointsCount() == 3);
    CHECK(control.handleEvent(keyEvent(KeyCode::Num2)));
    CHECK(curve->pointAtIndex(0)->pointType() == BezierCurveControl::PointType::Corner);
    CHECK(control.handleEvent(keyEvent(KeyCode::Num3)));
    CHECK(curve->pointAtIndex(0)->pointType() == BezierCurveControl::PointType::Smooth1);
    CHECK(control.handleEvent(keyEvent(KeyCode::Num5)));
    CHECK(curve->pointAtIndex(0)->pointType() == BezierCurveControl::PointType::Right);
    CHECK(control.handleEvent(keyEvent(KeyCode::Num6)));
    CHECK(curve->pointAtIndex(0)->pointType() == BezierCurveControl::PointType::Left);
    CHECK(control.handleEvent(keyEvent(KeyCode::Delete)));
    CHECK(curve->pointCount() == 0);

    static_cast<void>(curve->addLinearPoint(0.0, 0.0));
    static_cast<void>(curve->addLinearPoint(0.5, 0.5));
    static_cast<void>(curve->addLinearPoint(1.0, 0.0));
    control.refresh();
    const double old_min_x = control.range().min_x_;
    CHECK(control.handleEvent(keyEvent(KeyCode::Right)));
    CHECK(control.range().min_x_ == Catch::Approx(old_min_x + 0.7));
    const double old_width = control.range().width();
    CHECK(control.handleEvent(keyEvent(KeyCode::Unknown, KeyModifiers::None, U'+')));
    CHECK(control.range().width() == Catch::Approx(old_width * 0.5));
    CHECK(control.handleEvent(keyEvent(KeyCode::Unknown, KeyModifiers::None, U'-')));
    CHECK(control.range().width() == Catch::Approx(old_width));

    const auto info = control.accessibilityInfo();
    CHECK(info.role == AccessibilityRole::Group);
    CHECK(info.value != nullptr);
    CHECK(info.value->find("Points 3") != std::string::npos);
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::SelectAll));
    CHECK(control.performAccessibilityAction(AccessibilityAction::SelectAll));
    CHECK(control.selectedPointsCount() == 3);
    CHECK(control.performAccessibilityAction(AccessibilityAction::Clear));
    CHECK(control.selectedPointsCount() == 0);

    REQUIRE(control.setRange(-0.2, 1.2, -0.2, 1.2));
    const Vec2d origin = control.pointPosition(0);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
    CHECK(control.interactionActive());
    CHECK(control.performAccessibilityAction(AccessibilityAction::Cancel));
    CHECK_FALSE(control.interactionActive());
    CHECK_FALSE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, origin)));
    CHECK_FALSE(
        control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin, MouseButton::Right))
    );
    CHECK_FALSE(control.performAccessibilityAction(AccessibilityAction::ShowMenu));

    control.setEnabled(false);
    CHECK_FALSE(control.handleEvent(keyEvent(KeyCode::A, KeyModifiers::Command)));
    CHECK_FALSE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
    CHECK_FALSE(control.performAccessibilityAction(AccessibilityAction::SelectAll));
    control.setEnabled(true);
    control.setVisible(false);
    CHECK_FALSE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
}

TEST_CASE(
    "BezierCurveControl callback exceptions clean up interaction",
    "[BezierCurveControl][Notifications]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 0.0}});
    BezierCurveControl control{curve};
    control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
    auto curve_connection
        = control.curveChanged.connect([&] { throw std::runtime_error("curve"); });

    const Vec2d origin = control.pointPosition(0);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
    CHECK(control.interactionActive());
    CHECK_THROWS_AS(
        control.handleEvent(mouseEvent(EventType::MouseMove, origin + Vec2d{10.0, 0.0})),
        std::runtime_error
    );
    CHECK_FALSE(control.interactionActive());
    curve_connection.disconnect();

    auto selection_connection
        = control.selectionChanged.connect([&] { throw std::runtime_error("selection"); });
    const Vec2d second_origin = control.pointPosition(1);
    CHECK_THROWS_AS(
        control.handleEvent(mouseEvent(EventType::MouseButtonDown, second_origin)),
        std::runtime_error
    );
    CHECK_FALSE(control.interactionActive());
}

#if defined(__APPLE__) && defined(__MACH__)
TEST_CASE(
    "BezierCurveControl renders portable colors points and disabled state",
    "[BezierCurveControl][Rendering]"
) {
    Image image;
    REQUIRE(image.create(160, 160, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    auto curve = std::make_shared<BezierValueCurve>();
    static_cast<void>(curve->addLinearPoint(0.0, 0.0));
    static_cast<void>(
        curve->addPoint(1.0, 1.0, 0.0, 0.0, 0.0, 0.0, BezierCurveControl::PointType::Corner)
    );
    BezierCurveControl control{curve};
    control.layoutPositioning(Rectd{0.0, 0.0, 160.0, 160.0});
    auto visual = control.style();
    visual.visual.border_width = 0.0;
    visual.visual.normal.background = Color{0.0F, 0.0F, 0.2F, 1.0F};
    visual.visual.normal.foreground = Color{1.0F, 1.0F, 0.0F, 1.0F};
    visual.visual.disabled = visual.visual.normal;
    visual.visual.disabled.foreground = Color{0.4F, 0.4F, 0.4F, 1.0F};
    control.setStyle(visual);
    auto metrics = control.bezierCurveStyle();
    metrics.grid_visible = false;
    metrics.curve_width = 2.0;
    metrics.point_radius = 5.0;
    metrics.selected_point_radius = 5.0;
    metrics.point_colors[0] = Color{1.0F, 0.0F, 0.0F, 1.0F};
    metrics.point_colors[1] = Color{0.0F, 1.0F, 0.0F, 1.0F};
    REQUIRE(control.setBezierCurveStyle(metrics));

    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 160.0, 160.0});
    control.draw(*gc, Rectd{0.0, 0.0, 160.0, 160.0});
    requireColor(rgbPixel(image, control.pointPosition(0)), {255, 0, 0});
    requireColor(rgbPixel(image, control.pointPosition(1)), {0, 255, 0});
    requireColor(rgbPixel(image, {80.0, 80.0}), {255, 255, 0});

    control.setEnabled(false);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 160.0, 160.0});
    control.draw(*gc, Rectd{0.0, 0.0, 160.0, 160.0});
    requireColor(rgbPixel(image, control.pointPosition(0)), {102, 102, 102});

    control.setShowKeyboard(true);
    CHECK_NOTHROW(control.draw(*gc, Rectd{0.0, 0.0, 160.0, 160.0}));
    BezierCurveControl empty;
    empty.layoutPositioning(Rectd{0.0, 0.0, 160.0, 160.0});
    CHECK_NOTHROW(empty.draw(*gc, Rectd{0.0, 0.0, 160.0, 160.0}));
}
#endif

TEST_CASE(
    "BezierCurveControl fit ignores nonexistent endpoint handles",
    "[BezierCurveControl][Editing]"
) {
    auto curve = std::make_shared<BezierValueCurve>();
    static_cast<void>(
        curve->addPoint(100.0, 100.0, 0.0, 0.0, 0.0, 0.0, BezierCurveControl::PointType::Smooth1)
    );
    static_cast<void>(
        curve->addPoint(200.0, 200.0, 0.0, 0.0, 0.0, 0.0, BezierCurveControl::PointType::Smooth1)
    );
    BezierCurveControl control{curve};
    CHECK(control.fitToView());
    requireRange(control.range(), 90.0, 210.0, 90.0, 210.0);
}

TEST_CASE(
    "BezierCurveControl refresh cancels every obsolete drag",
    "[BezierCurveControl][Mouse][Refresh]"
) {
    SECTION("point") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        BezierCurveControl control{curve};
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        const Vec2d origin = control.pointPosition(0);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
        REQUIRE(control.interactionActive());
        curve->clear();
        static_cast<void>(curve->addLinearPoint(0.2, 0.2));
        static_cast<void>(curve->addLinearPoint(0.8, 0.8));
        control.refresh();
        CHECK_FALSE(control.interactionActive());
        const Vec2d before = curve->pointAtIndex(0)->pos();
        CHECK_FALSE(
            control.handleEvent(mouseEvent(EventType::MouseMove, origin + Vec2d{20.0, 20.0}))
        );
        requirePoint(curve->pointAtIndex(0)->pos(), before);
    }

    SECTION("tangent") {
        auto curve = std::make_shared<BezierValueCurve>();
        static_cast<void>(
            curve->addPoint(0.0, 0.0, -0.2, 0.0, 0.2, 0.2, BezierCurveControl::PointType::Smooth1)
        );
        static_cast<void>(
            curve->addPoint(1.0, 1.0, -0.2, -0.2, 0.2, 0.0, BezierCurveControl::PointType::Smooth1)
        );
        BezierCurveControl control{curve};
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        REQUIRE(control.selectAllPoints());
        const Vec2d origin = control.posToView(curve->pointAtIndex(0)->rightPos());
        BezierCurveControl::Part part = BezierCurveControl::Part::None;
        REQUIRE(control.pointIndexAtPos(origin, &part) == 0);
        REQUIRE(part == BezierCurveControl::Part::Right);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
        REQUIRE(control.interactionActive());
        curve->clear();
        static_cast<void>(curve->addLinearPoint(0.2, 0.2));
        static_cast<void>(curve->addLinearPoint(0.8, 0.8));
        control.refresh();
        CHECK_FALSE(control.interactionActive());
        const Vec2d before = curve->pointAtIndex(0)->pos();
        CHECK_FALSE(
            control.handleEvent(mouseEvent(EventType::MouseMove, origin + Vec2d{20.0, 20.0}))
        );
        requirePoint(curve->pointAtIndex(0)->pos(), before);
        CHECK(curve->pointAtIndex(0)->pointType() == BezierCurveControl::PointType::Linear);
    }

    SECTION("marquee") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {0.5, 0.5}, {1.0, 1.0}});
        BezierCurveControl control{curve};
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, {5.0, 5.0})));
        REQUIRE(control.interactionActive());
        curve->clear();
        static_cast<void>(curve->addLinearPoint(0.2, 0.2));
        static_cast<void>(curve->addLinearPoint(0.8, 0.8));
        control.refresh();
        CHECK_FALSE(control.interactionActive());
        CHECK_FALSE(control.handleEvent(mouseEvent(EventType::MouseMove, {100.0, 100.0})));
        CHECK(control.selectedPointsCount() == 0);
        REQUIRE(curve->pointCount() == 2);
        requirePoint(curve->pointAtIndex(0)->pos(), {0.2, 0.2});
        requirePoint(curve->pointAtIndex(1)->pos(), {0.8, 0.8});
    }

    SECTION("zoom") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        BezierCurveControl control{curve};
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        REQUIRE(control.handleEvent(mouseEvent(
            EventType::MouseButtonDown,
            {70.0, 70.0},
            MouseButton::Left,
            KeyModifiers::Alt
        )));
        REQUIRE(control.interactionActive());
        curve->clear();
        static_cast<void>(curve->addLinearPoint(0.2, 0.2));
        static_cast<void>(curve->addLinearPoint(0.8, 0.8));
        control.refresh();
        CHECK_FALSE(control.interactionActive());
        const Boundsd before = control.range();
        CHECK_FALSE(control.handleEvent(
            mouseEvent(EventType::MouseMove, {100.0, 100.0}, MouseButton::Left, KeyModifiers::Alt)
        ));
        CHECK(control.range() == before);
    }
}

TEST_CASE(
    "BezierCurveControl collapsed marquees restore remembered selection",
    "[BezierCurveControl][Mouse][Selection]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {0.5, 0.5}, {1.0, 1.0}});
    BezierCurveControl control{curve};
    control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
    REQUIRE(control.selectAllPoints());
    REQUIRE(control.deselectAllPoints());
    static_cast<void>(curve->mutPointAtIndex(1)->select());
    control.refresh();
    REQUIRE(control.selectedPointIndex() == 1);

    CHECK(control.handleEvent(
        mouseEvent(EventType::MouseButtonDown, {5.0, 5.0}, MouseButton::Left, KeyModifiers::Shift)
    ));
    CHECK(control.handleEvent(mouseEvent(EventType::MouseMove, {40.0, 140.0})));
    CHECK(control.selectedPointsCount() == 2);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseMove, {5.0, 5.0})));
    CHECK(control.selectionRect().width == Catch::Approx(0.0));
    CHECK(control.selectionRect().height == Catch::Approx(0.0));
    CHECK(control.selectedPointsCount() == 1);
    CHECK(control.selectedPointIndex() == 1);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, {5.0, 5.0})));

    REQUIRE(control.deselectAllPoints());
    static_cast<void>(curve->mutPointAtIndex(1)->select());
    control.refresh();
    CHECK(control.handleEvent(mouseEvent(
        EventType::MouseButtonDown,
        {40.0, 139.0},
        MouseButton::Left,
        KeyModifiers::Shift
    )));
    CHECK(control.handleEvent(mouseEvent(EventType::MouseMove, {5.0, 5.0})));
    CHECK(control.selectedPointsCount() == 2);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseMove, {40.0, 139.0})));
    CHECK(control.selectedPointsCount() == 1);
    CHECK(control.selectedPointIndex() == 1);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, {40.0, 139.0})));
}

TEST_CASE(
    "BezierCurveControl interaction accessibility transitions are not silent",
    "[BezierCurveControl][Accessibility][Notifications]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 0.0}});
    BezierCurveControl control{curve};
    control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
    int notifications = 0;
    auto accessibility_connection = control.accessibilityChanged.connect([&] { ++notifications; });
    const Vec2d origin = control.pointPosition(0);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
    CHECK(control.interactionActive());
    CHECK(notifications == 1);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseMove, origin)));
    CHECK(notifications == 1);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, origin)));
    CHECK_FALSE(control.interactionActive());
    CHECK(notifications == 2);
    CHECK_FALSE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, origin)));
    CHECK(notifications == 2);
    accessibility_connection.disconnect();

    std::vector<bool> active_states;
    auto state_connection = control.accessibilityChanged.connect([&] {
        active_states.push_back(control.accessibilityInfo().active);
    });
    auto curve_connection
        = control.curveChanged.connect([&] { throw std::runtime_error("curve"); });
    const Vec2d second_origin = control.pointPosition(1);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonDown, second_origin)));
    CHECK_THROWS_AS(
        control.handleEvent(mouseEvent(EventType::MouseMove, second_origin + Vec2d{10.0, 0.0})),
        std::runtime_error
    );
    CHECK_FALSE(control.interactionActive());
    REQUIRE_FALSE(active_states.empty());
    CHECK_FALSE(active_states.back());
    CHECK_FALSE(control.accessibilityInfo().active);
}

TEST_CASE(
    "BezierCurveControl no-op operations preserve active drags and notifications",
    "[BezierCurveControl][Accessibility][Notifications]"
) {
    auto check_no_ops = [](BezierCurveControl& control,
                           const std::shared_ptr<BezierValueCurve>& curve,
                           BezierCurveControl::PointType point_type,
                           int& notifications,
                           bool has_selection) {
        REQUIRE(control.interactionActive());
        REQUIRE(notifications == 1);
        CHECK_FALSE(control.setRange(0.0, 0.0, -1.0, 1.0));
        CHECK(control.interactionActive());
        CHECK(notifications == 1);
        CHECK_FALSE(control.setRange(
            control.range().min_x_,
            control.range().max_x_,
            control.range().min_y_,
            control.range().max_y_
        ));
        CHECK_FALSE(control.scrollBy({0.0, 0.0}));
        CHECK_FALSE(control.setBezierValueCurve(curve));
        CHECK_FALSE(control.setPointTypeOfSelectedPoints(point_type));
        CHECK_FALSE(control.flipVertical());
        CHECK_FALSE(control.alignSelectedPoints(Alignment::No));
        CHECK_FALSE(control.splitSegment(0, std::numeric_limits<double>::denorm_min()));
        if (!has_selection) {
            CHECK(control.removeSelectedPoints() == 0);
            CHECK_FALSE(control.deselectAllPoints());
        }
        CHECK(control.interactionActive());
        CHECK(notifications == 1);
        CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, {0.0, 0.0})));
        CHECK_FALSE(control.interactionActive());
        CHECK(notifications == 2);
        CHECK_FALSE(control.accessibilityInfo().active);
    };

    SECTION("point") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 0.0}});
        BezierCurveControl control{curve};
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        int notifications = 0;
        auto connection = control.accessibilityChanged.connect([&] { ++notifications; });
        REQUIRE(
            control.handleEvent(mouseEvent(EventType::MouseButtonDown, control.pointPosition(0)))
        );
        check_no_ops(control, curve, BezierCurveControl::PointType::Linear, notifications, true);
    }

    SECTION("tangent") {
        auto curve = std::make_shared<BezierValueCurve>();
        static_cast<void>(
            curve->addPoint(0.0, 0.0, -0.2, 0.0, 0.2, 0.0, BezierCurveControl::PointType::Smooth1)
        );
        static_cast<void>(
            curve->addPoint(1.0, 0.0, -0.2, 0.0, 0.2, 0.0, BezierCurveControl::PointType::Smooth1)
        );
        BezierCurveControl control{curve};
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        REQUIRE(control.selectAllPoints());
        int notifications = 0;
        auto connection = control.accessibilityChanged.connect([&] { ++notifications; });
        const Vec2d origin = control.posToView(curve->pointAtIndex(0)->rightPos());
        BezierCurveControl::Part part = BezierCurveControl::Part::None;
        REQUIRE(control.pointIndexAtPos(origin, &part) == 0);
        REQUIRE(part == BezierCurveControl::Part::Right);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
        check_no_ops(control, curve, BezierCurveControl::PointType::Smooth1, notifications, true);
    }

    SECTION("marquee") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 0.0}});
        BezierCurveControl control{curve};
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        int notifications = 0;
        auto connection = control.accessibilityChanged.connect([&] { ++notifications; });
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, {5.0, 5.0})));
        check_no_ops(control, curve, BezierCurveControl::PointType::Linear, notifications, false);
    }

    SECTION("zoom") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 0.0}});
        BezierCurveControl control{curve};
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        int notifications = 0;
        auto connection = control.accessibilityChanged.connect([&] { ++notifications; });
        REQUIRE(control.handleEvent(mouseEvent(
            EventType::MouseButtonDown,
            {70.0, 70.0},
            MouseButton::Left,
            KeyModifiers::Alt
        )));
        check_no_ops(control, curve, BezierCurveControl::PointType::Linear, notifications, false);
    }
}

TEST_CASE(
    "BezierCurveControl rejected splits preserve selection and active drags",
    "[BezierCurveControl][Editing][Split]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 0.0}});
    BezierCurveControl control{curve};
    control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
    const Vec2d origin = control.pointPosition(0);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
    REQUIRE(control.interactionActive());
    const auto selection_before = control.selectedPointsCount();
    const Vec2d position_before = curve->pointAtIndex(0)->pos();
    CHECK_FALSE(control.splitSegment(0, std::numeric_limits<double>::denorm_min()));
    CHECK(control.interactionActive());
    CHECK(control.selectedPointsCount() == selection_before);
    requirePoint(curve->pointAtIndex(0)->pos(), position_before);
    CHECK_FALSE(control.splitSegment(0, std::nextafter(1.0, 0.0)));
    CHECK(control.interactionActive());
    CHECK(control.selectedPointsCount() == selection_before);
    requirePoint(curve->pointAtIndex(0)->pos(), position_before);
    CHECK(curve->pointCount() == 2);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, origin)));
}

TEST_CASE(
    "BezierCurveControl overflow and hostless menu cancellation are safe",
    "[BezierCurveControl][Geometry][Menu]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 0.0}});
    BezierCurveControl control{curve};
    control.layoutPositioning(Rectd{0.0, 0.0, 1.0, 1.0});
    REQUIRE(control.setRange(-std::numeric_limits<double>::max(), 0.0, -1.0, 1.0));
    requirePoint(control.deltaFromView({2.0, 0.0}), {});

    control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
    REQUIRE(control.setRange(-0.2, 1.2, -0.2, 1.2));
    const Vec2d origin = control.pointPosition(0);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
    REQUIRE(control.interactionActive());
    CHECK_FALSE(control.performAccessibilityAction(AccessibilityAction::ShowMenu));
    CHECK_FALSE(control.interactionActive());

    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
    REQUIRE(control.interactionActive());
    CHECK_FALSE(
        control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin, MouseButton::Right))
    );
    CHECK_FALSE(control.interactionActive());
}

TEST_CASE(
    "BezierCurveControl defers menu destruction during legacy activation",
    "[BezierCurveControl][Menu][Lifetime]"
) {
    SECTION("disable from curve callback") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        auto lifetime = std::make_shared<PopupLifetime>();
        Window* window = makeMenuWindow("bezier-menu-disable-test");
        auto& control = window->rootView().addChild<MenuTestBezierCurveControl>(curve, lifetime);
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        REQUIRE(control.performAccessibilityAction(AccessibilityAction::ShowMenu));
        REQUIRE(control.menu != nullptr);
        REQUIRE(control.menu->isVisible());

        bool callback_ran = false;
        auto connection = control.curveChanged.connect([&] {
            if (callback_ran) {
                return;
            }
            callback_ran = true;
            control.setEnabled(false);
            REQUIRE(control.menu != nullptr);
            CHECK(control.menu->isLegacyActivationActive());
            CHECK(lifetime->destructions == 0);
        });
        control.menu->contentView().handleKeyEvent(keyEvent(KeyCode::Down));
        control.menu->contentView().handleKeyEvent(keyEvent(KeyCode::Enter));

        REQUIRE(callback_ran);
        CHECK_FALSE(control.enabled());
        REQUIRE(control.menu != nullptr);
        CHECK_FALSE(control.menu->isLegacyActivationActive());
        CHECK_FALSE(control.menu->isVisible());
        CHECK(lifetime->destructions == 0);
        control.refresh();
        CHECK(lifetime->destructions == 1);
    }

    SECTION("replace model from curve callback") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        auto replacement = makeLinearCurve({{0.0, 2.0}, {1.0, 3.0}});
        auto lifetime = std::make_shared<PopupLifetime>();
        Window* window = makeMenuWindow("bezier-menu-replace-test");
        auto& control = window->rootView().addChild<MenuTestBezierCurveControl>(curve, lifetime);
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        REQUIRE(control.performAccessibilityAction(AccessibilityAction::ShowMenu));
        REQUIRE(control.menu != nullptr);
        REQUIRE(control.menu->isVisible());

        bool callback_ran = false;
        auto connection = control.curveChanged.connect([&] {
            if (callback_ran) {
                return;
            }
            callback_ran = true;
            CHECK(control.setBezierValueCurve(replacement));
            REQUIRE(control.menu != nullptr);
            CHECK(control.menu->isLegacyActivationActive());
            CHECK(lifetime->destructions == 0);
        });
        control.menu->contentView().handleKeyEvent(keyEvent(KeyCode::Down));
        control.menu->contentView().handleKeyEvent(keyEvent(KeyCode::Enter));

        REQUIRE(callback_ran);
        CHECK(control.bezierValueCurve() == replacement);
        REQUIRE(control.menu != nullptr);
        CHECK_FALSE(control.menu->isLegacyActivationActive());
        CHECK_FALSE(control.menu->isVisible());
        CHECK(lifetime->destructions == 0);
        control.refresh();
        CHECK(lifetime->destructions == 1);
    }

    SECTION("reentrant Show Menu from curve callback") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        auto lifetime = std::make_shared<PopupLifetime>();
        Window* window = makeMenuWindow("bezier-menu-reentrant-show-test");
        auto& control = window->rootView().addChild<MenuTestBezierCurveControl>(curve, lifetime);
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        REQUIRE(control.performAccessibilityAction(AccessibilityAction::ShowMenu));
        REQUIRE(control.menu != nullptr);
        REQUIRE(control.menu->isVisible());

        bool callback_ran = false;
        auto connection = control.curveChanged.connect([&] {
            if (callback_ran) {
                return;
            }
            callback_ran = true;
            CHECK_FALSE(control.performAccessibilityAction(AccessibilityAction::ShowMenu));
            CHECK(control.factory_calls == 1);
            REQUIRE(control.menu != nullptr);
            CHECK(control.menu->isLegacyActivationActive());
            CHECK(lifetime->destructions == 0);
        });
        control.menu->contentView().handleKeyEvent(keyEvent(KeyCode::Down));
        control.menu->contentView().handleKeyEvent(keyEvent(KeyCode::Enter));

        REQUIRE(callback_ran);
        CHECK(control.factory_calls == 1);
        REQUIRE(control.menu != nullptr);
        CHECK_FALSE(control.menu->isLegacyActivationActive());
        CHECK_FALSE(control.menu->isVisible());
        CHECK(lifetime->destructions == 0);
        control.refresh();
        CHECK(lifetime->destructions == 1);
    }

    SECTION("reentrant Show Menu during presentation") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        auto lifetime = std::make_shared<PopupLifetime>();
        Window* window = makeMenuWindow("bezier-menu-presentation-test");
        auto& control = window->rootView().addChild<MenuTestBezierCurveControl>(curve, lifetime);
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});

        bool callback_ran = false;
        control.on_show = [&] {
            if (callback_ran) {
                return;
            }
            callback_ran = true;
            REQUIRE(control.menu != nullptr);
            CHECK(control.menu->isPresentationActive());
            CHECK_FALSE(control.performAccessibilityAction(AccessibilityAction::ShowMenu));
            CHECK(control.factory_calls == 1);
            CHECK(control.menu->isPresentationActive());
            CHECK(control.menu->isVisible());
            CHECK(lifetime->destructions == 0);
        };
        CHECK_FALSE(control.performAccessibilityAction(AccessibilityAction::ShowMenu));

        REQUIRE(callback_ran);
        CHECK(control.factory_calls == 1);
        CHECK(lifetime->destructions == 1);
        control.refresh();
        CHECK(lifetime->destructions == 1);
    }

    SECTION("refresh during presentation") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        auto lifetime = std::make_shared<PopupLifetime>();
        Window* window = makeMenuWindow("bezier-menu-refresh-presentation-test");
        auto& control = window->rootView().addChild<MenuTestBezierCurveControl>(curve, lifetime);
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});

        bool callback_ran = false;
        control.on_show = [&] {
            if (callback_ran) {
                return;
            }
            callback_ran = true;
            REQUIRE(control.menu != nullptr);
            CHECK(control.menu->isPresentationActive());
            control.refresh();
            CHECK(control.menu->isPresentationActive());
            CHECK(control.menu->isVisible());
            CHECK(lifetime->destructions == 0);
        };
        CHECK_FALSE(control.performAccessibilityAction(AccessibilityAction::ShowMenu));

        REQUIRE(callback_ran);
        REQUIRE(control.menu != nullptr);
        CHECK_FALSE(control.menu->isPresentationActive());
        CHECK_FALSE(control.menu->isVisible());
        CHECK(lifetime->destructions == 0);
        CHECK(control.setBezierValueCurve(nullptr));
        CHECK(lifetime->destructions == 1);
    }
}

TEST_CASE(
    "BezierCurveControl finishes menu cleanup after backend callbacks unwind",
    "[BezierCurveControl][Menu][Lifetime]"
) {
    SECTION("model replacement from synchronous hide callback") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        auto replacement = makeLinearCurve({{0.0, 2.0}, {1.0, 3.0}});
        auto lifetime = std::make_shared<PopupLifetime>();
        Window* window = makeMenuWindow("bezier-menu-hide-callback-test");
        auto& control = window->rootView().addChild<MenuTestBezierCurveControl>(curve, lifetime);
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        REQUIRE(control.performAccessibilityAction(AccessibilityAction::ShowMenu));
        REQUIRE(control.menu != nullptr);
        REQUIRE(control.fake != nullptr);
        MenuPopup* old_menu = control.menu;
        FakePlatformPopup* old_fake = control.fake;

        bool callback_ran = false;
        old_fake->hide_callback = [&] {
            callback_ran = true;
            CHECK(old_menu->isPresentationActive());
            CHECK(old_fake->hide_count == 1);
            CHECK_FALSE(old_fake->visible_);
            CHECK(lifetime->destructions == 0);
            CHECK(control.setBezierValueCurve(replacement));
            CHECK(control.bezierValueCurve() == replacement);
            CHECK(lifetime->destructions == 0);
        };

        control.refresh();

        REQUIRE(callback_ran);
        CHECK(control.bezierValueCurve() == replacement);
        CHECK(lifetime->destructions == 1);
    }

    SECTION("native dismissal defers model replacement from focusLost") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        auto replacement = makeLinearCurve({{0.0, 2.0}, {1.0, 3.0}});
        auto lifetime = std::make_shared<PopupLifetime>();
        Window* window = makeMenuWindow("bezier-menu-native-focus-test");
        auto& control = window->rootView().addChild<MenuTestBezierCurveControl>(curve, lifetime);
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        REQUIRE(control.performAccessibilityAction(AccessibilityAction::ShowMenu));
        REQUIRE(control.menu != nullptr);
        REQUIRE(control.fake != nullptr);
        UIElement* focused = control.menu->contentView().focusedElement();
        REQUIRE(focused != nullptr);

        bool callback_ran = false;
        auto focus_connection = focused->focusLost.connect([&] {
            callback_ran = true;
            CHECK(control.menu->isPresentationActive());
            CHECK(lifetime->destructions == 0);
            CHECK(control.setBezierValueCurve(replacement));
            CHECK(control.bezierValueCurve() == replacement);
            CHECK(lifetime->destructions == 0);
        });

        control.fake->simulateNativeDismiss(
            PopupCloseReason::OutsideClick,
            control.fake->presentation_generation_
        );

        REQUIRE(callback_ran);
        CHECK(control.bezierValueCurve() == replacement);
        REQUIRE(control.menu != nullptr);
        CHECK_FALSE(control.menu->isPresentationActive());
        CHECK_FALSE(control.menu->isVisible());
        CHECK(lifetime->destructions == 0);
        focus_connection.disconnect();
        control.refresh();
        CHECK(lifetime->destructions == 1);
    }

    SECTION("failed hide does not recursively service a newer refresh") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        auto lifetime = std::make_shared<PopupLifetime>();
        Window* window = makeMenuWindow("bezier-menu-failed-hide-test");
        auto& control = window->rootView().addChild<MenuTestBezierCurveControl>(curve, lifetime);
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        REQUIRE(control.performAccessibilityAction(AccessibilityAction::ShowMenu));
        REQUIRE(control.menu != nullptr);
        REQUIRE(control.fake != nullptr);
        control.fake->fail_hide = true;

        int callback_count = 0;
        control.fake->hide_callback = [&] {
            ++callback_count;
            CHECK(control.menu->isPresentationActive());
            control.refresh();
            CHECK(lifetime->destructions == 0);
        };

        control.refresh();

        CHECK(callback_count == 1);
        CHECK(control.fake->hide_count == 1);
        CHECK(control.menu->isVisible());
        CHECK(lifetime->destructions == 0);
        control.fake->fail_hide = false;
        control.fake->hide_callback = nullptr;
        control.refresh();
        CHECK(control.fake->hide_count == 2);
        CHECK_FALSE(control.menu->isVisible());
        CHECK(control.setBezierValueCurve(nullptr));
        CHECK(lifetime->destructions == 1);
    }

    SECTION("throwing show preserves refresh cleanup and the original exception") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        auto lifetime = std::make_shared<PopupLifetime>();
        Window* window = makeMenuWindow("bezier-menu-throwing-refresh-test");
        auto& control = window->rootView().addChild<MenuTestBezierCurveControl>(curve, lifetime);
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});

        bool callback_ran = false;
        control.on_show = [&] {
            callback_ran = true;
            REQUIRE(control.menu != nullptr);
            CHECK(control.menu->isPresentationActive());
            CHECK(control.menu->isVisible());
            control.refresh();
            CHECK(control.menu->isPresentationActive());
            CHECK(control.menu->isVisible());
            CHECK(lifetime->destructions == 0);
            throw std::runtime_error("show refresh");
        };

        CHECK_THROWS_WITH(
            control.performAccessibilityAction(AccessibilityAction::ShowMenu),
            "show refresh"
        );

        REQUIRE(callback_ran);
        REQUIRE(control.menu != nullptr);
        REQUIRE(control.fake != nullptr);
        CHECK_FALSE(control.menu->isPresentationActive());
        CHECK_FALSE(control.menu->isVisible());
        CHECK(control.fake->hide_count == 1);
        CHECK(lifetime->destructions == 0);
        CHECK(control.setBezierValueCurve(nullptr));
        CHECK(lifetime->destructions == 1);
    }

    SECTION("cleanup failure preserves the original show exception") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        auto lifetime = std::make_shared<PopupLifetime>();
        Window* window = makeMenuWindow("bezier-menu-throwing-cleanup-test");
        auto& control = window->rootView().addChild<MenuTestBezierCurveControl>(curve, lifetime);
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});

        control.on_show = [&] {
            control.refresh();
            throw std::runtime_error("original show");
        };
        control.on_hide = [&] {
            CHECK(lifetime->destructions == 0);
            throw std::runtime_error("cleanup hide");
        };

        CHECK_THROWS_WITH(
            control.performAccessibilityAction(AccessibilityAction::ShowMenu),
            "original show"
        );

        REQUIRE(control.menu != nullptr);
        REQUIRE(control.fake != nullptr);
        CHECK_FALSE(control.menu->isVisible());
        CHECK(control.fake->hide_count == 1);
        CHECK(lifetime->destructions == 0);
        control.fake->hide_callback = nullptr;
        CHECK_NOTHROW(control.refresh());
        CHECK(lifetime->destructions == 0);
        CHECK(control.setBezierValueCurve(nullptr));
        CHECK(lifetime->destructions == 1);
    }

    SECTION("throwing show preserves model replacement cleanup and the original exception") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        auto replacement = makeLinearCurve({{0.0, 2.0}, {1.0, 3.0}});
        auto lifetime = std::make_shared<PopupLifetime>();
        Window* window = makeMenuWindow("bezier-menu-throwing-replacement-test");
        auto& control = window->rootView().addChild<MenuTestBezierCurveControl>(curve, lifetime);
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});

        bool callback_ran = false;
        control.on_show = [&] {
            callback_ran = true;
            REQUIRE(control.menu != nullptr);
            CHECK(control.menu->isPresentationActive());
            CHECK(control.setBezierValueCurve(replacement));
            CHECK(control.bezierValueCurve() == replacement);
            CHECK(control.menu->isVisible());
            CHECK(lifetime->destructions == 0);
            throw std::runtime_error("show replacement");
        };

        CHECK_THROWS_WITH(
            control.performAccessibilityAction(AccessibilityAction::ShowMenu),
            "show replacement"
        );

        REQUIRE(callback_ran);
        CHECK(control.bezierValueCurve() == replacement);
        CHECK(control.factory_calls == 1);
        CHECK(lifetime->destructions == 1);
        control.refresh();
        CHECK(lifetime->destructions == 1);
    }
}

TEST_CASE(
    "BezierCurveControl nonlinear click splitting uses the global hit basin",
    "[BezierCurveControl][Mouse][Split]"
) {
    auto curve = std::make_shared<BezierValueCurve>();
    static_cast<void>(curve->addPoint(
        0.0,
        0.0,
        0.0,
        0.0,
        0.78203290713829,
        2.649578125303325,
        BezierCurveControl::PointType::Corner
    ));
    static_cast<void>(curve->addPoint(
        1.0,
        0.0,
        0.7392561884708823 - 1.0,
        -2.738007264260602,
        0.0,
        0.0,
        BezierCurveControl::PointType::Corner
    ));
    BezierCurveControl control{curve};
    control.layoutPositioning(Rectd{0.0, 0.0, 100.0, 600.0});
    REQUIRE(control.setRange(0.0, 1.0, -3.0, 3.0));
    constexpr float kSplitT = 0.6829386353492737F;
    constexpr double kSplitTDouble = static_cast<double>(kSplitT);
    const Bezier original = curve->segmentAtIndex(0);
    const Vec2d model_click = original.posOnCurve(kSplitTDouble);
    const Vec2d view_click = control.posToView(model_click);
    REQUIRE(control.curveRect().contains(view_click));
    REQUIRE(curve->canSplitSegment(0, kSplitT));
    const Bezier view_original{
        control.posToView(original.pos_[0]),
        control.posToView(original.pos_[1]),
        control.posToView(original.pos_[2]),
        control.posToView(original.pos_[3])
    };
    REQUIRE(view_original.hit(view_click, 6.0) == Catch::Approx(kSplitTDouble).margin(1.0e-5));
    BezierCurveControl::Part click_part = BezierCurveControl::Part::None;
    REQUIRE(control.pointIndexAtPos(view_click, &click_part) == -1);

    int curve_changes = 0;
    auto connection = control.curveChanged.connect([&] { ++curve_changes; });
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonDown, view_click)));
    REQUIRE(curve->pointCount() == 3);
    CHECK(curve_changes == 1);
    CHECK_FALSE(control.interactionActive());
    requirePoint(curve->pointAtIndex(1)->pos(), model_click, 1.0e-5);
    CHECK(curve->pointAtIndex(1)->isSelected());
}

TEST_CASE(
    "BezierCurveControl tangent hit targets follow visible control metrics",
    "[BezierCurveControl][Mouse][Style]"
) {
    auto curve = std::make_shared<BezierValueCurve>();
    static_cast<void>(
        curve->addPoint(0.0, 0.0, -0.2, 0.0, 0.2, 0.2, BezierCurveControl::PointType::Smooth1)
    );
    static_cast<void>(
        curve->addPoint(1.0, 1.0, -0.2, -0.2, 0.2, 0.0, BezierCurveControl::PointType::Smooth1)
    );
    BezierCurveControl control{curve};
    control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
    REQUIRE(control.selectAllPoints());
    const Vec2d tangent = control.posToView(curve->pointAtIndex(0)->rightPos());
    BezierCurveControl::Part part = BezierCurveControl::Part::None;
    auto metrics = control.bezierCurveStyle();
    metrics.control_line_width = 0.0;
    metrics.control_radius = 4.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
    CHECK(control.pointIndexAtPos(tangent, &part) == 0);
    CHECK(part == BezierCurveControl::Part::Right);

    metrics.control_radius = 0.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
    CHECK(control.pointIndexAtPos(tangent, &part) == -1);
    CHECK(part == BezierCurveControl::Part::None);
}
