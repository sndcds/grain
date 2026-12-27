#include <grain/Platform/App.hpp>
#include <grain/Platform/Platform.hpp>
#include <grain/Platform/Window.hpp>
#include <grain/UI/Button.hpp>
#include <grain/UI/Popup.hpp>
#include <grain/UI/View.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers.hpp>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace Grain;

namespace {

class ScaleView final : public View {
  public:
    explicit ScaleView(const Rectd& origin) : origin_(origin) {
        setLayoutBounds(origin);
    }

  protected:
    auto mapRectToParent(const Rectd& rect) const -> Rectd override {
        return {origin_.x + (rect.x - origin_.x) * 2.0, origin_.y + (rect.y - origin_.y) * 2.0,
                rect.width * 2.0, rect.height * 2.0};
    }

    auto mapRectFromParent(const Rectd& rect) const -> Rectd override {
        return {origin_.x + (rect.x - origin_.x) / 2.0, origin_.y + (rect.y - origin_.y) / 2.0,
                rect.width / 2.0, rect.height / 2.0};
    }

  private:
    Rectd origin_;
};

class FakePlatformPopup final : public Platform::Popup {
  public:
    void show(Platform::Window& parent, Platform::View* content, const Rectd& anchor,
              const Sized& size, const PopupOptions& options) override {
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
    }

    void hide() override {
        ++hide_count;
        if (throw_hide) {
            throw std::runtime_error("hide");
        }
        if (!fail_hide) {
            visible_ = false;
        }
    }

    void reposition(const Rectd& anchor) override {
        anchor_ = anchor;
    }

    void resize(const Sized& size) override {
        size_ = size;
    }

    auto isVisible() const -> bool override {
        if (throw_visibility_once) {
            throw_visibility_once = false;
            throw std::runtime_error("visibility");
        }
        return visible_;
    }

    auto setDismissalHandler(DismissalHandler handler) -> bool override {
        dismissal_handler_ = std::move(handler);
        return true;
    }

    auto presentationGeneration() const -> std::uint64_t override {
        return presentation_generation_;
    }

    void simulateNativeDismiss(PopupCloseReason reason, std::uint64_t generation) {
        if (generation == presentation_generation_) {
            visible_ = false;
            ++native_dismiss_count;
        }
        if (dismissal_handler_) {
            dismissal_handler_(reason, generation);
        }
    }

    int show_count = 0;
    int hide_count = 0;
    int native_dismiss_count = 0;
    bool visible_ = false;
    bool fail_hide = false;
    bool throw_hide = false;
    mutable bool throw_visibility_once = false;
    std::uint64_t presentation_generation_ = 0;
    Platform::Window* parent_ = nullptr;
    Platform::View* content_ = nullptr;
    Rectd anchor_{};
    Sized size_{};
    PopupOptions options_{};
    DismissalHandler dismissal_handler_;
};

auto makeWindow(const std::string& tag) -> Window* {
    auto& app = App::instance();
    REQUIRE(app.getWindow(tag) == nullptr);
    Window* window = app.addWindow(tag, "Grain Popup Primitive Test", Recti{40, 60, 320, 240});
    REQUIRE(window != nullptr);
    return window;
}

} // namespace

TEST_CASE("UIElement shares root coordinate transforms between Views and Components",
          "[Popup][Geometry]") {
    View root;
    auto& scale = root.addChild<ScaleView>(Rectd{10.0, 20.0, 100.0, 80.0});
    auto& button = scale.addChild<Button>("Anchor");
    const Rectd local{15.0, 25.0, 30.0, 10.0};
    button.layoutPositioning(local);

    const Rectd expected{20.0, 30.0, 60.0, 20.0};
    CHECK(button.mapRectToRoot(local) == expected);
    CHECK(scale.mapRectToRoot(local) == expected);
    CHECK(root.mapRectToRoot(local) == local);
    CHECK(button.mapPointFromRoot(Vec2d{20.0, 30.0}) == Vec2d{15.0, 25.0});
    CHECK(scale.mapPointFromRoot(Vec2d{20.0, 30.0}) == Vec2d{15.0, 25.0});

    CHECK(root.hostWindow() == nullptr);
    CHECK(button.hostWindow() == nullptr);
}

TEST_CASE("Window root association is visible to descendant elements", "[Popup][Native]") {
    Window* window = makeWindow("popup-host-association-test");
    auto& root = window->rootView();
    auto& child = root.addChild<Button>("Child");

    CHECK(root.hostWindow() == window);
    CHECK(child.hostWindow() == window);

    Button standalone("Standalone");
    CHECK(standalone.hostWindow() == nullptr);
}

TEST_CASE("Popup close reasons are exactly once and generation scoped", "[Popup][Native]") {
    Window* window = makeWindow("popup-close-generation-test");
    auto backend = std::make_unique<FakePlatformPopup>();
    auto* fake = backend.get();
    auto content = std::make_unique<View>();
    auto& button = content->addChild<Button>("Item");

    PopupOptions options;
    options.accepts_keyboard_focus = true;
    Popup popup(*window, std::move(content), Rectd{1.0, 2.0, 30.0, 20.0}, Sized{100.0, 80.0},
                options, std::move(backend));

    std::vector<PopupCloseEvent> events;
    auto connection = popup.closed.connect([&](PopupCloseEvent event) { events.push_back(event); });

    popup.show();
    REQUIRE(popup.isVisible());
    CHECK(popup.generation() == 1);
    CHECK(button.focused());
    CHECK(popup.dismiss(PopupCloseReason::Programmatic));
    REQUIRE(events.size() == 1);
    CHECK(events[0].reason == PopupCloseReason::Programmatic);
    CHECK(events[0].generation == 1);
    CHECK_FALSE(button.focused());
    CHECK_FALSE(popup.dismiss(PopupCloseReason::Programmatic));
    popup.hide();
    CHECK(events.size() == 1);

    popup.show();
    REQUIRE(popup.generation() == 2);
    fake->simulateNativeDismiss(PopupCloseReason::OutsideClick, 1);
    CHECK(popup.isVisible());
    CHECK(events.size() == 1);

    fake->simulateNativeDismiss(PopupCloseReason::OutsideClick, 2);
    CHECK_FALSE(popup.isVisible());
    REQUIRE(events.size() == 2);
    CHECK(events[1].reason == PopupCloseReason::OutsideClick);
    CHECK(events[1].generation == 2);
    CHECK(fake->native_dismiss_count == 1);

    popup.show();
    REQUIRE(popup.generation() == 3);
    fake->simulateNativeDismiss(PopupCloseReason::Escape, 3);
    REQUIRE(events.size() == 3);
    CHECK(events[2].reason == PopupCloseReason::Escape);
    CHECK(events[2].generation == 3);

    popup.show();
    REQUIRE(popup.generation() == 4);
    CHECK(popup.dismiss(PopupCloseReason::Activation));
    REQUIRE(events.size() == 4);
    CHECK(events[3].reason == PopupCloseReason::Activation);
    CHECK(events[3].generation == 4);

    popup.show();
    REQUIRE(popup.generation() == 5);
    popup.hide();
    REQUIRE(events.size() == 5);
    CHECK(events[4].reason == PopupCloseReason::Programmatic);
    CHECK(events[4].generation == 5);
}

TEST_CASE("Popup failed hides remain armed and close exceptions preserve state",
          "[Popup][Native][Errors]") {
    Window* window = makeWindow("popup-close-error-test");
    auto backend = std::make_unique<FakePlatformPopup>();
    auto* fake = backend.get();
    Popup popup(*window, std::make_unique<View>(), Rectd{}, Sized{100.0, 80.0}, PopupOptions{},
                std::move(backend));

    std::vector<PopupCloseEvent> events;
    auto connection = popup.closed.connect([&](PopupCloseEvent event) { events.push_back(event); });

    popup.show();
    fake->fail_hide = true;
    CHECK_FALSE(popup.dismiss(PopupCloseReason::Programmatic));
    CHECK(popup.isVisible());
    CHECK(events.empty());

    fake->fail_hide = false;
    CHECK(popup.dismiss(PopupCloseReason::Escape));
    REQUIRE(events.size() == 1);
    CHECK(events[0].reason == PopupCloseReason::Escape);
    CHECK(events[0].generation == 1);

    auto throwing_connection =
        popup.closed.connect([](PopupCloseEvent) -> void { throw std::runtime_error("closed"); });
    popup.show();
    REQUIRE(popup.generation() == 2);
    CHECK_THROWS_WITH(popup.dismiss(PopupCloseReason::Activation), "closed");
    CHECK_FALSE(popup.isVisible());
    CHECK_FALSE(popup.dismiss(PopupCloseReason::Activation));

    popup.show();
    CHECK(popup.isVisible());
    CHECK(popup.generation() == 3);
}

TEST_CASE("Popup visibility failures preserve errors and permit recovery",
          "[Popup][Native][Errors]") {
    SECTION("show recovers after a one-shot visibility failure") {
        Window* window = makeWindow("popup-visibility-show-recovery-test");
        auto backend = std::make_unique<FakePlatformPopup>();
        auto* fake = backend.get();
        Popup popup(*window, std::make_unique<View>(), Rectd{}, Sized{100.0, 80.0}, PopupOptions{},
                    std::move(backend));
        std::vector<PopupCloseEvent> events;
        auto connection = popup.closed.connect([&](PopupCloseEvent event) { events.push_back(event); });

        popup.show();
        REQUIRE(popup.generation() == 1);
        fake->throw_visibility_once = true;
        CHECK_THROWS_WITH(popup.dismiss(PopupCloseReason::Programmatic), "visibility");
        CHECK(events.empty());
        CHECK_FALSE(popup.isVisible());

        popup.show();
        CHECK(popup.isVisible());
        CHECK(popup.generation() == 2);
        CHECK(popup.dismiss(PopupCloseReason::Escape));
        REQUIRE(events.size() == 1);
        CHECK(events[0].reason == PopupCloseReason::Escape);
        CHECK(events[0].generation == 2);
        CHECK_FALSE(popup.dismiss(PopupCloseReason::Escape));
        CHECK(events.size() == 1);
    }

    SECTION("the first hide error survives and a later dismiss closes once") {
        Window* window = makeWindow("popup-visibility-dismiss-recovery-test");
        auto backend = std::make_unique<FakePlatformPopup>();
        auto* fake = backend.get();
        Popup popup(*window, std::make_unique<View>(), Rectd{}, Sized{100.0, 80.0}, PopupOptions{},
                    std::move(backend));
        std::vector<PopupCloseEvent> events;
        auto connection = popup.closed.connect([&](PopupCloseEvent event) { events.push_back(event); });

        popup.show();
        REQUIRE(popup.generation() == 1);
        fake->throw_hide = true;
        fake->throw_visibility_once = true;
        CHECK_THROWS_WITH(popup.dismiss(PopupCloseReason::Activation), "hide");
        CHECK(events.empty());
        CHECK(popup.isVisible());

        fake->throw_hide = false;
        CHECK(popup.dismiss(PopupCloseReason::Activation));
        REQUIRE(events.size() == 1);
        CHECK(events[0].reason == PopupCloseReason::Activation);
        CHECK(events[0].generation == 1);
        CHECK_FALSE(popup.dismiss(PopupCloseReason::Activation));
        CHECK(events.size() == 1);
    }
}

TEST_CASE("Popup view anchoring maps exactly once and preserves legacy reposition",
          "[Popup][Geometry][Native]") {
    Window* window = makeWindow("popup-anchor-mapping-test");
    auto backend = std::make_unique<FakePlatformPopup>();
    auto* fake = backend.get();
    Popup popup(*window, std::make_unique<View>(), Rectd{}, Sized{100.0, 80.0}, PopupOptions{},
                std::move(backend));

    ScaleView coordinate_view(Rectd{10.0, 20.0, 100.0, 80.0});
    const Rectd local{15.0, 25.0, 30.0, 10.0};
    popup.repositionInView(coordinate_view, local);
    CHECK(fake->anchor_ == Rectd{20.0, 30.0, 60.0, 20.0});

    const Rectd legacy{1.0, 2.0, 3.0, 4.0};
    popup.reposition(legacy);
    CHECK(fake->anchor_ == legacy);
}
