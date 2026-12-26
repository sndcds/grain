#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/UI/SignalView.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#if defined(__APPLE__) && defined(__MACH__)
#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Image/Image.hpp>
#endif

using namespace Grain;

namespace {

auto makeSignal(
    int64_t sample_count,
    int32_t channel_count = 1,
    SignalSampleType sample_type = SignalSampleType::Float32
) -> std::shared_ptr<Signal> {
    auto signal = std::make_shared<Signal>();
    if (signal->configure(channel_count, 48000, sample_count, sample_type)
        != SignalData::kErrNone) {
        throw std::runtime_error("Failed to configure test signal");
    }
    return signal;
}

void setFixed(LayoutSizingAxis& axis, double value) {
    axis.type = LayoutSizingType::Fixed;
    axis.value = value;
    axis.min_value = value;
    axis.max_value = value;
}

struct SignalViewFixture {
    std::shared_ptr<Signal> signal;
    View root;
    SignalView* view = nullptr;

    explicit SignalViewFixture(
        std::shared_ptr<Signal> signal,
        double width = 200.0,
        double height = 100.0
    )
        : signal(std::move(signal)) {
        view = &root.addChild<SignalView>(this->signal);

        LayoutViewStyle style;
        setFixed(style.element.sizing.width, width);
        setFixed(style.element.sizing.height, height);
        view->setStyle(style);

        root.setLayoutBounds({0.0, 0.0, width, height});
        root.updateLayoutIfNeeded();
    }
};

auto mouseEvent(EventType type, Vec2d position, MouseButton button = MouseButton::None) -> Event {
    Event event;
    event.type_ = type;
    event.mouse_pos_ = position;
    event.mouse_button_ = button;
    return event;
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

} // namespace

TEST_CASE("SignalView fits and maps sample coordinates", "[SignalView][Geometry]") {
    SignalViewFixture fixture(makeSignal(1000));
    auto& view = *fixture.view;

    CHECK(view.zoom() == Catch::Approx(0.2));
    CHECK(view.samplesPerPixel() == Catch::Approx(5.0));
    CHECK(view.samplesInView() == Catch::Approx(1000.0));
    CHECK(view.visibleSampleRange() == SignalSampleRange{0, 999});
    CHECK(view.contentSize().width == Catch::Approx(1000.0));
    CHECK(view.contentSize().height == Catch::Approx(500.0));
    CHECK(view.sampleIndexFromViewX(50.0) == 250);
    CHECK(view.viewXFromSampleIndex(250) == Catch::Approx(50.0));

    view.setZoom(1.0);

    CHECK(view.zoom() == Catch::Approx(1.0));
    CHECK(view.scrollPosition().x == Catch::Approx(400.0));
    CHECK(view.sampleIndexFromViewX(100.0) == 500);
    CHECK(view.viewXFromSampleIndex(500) == Catch::Approx(100.0));
    CHECK(view.contentSize().height == Catch::Approx(88.0));
    CHECK(view.visibleSampleRange() == SignalSampleRange{400, 600});

    view.scrollRight();
    CHECK(view.scrollPosition().x == Catch::Approx(450.0));
    view.scrollLeft();
    CHECK(view.scrollPosition().x == Catch::Approx(400.0));

    view.setScrollPosition({400.25, 0.0});
    CHECK(view.visibleSampleRange() == SignalSampleRange{401, 600});
    CHECK_FALSE(view.isSampleInView(400));
    CHECK(view.isSampleInView(401));
    CHECK(view.isSampleInView(600));
}

TEST_CASE(
    "SignalView pointer zoom and fit preserve the expected sample range",
    "[SignalView][Zoom]"
) {
    SignalViewFixture fixture(makeSignal(1000));
    auto& view = *fixture.view;

    view.zoomAt({50.0, 10.0}, 5.0);

    CHECK(view.zoom() == Catch::Approx(1.0));
    CHECK(view.sampleIndexFromViewX(50.0) == 250);
    CHECK(view.scrollPosition().x == Catch::Approx(200.0));

    view.zoomFit();
    CHECK(view.zoom() == Catch::Approx(0.2));
    CHECK(view.scrollPosition().x == Catch::Approx(0.0));
    CHECK(view.visibleSampleRange() == SignalSampleRange{0, 999});

    SignalViewFixture large_fit(makeSignal(1000000));
    CHECK(large_fit.view->zoom() == Catch::Approx(0.0002));
    CHECK(large_fit.view->visibleSampleRange() == SignalSampleRange{0, 999999});
}

TEST_CASE("SignalView mouse selection is normalized and can be fitted", "[SignalView][Selection]") {
    SignalViewFixture fixture(makeSignal(1000));
    auto& view = *fixture.view;

    int selection_notifications = 0;
    auto connection
        = view.selectionChanged.connect([&selection_notifications] { ++selection_notifications; });

    fixture.root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {40.0, 30.0}, MouseButton::Left)
    );
    fixture.root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {20.0, 30.0}));
    fixture.root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonUp, {20.0, 30.0}, MouseButton::Left)
    );

    REQUIRE(view.hasSelection());
    CHECK(view.selection() == std::optional<SignalSampleRange>{SignalSampleRange{100, 200}});
    CHECK(selection_notifications > 0);

    view.zoomFit();
    CHECK_FALSE(view.hasSelection());
    CHECK(view.zoom() == Catch::Approx(200.0 / 101.0));
    CHECK(view.visibleSampleRange() == SignalSampleRange{100, 200});
}

TEST_CASE(
    "SignalView region handles resize and move with clamped mouse drags",
    "[SignalView][Region][Mouse]"
) {
    SignalViewFixture fixture(makeSignal(1000));
    auto& view = *fixture.view;

    REQUIRE(view.setSelection(100, 400));
    SignalRegion* region = view.addRegionAtSelection();
    REQUIRE(region != nullptr);
    CHECK(view.currentSignalRegion() == region);
    CHECK(region->range() == SignalSampleRange{100, 400});
    CHECK_FALSE(view.hasSelection());

    Rectd handle = view.regionHandleRect(region);
    CHECK(handle.x == Catch::Approx(20.0));
    CHECK(handle.y == Catch::Approx(12.0));
    CHECK(handle.width == Catch::Approx(60.0));
    CHECK(handle.height == Catch::Approx(6.0));

    fixture.root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {20.0, 30.0}, MouseButton::Left)
    );
    fixture.root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {30.0, 30.0}));
    fixture.root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonUp, {30.0, 30.0}, MouseButton::Left)
    );
    CHECK(region->range() == SignalSampleRange{150, 400});

    handle = view.regionHandleRect(region);
    const Vec2d handle_center = handle.center();
    fixture.root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, handle_center, MouseButton::Left)
    );
    fixture.root.dispatchMouseEvent(
        mouseEvent(EventType::MouseMove, handle_center + Vec2d{10.0, 0.0})
    );
    fixture.root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonUp, handle_center + Vec2d{10.0, 0.0}, MouseButton::Left)
    );
    CHECK(region->range() == SignalSampleRange{200, 450});

    view.toggleRegionLock();
    REQUIRE(region->isLocked());
    CHECK_FALSE(view.canEditRegion());
    CHECK_FALSE(view.setRegionLeftToViewX(view.viewXFromSampleIndex(225)));
    CHECK_FALSE(view.removeCurrentRegion());

    fixture.root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {40.0, 30.0}, MouseButton::Left)
    );
    fixture.root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {60.0, 30.0}));
    fixture.root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonUp, {60.0, 30.0}, MouseButton::Left)
    );
    CHECK(region->range() == SignalSampleRange{200, 450});

    view.toggleRegionLock();
    CHECK(view.setRegionLeftToViewX(view.viewXFromSampleIndex(225)));
    CHECK(region->left() == 225);
    CHECK(view.removeCurrentRegion());
    CHECK(fixture.signal->regionCount() == 0U);
    CHECK(view.currentSignalRegion() == nullptr);
}

TEST_CASE(
    "SignalView keyboard region editing and focus cancellation",
    "[SignalView][Region][Keys]"
) {
    SignalViewFixture fixture(makeSignal(1000));
    auto& view = *fixture.view;

    SignalRegion* region = fixture.signal->addRegion("Region", 100, 200);
    REQUIRE(region != nullptr);
    view.refresh();
    REQUIRE(view.selectRegion(region));

    int edit_notifications = 0;
    auto connection
        = view.regionEdited.connect([&edit_notifications](SignalRegion*) { ++edit_notifications; });

    CHECK(view.onKeyEvent(keyEvent(KeyCode::Right, KeyModifiers::Alt)));
    CHECK(region->range() == SignalSampleRange{101, 201});
    CHECK(edit_notifications == 1);

    CHECK(view.onKeyEvent(keyEvent(KeyCode::L)));
    CHECK(region->isLocked());
    CHECK_FALSE(view.onKeyEvent(keyEvent(KeyCode::Right, KeyModifiers::Alt)));
    CHECK(region->range() == SignalSampleRange{101, 201});
    CHECK(view.onKeyEvent(keyEvent(KeyCode::L)));

    const Rectd handle = view.regionHandleRect(region);
    const Vec2d center = handle.center();
    fixture.root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, center, MouseButton::Left)
    );

    Event focus_lost;
    focus_lost.type_ = EventType::WindowFocusLost;
    fixture.root.handleEvent(focus_lost);

    fixture.root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, center + Vec2d{20.0, 0.0}));
    CHECK(region->range() == SignalSampleRange{101, 201});
}

TEST_CASE("SignalView refresh revalidates external model changes", "[SignalView][Refresh]") {
    SignalViewFixture fixture(makeSignal(100, 2));
    auto& view = *fixture.view;

    CHECK(view.setChannel(1));
    CHECK_FALSE(view.setChannel(1));
    CHECK_FALSE(view.setChannel(2));
    REQUIRE(view.setSelection(10, 20));

    SignalRegion* region = fixture.signal->addRegion("Region", 30, 40);
    REQUIRE(region != nullptr);
    view.refresh();
    REQUIRE(view.selectRegion(region));

    REQUIRE(fixture.signal->removeRegion(region));
    view.refresh();
    CHECK(view.currentSignalRegion() == nullptr);

    REQUIRE(
        fixture.signal->configure(1, 48000, 5, SignalSampleType::Float32) == SignalData::kErrNone
    );
    view.refresh();
    CHECK(view.channel() == 0);
    CHECK_FALSE(view.hasSelection());
    CHECK(view.lastSampleIndex() == 4);
    CHECK(view.visibleSampleRange() == SignalSampleRange{0, 4});
}

TEST_CASE("SignalView validates empty state and vertical scale", "[SignalView][Validation]") {
    SignalView empty_view;
    CHECK(empty_view.lastSampleIndex() == -1);
    CHECK_FALSE(empty_view.visibleSampleRange().isValid());
    CHECK(empty_view.sampleIndexFromViewX(20.0) == 0);
    CHECK_FALSE(empty_view.setChannel(0));
    CHECK_FALSE(empty_view.setSelection(0, 1));
    CHECK(empty_view.addRegionAtSelection() == nullptr);
    empty_view.zoomFit();

    SignalViewFixture fixture(makeSignal(100, 2));
    auto& view = *fixture.view;
    CHECK(view.setVerticalScale(2.0));
    CHECK(view.verticalScale() == Catch::Approx(2.0));
    CHECK_FALSE(view.setVerticalScale(2.0));
    CHECK_FALSE(view.setVerticalScale(std::numeric_limits<double>::quiet_NaN()));
    CHECK_FALSE(view.setVerticalScale(-1.0));
    CHECK(view.setVerticalScale(100.0));
    CHECK(view.verticalScale() == Catch::Approx(16.0));
}

TEST_CASE(
    "SignalView content child removal does not leave stale pointers",
    "[SignalView][Lifetime]"
) {
    SignalViewFixture fixture(makeSignal(1000));
    auto& view = *fixture.view;
    auto& content = view.contentView();

    REQUIRE(content.elementCount_() > 0U);
    content.removeAllChildren();
    CHECK(content.elementCount_() == 0U);

    view.setSignalStyle(view.signalStyle());
    view.refresh();
    view.layoutPositioning({0.0, 0.0, 200.0, 100.0});
}

TEST_CASE(
    "SignalView narrow region handles move instead of resizing",
    "[SignalView][Region][Mouse]"
) {
    SignalViewFixture fixture(makeSignal(1000));
    auto& view = *fixture.view;

    REQUIRE(view.setSelection(100, 110));
    SignalRegion* region = view.addRegionAtSelection();
    REQUIRE(region != nullptr);

    const Vec2d center = view.regionHandleRect(region).center();
    fixture.root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, center, MouseButton::Left)
    );
    fixture.root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, center + Vec2d{10.0, 0.0}));
    fixture.root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonUp, center + Vec2d{10.0, 0.0}, MouseButton::Left)
    );

    CHECK(region->range() == SignalSampleRange{150, 160});
}

TEST_CASE(
    "SignalView coincident region endpoints have distinct drag zones",
    "[SignalView][Region][Mouse]"
) {
    SignalViewFixture fixture(makeSignal(1000));
    auto& view = *fixture.view;

    SignalRegion* region = fixture.signal->addRegion("Point", 100, 100);
    REQUIRE(region != nullptr);
    view.refresh();
    REQUIRE(view.selectRegion(region));

    const double endpoint = view.viewXFromSampleIndex(100);
    fixture.root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {endpoint - 1.0, 30.0}, MouseButton::Left)
    );
    fixture.root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {endpoint - 11.0, 30.0}));
    fixture.root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonUp, {endpoint - 11.0, 30.0}, MouseButton::Left)
    );
    CHECK(region->range() == SignalSampleRange{50, 100});

    REQUIRE(region->setRange({100, 100}));
    view.refresh();
    fixture.root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonDown, {endpoint + 1.0, 30.0}, MouseButton::Left)
    );
    fixture.root.dispatchMouseEvent(mouseEvent(EventType::MouseMove, {endpoint + 11.0, 30.0}));
    fixture.root.dispatchMouseEvent(
        mouseEvent(EventType::MouseButtonUp, {endpoint + 11.0, 30.0}, MouseButton::Left)
    );
    CHECK(region->range() == SignalSampleRange{100, 150});
}

TEST_CASE("SignalView rejects non-finite region and scroll inputs", "[SignalView][Validation]") {
    SignalViewFixture fixture(makeSignal(1000));
    auto& view = *fixture.view;

    SignalRegion* region = fixture.signal->addRegion("Region", 100, 200);
    REQUIRE(region != nullptr);
    view.refresh();
    REQUIRE(view.selectRegion(region));

    int edit_notifications = 0;
    auto connection
        = view.regionEdited.connect([&edit_notifications](SignalRegion*) { ++edit_notifications; });

    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double infinity = std::numeric_limits<double>::infinity();
    CHECK_FALSE(view.setRegionLeftToViewX(nan));
    CHECK_FALSE(view.setRegionLeftToViewX(infinity));
    CHECK_FALSE(view.setRegionRightToViewX(nan));
    CHECK_FALSE(view.setRegionRightToViewX(-infinity));
    CHECK(region->range() == SignalSampleRange{100, 200});
    CHECK(edit_notifications == 0);

    view.setZoom(1.0);
    const Vec2d valid_scroll = view.scrollPosition();
    view.setScrollPosition({nan, 0.0});
    view.setScrollPosition({infinity, 0.0});
    view.scrollBy({nan, 0.0});
    view.scrollBy({infinity, 0.0});

    CHECK(view.scrollPosition() == valid_scroll);
    CHECK(view.visibleSampleRange().isValid());
}

#if defined(__APPLE__) && defined(__MACH__)
namespace {

auto countRedPixels(const Image& image) -> int {
    int count = 0;
    for (uint32_t y = 0; y < image.height(); ++y) {
        for (uint32_t x = 0; x < image.width(); ++x) {
            if (image.pixel<uint8_t>(x, y, 0) > 80 && image.pixel<uint8_t>(x, y, 1) < 80
                && image.pixel<uint8_t>(x, y, 2) < 80) {
                ++count;
            }
        }
    }
    return count;
}

auto redWaveformStyle() -> SignalViewStyle {
    SignalViewStyle style;
    style.background = Color::black();
    style.waveform = {1.0F, 0.0F, 0.0F, 1.0F};
    style.grid = Color::transparent();
    style.sub_grid = Color::transparent();
    style.selection = Color::transparent();
    style.region_dim = Color::transparent();
    style.region_left = Color::transparent();
    style.region_right = Color::transparent();
    return style;
}

} // namespace

TEST_CASE("SignalView renders detailed and cached envelope waveforms", "[SignalView][Rendering]") {
    for (const int64_t sample_count : {int64_t{100}, int64_t{100000}}) {
        CAPTURE(sample_count);
        auto signal = makeSignal(sample_count);
        std::vector<float> samples(static_cast<size_t>(sample_count), 0.5F);
        REQUIRE(signal->writeChannel(0, 0, samples) == Result::Success);

        SignalView view(signal);
        view.setSignalStyle(redWaveformStyle());
        view.setShowRegions(false);
        view.layoutPositioning({0.0, 0.0, 200.0, 100.0});

        Image image;
        REQUIRE(image.create(200, 100, 4, Image::PixelType::UInt8));
        auto gc = GraphicContext::createGraphicContext(image);
        REQUIRE(gc != nullptr);

        view.draw(*gc, {0.0, 0.0, 200.0, 100.0});
        CHECK(countRedPixels(image) > 0);
    }
}

TEST_CASE(
    "SignalView paints coincident region edges in their hit zones",
    "[SignalView][Region][Rendering]"
) {
    auto signal = makeSignal(100);
    SignalRegion* region = signal->addRegion("Point", 50, 50);
    REQUIRE(region != nullptr);

    SignalView view(signal);
    auto style = redWaveformStyle();
    style.waveform = Color::transparent();
    style.current_region = Color::transparent();
    style.region_left = {0.0F, 1.0F, 0.0F, 1.0F};
    style.region_right = {0.0F, 0.0F, 1.0F, 1.0F};
    view.setSignalStyle(style);
    REQUIRE(view.selectRegion(region));
    view.layoutPositioning({0.0, 0.0, 200.0, 100.0});

    Image image;
    REQUIRE(image.create(200, 100, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    view.draw(*gc, {0.0, 0.0, 200.0, 100.0});

    CHECK(image.pixel<uint8_t>(98, 50, 0) < 80);
    CHECK(image.pixel<uint8_t>(98, 50, 1) > 200);
    CHECK(image.pixel<uint8_t>(98, 50, 2) < 80);
    CHECK(image.pixel<uint8_t>(100, 50, 0) < 80);
    CHECK(image.pixel<uint8_t>(100, 50, 1) < 80);
    CHECK(image.pixel<uint8_t>(100, 50, 2) > 200);
}

TEST_CASE("SignalView renders one sample in a narrow viewport", "[SignalView][Rendering]") {
    auto signal = makeSignal(1);
    signal->writeFloat(0, 0, 0.5F);

    SignalView view(signal);
    view.setSignalStyle(redWaveformStyle());
    view.setShowRegions(false);
    view.layoutPositioning({0.0, 0.0, 4.0, 20.0});

    Image image;
    REQUIRE(image.create(4, 20, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    view.draw(*gc, {0.0, 0.0, 4.0, 20.0});
    CHECK(countRedPixels(image) > 0);
}

TEST_CASE("SignalView renders current region handles", "[SignalView][Region][Rendering]") {
    auto signal = makeSignal(100);
    SignalRegion* region = signal->addRegion("Region", 25, 75);
    REQUIRE(region != nullptr);

    SignalView view(signal);
    auto style = redWaveformStyle();
    style.current_region = {0.0F, 0.0F, 1.0F, 1.0F};
    view.setSignalStyle(style);
    REQUIRE(view.selectRegion(region));
    view.layoutPositioning({0.0, 0.0, 200.0, 100.0});

    Image image;
    REQUIRE(image.create(200, 100, 4, Image::PixelType::UInt8));
    auto gc = GraphicContext::createGraphicContext(image);
    REQUIRE(gc != nullptr);

    view.draw(*gc, {0.0, 0.0, 200.0, 100.0});

    CHECK(image.pixel<uint8_t>(60, 14, 0) < 80);
    CHECK(image.pixel<uint8_t>(60, 14, 1) < 80);
    CHECK(image.pixel<uint8_t>(60, 14, 2) > 200);
}
#endif
