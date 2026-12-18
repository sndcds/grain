
#include <Grain.hpp>
#include <grain/UI/Viewport.hpp>
#include <grain/UI/Button.hpp>
#include <grain/UI/Slider.hpp>

#include <cmath>
#include <string>

using namespace Grain;


//------------------------------------------------------------------------------
//  Styles
//------------------------------------------------------------------------------

namespace ViewportDemoStyles {

inline auto create(UIStyles& styles) -> void {

    // Root: menu, main area, footer.
    LayoutViewStyle root;
    root.direction = LayoutDirection::TopToBottom;
    root.element.padding = {0, 0, 0, 0};
    root.element.child_gap = 0;

    styles.defineViewStyle("root", root);


    // Triangle content view.
    LayoutViewStyle triangle;
    triangle.direction = LayoutDirection::TopToBottom;
    triangle.element.padding = {0, 0, 0, 0};

    triangle.element.sizing.width.type = LayoutSizingType::Grow;
    triangle.element.sizing.height.type = LayoutSizingType::Grow;

    styles.defineViewStyle("triangle", triangle);


    // Top menu.
    LayoutViewStyle menu;
    menu.direction = LayoutDirection::LeftToRight;
    menu.element.padding = {8, 8, 0, 0};
    menu.element.child_gap = 12;

    menu.element.sizing.width.type = LayoutSizingType::Grow;
    menu.element.sizing.height.type = LayoutSizingType::Fixed;
    menu.element.sizing.height.min_value = 44;
    menu.element.sizing.height.max_value = 44;

    styles.defineViewStyle("menu", menu);


    // Main horizontal area.
    LayoutViewStyle main;
    main.direction = LayoutDirection::LeftToRight;
    main.element.padding = {0, 0, 0, 0};
    main.element.child_gap = 0;

    main.element.sizing.width.type = LayoutSizingType::Grow;
    main.element.sizing.height.type = LayoutSizingType::Grow;

    styles.defineViewStyle("main", main);


    // Left icon/tool area.
    LayoutViewStyle tools;
    tools.direction = LayoutDirection::TopToBottom;
    tools.element.padding = {6, 6, 8, 8};
    tools.element.child_gap = 4;

    tools.element.sizing.width.type = LayoutSizingType::Fixed;
    tools.element.sizing.width.min_value = 100;
    tools.element.sizing.width.max_value = 100;
    tools.element.sizing.height.type = LayoutSizingType::Grow;

    styles.defineViewStyle("tools", tools);


    // Center viewport.
    LayoutViewStyle viewport;
    viewport.direction = LayoutDirection::TopToBottom;
    viewport.element.padding = {0, 0, 0, 0};

    viewport.element.sizing.width.type = LayoutSizingType::Grow;
    viewport.element.sizing.height.type = LayoutSizingType::Grow;

    styles.defineViewStyle("viewport", viewport);


    // Right palette area.
    LayoutViewStyle palette;
    palette.direction = LayoutDirection::TopToBottom;
    palette.element.padding = {8, 8, 8, 8};
    palette.element.child_gap = 8;

    palette.element.sizing.width.type = LayoutSizingType::Fixed;
    palette.element.sizing.width.min_value = 100;
    palette.element.sizing.width.max_value = 100;
    palette.element.sizing.height.type = LayoutSizingType::Grow;

    styles.defineViewStyle("palette", palette);


    // Footer.
    LayoutComponentStyle footer;
    footer.element.padding = {8, 8, 4, 4};

    footer.element.sizing.width.type = LayoutSizingType::Grow;
    footer.element.sizing.height.type = LayoutSizingType::Fixed;
    footer.element.sizing.height.min_value = 40;
    footer.element.sizing.height.max_value = 40;

    styles.defineComponentStyle("footer", footer);


    // Menu items.
    LayoutComponentStyle menu_item;
    menu_item.element.padding = {8, 8, 4, 4};

    styles.defineComponentStyle("menu-item", menu_item);


    // Zoom buttons.
    LayoutComponentStyle zoom_button;
    zoom_button.element.padding = {4, 4, 8, 8};

    zoom_button.element.sizing.width.type = LayoutSizingType::Fixed;
    zoom_button.element.sizing.width.min_value = 32;
    zoom_button.element.sizing.width.max_value = 32;

    zoom_button.element.sizing.height.type = LayoutSizingType::Fixed;
    zoom_button.element.sizing.height.min_value = 28;
    zoom_button.element.sizing.height.max_value = 28;

    styles.defineComponentStyle("zoom-button", zoom_button);


    // Zoom slider.
    LayoutComponentStyle zoom_slider;
    zoom_slider.element.padding = {4, 4, 4, 4};

    zoom_slider.element.sizing.width.type = LayoutSizingType::Fixed;
    zoom_slider.element.sizing.width.min_value = 140;
    zoom_slider.element.sizing.width.max_value = 140;

    zoom_slider.element.sizing.height.type = LayoutSizingType::Fixed;
    zoom_slider.element.sizing.height.min_value = 28;
    zoom_slider.element.sizing.height.max_value = 28;

    styles.defineComponentStyle("zoom-slider", zoom_slider);


    // Zoom percentage label.
    LayoutComponentStyle zoom_label;
    zoom_label.element.padding = {4, 4, 8, 4};

    zoom_label.element.sizing.width.type = LayoutSizingType::Fixed;
    zoom_label.element.sizing.width.min_value = 52;
    zoom_label.element.sizing.width.max_value = 52;

    styles.defineComponentStyle("zoom-label", zoom_label);


    // Tool labels.
    LayoutComponentStyle tool_item;
    tool_item.element.padding = {4, 4, 5, 5};

    tool_item.element.sizing.width.type = LayoutSizingType::Grow;
    tool_item.element.sizing.height.type = LayoutSizingType::Fixed;
    tool_item.element.sizing.height.min_value = 30;
    tool_item.element.sizing.height.max_value = 30;

    styles.defineComponentStyle("tool-item", tool_item);


    // Palette heading.
    LayoutComponentStyle palette_heading;
    palette_heading.element.padding = {0, 0, 2, 4};

    styles.defineComponentStyle("palette-heading", palette_heading);


    // Palette swatches.
    LayoutViewStyle swatch;
    swatch.direction = LayoutDirection::TopToBottom;
    swatch.element.padding = {0, 0, 0, 0};

    swatch.element.sizing.width.type = LayoutSizingType::Grow;
    swatch.element.sizing.height.type = LayoutSizingType::Fixed;
    swatch.element.sizing.height.min_value = 20;
    swatch.element.sizing.height.max_value = 20;

    styles.defineViewStyle("swatch", swatch);
}

} // namespace ViewportDemoStyles


//------------------------------------------------------------------------------
//  SurfaceView
//------------------------------------------------------------------------------

class SurfaceView : public View {
public:

    explicit SurfaceView(Color color)
        : color_(color) {
    }

    void drawContent(
        GraphicContext& gc,
        const Rectd& dirty_rect
    ) override {

        (void)dirty_rect;

        gc.setFillColor(color_);
        gc.fillRect({
            0,
            0,
            bounds().width,
            bounds().height
        });
    }

private:
    Color color_;
};


//------------------------------------------------------------------------------
//  PaletteSwatch
//------------------------------------------------------------------------------

class PaletteSwatch : public View {
public:

    explicit PaletteSwatch(Color color)
        : color_(color) {
    }

    void drawContent(
        GraphicContext& gc,
        const Rectd& dirty_rect
    ) override {

        (void)dirty_rect;

        const Rectd rect{
            0,
            0,
            bounds().width,
            bounds().height
        };

        gc.setFillColor(color_);
        gc.fillRect(rect);

        gc.setStrokeColor(Color::fromRGBA32(0x00000030));
        gc.setStrokeWidth(1.0);
        gc.strokeRect(rect);
    }

private:
    Color color_;
};


//------------------------------------------------------------------------------
//  TriangleView
//------------------------------------------------------------------------------

class TriangleView : public View {
public:

    TriangleView() = default;

    void drawContent(
        GraphicContext& gc,
        const Rectd& dirty_rect
    ) override {

        (void)dirty_rect;

        const double width = bounds().width;
        const double height = bounds().height;

        if (width <= 0.0 || height <= 0.0) {
            return;
        }

        // Background.
        gc.setFillColor({0.97f, 0.97f, 0.98f, 1.0f});
        gc.fillRect({0.0, 0.0, width, height});

        // Triangle.
        const Vec2d a{width * 0.5, height * 0.2};
        const Vec2d b{width * 0.2, height * 0.8};
        const Vec2d c{width * 0.8, height * 0.8};

        gc.beginPath();
        gc.moveTo(a);
        gc.lineTo(b);
        gc.lineTo(c);
        gc.closePath();

        gc.setFillColor({0.3f, 0.5f, 0.85f, 0.25f});
        gc.fillPath();

        gc.setStrokeColor({0.12f, 0.25f, 0.5f, 1.0f});
        gc.setStrokeWidth(3.0);
        gc.strokePath();

        // Circumcircle reference.
        const Vec2d center{
            width * 0.5,
            height * 0.5
        };

        gc.setStrokeColor({0.3f, 0.5f, 0.85f, 0.25f});
        gc.setStrokeWidth(1.0);

        const double radius = std::min(width, height) * 0.3;
        gc.fillCircle(center, radius);
        gc.strokeCircle(center, radius);
    }
};


//------------------------------------------------------------------------------
//  DemoViewport
//------------------------------------------------------------------------------

class DemoViewport : public Viewport {
public:

    void onMouseEvent(const Event& event) override {

        if (event.type_ == EventType::MouseWheel &&
            event.hasKeyModifier(KeyModifiers::Control)) {

            // Mouse positions are in the window coordinate system.
            // Convert them to viewport-local coordinates.
            const Vec2d local_position{
                event.mouse_pos_.x - bounds().x,
                event.mouse_pos_.y - bounds().y
            };

            const double factor = std::pow(
                1.1,
                event.mouse_wheel_.y
            );

            zoomAt(local_position, factor);
            return;
        }

        // Preserve normal scrolling and scrollbar interaction.
        Viewport::onMouseEvent(event);
    }
};


//------------------------------------------------------------------------------
//  ViewportDemoWindow
//------------------------------------------------------------------------------

class ViewportDemoWindow {
public:

    explicit ViewportDemoWindow(App& app) {

        ViewportDemoStyles::create(styles_);

        window_ = app.addWindow(
            "viewport_demo",
            "Grain Viewport Demo",
            {0, 0, 1200, 800}
        );

        auto& root = window_->rootView();
        root.setStyle(styles_.viewStyle("root"));


        //----------------------------------------------------------------------
        //  Menu
        //----------------------------------------------------------------------

        auto& menu = root.addChild<SurfaceView>(
            Color::fromRGBA32(0xE9EBEFFF)
        );

        menu.setStyle(styles_.viewStyle("menu"));

        for (const char* item : {
            "File",
            "Edit",
            "View",
            "Arrange",
            "Help"
        }) {

            menu.addChild<Label>(item).setStyle(
                styles_.componentStyle("menu-item")
            );
        }


        // Zoom controls.
        auto& zoom_out = menu.addChild<Button>("-");
        zoom_out.setStyle(
            styles_.componentStyle("zoom-button")
        );

        auto& zoom_in = menu.addChild<Button>("+");
        zoom_in.setStyle(
            styles_.componentStyle("zoom-button")
        );

        zoom_slider_ = &menu.addChild<Slider>(
            0.1,
            8.0,
            1.0
        );

        zoom_slider_->setStyle(
            styles_.componentStyle("zoom-slider")
        );

        zoom_slider_->setStep(0.05);

        zoom_label_ = &menu.addChild<Label>("100%");
        zoom_label_->setStyle(
            styles_.componentStyle("zoom-label")
        );

        auto& zoom_reset = menu.addChild<Button>("Reset");
        zoom_reset.setStyle(
            styles_.componentStyle("zoom-button")
        );


        //----------------------------------------------------------------------
        //  Main area
        //----------------------------------------------------------------------

        auto& main = root.addChild<View>();
        main.setStyle(styles_.viewStyle("main"));


        //----------------------------------------------------------------------
        //  Left tool area
        //----------------------------------------------------------------------

        auto& tools = main.addChild<SurfaceView>(
            Color::fromRGBA32(0xECEEF2FF)
        );

        tools.setStyle(styles_.viewStyle("tools"));

        tools.addChild<Label>("Tools").setStyle(
            styles_.componentStyle("palette-heading")
        );

        for (const char* item : {
            "Select",
            "Move",
            "Pen",
            "Line",
            "Triangle",
            "Circle"
        }) {

            tools.addChild<Label>(item).setStyle(
                styles_.componentStyle("tool-item")
            );
        }


        //----------------------------------------------------------------------
        //  Center viewport
        //----------------------------------------------------------------------

        auto& viewport = main.addChild<DemoViewport>();
        viewport_ = &viewport;

        viewport.setStyle(styles_.viewStyle("viewport"));

        // Virtual content area.
        viewport.setContentSize({1000.0, 800.0});

        // Triangle is a child of the viewport's content view.
        auto& triangle = viewport.contentView().addChild<TriangleView>();

        triangle.setStyle(styles_.viewStyle("triangle"));


        //----------------------------------------------------------------------
        //  Right palette area
        //----------------------------------------------------------------------

        auto& palette = main.addChild<SurfaceView>(
            Color::fromRGBA32(0xECEEF2FF)
        );

        palette.setStyle(styles_.viewStyle("palette"));

        palette.addChild<Label>("Palette").setStyle(
            styles_.componentStyle("palette-heading")
        );

        palette.addChild<PaletteSwatch>(
            Color::fromRGBA32(0xE85D75FF)
        ).setStyle(styles_.viewStyle("swatch"));

        palette.addChild<PaletteSwatch>(
            Color::fromRGBA32(0xF2A65AFF)
        ).setStyle(styles_.viewStyle("swatch"));

        palette.addChild<PaletteSwatch>(
            Color::fromRGBA32(0xF2D35EFF)
        ).setStyle(styles_.viewStyle("swatch"));

        palette.addChild<PaletteSwatch>(
            Color::fromRGBA32(0x63B98AFF)
        ).setStyle(styles_.viewStyle("swatch"));

        palette.addChild<PaletteSwatch>(
            Color::fromRGBA32(0x55A6D9FF)
        ).setStyle(styles_.viewStyle("swatch"));

        palette.addChild<PaletteSwatch>(
            Color::fromRGBA32(0x8068B5FF)
        ).setStyle(styles_.viewStyle("swatch"));

        palette.addChild<PaletteSwatch>(
            Color::fromRGBA32(0x333B4AFF)
        ).setStyle(styles_.viewStyle("swatch"));


        //----------------------------------------------------------------------
        //  Footer
        //----------------------------------------------------------------------

        root.addChild<Label>(
            "Ctrl + Mouse Wheel: Zoom at Pointer"
            "    |    Mouse Wheel: Scroll"
            "    |    Zoom: 10% - 800%"
        ).setStyle(styles_.componentStyle("footer"));


        //----------------------------------------------------------------------
        //  Zoom control connections
        //----------------------------------------------------------------------

        zoom_out_connection_ = zoom_out.clicked.connect([this]() {
            viewport_->zoomOut();
            synchronizeZoomControls();
        });

        zoom_in_connection_ = zoom_in.clicked.connect([this]() {
            viewport_->zoomIn();
            synchronizeZoomControls();
        });

        zoom_reset_connection_ = zoom_reset.clicked.connect([this]() {
            viewport_->resetZoom();
            synchronizeZoomControls();
        });

        zoom_slider_connection_ = zoom_slider_->valueChanged.connect(
            [this](double value) {
                viewport_->setZoom(value);
                updateZoomLabel();
            }
        );


        //----------------------------------------------------------------------
        //  Layout and show
        //----------------------------------------------------------------------

        window_->updateLayout();

        updateZoomLabel();

        window_->show();
    }


private:

    void updateZoomLabel() {

        const int percentage = static_cast<int>(
            std::round(viewport_->zoom() * 100.0)
        );

        zoom_label_->setText(
            std::to_string(percentage) + "%"
        );
    }


    void synchronizeZoomControls() {

        zoom_slider_->setValue(viewport_->zoom());
        updateZoomLabel();
    }


private:

    // Styles must outlive the views using them.
    UIStyles styles_;

    // The App owns the actual Window.
    Window* window_ = nullptr;

    // Viewport and zoom controls.
    DemoViewport* viewport_ = nullptr;
    Slider* zoom_slider_ = nullptr;
    Label* zoom_label_ = nullptr;

    // Keep signal connections alive.
    Events::Emitter<>::Connection zoom_in_connection_;
    Events::Emitter<>::Connection zoom_out_connection_;
    Events::Emitter<>::Connection zoom_reset_connection_;

    Events::Emitter<double>::Connection zoom_slider_connection_;
};


//------------------------------------------------------------------------------
//  Main
//------------------------------------------------------------------------------

int main() {

    auto& app = App::instance();

    ViewportDemoWindow demo(app);

    app.run();

    return 0;
}
