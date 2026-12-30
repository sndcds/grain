#include "SVGDemoWindow.hpp"

#include <Grain.hpp>
#include <grain/UI/Button.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/LayoutStyle.hpp>

#include "IconMatrix.hpp"
#include "Samples.hpp"

#include <cmath>
#include <memory>
#include <string>

using namespace Grain;

namespace {

class DemoViewport : public Viewport {
  public:
    auto onMouseEvent(const Event& event) -> bool override {
        if (event.type_ == EventType::MouseWheel && event.hasKeyModifier(KeyModifiers::Alt)) {
            constexpr double zoom_sensitivity = 0.002;
            const double factor = std::exp(event.mouse_wheel_.y * zoom_sensitivity);
            zoomAt(event.mouse_pos_, factor);
            return true;
        }

        return Viewport::onMouseEvent(event);
    }
};

void createStyles(UIStyles& styles) {
    LayoutViewStyle root;
    root.direction = LayoutDirection::TopToBottom;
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

    LayoutViewStyle viewport;
    viewport.direction = LayoutDirection::TopToBottom;
    viewport.element.sizing.width.type = LayoutSizingType::Grow;
    viewport.element.sizing.height.type = LayoutSizingType::Grow;
    styles.defineViewStyle("viewport", viewport);

    LayoutViewStyle content;
    content.direction = LayoutDirection::TopToBottom;
    content.element.sizing.width.type = LayoutSizingType::Grow;
    content.element.sizing.height.type = LayoutSizingType::Grow;
    styles.defineViewStyle("content", content);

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

    LayoutComponentStyle footer;
    footer.element.padding = {8, 8, 4, 4};
    footer.element.sizing.width.type = LayoutSizingType::Grow;
    footer.element.sizing.height.type = LayoutSizingType::Fixed;
    footer.element.sizing.height.min_value = 32;
    footer.element.sizing.height.max_value = 32;
    styles.defineComponentStyle("footer", footer);
}

} // namespace

SVGDemoWindow::SVGDemoWindow(
    App& app,
    std::optional<std::filesystem::path> file_path,
    std::optional<std::filesystem::path> icon_dir
) {
    createStyles(styles_);

    std::string title = "Grain SVG Demo";
    if (file_path.has_value()) {
        title += " - " + file_path->filename().string();
    } else if (icon_dir.has_value()) {
        title += " - icons: " + icon_dir->filename().string();
    }

    window_ = app.addWindow("svg_demo", title, {0, 0, 1000, 700});

    auto& root = window_->rootView();
    root.setStyle(styles_.viewStyle("root"));

    auto& menu = root.addChild<View>();
    menu.setStyle(styles_.viewStyle("menu"));

    std::size_t index = 0;
    for (const auto& sample : SVGDemo::kSamples) {
        auto& button = menu.addChild<Button>(std::string(sample.name));
        button.setStyle(styles_.componentStyle("menu-item"));
        const std::size_t sample_index = index++;
        button.clicked.connect([this, sample_index]() { loadSample(sample_index); });
    }

    auto& zoom_out = menu.addChild<Button>("-");
    zoom_out.setStyle(styles_.componentStyle("zoom-button"));
    zoom_out.clicked.connect([this]() {
        viewport_->zoomOut();
        synchronizeZoomControls();
    });

    auto& zoom_in = menu.addChild<Button>("+");
    zoom_in.setStyle(styles_.componentStyle("zoom-button"));
    zoom_in.clicked.connect([this]() {
        viewport_->zoomIn();
        synchronizeZoomControls();
    });

    zoom_slider_ = &menu.addChild<Slider>(FixValue(0.1), FixValue(8.0), FixValue(1.0));
    zoom_slider_->setStyle(styles_.componentStyle("zoom-slider"));
    zoom_slider_->setStep(FixValue(0.05));

    zoom_label_ = &menu.addChild<Label>("100%");
    zoom_label_->setStyle(styles_.componentStyle("zoom-label"));

    auto& zoom_reset = menu.addChild<Button>("Reset");
    zoom_reset.setStyle(styles_.componentStyle("zoom-button"));
    zoom_reset.clicked.connect([this]() {
        viewport_->resetZoom();
        synchronizeZoomControls();
    });

    zoom_slider_connection_ = zoom_slider_->valueChanged.connect([this](FixValue value) {
        viewport_->setZoom(value.asDouble());
        updateZoomLabel();
    });

    auto& viewport = root.addChild<DemoViewport>();
    viewport_ = &viewport;
    viewport.setResizeMode(ViewportResizeMode::KeepScrollPosition);
    viewport.setStyle(styles_.viewStyle("viewport"));

    svg_view_ = &viewport.contentView().addChild<SVGView>();
    svg_view_->setStyle(styles_.viewStyle("content"));
    svg_view_->setCanGetFocus(true);
    svg_view_->setFocused(true);
    svg_view_->zoom_in_requested.connect([this]() {
        viewport_->zoomIn();
        synchronizeZoomControls();
    });
    svg_view_->zoom_out_requested.connect([this]() {
        viewport_->zoomOut();
        synchronizeZoomControls();
    });
    svg_view_->zoom_reset_requested.connect([this]() {
        viewport_->resetZoom();
        synchronizeZoomControls();
    });

    root.addChild<Label>("Usage: SVGDemo [file.svg | --icons [dir]]"
                         "    |    Alt + Mouse Wheel: Zoom at Pointer"
                         "    |    Mouse Wheel: Scroll"
                         "    |    PageUp/PageDown: Zoom")
        .setStyle(styles_.componentStyle("footer"));

    if (file_path.has_value()) {
        loadFile(file_path.value());
    } else if (icon_dir.has_value()) {
        loadIconMatrix(icon_dir.value());
    } else {
        loadSample(0);
    }

    window_->updateLayout();
    fitZoomToContent();
    updateZoomLabel();
    window_->show();
}

auto SVGDemoWindow::loadIconMatrix(const std::filesystem::path& dir) -> void {
    const auto matrix = SVGDemo::buildIconMatrixSVG(dir);
    if (!matrix.has_value()) {
        svg_view_->loadXML("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"200\" height=\"40\">"
                           "<text x=\"10\" y=\"24\" font-size=\"14\" fill=\"#b03030\">no icons found</text>"
                           "</svg>");
    } else {
        svg_view_->loadXML(*matrix);
    }
    viewport_->setContentSize(svg_view_->contentSize());
    fitZoomToContent();
}

auto SVGDemoWindow::loadSample(std::size_t index) -> void {
    if (index >= std::size(SVGDemo::kSamples)) {
        return;
    }

    const auto& sample = SVGDemo::kSamples[index];
    svg_view_->loadXML(sample.xml);
    viewport_->setContentSize(svg_view_->contentSize());
    fitZoomToContent();
}

auto SVGDemoWindow::loadFile(const std::filesystem::path& file_path) -> void {
    svg_view_->loadFile(file_path);
    viewport_->setContentSize(svg_view_->contentSize());
    fitZoomToContent();
}

auto SVGDemoWindow::fitZoomToContent() -> void {
    const Rectd viewport_bounds = viewport_->bounds();
    const auto content = svg_view_->contentSize();
    if (viewport_bounds.width <= 0.0 || viewport_bounds.height <= 0.0 ||
        content.width <= 0.0 || content.height <= 0.0) {
        return;
    }

    const double margin = 24.0;
    const double fit = std::min(
        std::max(viewport_bounds.width - 2.0 * margin, 1.0) / content.width,
        std::max(viewport_bounds.height - 2.0 * margin, 1.0) / content.height
    );
    // Clamp to the slider range [0.1, 8.0].
    const double zoom = std::clamp(fit, 0.1, 8.0);
    viewport_->setZoom(zoom);
    synchronizeZoomControls();
}

auto SVGDemoWindow::updateZoomLabel() -> void {
    const int percentage = static_cast<int>(std::round(viewport_->zoom() * 100.0));
    zoom_label_->setText(std::to_string(percentage) + "%");
}

auto SVGDemoWindow::synchronizeZoomControls() -> void {
    zoom_slider_->setValue(FixValue(viewport_->zoom()));
    updateZoomLabel();
}
