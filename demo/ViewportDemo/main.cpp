
#include <Grain.hpp>
#include <grain/UI/Viewport.hpp>

#include <array>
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


    // Top menu.
    LayoutViewStyle menu;
    menu.direction = LayoutDirection::LeftToRight;
    menu.element.padding = {8, 8, 0, 0};
    menu.element.child_gap = 12;

    menu.element.sizing.width.type = LayoutSizingType::Grow;
    menu.element.sizing.height.type = LayoutSizingType::Fixed;
    menu.element.sizing.height.min_value = 36;
    menu.element.sizing.height.max_value = 36;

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

        gc.save();

        // Background.
        gc.setFillColor(Color::fromRGBA32(0xF7F8FAFF));
        gc.fillRect({0, 0, width, height});


        // Subtle grid.
        gc.setStrokeColor(Color::fromRGBA32(0xDDE1E8FF));
        gc.setStrokeWidth(1.0);

        constexpr double grid_spacing = 32.0;

        for (double x = grid_spacing; x < width; x += grid_spacing) {
            gc.beginPath();
            gc.moveTo({x, 0});
            gc.lineTo({x, height});
            gc.strokePath();
        }

        for (double y = grid_spacing; y < height; y += grid_spacing) {
            gc.beginPath();
            gc.moveTo({0, y});
            gc.lineTo({width, y});
            gc.strokePath();
        }


        // Triangle geometry.
        const Vec2d center{
            width * 0.5,
            height * 0.5
        };

        const double size = std::min(width, height) * 0.32;

        const std::array<Vec2d, 3> points = {{
            {center.x, center.y - size},
            {center.x - size, center.y + size * 0.72},
            {center.x + size, center.y + size * 0.72}
        }};


        // Triangle fill.
        gc.beginPath();
        gc.moveTo(points[0]);
        gc.lineTo(points[1]);
        gc.lineTo(points[2]);
        gc.closePath();

        gc.setFillColor({0.30f, 0.52f, 0.88f, 0.18f});
        gc.fillPath();


        // Triangle outline.
        gc.setStrokeColor({0.16f, 0.32f, 0.62f, 1.0f});
        gc.setStrokeWidth(3.0);
        gc.strokePath();


        // Vertices.
        for (const auto& point : points) {

            gc.setFillColor(Color::white());
            gc.fillCircle(point, 7.0);

            gc.setFillColor({0.16f, 0.32f, 0.62f, 1.0f});
            gc.fillCircle(point, 4.5);
        }

        gc.restore();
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

        for (const char* item : {"File", "Edit", "View", "Arrange", "Help"}) {

            menu.addChild<Label>(item).setStyle(
                styles_.componentStyle("menu-item")
            );
        }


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

        auto& viewport = main.addChild<Viewport>();

        viewport.setStyle(styles_.viewStyle("viewport"));

        // The triangle is a child of the viewport's content view.
        // Viewport handles clipping and scrolling.
        auto& triangle = viewport.contentView().addChild<TriangleView>();

        LayoutViewStyle triangle_style;
        triangle_style.direction = LayoutDirection::TopToBottom;
        triangle_style.element.padding = {0, 0, 0, 0};
        triangle_style.element.sizing.width.type = LayoutSizingType::Grow;
        triangle_style.element.sizing.height.type = LayoutSizingType::Grow;

        triangle.setStyle(triangle_style);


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
            "Ready    |    Viewport Demo    |    Triangle"
        ).setStyle(styles_.componentStyle("footer"));


        //----------------------------------------------------------------------
        //  Layout and show
        //----------------------------------------------------------------------

        window_->updateLayout();
        window_->show();
    }

private:

    // Styles must outlive the views using them.
    UIStyles styles_;

    // The App owns the actual Window.
    Window* window_ = nullptr;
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
