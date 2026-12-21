#include "ViewportDemoWindow.hpp"

#include <Grain.hpp>
#include <grain/UI/Button.hpp>
#include <grain/UI/Label.hpp>

#include "Modes/TriangleMode.hpp"
#include "Modes/TextMode.hpp"
#include "Modes/ObjMode.hpp"
#include "Modes/TreeMode.hpp"
#include "Modes/TextEditorMode.hpp"

#include <cmath>
#include <memory>
#include <string>

using namespace Grain;

namespace {

class SurfaceView : public View {
public:
    explicit SurfaceView(Color color) : color_(color) {}

    void drawContent(GraphicContext& gc, const Rectd& dirty_rect) override {
        (void)dirty_rect;
        gc.setFillColor(color_);
        gc.fillRect({0.0, 0.0, bounds().width, bounds().height});
    }

private:
    Color color_;
};

class DemoViewport : public Viewport {
public:
    void onMouseEvent(const Event& event) override {
        if (event.type_ == EventType::MouseWheel &&
            event.hasKeyModifier(KeyModifiers::Alt)) {
            constexpr double zoom_sensitivity = 0.002;
            const double factor = std::exp(
                event.mouse_wheel_.y * zoom_sensitivity
            );
            zoomAt(event.mouse_pos_, factor);
            return;
        }

        Viewport::onMouseEvent(event);
    }
};

void createStyles(UIStyles& styles) {
    LayoutViewStyle root;
    root.direction = LayoutDirection::TopToBottom;
    root.element.padding = {0, 0, 0, 0};
    root.element.child_gap = 0;
    styles.defineViewStyle("root", root);

    LayoutViewStyle menu;
    menu.direction = LayoutDirection::LeftToRight;
    menu.element.padding = {8, 8, 0, 0};
    menu.element.child_gap = 8;
    menu.element.sizing.width.type = LayoutSizingType::Grow;
    menu.element.sizing.height.type = LayoutSizingType::Fixed;
    menu.element.sizing.height.min_value = 44;
    menu.element.sizing.height.max_value = 44;
    styles.defineViewStyle("menu", menu);

    LayoutViewStyle main;
    main.direction = LayoutDirection::LeftToRight;
    main.element.padding = {0, 0, 0, 0};
    main.element.child_gap = 0;
    main.element.sizing.width.type = LayoutSizingType::Grow;
    main.element.sizing.height.type = LayoutSizingType::Grow;
    styles.defineViewStyle("main", main);

    LayoutViewStyle tools;
    tools.direction = LayoutDirection::TopToBottom;
    tools.element.padding = {6, 6, 8, 8};
    tools.element.child_gap = 4;
    tools.element.sizing.width.type = LayoutSizingType::Fixed;
    tools.element.sizing.width.min_value = 100;
    tools.element.sizing.width.max_value = 100;
    tools.element.sizing.height.type = LayoutSizingType::Grow;
    styles.defineViewStyle("tools", tools);

    LayoutViewStyle viewport;
    viewport.direction = LayoutDirection::TopToBottom;
    viewport.element.padding = {0, 0, 0, 0};
    viewport.element.sizing.width.type = LayoutSizingType::Grow;
    viewport.element.sizing.height.type = LayoutSizingType::Grow;
    styles.defineViewStyle("viewport", viewport);

    LayoutViewStyle palette;
    palette.direction = LayoutDirection::TopToBottom;
    palette.element.padding = {8, 8, 8, 8};
    palette.element.child_gap = 8;
    palette.element.sizing.width.type = LayoutSizingType::Fixed;
    palette.element.sizing.width.min_value = 100;
    palette.element.sizing.width.max_value = 100;
    palette.element.sizing.height.type = LayoutSizingType::Grow;
    styles.defineViewStyle("palette", palette);

    LayoutViewStyle content;
    content.direction = LayoutDirection::TopToBottom;
    content.element.padding = {0, 0, 0, 0};
    content.element.sizing.width.type = LayoutSizingType::Grow;
    content.element.sizing.height.type = LayoutSizingType::Grow;
    styles.defineViewStyle("content", content);

    LayoutComponentStyle footer;
    footer.element.padding = {8, 8, 4, 4};
    footer.element.sizing.width.type = LayoutSizingType::Grow;
    footer.element.sizing.height.type = LayoutSizingType::Fixed;
    footer.element.sizing.height.min_value = 40;
    footer.element.sizing.height.max_value = 40;
    styles.defineComponentStyle("footer", footer);

    LayoutComponentStyle menu_item;
    menu_item.element.padding = {8, 8, 4, 4};
    styles.defineComponentStyle("menu-item", menu_item);

    LayoutComponentStyle zoom_button;
    zoom_button.element.padding = {4, 4, 8, 8};
    zoom_button.element.sizing.width.type = LayoutSizingType::Fixed;
    zoom_button.element.sizing.width.min_value = 32;
    zoom_button.element.sizing.width.max_value = 32;
    zoom_button.element.sizing.height.type = LayoutSizingType::Fixed;
    zoom_button.element.sizing.height.min_value = 28;
    zoom_button.element.sizing.height.max_value = 28;
    styles.defineComponentStyle("zoom-button", zoom_button);

    LayoutComponentStyle zoom_slider;
    zoom_slider.element.padding = {4, 4, 4, 4};
    zoom_slider.element.sizing.width.type = LayoutSizingType::Fixed;
    zoom_slider.element.sizing.width.min_value = 140;
    zoom_slider.element.sizing.width.max_value = 140;
    zoom_slider.element.sizing.height.type = LayoutSizingType::Fixed;
    zoom_slider.element.sizing.height.min_value = 28;
    zoom_slider.element.sizing.height.max_value = 28;
    styles.defineComponentStyle("zoom-slider", zoom_slider);

    LayoutComponentStyle zoom_label;
    zoom_label.element.padding = {4, 4, 8, 4};
    zoom_label.element.sizing.width.type = LayoutSizingType::Fixed;
    zoom_label.element.sizing.width.min_value = 52;
    zoom_label.element.sizing.width.max_value = 52;
    styles.defineComponentStyle("zoom-label", zoom_label);

    LayoutComponentStyle tool_item;
    tool_item.element.padding = {4, 4, 5, 5};
    tool_item.element.sizing.width.type = LayoutSizingType::Grow;
    tool_item.element.sizing.height.type = LayoutSizingType::Fixed;
    tool_item.element.sizing.height.min_value = 30;
    tool_item.element.sizing.height.max_value = 30;
    styles.defineComponentStyle("tool-item", tool_item);

    LayoutComponentStyle palette_heading;
    palette_heading.element.padding = {0, 0, 2, 4};
    styles.defineComponentStyle("palette-heading", palette_heading);

    LayoutViewStyle swatch;
    swatch.direction = LayoutDirection::TopToBottom;
    swatch.element.padding = {0, 0, 0, 0};
    swatch.element.sizing.width.type = LayoutSizingType::Grow;
    swatch.element.sizing.height.type = LayoutSizingType::Fixed;
    swatch.element.sizing.height.min_value = 20;
    swatch.element.sizing.height.max_value = 20;
    styles.defineViewStyle("swatch", swatch);
}

class PaletteSwatch : public View {
public:
    explicit PaletteSwatch(Color color) : color_(color) {}

    void drawContent(GraphicContext& gc, const Rectd& dirty_rect) override {
        (void)dirty_rect;
        const Rectd rect{0.0, 0.0, bounds().width, bounds().height};
        gc.setFillColor(color_);
        gc.fillRect(rect);
        gc.setStrokeColor(Color::fromRGBA32(0x00000030));
        gc.setStrokeWidth(1.0);
        gc.strokeRect(rect);
    }

private:
    Color color_;
};

} // namespace

ViewportDemoWindow::ViewportDemoWindow(App& app) {
    createStyles(styles_);

    window_ = app.addWindow(
        "viewport_demo",
        "Grain Viewport Demo",
        {0, 0, 1200, 800}
    );

    auto& root = window_->rootView();
    root.setStyle(styles_.viewStyle("root"));

    auto& menu = root.addChild<SurfaceView>(
        Color::fromRGBA32(0xE9EBEFFF)
    );
    menu.setStyle(styles_.viewStyle("menu"));

    for (const char* item : {"File", "Edit", "View", "Arrange", "Help"}) {
        menu.addChild<Label>(item).setStyle(
            styles_.componentStyle("menu-item")
        );
    }

    auto& triangle_button = menu.addChild<Button>("Triangle");
    triangle_button.setStyle(styles_.componentStyle("menu-item"));

    auto& text_button = menu.addChild<Button>("Text");
    text_button.setStyle(styles_.componentStyle("menu-item"));

    auto& obj_button = menu.addChild<Button>("OBJ");
    obj_button.setStyle(styles_.componentStyle("menu-item"));

    auto& tree_button = menu.addChild<Button>("Tree");
    tree_button.setStyle(styles_.componentStyle("menu-item"));

    auto& text_editor_button = menu.addChild<Button>("Text Editor");
    text_editor_button.setStyle(styles_.componentStyle("menu-item"));

    auto& zoom_out = menu.addChild<Button>("-");
    zoom_out.setStyle(styles_.componentStyle("zoom-button"));

    auto& zoom_in = menu.addChild<Button>("+");
    zoom_in.setStyle(styles_.componentStyle("zoom-button"));

    zoom_slider_ = &menu.addChild<Slider>(0.1, 8.0, 1.0);
    zoom_slider_->setStyle(styles_.componentStyle("zoom-slider"));
    zoom_slider_->setStep(0.05);

    zoom_label_ = &menu.addChild<Label>("100%");
    zoom_label_->setStyle(styles_.componentStyle("zoom-label"));

    auto& zoom_reset = menu.addChild<Button>("Reset");
    zoom_reset.setStyle(styles_.componentStyle("zoom-button"));

    auto& main = root.addChild<View>();
    main.setStyle(styles_.viewStyle("main"));

    auto& tools = main.addChild<SurfaceView>(
        Color::fromRGBA32(0xECEEF2FF)
    );
    tools.setStyle(styles_.viewStyle("tools"));
    tools.addChild<Label>("Tools").setStyle(
        styles_.componentStyle("palette-heading")
    );

    for (const char* item : {"Select", "Move", "Pen", "Line", "Triangle", "Circle"}) {
        tools.addChild<Label>(item).setStyle(
            styles_.componentStyle("tool-item")
        );
    }

    auto& viewport = main.addChild<DemoViewport>();
    viewport_ = &viewport;
    viewport.setResizeMode(ViewportResizeMode::KeepScrollPosition);
    viewport.setStyle(styles_.viewStyle("viewport"));

    content_view_ = &viewport.contentView().addChild<DemoContentView>();
    content_view_->setStyle(styles_.viewStyle("content"));
    content_view_->setViewport(&viewport);

    auto& palette = main.addChild<SurfaceView>(
        Color::fromRGBA32(0xECEEF2FF)
    );
    palette.setStyle(styles_.viewStyle("palette"));
    palette.addChild<Label>("Palette").setStyle(
        styles_.componentStyle("palette-heading")
    );

    for (const uint32_t color : {
        0xE85D75FFU, 0xF2A65AFFU, 0xF2D35EFFU, 0x63B98AFFU,
        0x55A6D9FFU, 0x8068B5FFU, 0x333B4AFFU
    }) {
        palette.addChild<PaletteSwatch>(
            Color::fromRGBA32(color)
        ).setStyle(styles_.viewStyle("swatch"));
    }

    root.addChild<Label>(
        "Alt + Mouse Wheel: Zoom at Pointer"
        "    |    Mouse Wheel: Scroll"
        "    |    Zoom: 10% - 800%"
    ).setStyle(styles_.componentStyle("footer"));

    triangle_connection_ = triangle_button.clicked.connect([this]() {
        setMode(std::make_unique<TriangleMode>());
    });

    text_connection_ = text_button.clicked.connect([this]() {
        setMode(std::make_unique<TextMode>());
    });

    obj_connection_ = obj_button.clicked.connect([this]() {
        setMode(std::make_unique<ObjMode>("./demo/test-data/obj/sydney-opera.obj"));
    });

    tree_connection_ = tree_button.clicked.connect([this]() {
        setMode(std::make_unique<TreeMode>(
            "./demo/test-data/tree-extended.json"
        ));
    });

    text_editor_connection_ = text_editor_button.clicked.connect([this]() {
        setMode(std::make_unique<TextEditorMode>());
    });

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

    setMode(std::make_unique<TriangleMode>());

    window_->updateLayout();
    updateZoomLabel();
    window_->show();
}

void ViewportDemoWindow::setMode(std::unique_ptr<DemoMode> mode) {
    content_view_->setMode(std::move(mode));
    viewport_->setContentSize(content_view_->contentSize());
}

void ViewportDemoWindow::updateZoomLabel() {
    const int percentage = static_cast<int>(
        std::round(viewport_->zoom() * 100.0)
    );

    zoom_label_->setText(std::to_string(percentage) + "%");
}

void ViewportDemoWindow::synchronizeZoomControls() {
    zoom_slider_->setValue(viewport_->zoom());
    updateZoomLabel();
}
