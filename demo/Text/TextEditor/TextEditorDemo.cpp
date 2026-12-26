#include <Grain.hpp>

#include <grain/Text/TextDocument.hpp>
#include <grain/UI/Button.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/Slider.hpp>
#include <grain/UI/TextEditor.hpp>

#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace Grain;

namespace {

class ToolBarView final : public View {
  public:
    void drawContent(GraphicContext& gc, const Rectd& dirty_rect) override {
        static_cast<void>(dirty_rect);
        gc.setFillColor(Color::fromRGBA32(0xE9EBEFFF));
        gc.fillRect({0.0, 0.0, bounds().width, bounds().height});
    }
};

class TextEditorDemoWindow {
  public:
    TextEditorDemoWindow(App& app, Text::TextDocument document) : app_(app) {
        createStyles();

        window_ =
            app_.addWindow("text_editor_demo", "Grain Text Editor Demo", {100, 100, 1200, 760});

        auto& root = window_->rootView();
        root.setStyle(styles_.viewStyle("root"));

        // The container is created before the editor so the tool area stays on top.
        auto& toolbar = root.addChild<ToolBarView>();
        toolbar.setStyle(styles_.viewStyle("toolbar"));

        editor_ = &root.addChild<TextEditor>();
        editor_->setStyle(styles_.viewStyle("editor"));
        editor_->setDocument(std::move(document));
        editor_->setMinZoom(0.1);
        editor_->setMaxZoom(8.0);

        // Controls are populated after the editor exists so their callbacks can use it.
        createToolbar(toolbar);

        window_->updateLayout();
        updateZoomLabel();
        window_->show();
    }

  private:
    App& app_;
    UIStyles styles_;
    Window* window_ = nullptr;
    TextEditor* editor_ = nullptr;
    Slider* zoom_slider_ = nullptr;
    Label* zoom_label_ = nullptr;

    std::vector<Events::Emitter<>::Connection> connections_;
    Events::Emitter<FixValue>::Connection zoom_slider_connection_;

    void createStyles() {
        LayoutViewStyle root;
        root.direction = LayoutDirection::TopToBottom;
        root.element.padding = {0, 0, 0, 0};
        root.element.child_gap = 0;
        root.element.sizing.width.type = LayoutSizingType::Grow;
        root.element.sizing.height.type = LayoutSizingType::Grow;
        styles_.defineViewStyle("root", root);

        LayoutViewStyle toolbar;
        toolbar.direction = LayoutDirection::TopToBottom;
        toolbar.element.padding = {0, 0, 0, 0};
        toolbar.element.child_gap = 0;
        toolbar.element.sizing.width.type = LayoutSizingType::Grow;
        toolbar.element.sizing.height.type = LayoutSizingType::Fixed;
        toolbar.element.sizing.height.min_value = 100;
        toolbar.element.sizing.height.max_value = 100;
        styles_.defineViewStyle("toolbar", toolbar);

        LayoutViewStyle toolbar_row;
        toolbar_row.direction = LayoutDirection::LeftToRight;
        toolbar_row.element.padding = {8, 8, 8, 8};
        toolbar_row.element.child_gap = 6;
        toolbar_row.element.sizing.width.type = LayoutSizingType::Grow;
        toolbar_row.element.sizing.height.type = LayoutSizingType::Fixed;
        toolbar_row.element.sizing.height.min_value = 50;
        toolbar_row.element.sizing.height.max_value = 50;
        styles_.defineViewStyle("toolbar-row", toolbar_row);

        LayoutViewStyle editor;
        editor.direction = LayoutDirection::TopToBottom;
        editor.element.padding = {0, 0, 0, 0};
        editor.element.sizing.width.type = LayoutSizingType::Grow;
        editor.element.sizing.height.type = LayoutSizingType::Grow;
        styles_.defineViewStyle("editor", editor);

        LayoutComponentStyle zoom_caption;
        zoom_caption.element.padding = {4, 4, 6, 4};
        zoom_caption.element.sizing.width.type = LayoutSizingType::Fixed;
        zoom_caption.element.sizing.width.min_value = 42;
        zoom_caption.element.sizing.width.max_value = 42;
        zoom_caption.element.sizing.height.type = LayoutSizingType::Fixed;
        zoom_caption.element.sizing.height.min_value = 30;
        zoom_caption.element.sizing.height.max_value = 30;
        styles_.defineComponentStyle("zoom-caption", zoom_caption);

        LayoutComponentStyle zoom_button;
        zoom_button.element.padding = {4, 4, 4, 4};
        zoom_button.element.sizing.width.type = LayoutSizingType::Fixed;
        zoom_button.element.sizing.width.min_value = 32;
        zoom_button.element.sizing.width.max_value = 32;
        zoom_button.element.sizing.height.type = LayoutSizingType::Fixed;
        zoom_button.element.sizing.height.min_value = 30;
        zoom_button.element.sizing.height.max_value = 30;
        styles_.defineComponentStyle("zoom-button", zoom_button);

        LayoutComponentStyle zoom_slider;
        zoom_slider.element.padding = {4, 4, 4, 4};
        zoom_slider.element.sizing.width.type = LayoutSizingType::Fixed;
        zoom_slider.element.sizing.width.min_value = 140;
        zoom_slider.element.sizing.width.max_value = 140;
        zoom_slider.element.sizing.height.type = LayoutSizingType::Fixed;
        zoom_slider.element.sizing.height.min_value = 30;
        zoom_slider.element.sizing.height.max_value = 30;
        styles_.defineComponentStyle("zoom-slider", zoom_slider);

        LayoutComponentStyle zoom_label;
        zoom_label.element.padding = {4, 4, 6, 4};
        zoom_label.element.sizing.width.type = LayoutSizingType::Fixed;
        zoom_label.element.sizing.width.min_value = 56;
        zoom_label.element.sizing.width.max_value = 56;
        zoom_label.element.sizing.height.type = LayoutSizingType::Fixed;
        zoom_label.element.sizing.height.min_value = 30;
        zoom_label.element.sizing.height.max_value = 30;
        styles_.defineComponentStyle("zoom-label", zoom_label);

        LayoutComponentStyle tool_button;
        tool_button.element.padding = {10, 10, 4, 4};
        tool_button.element.sizing.height.type = LayoutSizingType::Fixed;
        tool_button.element.sizing.height.min_value = 30;
        tool_button.element.sizing.height.max_value = 30;
        styles_.defineComponentStyle("tool-button", tool_button);

        LayoutComponentStyle toolbar_label;
        toolbar_label.element.padding = {10, 10, 6, 4};
        toolbar_label.element.sizing.height.type = LayoutSizingType::Fixed;
        toolbar_label.element.sizing.height.min_value = 30;
        toolbar_label.element.sizing.height.max_value = 30;
        styles_.defineComponentStyle("toolbar-label", toolbar_label);
    }

    void createToolbar(View& toolbar) {
        connections_.reserve(13);

        auto& formatting_row = toolbar.addChild<View>();
        formatting_row.setStyle(styles_.viewStyle("toolbar-row"));

        formatting_row.addChild<Label>("Zoom").setStyle(styles_.componentStyle("zoom-caption"));

        auto& zoom_out = formatting_row.addChild<Button>("-");
        zoom_out.setStyle(styles_.componentStyle("zoom-button"));

        auto& zoom_in = formatting_row.addChild<Button>("+");
        zoom_in.setStyle(styles_.componentStyle("zoom-button"));

        zoom_slider_ = &formatting_row.addChild<Slider>(FixValue(0.1), FixValue(8.0), FixValue(1.0));
        zoom_slider_->setStyle(styles_.componentStyle("zoom-slider"));
        zoom_slider_->setStep(FixValue(0.05));

        zoom_label_ = &formatting_row.addChild<Label>("100%");
        zoom_label_->setStyle(styles_.componentStyle("zoom-label"));

        auto& zoom_reset = formatting_row.addChild<Button>("Reset");
        zoom_reset.setStyle(styles_.componentStyle("tool-button"));

        addFormattingButton(formatting_row, "Bold", Text::TextFormatField::Bold);
        addFormattingButton(formatting_row, "Italic", Text::TextFormatField::Italic);
        addFormattingButton(formatting_row, "StrikeThrough", Text::TextFormatField::Strikethrough);
        addFormattingButton(formatting_row, "Underlined", Text::TextFormatField::Underline);
        addFormattingButton(formatting_row, "Marker", Text::TextFormatField::Background,
                            Text::TextColor{1.0F, 0.85F, 0.2F, 1.0F});
        addFormattingButton(formatting_row, "Colored", Text::TextFormatField::Foreground,
                            Text::TextColor{0.1F, 0.35F, 0.9F, 1.0F});

        auto& alignment_row = toolbar.addChild<View>();
        alignment_row.setStyle(styles_.viewStyle("toolbar-row"));
        alignment_row.addChild<Label>("Alignment")
            .setStyle(styles_.componentStyle("toolbar-label"));

        addAlignmentButton(alignment_row, "Left", Text::TextAlignment::Left);
        addAlignmentButton(alignment_row, "Center", Text::TextAlignment::Center);
        addAlignmentButton(alignment_row, "Right", Text::TextAlignment::Right);
        addAlignmentButton(alignment_row, "Justified", Text::TextAlignment::Justified);

        connections_.emplace_back(zoom_out.clicked.connect([this] {
            editor_->zoomOut();
            synchronizeZoomControls();
        }));

        connections_.emplace_back(zoom_in.clicked.connect([this] {
            editor_->zoomIn();
            synchronizeZoomControls();
        }));

        connections_.emplace_back(zoom_reset.clicked.connect([this] {
            editor_->resetZoom();
            synchronizeZoomControls();
        }));

        zoom_slider_connection_ = zoom_slider_->valueChanged.connect([this](FixValue value) {
            editor_->setZoom(value.asDouble());
            updateZoomLabel();
        });
    }

    void addFormattingButton(View& toolbar, const std::string& title, Text::TextFormatField field,
                             Text::TextColor color = {}) {
        auto& button = toolbar.addChild<Button>(title);
        button.setStyle(styles_.componentStyle("tool-button"));

        connections_.emplace_back(button.clicked.connect(
            [this, field, color] { static_cast<void>(editor_->toggleFormatting(field, color)); }));
    }

    void addAlignmentButton(View& toolbar, const std::string& title,
                            Text::TextAlignment alignment) {
        auto& button = toolbar.addChild<Button>(title);
        button.setStyle(styles_.componentStyle("tool-button"));

        connections_.emplace_back(button.clicked.connect(
            [this, alignment] { static_cast<void>(editor_->setParagraphAlignment(alignment)); }));
    }

    void updateZoomLabel() {
        if (editor_ == nullptr || zoom_label_ == nullptr) {
            return;
        }

        const int percentage = static_cast<int>(std::round(editor_->zoom() * 100.0));
        zoom_label_->setText(std::to_string(percentage) + "%");
    }

    void synchronizeZoomControls() {
        if (editor_ == nullptr || zoom_slider_ == nullptr) {
            return;
        }

        zoom_slider_->setValue(FixValue(editor_->zoom()));
        updateZoomLabel();
    }
};

void configureDocument(Text::TextDocument& document) {
    document.setFormat(Text::TextDocumentFormat{1100.0, 32.0, 32.0, {200.0, 400.0, 600.0}});

    Text::ParagraphStyle title_style;
    title_style.font_family = "PolySans Bulky";
    title_style.font_size = 48.0;
    title_style.alignment = Text::TextAlignment::Left;
    title_style.space_after = 20.0;
    title_style.first_line_indent = 0.0;

    const auto title_style_id = document.addParagraphStyle(title_style);

    Text::ParagraphStyle heading_style;
    heading_style.font_family = "New York Bold";
    heading_style.font_size = title_style.font_size / 1.618;
    heading_style.alignment = Text::TextAlignment::Left;
    heading_style.space_before = heading_style.font_size * 1.2;
    heading_style.space_after = heading_style.font_size / 2.0;

    const auto heading_style_id = document.addParagraphStyle(heading_style);

    Text::ParagraphStyle body_style;
    body_style.font_family = "New York Small";
    body_style.font_size = heading_style.font_size / 1.618;
    body_style.alignment = Text::TextAlignment::Left;
    body_style.line_height = body_style.font_size * 1.6;
    body_style.space_after = 12.0;
    body_style.first_line_indent = 20.0;

    const auto body_style_id = document.addParagraphStyle(body_style);

    if (document.paragraphCount() > 0) {
        static_cast<void>(document.setParagraphStyle(0, title_style_id));
    }

    for (std::size_t index = 2; index < document.paragraphCount(); index += 2) {
        static_cast<void>(document.setParagraphStyle(index, heading_style_id));
    }

    for (std::size_t index = 1; index < document.paragraphCount(); ++index) {
        if (index % 2 != 0) {
            static_cast<void>(document.setParagraphStyle(index, body_style_id));
        }
    }
}

} // namespace

auto main(int argc, char* argv[]) -> int {
    if (argc < 2) {
        std::cerr << "Usage: TextEditorDemo <text-file>\n";
        return 1;
    }

    const std::string text_file_path = argv[1];
    std::ifstream text_file(text_file_path);

    if (!text_file.is_open()) {
        std::cerr << "Could not open text file: " << text_file_path << '\n';
        return 1;
    }

    std::stringstream text_stream;
    text_stream << text_file.rdbuf();

    Text::TextDocument document;
    document.assign(text_stream.str());
    configureDocument(document);

    auto& app = App::instance();
    TextEditorDemoWindow demo_window(app, std::move(document));
    app.run();

    return 0;
}
