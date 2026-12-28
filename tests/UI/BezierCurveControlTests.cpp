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

class ReentrantRedrawView final : public View {
  public:
    std::function<void()> on_redraw;

    void requestRedraw(const Rectd& dirty_rect) override {
        View::requestRedraw(dirty_rect);
        if (on_redraw) {
            auto callback = std::move(on_redraw);
            on_redraw = nullptr;
            callback();
        }
    }
};

class CountingRedrawView final : public View {
  public:
    int redraw_count = 0;
    bool throw_on_redraw = false;

    void requestRedraw(const Rectd& dirty_rect) override {
        ++redraw_count;
        if (throw_on_redraw) {
            throw std::runtime_error("redraw");
        }
        View::requestRedraw(dirty_rect);
    }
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

void requireColorNear(
    const Image& image,
    const Vec2d& point,
    const std::array<int, 3>& expected
) {
    bool found = false;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            const auto actual = rgbPixel(
                image,
                point + Vec2d{static_cast<double>(x), static_cast<double>(y)}
            );
            found = found
                || (std::abs(actual[0] - expected[0]) < 45
                    && std::abs(actual[1] - expected[1]) < 45
                    && std::abs(actual[2] - expected[2]) < 45);
        }
    }
    CHECK(found);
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

    auto metrics = control.bezierCurveStyle();
    metrics.draw_padding = 0.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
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
    "BezierCurveControl disabling clears point selection",
    "[BezierCurveControl][Enabled]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {0.5, 0.5}, {1.0, 1.0}});
    BezierCurveControl control{curve};
    REQUIRE(control.selectAllPoints());
    CHECK(control.selectedPointsCount() == 3);
    CHECK(control.selectedPointIndex() >= 0);

    control.setEnabled(false);
    CHECK_FALSE(control.enabled());
    CHECK(control.selectedPointsCount() == 0);
    CHECK(control.selectedPointIndex() == -1);

    control.setEnabled(true);
    CHECK(control.enabled());
    CHECK(control.selectedPointsCount() == 0);
}

TEST_CASE(
    "BezierCurveControl can fix selected points such as the right endpoint",
    "[BezierCurveControl][Editing]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {0.5, 0.5}, {1.0, 1.0}});
    BezierCurveControl control{curve};
    REQUIRE(curve->mutPointAtIndex(2) != nullptr);
    static_cast<void>(curve->mutPointAtIndex(2)->select());
    REQUIRE(control.setSelectedPointsFixed(true, true));
    CHECK(curve->pointAtIndex(2)->isXFixed());
    CHECK(curve->pointAtIndex(2)->isYFixed());
    CHECK_FALSE(curve->pointAtIndex(0)->isXFixed());
    REQUIRE(control.setSelectedPointsFixed(false, false));
    CHECK_FALSE(curve->pointAtIndex(2)->isXFixed());
    CHECK_FALSE(curve->pointAtIndex(2)->isYFixed());
}

TEST_CASE(
    "BezierCurveControl defaults monochrome colors and padded mapping",
    "[BezierCurveControl][Style]"
) {
    BezierCurveControl control;
    const auto visual = control.style();
    const Color disabled_gray{0.45F, 0.45F, 0.45F, 1.0F};
    CHECK(visual.visual.normal.background == Color::white());
    CHECK(visual.visual.normal.foreground == Color::black());
    CHECK(visual.visual.normal.border == Color::black());
    CHECK(visual.visual.disabled.background == Color::white());
    CHECK(visual.visual.disabled.foreground == disabled_gray);
    CHECK(visual.visual.disabled.border == disabled_gray);
    CHECK(control.bezierCurveStyle().draw_padding == Catch::Approx(12.0));

    REQUIRE(control.setRange(0.0, 1.0, 0.0, 1.0));
    control.layoutPositioning(Rectd{10.0, 20.0, 140.0, 140.0});
    CHECK((control.curveRect() == Rectd{22.0, 32.0, 116.0, 116.0}));
    requirePoint(control.posToView({0.0, 0.0}), {22.0, 148.0});
    requirePoint(control.posToView({1.0, 1.0}), {138.0, 32.0});
    requirePoint(control.posToView({0.5, 0.5}), {80.0, 90.0});
    requirePoint(control.posFromView({22.0, 148.0}), {0.0, 0.0});
    requirePoint(control.posFromView({138.0, 32.0}), {1.0, 1.0});
    requirePoint(control.deltaFromView({11.6, -11.6}), {0.1, 0.1});

    auto metrics = control.bezierCurveStyle();
    metrics.draw_padding = -1.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
    CHECK(control.bezierCurveStyle().draw_padding == 0.0);
    metrics.draw_padding = 100.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
    CHECK(control.curveRect() == Rectd{});
}

TEST_CASE(
    "BezierCurveControl collapsed mapping rejects point and mouse hits",
    "[BezierCurveControl][Mouse][Style]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}});
    BezierCurveControl control{curve};
    SECTION("small bounds") {
        control.layoutPositioning(Rectd{0.0, 0.0, 20.0, 20.0});
    }
    SECTION("excessive padding") {
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        auto metrics = control.bezierCurveStyle();
        metrics.draw_padding = 100.0;
        REQUIRE(control.setBezierCurveStyle(metrics));
    }

    REQUIRE(control.setRange(0.0, 1.0, 0.0, 1.0));
    REQUIRE(control.curveRect() == Rectd{});
    BezierCurveControl::Part part = BezierCurveControl::Part::Point;
    CHECK(control.pointIndexAtPos({1.0, 1.0}, &part) == -1);
    CHECK(part == BezierCurveControl::Part::None);
    CHECK_FALSE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, {1.0, 1.0})));
    CHECK_FALSE(control.interactionActive());
    CHECK(control.selectedPointIndex() == -1);

    int viewport_changes = 0;
    auto viewport_connection = control.viewportChanged.connect([&] { ++viewport_changes; });
    for (const auto modifiers : {KeyModifiers::Command, KeyModifiers::Super}) {
        auto wheel = mouseEvent(
            EventType::MouseWheel,
            {10.0, 10.0},
            MouseButton::Left,
            modifiers
        );
        wheel.mouse_wheel_ = {0.0, 1.0};
        CHECK_FALSE(control.handleEvent(wheel));
        requireRange(control.range(), 0.0, 1.0, 0.0, 1.0);
    }
    CHECK(viewport_changes == 0);
}

TEST_CASE(
    "BezierCurveControl padding changes cancel drags without zero delta edits",
    "[BezierCurveControl][Mouse][Tangent][Style]"
) {
    auto curve = std::make_shared<BezierValueCurve>();
    static_cast<void>(curve->addPoint(
        0.0,
        0.0,
        -0.25,
        -0.25,
        0.25,
        0.25,
        BezierCurveControl::PointType::Corner
    ));
    static_cast<void>(curve->addLinearPoint(1.0, 1.0));
    BezierCurveControl control{curve};
    auto metrics = control.bezierCurveStyle();
    metrics.draw_padding = 0.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
    REQUIRE(control.setRange(0.0, 1.0, 0.0, 1.0));
    control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
    REQUIRE(control.selectAllPoints());

    const Vec2d origin = control.posToView(curve->pointAtIndex(0)->rightPos());
    requirePoint(origin, {35.0, 105.0});
    BezierCurveControl::Part part = BezierCurveControl::Part::None;
    REQUIRE(control.pointIndexAtPos(origin, &part) == 0);
    REQUIRE(part == BezierCurveControl::Part::Right);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
    REQUIRE(control.interactionActive());
    const auto before = curve->capturePointStates();

    int curve_changes = 0;
    int accessibility_changes = 0;
    auto curve_connection = control.curveChanged.connect([&] { ++curve_changes; });
    auto accessibility_connection
        = control.accessibilityChanged.connect([&] { ++accessibility_changes; });
    metrics.draw_padding = 12.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
    CHECK_FALSE(control.interactionActive());
    CHECK_FALSE(control.accessibilityInfo().active);
    CHECK(accessibility_changes == 1);
    CHECK(curve->capturePointStates() == before);

    CHECK_FALSE(control.handleEvent(mouseEvent(EventType::MouseMove, origin)));
    CHECK(curve_changes == 0);
    CHECK(curve->capturePointStates() == before);
    CHECK(control.undoSteps() == 0);
    CHECK(control.redoSteps() == 0);
}

TEST_CASE(
    "BezierCurveControl padding cancellation precedes reentrant redraw",
    "[BezierCurveControl][Mouse][Style][Accessibility]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
    ReentrantRedrawView root;
    auto& control = root.addChild<BezierCurveControl>(curve);
    auto metrics = control.bezierCurveStyle();
    metrics.draw_padding = 0.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
    control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
    const Vec2d old_origin = control.pointPosition(0);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, old_origin)));
    REQUIRE(control.interactionActive());
    const auto before = curve->capturePointStates();

    std::vector<bool> active_states;
    auto accessibility_connection = control.accessibilityChanged.connect([&] {
        active_states.push_back(control.accessibilityInfo().active);
    });
    Vec2d new_origin{};
    bool callback_result = false;
    root.on_redraw = [&] {
        new_origin = control.pointPosition(0);
        callback_result
            = control.handleEvent(mouseEvent(EventType::MouseButtonDown, new_origin));
    };
    metrics.draw_padding = 12.0;
    REQUIRE(control.setBezierCurveStyle(metrics));

    CHECK(callback_result);
    CHECK(control.interactionActive());
    REQUIRE(active_states.size() == 2);
    CHECK_FALSE(active_states[0]);
    CHECK(active_states[1]);
    CHECK(curve->capturePointStates() == before);

    accessibility_connection.disconnect();
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, new_origin)));
}

TEST_CASE(
    "BezierCurveControl padding cancellation still attempts redraw after errors",
    "[BezierCurveControl][Mouse][Style][Errors]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
    CountingRedrawView root;
    auto& control = root.addChild<BezierCurveControl>(curve);
    auto metrics = control.bezierCurveStyle();
    metrics.draw_padding = 0.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
    control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
    const Vec2d origin = control.pointPosition(0);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
    REQUIRE(control.interactionActive());
    const auto before = curve->capturePointStates();
    root.redraw_count = 0;

    auto accessibility_connection = control.accessibilityChanged.connect([] {
        throw std::runtime_error("a11y");
    });
    SECTION("redraw succeeds") {
        root.throw_on_redraw = false;
    }
    SECTION("redraw also throws") {
        root.throw_on_redraw = true;
    }

    metrics.draw_padding = 12.0;
    CHECK_THROWS_WITH(control.setBezierCurveStyle(metrics), "a11y");
    CHECK(root.redraw_count == 1);
    CHECK(control.bezierCurveStyle().draw_padding == 12.0);
    CHECK_FALSE(control.interactionActive());
    CHECK_FALSE(control.accessibilityInfo().active);
    CHECK(curve->capturePointStates() == before);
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
    metrics.draw_padding = std::numeric_limits<double>::quiet_NaN();
    metrics.grid_visible = false;
    CHECK(control.setBezierCurveStyle(metrics));
    CHECK(control.bezierCurveStyle().curve_width == 0.0);
    CHECK(control.bezierCurveStyle().control_line_width == 0.0);
    CHECK(control.bezierCurveStyle().point_radius == 0.0);
    CHECK(control.bezierCurveStyle().keyboard_height == 0.0);
    CHECK(control.bezierCurveStyle().draw_padding == 0.0);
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
    auto metrics = control.bezierCurveStyle();
    metrics.draw_padding = 0.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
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
    "BezierCurveControl anchor dragging preserves automatic point modes",
    "[BezierCurveControl][Mouse][Types]"
) {
    using PointType = BezierCurveControl::PointType;
    auto curve = std::make_shared<BezierValueCurve>();
    static_cast<void>(curve->addPoint(0.0, 0.0, 0.0, 0.0, 0.0, 0.0, PointType::Linear));
    static_cast<void>(curve->addPoint(0.4, 0.4, 0.0, 0.0, 0.0, 0.0, PointType::Left));
    static_cast<void>(curve->addPoint(0.8, 0.2, 0.0, 0.0, 0.0, 0.0, PointType::Right));
    static_cast<void>(curve->addPoint(1.2, 0.0, 0.0, 0.0, 0.0, 0.0, PointType::Linear));
    BezierCurveControl control{curve};
    auto metrics = control.bezierCurveStyle();
    metrics.draw_padding = 0.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
    control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
    REQUIRE(control.setRange(0.0, 1.2, -1.0, 1.0));

    const Vec2d origin = control.pointPosition(1);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
    REQUIRE(control.interactionActive());
    // Cross the neighboring Right point and then return to the remembered origin.
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, origin + Vec2d{70.0, -20.0})));
    int left_count = 0;
    Vec2d left_pos{};
    for (const auto& point : curve->points()) {
        if (point.pointType() == PointType::Left) {
            ++left_count;
            left_pos = point.pos();
        }
    }
    CHECK(left_count == 1);
    CHECK(left_pos.x > 0.8);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, origin)));
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, origin)));
    CHECK_FALSE(control.interactionActive());

    REQUIRE(curve->pointCount() == 4);
    CHECK(curve->pointAtIndex(0)->pointType() == PointType::Linear);
    CHECK(curve->pointAtIndex(1)->pointType() == PointType::Left);
    CHECK(curve->pointAtIndex(2)->pointType() == PointType::Right);
    CHECK(curve->pointAtIndex(3)->pointType() == PointType::Linear);
    requirePoint(curve->pointAtIndex(1)->pos(), {0.4, 0.4});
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
    auto metrics = control.bezierCurveStyle();
    metrics.draw_padding = 0.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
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
    auto metrics = control.bezierCurveStyle();
    metrics.draw_padding = 0.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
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
    auto split_metrics = split_control.bezierCurveStyle();
    split_metrics.draw_padding = 0.0;
    REQUIRE(split_control.setBezierCurveStyle(split_metrics));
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
    "BezierCurveControl renders monochrome point shapes and disabled state",
    "[BezierCurveControl][Rendering]"
) {
    Image image;
    REQUIRE(image.create(300, 180, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    const std::array<BezierCurveControl::PointType, 6> types{
        BezierCurveControl::PointType::Linear,
        BezierCurveControl::PointType::Corner,
        BezierCurveControl::PointType::Left,
        BezierCurveControl::PointType::Right,
        BezierCurveControl::PointType::Smooth1,
        BezierCurveControl::PointType::Smooth2
    };
    auto curve = std::make_shared<BezierValueCurve>();
    for (std::size_t index = 0; index < types.size(); ++index) {
        static_cast<void>(curve->addPoint(
            static_cast<double>(index),
            0.5,
            0.0,
            0.0,
            0.0,
            0.0,
            types[index]
        ));
    }
    REQUIRE(curve->pointCount() == 6);
    BezierCurveControl control{curve};
    control.layoutPositioning(Rectd{0.0, 0.0, 300.0, 180.0});
    REQUIRE(control.setRange(0.0, 5.0, 0.0, 1.0));
    auto visual = control.style();
    visual.visual.border_width = 0.0;
    control.setStyle(visual);
    auto metrics = control.bezierCurveStyle();
    metrics.grid_visible = false;
    metrics.curve_width = 0.0;
    metrics.control_line_width = 0.0;
    metrics.control_radius = 0.0;
    metrics.point_radius = 6.0;
    metrics.selected_point_radius = 6.0;
    REQUIRE(control.setBezierCurveStyle(metrics));

    const auto redraw = [&] {
        gc->setFillColor(Color::white());
        gc->fillRect(Rectd{0.0, 0.0, 300.0, 180.0});
        control.draw(*gc, Rectd{0.0, 0.0, 300.0, 180.0});
    };
    const std::array<int, 3> black{0, 0, 0};
    const std::array<int, 3> white{255, 255, 255};
    const std::array<int, 3> gray{115, 115, 115};
    std::array<Vec2d, 6> centers;
    for (std::size_t index = 0; index < centers.size(); ++index) {
        centers[index] = control.pointPosition(static_cast<std::int32_t>(index));
    }

    redraw();
    requireColor(rgbPixel(image, {150.0, 20.0}), white);
    requireColor(rgbPixel(image, centers[0]), black);
    requireColor(rgbPixel(image, centers[1]), black);
    requireColor(rgbPixel(image, centers[2]), black);
    requireColor(rgbPixel(image, centers[3]), black);
    requireColor(rgbPixel(image, centers[4]), white);
    requireColor(rgbPixel(image, centers[5]), black);

    // Filled circle versus diamond, and left versus right triangle.
    requireColorNear(image, centers[0] + Vec2d{3.6, 3.6}, black);
    requireColor(rgbPixel(image, centers[1] + Vec2d{3.6, 3.6}), white);
    requireColorNear(image, centers[2] + Vec2d{-4.8, 0.0}, black);
    requireColor(rgbPixel(image, centers[2] + Vec2d{4.8, 0.0}), white);
    requireColorNear(image, centers[3] + Vec2d{4.8, 0.0}, black);
    requireColor(rgbPixel(image, centers[3] + Vec2d{-4.8, 0.0}), white);

    // Open circle versus ringed circle with a center dot and a white gap.
    requireColorNear(image, centers[4] + Vec2d{6.0, 0.0}, black);
    requireColor(rgbPixel(image, centers[5] + Vec2d{3.6, 0.0}), white);
    requireColorNear(image, centers[5] + Vec2d{6.0, 0.0}, black);

    metrics.curve_width = 2.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
    redraw();
    const Vec2d curve_sample{
        (centers[0].x + centers[1].x) * 0.5,
        centers[0].y
    };
    requireColor(rgbPixel(image, curve_sample), black);

    control.setEnabled(false);
    redraw();
    requireColor(rgbPixel(image, {150.0, 20.0}), white);
    requireColor(rgbPixel(image, centers[0]), gray);
    requireColor(rgbPixel(image, centers[4]), white);
    requireColorNear(image, centers[4] + Vec2d{6.0, 0.0}, gray);
    requireColor(rgbPixel(image, curve_sample), gray);

    control.setShowKeyboard(true);
    CHECK_NOTHROW(control.draw(*gc, Rectd{0.0, 0.0, 300.0, 180.0}));
    BezierCurveControl empty;
    empty.layoutPositioning(Rectd{0.0, 0.0, 300.0, 180.0});
    CHECK_NOTHROW(empty.draw(*gc, Rectd{0.0, 0.0, 300.0, 180.0}));
}

TEST_CASE(
    "BezierCurveControl rotates Right triangles toward the used curve direction",
    "[BezierCurveControl][Rendering][Types]"
) {
    auto curve = std::make_shared<BezierValueCurve>();
    static_cast<void>(curve->addLinearPoint(2.0, -2.0));
    static_cast<void>(curve->addPoint(
        2.0, 0.0, 0.0, 0.0, 0.0, 0.0, BezierCurveControl::PointType::Right
    ));
    static_cast<void>(curve->addLinearPoint(4.0, 0.0));
    static_cast<void>(curve->_update());

    BezierCurveControl control{curve};
    auto metrics = control.bezierCurveStyle();
    metrics.draw_padding = 0.0;
    metrics.grid_visible = false;
    metrics.curve_width = 0.0;
    metrics.control_line_width = 0.0;
    metrics.control_radius = 0.0;
    metrics.point_radius = 8.0;
    metrics.selected_point_radius = 8.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
    control.layoutPositioning(Rectd{0.0, 0.0, 160.0, 160.0});
    REQUIRE(control.setRange(0.0, 4.0, -2.0, 2.0));
    auto visual = control.style();
    visual.visual.border_width = 0.0;
    control.setStyle(visual);

    const auto* point = curve->pointAtIndex(1);
    REQUIRE(point != nullptr);
    const Vec2d anchor = control.posToView(point->pos());
    const Vec2d target = control.posToView(point->usedRightPos());
    const Vec2d delta = target - anchor;
    const double length = delta.length();
    REQUIRE(length > 0.0);
    const Vec2d direction = delta / length;
    const Vec2d rotated_inside = anchor + direction * (metrics.point_radius * 0.8);
    const Vec2d fixed_right = anchor + Vec2d{metrics.point_radius * 0.8, 0.0};

    Image image;
    REQUIRE(image.create(160, 160, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 160.0, 160.0});
    control.draw(*gc, Rectd{0.0, 0.0, 160.0, 160.0});

    const std::array<int, 3> black{0, 0, 0};
    const std::array<int, 3> white{255, 255, 255};
    requireColorNear(image, rotated_inside, black);
    requireColor(rgbPixel(image, fixed_right), white);
}

TEST_CASE(
    "BezierCurveControl renders a vertical grey decay marker independent of grid",
    "[BezierCurveControl][Rendering][Types]"
) {
    auto curve = std::make_shared<BezierValueCurve>();
    static_cast<void>(curve->addLinearPoint(0.0, 0.0));
    static_cast<void>(curve->addLinearPoint(2.0, 0.0));
    static_cast<void>(curve->addLinearPoint(4.0, 0.0));
    curve->setDecayBeginIndex(1);

    BezierCurveControl control{curve};
    auto metrics = control.bezierCurveStyle();
    metrics.draw_padding = 0.0;
    metrics.grid_visible = false;
    metrics.curve_width = 0.0;
    metrics.control_line_width = 0.0;
    metrics.control_radius = 0.0;
    metrics.point_radius = 0.0;
    metrics.selected_point_radius = 0.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
    control.layoutPositioning(Rectd{0.0, 0.0, 160.0, 160.0});
    REQUIRE(control.setRange(0.0, 4.0, -1.0, 1.0));
    auto visual = control.style();
    visual.visual.border_width = 0.0;
    control.setStyle(visual);

    Image image;
    REQUIRE(image.create(160, 160, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    const auto redraw = [&] {
        gc->setFillColor(Color::white());
        gc->fillRect(Rectd{0.0, 0.0, 160.0, 160.0});
        control.draw(*gc, Rectd{0.0, 0.0, 160.0, 160.0});
    };

    const std::array<int, 3> grey{191, 191, 191};
    const std::array<int, 3> white{255, 255, 255};
    const Vec2d marker = control.posToView({2.0, 0.0});
    redraw();
    requireColorNear(image, marker, grey);
    requireColorNear(image, control.posToView({2.0, 1.0}), grey);
    requireColorNear(image, control.posToView({2.0, -1.0}), grey);
    requireColor(rgbPixel(image, marker + Vec2d{3.0, 0.0}), white);

    curve->setDecayBeginIndex(-1);
    redraw();
    requireColor(rgbPixel(image, marker), white);
}

TEST_CASE(
    "BezierCurveControl renders vertical grey lines at fixed-X points",
    "[BezierCurveControl][Rendering][Types]"
) {
    auto curve = std::make_shared<BezierValueCurve>();
    static_cast<void>(curve->addLinearPoint(1.0, 0.0));
    static_cast<void>(curve->addLinearPoint(3.0, 0.0));
    REQUIRE(curve->mutPointAtIndex(0) != nullptr);
    static_cast<void>(curve->mutPointAtIndex(0)->setHorizontalFixed(true));

    BezierCurveControl control{curve};
    auto metrics = control.bezierCurveStyle();
    metrics.draw_padding = 0.0;
    metrics.grid_visible = false;
    metrics.curve_width = 0.0;
    metrics.control_line_width = 0.0;
    metrics.control_radius = 0.0;
    metrics.point_radius = 0.0;
    metrics.selected_point_radius = 0.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
    control.layoutPositioning(Rectd{0.0, 0.0, 160.0, 160.0});
    REQUIRE(control.setRange(0.0, 4.0, -1.0, 1.0));
    auto visual = control.style();
    visual.visual.border_width = 0.0;
    control.setStyle(visual);

    Image image;
    REQUIRE(image.create(160, 160, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 160.0, 160.0});
    control.draw(*gc, Rectd{0.0, 0.0, 160.0, 160.0});

    const std::array<int, 3> grey{191, 191, 191};
    const std::array<int, 3> white{255, 255, 255};
    requireColorNear(image, control.posToView({1.0, 0.0}), grey);
    requireColor(rgbPixel(image, control.posToView({0.0, 0.0})), white);
    requireColor(rgbPixel(image, control.posToView({4.0, 0.0})), white);
    requireColor(rgbPixel(image, control.posToView({2.0, 0.0})), white);
}

TEST_CASE(
    "BezierCurveControl draws dragged point coordinates",
    "[BezierCurveControl][Rendering][Mouse]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {4.0, 0.0}});
    BezierCurveControl control{curve};
    auto metrics = control.bezierCurveStyle();
    metrics.draw_padding = 0.0;
    metrics.grid_visible = false;
    metrics.curve_width = 0.0;
    metrics.control_line_width = 0.0;
    metrics.control_radius = 0.0;
    metrics.point_radius = 0.0;
    metrics.selected_point_radius = 0.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
    control.layoutPositioning(Rectd{0.0, 0.0, 160.0, 160.0});
    REQUIRE(control.setRange(0.0, 4.0, -1.0, 1.0));
    auto visual = control.style();
    visual.visual.border_width = 0.0;
    control.setStyle(visual);

    const Vec2d origin = control.pointPosition(0);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, origin + Vec2d{8.0, -8.0})));
    REQUIRE(control.interactionActive());

    Image image;
    REQUIRE(image.create(160, 160, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 160.0, 160.0});
    control.draw(*gc, Rectd{0.0, 0.0, 160.0, 160.0});

    int dark_pixels = 0;
    const Vec2d label_origin = control.pointPosition(0) + Vec2d{8.0, -8.0};
    for (int y = -12; y <= 4; ++y) {
        for (int x = 0; x <= 70; ++x) {
            const auto pixel = rgbPixel(image, label_origin + Vec2d{static_cast<double>(x), static_cast<double>(y)});
            if (pixel[0] < 200 && pixel[1] < 200 && pixel[2] < 200) {
                ++dark_pixels;
            }
        }
    }
    CHECK(dark_pixels > 0);
}

TEST_CASE(
    "BezierCurveControl focus indicator is a translucent red overlay with the component radius",
    "[BezierCurveControl][Focus][Rendering]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
    BezierCurveControl control{curve};
    auto style = control.style();
    style.visual.normal.background = Color::white();
    style.visual.border_width = 0.0;
    style.visual.corner_radius = 12.0;
    control.setStyle(style);
    control.layoutPositioning(Rectd{10.0, 10.0, 60.0, 60.0});
    control.setFocused(true);

    Image image;
    REQUIRE(image.create(80, 80, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 80.0, 80.0});
    control.draw(*gc, Rectd{10.0, 10.0, 60.0, 60.0});
    control.drawFocusIndicator(*gc, Rectd{10.0, 10.0, 60.0, 60.0});

    const auto red = image.pixel<std::uint8_t>(40, 10, 0);
    const auto green = image.pixel<std::uint8_t>(40, 10, 1);
    CHECK(red > 200);
    CHECK(green < 200);
}

TEST_CASE(
    "BezierCurveControl collapsed mapping draws no curve artwork",
    "[BezierCurveControl][Rendering][Style]"
) {
    Image image;
    REQUIRE(image.create(40, 40, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    auto curve = makeLinearCurve({{0.0, 0.0}});
    BezierCurveControl control{curve};
    auto visual = control.style();
    visual.visual.border_width = 0.0;
    control.setStyle(visual);
    auto metrics = control.bezierCurveStyle();
    metrics.grid_visible = false;
    metrics.curve_width = 2.0;
    metrics.point_radius = 6.0;
    metrics.selected_point_radius = 6.0;
    REQUIRE(control.setBezierCurveStyle(metrics));

    SECTION("small bounds") {
        control.layoutPositioning(Rectd{0.0, 0.0, 20.0, 20.0});
    }
    SECTION("excessive padding") {
        control.layoutPositioning(Rectd{0.0, 0.0, 40.0, 40.0});
        metrics.draw_padding = 30.0;
        REQUIRE(control.setBezierCurveStyle(metrics));
    }

    REQUIRE(control.curveRect() == Rectd{});
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 40.0, 40.0});
    control.draw(*gc, control.bounds());
    requireColor(rgbPixel(image, {1.0, 1.0}), {255, 255, 255});
    requireColor(rgbPixel(image, {10.0, 10.0}), {255, 255, 255});
}

TEST_CASE(
    "BezierCurveControl renders generated Left/Right controls through the same projection",
    "[BezierCurveControl][Rendering][Types]"
) {
    using PointType = BezierCurveControl::PointType;
    auto curve = std::make_shared<BezierValueCurve>();
    static_cast<void>(curve->addPoint(0.0, 0.0, 0.0, 0.0, 0.0, 0.0, PointType::Linear));
    static_cast<void>(curve->addPoint(0.4, 0.4, 0.0, 0.0, 0.0, 0.0, PointType::Left));
    static_cast<void>(curve->addPoint(0.8, 0.2, 0.0, 0.0, 0.0, 0.0, PointType::Right));
    static_cast<void>(curve->addPoint(1.2, 0.0, 0.0, 0.0, 0.0, 0.0, PointType::Linear));

    BezierCurveControl control{curve};
    auto metrics = control.bezierCurveStyle();
    metrics.draw_padding = 0.0;
    metrics.grid_visible = false;
    metrics.curve_width = 0.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
    control.layoutPositioning(Rectd{0.0, 0.0, 160.0, 160.0});
    REQUIRE(control.setRange(0.0, 1.2, -1.0, 1.0));
    auto visual = control.style();
    visual.visual.border_width = 0.0;
    control.setStyle(visual);
    static_cast<void>(curve->_update());

    const auto* left_point = curve->pointAtIndex(1);
    const auto* right_point = curve->pointAtIndex(2);
    REQUIRE(left_point != nullptr);
    REQUIRE(right_point != nullptr);
    const Bezier left_segment = curve->segmentAtIndex(0);
    const Bezier right_segment = curve->segmentAtIndex(2);
    requirePoint(left_segment.pos_[2], left_point->usedLeftPos());
    requirePoint(right_segment.pos_[1], right_point->usedRightPos());

    const Vec2d left_anchor = control.posToView(left_point->pos());
    const Vec2d left_target = control.posToView(left_point->usedLeftPos());
    const Vec2d right_anchor = control.posToView(right_point->pos());
    const Vec2d right_target = control.posToView(right_point->usedRightPos());
    requirePoint(control.posToView(left_segment.pos_[2]), left_target);
    requirePoint(control.posToView(right_segment.pos_[1]), right_target);

    Image image;
    REQUIRE(image.create(160, 160, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 160.0, 160.0});
    control.draw(*gc, Rectd{0.0, 0.0, 160.0, 160.0});

    const std::array<int, 3> white{255, 255, 255};
    const Vec2d left_mid = (left_anchor + left_target) * 0.5;
    const Vec2d right_mid = (right_anchor + right_target) * 0.5;
    const auto clear_and_draw = [&] {
        gc->setFillColor(Color::white());
        gc->fillRect(Rectd{0.0, 0.0, 160.0, 160.0});
        control.draw(*gc, Rectd{0.0, 0.0, 160.0, 160.0});
    };

    // Debug-only red generated control references are commented out.
    clear_and_draw();
    requireColorNear(image, left_mid, white);
    requireColorNear(image, right_mid, white);
    requireColorNear(image, left_target + Vec2d{metrics.control_radius, 0.0}, white);
    requireColorNear(image, right_target - Vec2d{metrics.control_radius, 0.0}, white);

    control.setEnabled(false);
    clear_and_draw();
    requireColorNear(image, left_mid, white);
    requireColorNear(image, right_mid, white);
    control.setEnabled(true);

    curve->mutPointAtIndex(1)->setY(std::numeric_limits<double>::quiet_NaN());
    clear_and_draw();
    requireColor(rgbPixel(image, left_mid), white);
    requireColor(rgbPixel(image, {0.0, 0.0}), white);
    curve->mutPointAtIndex(1)->setY(1.0e308);
    clear_and_draw();
    requireColor(rgbPixel(image, left_mid), white);
    requireColor(rgbPixel(image, {0.0, 0.0}), white);
    curve->mutPointAtIndex(1)->setY(0.4);
    clear_and_draw();
    requireColorNear(image, left_mid, white);
}

TEST_CASE(
    "BezierCurveControl projects constant automatic handles to equal lengths under uniform scaling",
    "[BezierCurveControl][Rendering][Types]"
) {
    using PointType = BezierCurveControl::PointType;

    auto viewHandleLength = [](bool vertical) {
        auto curve = std::make_shared<BezierValueCurve>();
        if (vertical) {
            static_cast<void>(curve->addLinearPoint(2.0, -2.0));
            static_cast<void>(curve->addPoint(2.0, 0.0, 0.0, 0.0, 0.0, 0.0, PointType::Right));
            static_cast<void>(curve->addLinearPoint(4.0, 0.0));
        } else {
            static_cast<void>(curve->addLinearPoint(0.0, 0.0));
            static_cast<void>(curve->addPoint(2.0, 0.0, 0.0, 0.0, 0.0, 0.0, PointType::Right));
            static_cast<void>(curve->addLinearPoint(4.0, 0.0));
        }
        static_cast<void>(curve->_update());

        BezierCurveControl control{curve};
        auto metrics = control.bezierCurveStyle();
        metrics.draw_padding = 0.0;
        REQUIRE(control.setBezierCurveStyle(metrics));
        control.layoutPositioning(Rectd{0.0, 0.0, 160.0, 160.0});
        REQUIRE(control.setRange(0.0, 4.0, -2.0, 2.0));
        const auto* point = curve->pointAtIndex(1);
        REQUIRE(point != nullptr);
        return (control.posToView(point->usedRightPos()) - control.posToView(point->pos()))
            .length();
    };

    const double horizontal = viewHandleLength(false);
    const double vertical = viewHandleLength(true);
    CHECK(horizontal == Catch::Approx(40.0).margin(1.0e-9));
    CHECK(vertical == Catch::Approx(horizontal).margin(1.0e-9));
}

TEST_CASE(
    "BezierCurveControl skips invalid explicit controls and curve segments when drawing",
    "[BezierCurveControl][Rendering][Projection]"
) {
    auto curve = std::make_shared<BezierValueCurve>();
    static_cast<void>(curve->addPoint(
        0.2, 0.2, -0.1, 0.0, 0.1, 0.0, BezierCurveControl::PointType::Smooth1
    ));
    static_cast<void>(curve->addPoint(
        0.8, 0.8, -0.1, 0.0, 0.1, 0.0, BezierCurveControl::PointType::Smooth1
    ));
    BezierCurveControl control{curve};
    auto metrics = control.bezierCurveStyle();
    metrics.draw_padding = 0.0;
    metrics.grid_visible = false;
    metrics.curve_width = 2.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
    control.layoutPositioning(Rectd{0.0, 0.0, 160.0, 160.0});
    REQUIRE(control.setRange(0.0, 1.0, 0.0, 1.0));
    auto visual = control.style();
    visual.visual.border_width = 0.0;
    control.setStyle(visual);
    REQUIRE(control.selectAllPoints());
    curve->mutPointAtIndex(1)->setLeft({std::numeric_limits<double>::quiet_NaN(), 0.0});
    const Bezier invalid_segment = curve->segmentAtIndex(0);
    CHECK(std::isnan(invalid_segment.pos_[2].x));
    CHECK_FALSE(control.tryPosToView(invalid_segment.pos_[2]).has_value());

    Image image;
    REQUIRE(image.create(160, 160, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);
    gc->setFillColor(Color::white());
    gc->fillRect(Rectd{0.0, 0.0, 160.0, 160.0});
    control.draw(*gc, Rectd{0.0, 0.0, 160.0, 160.0});

    const std::array<int, 3> white{255, 255, 255};
    const auto origin_pixel = rgbPixel(image, {0.0, 0.0});
    const auto middle_pixel = rgbPixel(image, {80.0, 80.0});
    const auto point_pixel = rgbPixel(image, control.pointPosition(0));
    CAPTURE(origin_pixel[0], origin_pixel[1], origin_pixel[2]);
    CAPTURE(middle_pixel[0], middle_pixel[1], middle_pixel[2]);
    CAPTURE(point_pixel[0], point_pixel[1], point_pixel[2]);
    CAPTURE(control.pointPosition(0).x, control.pointPosition(0).y);
    requireColor(origin_pixel, white);
    requireColor(middle_pixel, white);
    requireColorNear(image, control.pointPosition(0) + Vec2d{6.0, 0.0}, {0, 0, 0});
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
    "BezierCurveControl hit testing rejects invalid point projections",
    "[BezierCurveControl][Mouse][Projection]"
) {
    auto curve = makeLinearCurve({{1.0, 1.0}, {2.0, 2.0}});
    BezierCurveControl control{curve};
    auto metrics = control.bezierCurveStyle();
    metrics.draw_padding = 0.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
    control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});

    REQUIRE(control.tryPosToView({0.0, 0.0}).has_value());
    CHECK_FALSE(control.tryPosToView({std::numeric_limits<double>::quiet_NaN(), 0.0}).has_value());
    CHECK_FALSE(control.tryPosToView({1.0e308, 0.0}).has_value());

    static_cast<void>(curve->mutPointAtIndex(1)->setPointType(BezierCurveControl::PointType::Left));
    curve->mutPointAtIndex(1)->setX(1.0e308);
    BezierCurveControl::Part part = BezierCurveControl::Part::None;
    CHECK(control.pointIndexAtPos({0.0, 0.0}, &part) == -1);
    CHECK(part == BezierCurveControl::Part::None);
    const Vec2d invalid_pos = curve->pointAtIndex(1)->pos();
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonDown, {0.0, 0.0})));
    CHECK(control.selectedPointIndex() == -1);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseMove, {10.0, 10.0})));
    requirePoint(curve->pointAtIndex(1)->pos(), invalid_pos);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, {10.0, 10.0})));
    CHECK_FALSE(control.interactionActive());

    curve->mutPointAtIndex(1)->setX(2.0);
    curve->mutPointAtIndex(1)->setY(std::numeric_limits<double>::quiet_NaN());
    CHECK(control.pointIndexAtPos({0.0, 0.0}, &part) == -1);
    const Vec2d nan_pos = curve->pointAtIndex(1)->pos();
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonDown, {0.0, 0.0})));
    CHECK(control.selectedPointIndex() == -1);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseMove, {10.0, 10.0})));
    CHECK(curve->pointAtIndex(1)->pos().x == 2.0);
    CHECK(std::isnan(curve->pointAtIndex(1)->pos().y));
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, {10.0, 10.0})));
    CHECK_FALSE(control.interactionActive());
}

TEST_CASE(
    "BezierCurveControl segment split skips invalid view projections",
    "[BezierCurveControl][Mouse][Split][Projection]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
    BezierCurveControl control{curve};
    auto metrics = control.bezierCurveStyle();
    metrics.draw_padding = 0.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
    control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
    curve->mutPointAtIndex(1)->setY(1.0e308);

    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonDown, {0.0, 0.0})));
    CHECK(curve->pointCount() == 2);
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, {0.0, 0.0})));
    CHECK(curve->pointCount() == 2);
}

TEST_CASE(
    "BezierCurveControl tangent drag does not use an invalid opposite handle length",
    "[BezierCurveControl][Mouse][Tangent][Projection]"
) {
    auto curve = std::make_shared<BezierValueCurve>();
    static_cast<void>(curve->addPoint(
        0.0,
        0.0,
        -0.2,
        0.0,
        0.2,
        0.2,
        BezierCurveControl::PointType::Smooth1
    ));
    static_cast<void>(curve->addPoint(
        1.0,
        1.0,
        -0.2,
        0.0,
        0.2,
        0.0,
        BezierCurveControl::PointType::Smooth1
    ));
    BezierCurveControl control{curve};
    auto metrics = control.bezierCurveStyle();
    metrics.draw_padding = 0.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
    control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
    REQUIRE(control.setRange(0.0, 1.0, 0.0, 1.0));
    REQUIRE(control.selectAllPoints());
    auto* point = curve->mutPointAtIndex(0);
    REQUIRE(point != nullptr);
    point->setLeft({std::numeric_limits<double>::quiet_NaN(), 0.0});
    const Vec2d right_origin = control.posToView(point->pos() + point->right());
    BezierCurveControl::Part part = BezierCurveControl::Part::None;
    REQUIRE(control.pointIndexAtPos(right_origin, &part) == 0);
    REQUIRE(part == BezierCurveControl::Part::Right);

    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, right_origin)));
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, right_origin + Vec2d{10.0, -10.0})));
    CHECK(std::isnan(point->left().x));
    CHECK(point->right() != Vec2d{0.2, 0.2});
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonUp, right_origin)));
    CHECK_FALSE(control.interactionActive());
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
    "BezierCurveControl automatic point click splitting preserves geometry and history",
    "[BezierCurveControl][Mouse][Split][Undo]"
) {
    using PointType = BezierCurveControl::PointType;
    auto curve = std::make_shared<BezierValueCurve>();
    static_cast<void>(curve->addPoint(0.0, 0.0, 0.0, 0.0, 0.0, 0.0, PointType::Right));
    static_cast<void>(curve->addPoint(1.0, 0.0, 0.0, 0.0, 0.0, 0.0, PointType::Left));
    BezierCurveControl control{curve};
    auto metrics = control.bezierCurveStyle();
    metrics.draw_padding = 0.0;
    REQUIRE(control.setBezierCurveStyle(metrics));
    control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
    REQUIRE(control.setRange(0.0, 1.0, -1.0, 1.0));

    const Bezier original = curve->segmentAtIndex(0);
    const Vec2d view_click = control.posToView(original.posOnCurve(0.5));
    REQUIRE(control.curveRect().contains(view_click));
    const Bezier view_original{
        control.posToView(original.pos_[0]),
        control.posToView(original.pos_[1]),
        control.posToView(original.pos_[2]),
        control.posToView(original.pos_[3])
    };
    const double hit_t = view_original.hit(view_click, metrics.curve_hit_radius);
    REQUIRE(std::isfinite(hit_t));
    REQUIRE(hit_t > 0.0);
    REQUIRE(hit_t < 1.0);
    const float split_t = static_cast<float>(hit_t);
    Bezier expected_left;
    Bezier expected_right;
    static_cast<void>(original.split(static_cast<double>(split_t), expected_left, expected_right));
    BezierCurveControl::Part part = BezierCurveControl::Part::None;
    REQUIRE(control.pointIndexAtPos(view_click, &part) == -1);
    const auto original_states = curve->capturePointStates();

    int curve_changes = 0;
    auto connection = control.curveChanged.connect([&] { ++curve_changes; });
    CHECK(control.handleEvent(mouseEvent(EventType::MouseButtonDown, view_click)));
    REQUIRE(curve->pointCount() == 3);
    CHECK(curve_changes == 1);
    CHECK_FALSE(control.interactionActive());
    CHECK(curve->pointAtIndex(0)->pointType() == PointType::Smooth1);
    CHECK(curve->pointAtIndex(2)->pointType() == PointType::Smooth1);
    const auto split_states = curve->capturePointStates();
    constexpr std::array<double, 7> kSamples{0.0, 0.1, 0.25, 0.5, 0.75, 0.9, 1.0};
    for (const double t : kSamples) {
        requirePoint(curve->segmentAtIndex(0).posOnCurve(t), expected_left.posOnCurve(t));
        requirePoint(curve->segmentAtIndex(1).posOnCurve(t), expected_right.posOnCurve(t));
    }

    REQUIRE(control.undo());
    CHECK(curve->capturePointStates() == original_states);
    for (const double t : kSamples) {
        requirePoint(curve->segmentAtIndex(0).posOnCurve(t), original.posOnCurve(t));
    }
    REQUIRE(control.redo());
    CHECK(curve->capturePointStates() == split_states);
    for (const double t : kSamples) {
        requirePoint(curve->segmentAtIndex(0).posOnCurve(t), expected_left.posOnCurve(t));
        requirePoint(curve->segmentAtIndex(1).posOnCurve(t), expected_right.posOnCurve(t));
    }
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

TEST_CASE(
    "BezierCurveControl history holds five undo and redo steps with branching",
    "[BezierCurveControl][Undo]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
    BezierCurveControl control{curve};
    using Snapshot = std::vector<BezierValueCurve::PointState>;
    std::vector<Snapshot> states{curve->capturePointStates()};

    CHECK_FALSE(control.canUndo());
    CHECK_FALSE(control.canRedo());
    CHECK(control.undoSteps() == 0);
    CHECK(control.redoSteps() == 0);
    CHECK_FALSE(control.undo());
    CHECK_FALSE(control.redo());

    for (int edit = 1; edit <= 6; ++edit) {
        REQUIRE(control.flipVertical());
        states.push_back(curve->capturePointStates());
        CHECK(control.undoSteps() == static_cast<std::size_t>(std::min(edit, 5)));
        CHECK(control.redoSteps() == 0);
    }

    for (int expected = 5; expected >= 1; --expected) {
        REQUIRE(control.undo());
        CHECK(curve->capturePointStates() == states[static_cast<std::size_t>(expected)]);
        CHECK(control.undoSteps() == static_cast<std::size_t>(expected - 1));
        CHECK(control.redoSteps() == static_cast<std::size_t>(6 - expected));
    }
    CHECK_FALSE(control.canUndo());
    CHECK(control.redoSteps() == 5);
    CHECK_FALSE(control.undo());

    for (int expected = 2; expected <= 6; ++expected) {
        REQUIRE(control.redo());
        CHECK(curve->capturePointStates() == states[static_cast<std::size_t>(expected)]);
    }
    CHECK(control.undoSteps() == 5);
    CHECK(control.redoSteps() == 0);
    CHECK_FALSE(control.redo());

    REQUIRE(control.undo());
    REQUIRE(control.undo());
    const auto before_branch = curve->capturePointStates();
    REQUIRE(control.redoSteps() == 2);
    REQUIRE(control.flipVertical());
    CHECK(control.redoSteps() == 0);
    CHECK_FALSE(control.canRedo());
    CHECK(control.undoSteps() == 4);
    REQUIRE(control.undo());
    CHECK(curve->capturePointStates() == before_branch);

    control.clearHistory();
    CHECK(control.undoSteps() == 0);
    CHECK(control.redoSteps() == 0);
    CHECK(curve->capturePointStates() == before_branch);
    control.clearHistory();
    CHECK_FALSE(control.undo());
    CHECK_FALSE(control.redo());
}

TEST_CASE(
    "BezierCurveControl undo restores edits without consuming selection or viewport changes",
    "[BezierCurveControl][Undo][Selection]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
    BezierCurveControl control{curve};
    REQUIRE(control.setRange(0.0, 1.0, 0.0, 1.0));
    REQUIRE(control.selectAllPoints());
    CHECK(control.undoSteps() == 0);
    const auto range = control.range();

    REQUIRE(control.splitSegment(0, 0.5));
    REQUIRE(curve->pointCount() == 3);
    CHECK(control.undoSteps() == 1);
    const auto split_state = curve->capturePointStates();

    REQUIRE(control.undo());
    CHECK(curve->pointCount() == 2);
    CHECK(control.selectedPointsCount() == 2);
    CHECK(control.range() == range);
    REQUIRE(control.redo());
    CHECK(curve->capturePointStates() == split_state);
    CHECK(control.range() == range);

    REQUIRE(control.removeSelectedPoints() == 3);
    CHECK(curve->pointCount() == 0);
    REQUIRE(control.undo());
    CHECK(curve->capturePointStates() == split_state);

    REQUIRE(control.undo());
    REQUIRE(control.redoSteps() == 2);
    static_cast<void>(curve->mutPointAtIndex(0)->deselect());
    control.refresh();
    CHECK(control.undoSteps() == 0);
    CHECK(control.redoSteps() == 2);
    REQUIRE(control.redo());
    CHECK(curve->capturePointStates() == split_state);
}

TEST_CASE(
    "BezierCurveControl coalesces each point drag into one undo step",
    "[BezierCurveControl][Undo][Mouse]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
    BezierCurveControl control{curve};
    control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});

    const Vec2d origin = control.pointPosition(0);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
    const auto drag_begin = curve->capturePointStates();
    const Vec2d first_move = origin + Vec2d{10.0, 5.0};
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, first_move)));
    CHECK(control.undoSteps() == 1);
    const auto first_move_state = curve->capturePointStates();
    const Vec2d final_move = origin + Vec2d{20.0, 10.0};
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, final_move)));
    CHECK(control.undoSteps() == 1);
    const auto final_move_state = curve->capturePointStates();
    CHECK(final_move_state != first_move_state);

    CHECK_FALSE(control.redo());
    CHECK(control.interactionActive());
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, final_move)));
    CHECK_FALSE(control.interactionActive());
    REQUIRE(control.undo());
    CHECK(curve->capturePointStates() == drag_begin);
    REQUIRE(control.redo());
    CHECK(curve->capturePointStates() == final_move_state);
}

TEST_CASE(
    "BezierCurveControl refresh captures direct edits silently and model replacement clears "
    "history",
    "[BezierCurveControl][Undo][Refresh]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
    BezierCurveControl control{curve};
    int curve_notifications = 0;
    auto connection = control.curveChanged.connect([&] { ++curve_notifications; });
    const auto initial_state = curve->capturePointStates();

    curve->mutPointAtIndex(0)->setX(0.25);
    control.refresh();
    CHECK(curve_notifications == 0);
    REQUIRE(control.undoSteps() == 1);
    const auto edited_state = curve->capturePointStates();

    REQUIRE(control.undo());
    CHECK(curve->capturePointStates() == initial_state);
    CHECK(curve_notifications == 1);
    REQUIRE(control.redo());
    CHECK(curve->capturePointStates() == edited_state);
    CHECK(curve_notifications == 2);

    REQUIRE(control.undo());
    REQUIRE(control.redoSteps() == 1);
    static_cast<void>(curve->mutPointAtIndex(1)->select());
    control.refresh();
    CHECK(curve_notifications == 3);
    CHECK(control.undoSteps() == 0);
    CHECK(control.redoSteps() == 1);

    auto replacement = makeLinearCurve({{0.0, 2.0}, {1.0, 3.0}});
    REQUIRE(control.setBezierValueCurve(replacement));
    CHECK(control.bezierValueCurve() == replacement);
    CHECK(control.undoSteps() == 0);
    CHECK(control.redoSteps() == 0);
    CHECK_FALSE(control.undo());
    CHECK_FALSE(control.redo());
}

TEST_CASE(
    "BezierCurveControl undo shortcuts accessibility and notification guards",
    "[BezierCurveControl][Undo][Keyboard][Accessibility]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
    BezierCurveControl control{curve};
    const auto initial_state = curve->capturePointStates();
    REQUIRE(control.flipVertical());
    const auto edited_state = curve->capturePointStates();

    CHECK(control.handleEvent(keyEvent(KeyCode::Z, KeyModifiers::Control)));
    CHECK(curve->capturePointStates() == initial_state);
    CHECK(control.handleEvent(keyEvent(KeyCode::Z, KeyModifiers::Command | KeyModifiers::Shift)));
    CHECK(curve->capturePointStates() == edited_state);
    CHECK(control.handleEvent(keyEvent(KeyCode::Z, KeyModifiers::Control)));
    CHECK(control.handleEvent(keyEvent(KeyCode::Y, KeyModifiers::Control)));
    CHECK(curve->capturePointStates() == edited_state);
    CHECK(control.handleEvent(keyEvent(KeyCode::Z, KeyModifiers::Command)));
    CHECK(curve->capturePointStates() == initial_state);

    auto info = control.accessibilityInfo();
    CHECK_FALSE(hasAccessibilityAction(info.actions, AccessibilityAction::Undo));
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Redo));
    CHECK(info.value->find("Undo 0/5") != std::string::npos);
    CHECK(info.value->find("Redo 1/5") != std::string::npos);
    CHECK(control.performAccessibilityAction(AccessibilityAction::Redo));
    CHECK(curve->capturePointStates() == edited_state);
    info = control.accessibilityInfo();
    CHECK(hasAccessibilityAction(info.actions, AccessibilityAction::Undo));
    CHECK(control.performAccessibilityAction(AccessibilityAction::Undo));
    CHECK(curve->capturePointStates() == initial_state);

    REQUIRE(control.redo());
    control.setEnabled(false);
    CHECK_FALSE(control.undo());
    CHECK_FALSE(control.performAccessibilityAction(AccessibilityAction::Undo));
    control.setEnabled(true);

    int phase = 0;
    auto guarded_connection = control.curveChanged.connect([&] {
        if (phase == 1) {
            CHECK_FALSE(control.redo());
        } else if (phase == 2) {
            CHECK_FALSE(control.undo());
        }
    });
    phase = 1;
    REQUIRE(control.undo());
    phase = 2;
    REQUIRE(control.redo());
    phase = 0;
    guarded_connection.disconnect();
}

TEST_CASE(
    "BezierCurveControl nested edit during undo starts a new history branch",
    "[BezierCurveControl][Undo][Notifications]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
    BezierCurveControl control{curve};
    REQUIRE(control.flipVertical());
    REQUIRE(control.undo());
    const auto initial_state = curve->capturePointStates();
    REQUIRE(control.redo());

    bool nested = false;
    auto connection = control.curveChanged.connect([&] {
        if (nested) {
            nested = false;
            REQUIRE(control.flipVertical());
        }
    });
    nested = true;
    REQUIRE(control.undo());
    connection.disconnect();

    CHECK(nested == false);
    CHECK(control.undoSteps() == 1);
    CHECK(control.redoSteps() == 0);
    CHECK_FALSE(control.canRedo());
    CHECK(curve->capturePointStates() != initial_state);
}

TEST_CASE(
    "BezierCurveControl undo restores smooth handles and coalesces tangent drags",
    "[BezierCurveControl][Undo][Tangent]"
) {
    auto curve = std::make_shared<BezierValueCurve>();
    static_cast<void>(curve->addLinearPoint(0.0, 0.0));
    static_cast<void>(curve->addPoint(
        100.0,
        100.0,
        -30.0,
        20.0,
        30.0,
        -20.0,
        BezierValueCurvePoint::PointType::Smooth2
    ));
    static_cast<void>(curve->addLinearPoint(200.0, 0.0));
    BezierCurveControl control{curve};
    control.layoutPositioning(Rectd{0.0, 0.0, 200.0, 200.0});
    REQUIRE(control.setRange(0.0, 200.0, 0.0, 200.0));
    REQUIRE(control.selectAllPoints());
    const auto before_type_edit = curve->capturePointStates();

    REQUIRE(control.setPointTypeOfSelectedPoints(BezierCurveControl::PointType::Smooth1));
    const auto after_type_edit = curve->capturePointStates();
    CHECK(after_type_edit != before_type_edit);
    REQUIRE(control.undo());
    CHECK(curve->capturePointStates() == before_type_edit);
    REQUIRE(control.redo());
    CHECK(curve->capturePointStates() == after_type_edit);

    BezierCurveControl::Part part = BezierCurveControl::Part::None;
    const Vec2d tangent = control.posToView(curve->pointAtIndex(1)->rightPos());
    REQUIRE(control.pointIndexAtPos(tangent, &part) == 1);
    REQUIRE(part == BezierCurveControl::Part::Right);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, tangent)));
    const auto drag_begin = curve->capturePointStates();
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, tangent + Vec2d{5.0, 5.0})));
    CHECK(control.undoSteps() == 2);
    const Vec2d final_move = tangent + Vec2d{10.0, 10.0};
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, final_move)));
    CHECK(control.undoSteps() == 2);
    const auto drag_end = curve->capturePointStates();
    CHECK(drag_end != drag_begin);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, final_move)));

    REQUIRE(control.undo());
    CHECK(curve->capturePointStates() == drag_begin);
    REQUIRE(control.redo());
    CHECK(curve->capturePointStates() == drag_end);
}

TEST_CASE(
    "BezierCurveControl selection commits cannot absorb pending direct geometry edits",
    "[BezierCurveControl][Undo][Refresh]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
    BezierCurveControl control{curve};
    const auto initial_state = curve->capturePointStates();
    REQUIRE(control.flipVertical());
    REQUIRE(control.undo());
    REQUIRE(control.redoSteps() == 1);

    curve->mutPointAtIndex(0)->setX(0.25);
    REQUIRE(control.selectAllPoints());
    CHECK(control.undoSteps() == 1);
    CHECK(control.redoSteps() == 0);
    const auto direct_edit_state = curve->capturePointStates();
    control.refresh();
    CHECK(control.undoSteps() == 1);
    CHECK(control.redoSteps() == 0);

    REQUIRE(control.undo());
    CHECK(curve->capturePointStates() == initial_state);
    REQUIRE(control.redo());
    CHECK(curve->capturePointStates() == direct_edit_state);
}

TEST_CASE(
    "BezierCurveControl exact drag round trips restore the pre-drag timeline",
    "[BezierCurveControl][Undo][Mouse]"
) {
    SECTION("redo survives an away and back drag") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        BezierCurveControl control{curve};
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        REQUIRE(control.flipVertical());
        REQUIRE(control.undo());
        REQUIRE(control.redoSteps() == 1);

        const Vec2d origin = control.pointPosition(0);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
        const auto drag_begin = curve->capturePointStates();
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, origin + Vec2d{15.0, 10.0})));
        CHECK(control.redoSteps() == 0);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, origin)));
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, origin)));

        CHECK(curve->capturePointStates() == drag_begin);
        CHECK(control.undoSteps() == 0);
        CHECK(control.redoSteps() == 1);
        REQUIRE(control.redo());
    }

    SECTION("an evicted entry is restored after an exact round trip") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        BezierCurveControl control{curve};
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        const auto initial_state = curve->capturePointStates();
        for (int edit = 0; edit < 5; ++edit) {
            REQUIRE(control.flipVertical());
        }
        REQUIRE(control.undoSteps() == 5);

        const Vec2d origin = control.pointPosition(0);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, origin + Vec2d{15.0, 10.0})));
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, origin)));
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, origin)));

        CHECK(control.undoSteps() == 5);
        CHECK(control.redoSteps() == 0);
        for (int undo = 0; undo < 5; ++undo) {
            REQUIRE(control.undo());
        }
        CHECK(curve->capturePointStates() == initial_state);
    }

    SECTION("away back away keeps one real edit and clears redo") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        BezierCurveControl control{curve};
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        REQUIRE(control.flipVertical());
        REQUIRE(control.undo());
        REQUIRE(control.redoSteps() == 1);

        const Vec2d origin = control.pointPosition(0);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
        const auto drag_begin = curve->capturePointStates();
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, origin + Vec2d{15.0, 10.0})));
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, origin)));
        const Vec2d final_move = origin + Vec2d{25.0, 15.0};
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, final_move)));
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, final_move)));
        const auto drag_end = curve->capturePointStates();

        CHECK(control.undoSteps() == 1);
        CHECK(control.redoSteps() == 0);
        REQUIRE(control.undo());
        CHECK(curve->capturePointStates() == drag_begin);
        REQUIRE(control.redo());
        CHECK(curve->capturePointStates() == drag_end);
    }
}

TEST_CASE(
    "BezierCurveControl drag finalization preserves separate subsequent edits",
    "[BezierCurveControl][Undo][Mouse]"
) {
    SECTION("flip during a drag") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        BezierCurveControl control{curve};
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        const Vec2d origin = control.pointPosition(0);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
        const auto initial_state = curve->capturePointStates();
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, origin + Vec2d{15.0, 10.0})));
        const auto drag_state = curve->capturePointStates();
        REQUIRE(control.undoSteps() == 1);

        REQUIRE(control.flipVertical());
        const auto flip_state = curve->capturePointStates();
        CHECK(flip_state != drag_state);
        CHECK(control.undoSteps() == 2);
        REQUIRE(control.undo());
        CHECK(curve->capturePointStates() == drag_state);
        REQUIRE(control.undo());
        CHECK(curve->capturePointStates() == initial_state);
        REQUIRE(control.redo());
        CHECK(curve->capturePointStates() == drag_state);
        REQUIRE(control.redo());
        CHECK(curve->capturePointStates() == flip_state);
    }

    SECTION("split during a drag") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        BezierCurveControl control{curve};
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        const Vec2d origin = control.pointPosition(0);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
        const auto initial_state = curve->capturePointStates();
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, origin + Vec2d{15.0, 10.0})));
        const auto drag_state = curve->capturePointStates();
        REQUIRE(control.undoSteps() == 1);

        REQUIRE(control.splitSegment(0, 0.5));
        const auto split_state = curve->capturePointStates();
        CHECK(split_state != drag_state);
        CHECK(control.undoSteps() == 2);
        REQUIRE(control.undo());
        CHECK(curve->capturePointStates() == drag_state);
        REQUIRE(control.undo());
        CHECK(curve->capturePointStates() == initial_state);
        REQUIRE(control.redo());
        CHECK(curve->capturePointStates() == drag_state);
        REQUIRE(control.redo());
        CHECK(curve->capturePointStates() == split_state);
    }

    SECTION("point type edit during a drag") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        BezierCurveControl control{curve};
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        const Vec2d origin = control.pointPosition(0);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
        const auto initial_state = curve->capturePointStates();
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, origin + Vec2d{15.0, 10.0})));
        const auto drag_state = curve->capturePointStates();
        REQUIRE(control.undoSteps() == 1);

        REQUIRE(control.setPointTypeOfSelectedPoints(BezierCurveControl::PointType::Smooth1));
        const auto type_state = curve->capturePointStates();
        CHECK(type_state != drag_state);
        CHECK(control.undoSteps() == 2);
        REQUIRE(control.undo());
        CHECK(curve->capturePointStates() == drag_state);
        REQUIRE(control.undo());
        CHECK(curve->capturePointStates() == initial_state);
        REQUIRE(control.redo());
        CHECK(curve->capturePointStates() == drag_state);
        REQUIRE(control.redo());
        CHECK(curve->capturePointStates() == type_state);
    }

    SECTION("removal during a drag") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {0.5, 0.5}, {1.0, 1.0}});
        BezierCurveControl control{curve};
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        const Vec2d origin = control.pointPosition(1);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
        const auto initial_state = curve->capturePointStates();
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, origin + Vec2d{15.0, 10.0})));
        const auto drag_state = curve->capturePointStates();
        REQUIRE(control.undoSteps() == 1);

        REQUIRE(control.removeSelectedPoints() == 1);
        const auto removal_state = curve->capturePointStates();
        CHECK(removal_state != drag_state);
        CHECK(control.undoSteps() == 2);
        REQUIRE(control.undo());
        CHECK(curve->capturePointStates() == drag_state);
        REQUIRE(control.undo());
        CHECK(curve->capturePointStates() == initial_state);
        REQUIRE(control.redo());
        CHECK(curve->capturePointStates() == drag_state);
        REQUIRE(control.redo());
        CHECK(curve->capturePointStates() == removal_state);
    }

    SECTION("direct edit before mouse up and refresh") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        BezierCurveControl control{curve};
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        const Vec2d origin = control.pointPosition(0);
        const Vec2d drag_end = origin + Vec2d{15.0, 10.0};
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
        const auto initial_state = curve->capturePointStates();
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, drag_end)));
        const auto drag_state = curve->capturePointStates();
        REQUIRE(control.undoSteps() == 1);

        curve->mutPointAtIndex(1)->setY(0.75);
        const auto direct_edit_state = curve->capturePointStates();
        REQUIRE(direct_edit_state != drag_state);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, drag_end)));
        control.refresh();
        CHECK(control.undoSteps() == 2);
        REQUIRE(control.undo());
        CHECK(curve->capturePointStates() == drag_state);
        REQUIRE(control.undo());
        CHECK(curve->capturePointStates() == initial_state);
        REQUIRE(control.redo());
        CHECK(curve->capturePointStates() == drag_state);
        REQUIRE(control.redo());
        CHECK(curve->capturePointStates() == direct_edit_state);
    }
}

TEST_CASE(
    "BezierCurveControl history commands preflight exact drag round trips",
    "[BezierCurveControl][Undo][Mouse][Accessibility]"
) {
    SECTION("rejected undo preserves the active drag and temporary timeline") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        BezierCurveControl control{curve};
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        REQUIRE(control.flipVertical());
        REQUIRE(control.undo());
        REQUIRE(control.redoSteps() == 1);

        const Vec2d origin = control.pointPosition(0);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
        const auto drag_begin = curve->capturePointStates();
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, origin + Vec2d{15.0, 10.0})));
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, origin)));
        REQUIRE(control.interactionActive());
        REQUIRE(control.undoSteps() == 1);
        REQUIRE(control.redoSteps() == 0);
        const auto before_info = control.accessibilityInfo();
        REQUIRE(before_info.active);
        REQUIRE(before_info.value != nullptr);

        int notifications = 0;
        auto accessibility_connection
            = control.accessibilityChanged.connect([&] { ++notifications; });
        CHECK_FALSE(control.undo());
        CHECK(notifications == 0);
        CHECK(control.interactionActive());
        CHECK(control.undoSteps() == 1);
        CHECK(control.redoSteps() == 0);
        CHECK(curve->capturePointStates() == drag_begin);
        const auto after_info = control.accessibilityInfo();
        REQUIRE(after_info.value != nullptr);
        CHECK(after_info.active);
        CHECK(*after_info.value == *before_info.value);

        const Vec2d final_move = origin + Vec2d{25.0, 15.0};
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, final_move)));
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonUp, final_move)));
        CHECK_FALSE(control.interactionActive());
        const auto drag_end = curve->capturePointStates();
        CHECK(drag_end != drag_begin);
        CHECK(control.undoSteps() == 1);
        CHECK(control.redoSteps() == 0);
        REQUIRE(control.undo());
        CHECK(curve->capturePointStates() == drag_begin);
        REQUIRE(control.redo());
        CHECK(curve->capturePointStates() == drag_end);
    }

    SECTION("redo uses availability restored by an exact round trip") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        BezierCurveControl control{curve};
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        REQUIRE(control.flipVertical());
        const auto edited_state = curve->capturePointStates();
        REQUIRE(control.undo());
        REQUIRE(control.redoSteps() == 1);

        const Vec2d origin = control.pointPosition(0);
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, origin + Vec2d{15.0, 10.0})));
        REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, origin)));
        REQUIRE(control.interactionActive());
        REQUIRE(control.redoSteps() == 0);

        REQUIRE(control.redo());
        CHECK_FALSE(control.interactionActive());
        CHECK(curve->capturePointStates() == edited_state);
        CHECK(control.undoSteps() == 1);
        CHECK(control.redoSteps() == 0);
    }
}

TEST_CASE(
    "BezierCurveControl undo revalidates reentrant redraw model replacement",
    "[BezierCurveControl][Undo][Mouse][Errors]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
    auto replacement = makeLinearCurve({{0.25, 0.25}, {0.75, 0.75}});
    const auto replacement_state = replacement->capturePointStates();
    ReentrantRedrawView root;
    auto& control = root.addChild<BezierCurveControl>(curve);
    control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
    REQUIRE(control.flipVertical());
    REQUIRE(control.flipVertical());
    const Vec2d origin = control.pointPosition(0);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, origin + Vec2d{15.0, 10.0})));
    REQUIRE(control.undoSteps() == 3);

    int replacement_calls = 0;
    bool replacement_result = false;
    root.on_redraw = [&] {
        ++replacement_calls;
        replacement_result = control.setBezierValueCurve(replacement);
    };
    CHECK_FALSE(control.undo());
    CHECK(replacement_calls == 1);
    CHECK(replacement_result);
    CHECK(control.bezierValueCurve() == replacement);
    CHECK(replacement->capturePointStates() == replacement_state);
    CHECK_FALSE(control.interactionActive());
    CHECK(control.undoSteps() == 0);
    CHECK(control.redoSteps() == 0);
    CHECK_FALSE(control.canUndo());
    CHECK_FALSE(control.canRedo());
    CHECK_FALSE(control.undo());
    CHECK_FALSE(control.redo());

    REQUIRE(control.flipVertical());
    CHECK(control.undoSteps() == 1);
    CHECK(control.redoSteps() == 0);
}

TEST_CASE(
    "BezierCurveControl undo rechecks enabled after reentrant redraw",
    "[BezierCurveControl][Undo][Mouse][Errors]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
    ReentrantRedrawView root;
    auto& control = root.addChild<BezierCurveControl>(curve);
    control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
    const Vec2d origin = control.pointPosition(0);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
    const auto drag_begin = curve->capturePointStates();
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, origin + Vec2d{15.0, 10.0})));
    const auto dragged_state = curve->capturePointStates();
    REQUIRE(control.undoSteps() == 1);

    int curve_notifications = 0;
    int accessibility_notifications = 0;
    auto curve_connection = control.curveChanged.connect([&] { ++curve_notifications; });
    auto accessibility_connection
        = control.accessibilityChanged.connect([&] { ++accessibility_notifications; });
    root.on_redraw = [&] {
        control.setEnabled(false);
        curve_notifications = 0;
        accessibility_notifications = 0;
    };
    CHECK_FALSE(control.undo());
    CHECK_FALSE(control.enabled());
    CHECK_FALSE(control.interactionActive());
    CHECK(control.selectedPointsCount() == 0);
    auto expected_dragged_state = dragged_state;
    for (auto& state : expected_dragged_state) {
        state.status = static_cast<BezierValueCurvePoint::Status>(
            state.status & ~BezierValueCurvePoint::Status::Selected
        );
    }
    CHECK(curve->capturePointStates() == expected_dragged_state);
    CHECK(control.undoSteps() == 1);
    CHECK(control.redoSteps() == 0);
    CHECK(curve_notifications == 0);
    CHECK(accessibility_notifications == 0);

    control.setEnabled(true);
    REQUIRE(control.undo());
    CHECK(curve->capturePointStates() == drag_begin);
}

TEST_CASE(
    "BezierCurveControl throwing redraw during undo reports interaction cancellation",
    "[BezierCurveControl][Undo][Mouse][Keyboard][Errors]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
    ReentrantRedrawView root;
    auto& control = root.addChild<BezierCurveControl>(curve);
    control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
    const Vec2d origin = control.pointPosition(0);
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseButtonDown, origin)));
    const auto drag_begin = curve->capturePointStates();
    REQUIRE(control.handleEvent(mouseEvent(EventType::MouseMove, origin + Vec2d{15.0, 10.0})));
    const auto dragged_state = curve->capturePointStates();
    REQUIRE(control.undoSteps() == 1);

    std::vector<bool> active_states;
    auto accessibility_connection = control.accessibilityChanged.connect([&] {
        active_states.push_back(control.accessibilityInfo().active);
    });
    root.on_redraw = [] { throw std::runtime_error("redraw"); };
    SECTION("direct undo") {
        CHECK_THROWS_WITH(control.undo(), "redraw");
    }
    SECTION("keyboard undo") {
        CHECK_THROWS_WITH(
            control.handleEvent(keyEvent(KeyCode::Z, KeyModifiers::Control)),
            "redraw"
        );
    }

    CHECK_FALSE(control.interactionActive());
    CHECK_FALSE(control.accessibilityInfo().active);
    REQUIRE(active_states.size() == 1);
    CHECK_FALSE(active_states.back());
    CHECK(curve->capturePointStates() == dragged_state);
    CHECK(control.undoSteps() == 1);
    CHECK(control.redoSteps() == 0);
    REQUIRE(control.undo());
    CHECK(curve->capturePointStates() == drag_begin);
}

TEST_CASE(
    "BezierCurveControl throwing commit redraw reports applied history changes",
    "[BezierCurveControl][Undo][Errors]"
) {
    SECTION("undo") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        ReentrantRedrawView root;
        auto& control = root.addChild<BezierCurveControl>(curve);
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        const auto initial_state = curve->capturePointStates();
        REQUIRE(control.flipVertical());
        const auto edited_state = curve->capturePointStates();

        int curve_notifications = 0;
        int accessibility_notifications = 0;
        auto curve_connection = control.curveChanged.connect([&] { ++curve_notifications; });
        auto accessibility_connection
            = control.accessibilityChanged.connect([&] { ++accessibility_notifications; });
        root.on_redraw = [] { throw std::runtime_error("redraw"); };
        CHECK_THROWS_WITH(control.undo(), "redraw");
        CHECK(curve->capturePointStates() == initial_state);
        CHECK(control.undoSteps() == 0);
        CHECK(control.redoSteps() == 1);
        CHECK(curve_notifications == 1);
        CHECK(accessibility_notifications == 1);

        REQUIRE(control.redo());
        CHECK(curve->capturePointStates() == edited_state);
        CHECK(control.undoSteps() == 1);
        CHECK(control.redoSteps() == 0);
    }

    SECTION("redo") {
        auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
        ReentrantRedrawView root;
        auto& control = root.addChild<BezierCurveControl>(curve);
        control.layoutPositioning(Rectd{0.0, 0.0, 140.0, 140.0});
        const auto initial_state = curve->capturePointStates();
        REQUIRE(control.flipVertical());
        const auto edited_state = curve->capturePointStates();
        REQUIRE(control.undo());

        int curve_notifications = 0;
        int accessibility_notifications = 0;
        auto curve_connection = control.curveChanged.connect([&] { ++curve_notifications; });
        auto accessibility_connection
            = control.accessibilityChanged.connect([&] { ++accessibility_notifications; });
        root.on_redraw = [] { throw std::runtime_error("redraw"); };
        CHECK_THROWS_WITH(control.redo(), "redraw");
        CHECK(curve->capturePointStates() == edited_state);
        CHECK(control.undoSteps() == 1);
        CHECK(control.redoSteps() == 0);
        CHECK(curve_notifications == 1);
        CHECK(accessibility_notifications == 1);

        REQUIRE(control.undo());
        CHECK(curve->capturePointStates() == initial_state);
        CHECK(control.undoSteps() == 0);
        CHECK(control.redoSteps() == 1);
    }
}

TEST_CASE(
    "BezierCurveControl repeated refresh treats matching NaN snapshots as unchanged",
    "[BezierCurveControl][Undo][Refresh]"
) {
    auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
    BezierCurveControl control{curve};
    curve->mutPointAtIndex(0)->setY(std::numeric_limits<double>::quiet_NaN());
    control.refresh();
    REQUIRE(control.undoSteps() == 1);
    REQUIRE(std::isnan(curve->pointAtIndex(0)->pos().y));

    control.refresh();
    CHECK(control.undoSteps() == 1);
    CHECK(control.redoSteps() == 0);
    REQUIRE(control.undo());
    CHECK(control.redoSteps() == 1);
    control.refresh();
    CHECK(control.undoSteps() == 0);
    CHECK(control.redoSteps() == 1);

    REQUIRE(control.redo());
    REQUIRE(std::isnan(curve->pointAtIndex(0)->pos().y));
    control.refresh();
    CHECK(control.undoSteps() == 1);
    CHECK(control.redoSteps() == 0);
    curve->mutPointAtIndex(0)->setY(2.0);
    control.refresh();
    CHECK(control.undoSteps() == 2);
}

TEST_CASE(
    "BezierCurveControl nested edits preserve FIFO notification state ordering",
    "[BezierCurveControl][Undo][Notifications]"
) {
    using Snapshot = std::vector<BezierValueCurve::PointState>;
    auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
    BezierCurveControl control{curve};
    const auto initial_state = curve->capturePointStates();
    REQUIRE(control.flipVertical());
    const auto edited_state = curve->capturePointStates();

    std::vector<Snapshot> observed;
    bool nest_edit = false;
    auto first_connection = control.curveChanged.connect([&] {
        if (nest_edit) {
            nest_edit = false;
            REQUIRE(control.flipVertical());
        }
    });
    auto second_connection
        = control.curveChanged.connect([&] { observed.push_back(curve->capturePointStates()); });

    nest_edit = true;
    REQUIRE(control.undo());
    REQUIRE(observed.size() == 2);
    CHECK(observed[0] == initial_state);
    CHECK(observed[1] == edited_state);
    CHECK(control.undoSteps() == 1);
    CHECK(control.redoSteps() == 0);

    observed.clear();
    nest_edit = true;
    REQUIRE(control.flipVertical());
    REQUIRE(observed.size() == 2);
    CHECK(observed[0] == initial_state);
    CHECK(observed[1] == edited_state);
}

TEST_CASE(
    "BezierCurveControl deferred edits drain after errors without poisoning history",
    "[BezierCurveControl][Undo][Notifications][Errors]"
) {
    using Snapshot = std::vector<BezierValueCurve::PointState>;
    auto curve = makeLinearCurve({{0.0, 0.0}, {1.0, 1.0}});
    BezierCurveControl control{curve};
    const auto initial_state = curve->capturePointStates();
    REQUIRE(control.flipVertical());
    const auto edited_state = curve->capturePointStates();

    std::vector<Snapshot> observed;
    bool nest_edit = true;
    auto first_connection = control.curveChanged.connect([&] {
        if (nest_edit) {
            nest_edit = false;
            REQUIRE(control.flipVertical());
            throw std::runtime_error("outer");
        }
    });
    auto second_connection
        = control.curveChanged.connect([&] { observed.push_back(curve->capturePointStates()); });

    CHECK_THROWS_WITH(control.undo(), "outer");
    REQUIRE(observed.size() == 1);
    CHECK(observed[0] == edited_state);
    CHECK(control.undoSteps() == 1);
    CHECK(control.redoSteps() == 0);
    first_connection.disconnect();
    second_connection.disconnect();

    REQUIRE(control.undo());
    CHECK(curve->capturePointStates() == initial_state);
    REQUIRE(control.flipVertical());
    CHECK(control.undoSteps() == 1);
    CHECK(control.redoSteps() == 0);
}
