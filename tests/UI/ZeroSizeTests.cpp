#include <catch2/catch_test_macros.hpp>

#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Image/Image.hpp>
#include <grain/UI/Button.hpp>
#include <grain/UI/CheckBox.hpp>
#include <grain/UI/ImageView.hpp>
#include <grain/UI/Label.hpp>
#include <grain/UI/ParagraphLayoutView.hpp>
#include <grain/UI/ProgressIndicator.hpp>
#include <grain/UI/RadioButton.hpp>
#include <grain/UI/SearchField.hpp>
#include <grain/UI/Slider.hpp>
#include <grain/UI/TextEditor.hpp>
#include <grain/UI/TextEditorView.hpp>
#include <grain/UI/TextField.hpp>
#include <grain/UI/UIMenuItem.hpp>
#include <grain/UI/UIMenuSeparator.hpp>
#include <grain/UI/View.hpp>
#include <grain/UI/Viewport.hpp>

#include <cstdint>
#include <memory>
#include <utility>

using namespace Grain;

namespace {

constexpr std::uint32_t image_size = 32;

auto drawAtZeroSize(UIElement& element) -> bool {
    Image image;
    if (!image.create(image_size, image_size, 4, Image::PixelType::UInt8)) {
        return false;
    }

    auto gc = GraphicContext::createGraphicContext(image);
    if (gc == nullptr) {
        return false;
    }

    const Rectd image_bounds{0.0, 0.0, image_size, image_size};
    gc->setFillColor(Color::white());
    gc->fillRect(image_bounds);

    const Rectd zero_bounds{0.0, 0.0, 0.0, 0.0};
    element.layoutPositioning(zero_bounds);
    element.draw(*gc, zero_bounds);

    for (std::uint32_t y = 0; y < image_size; ++y) {
        for (std::uint32_t x = 0; x < image_size; ++x) {
            for (std::uint32_t channel = 0; channel < 4; ++channel) {
                if (image.pixel<std::uint8_t>(x, y, static_cast<std::uint8_t>(channel)) != 255) {
                    return false;
                }
            }
        }
    }
    return true;
}

} // namespace

TEST_CASE("Button zero-size drawing is a no-op", "[Button][ZeroSize][Rendering]") {
    Button button("Zero");
    CHECK(drawAtZeroSize(button));
}

TEST_CASE("ImageView zero-size drawing is a no-op", "[ImageView][ZeroSize][Rendering]") {
    auto image = std::make_shared<Image>();
    REQUIRE(image->create(4, 4, 4, Image::PixelType::UInt8));
    ImageView view(image);
    CHECK(drawAtZeroSize(view));
}

TEST_CASE("CheckBox zero-size drawing is a no-op", "[CheckBox][ZeroSize][Rendering]") {
    CheckBox box("Zero");
    box.setChecked(true);
    CHECK(drawAtZeroSize(box));
}

TEST_CASE("RadioButton zero-size drawing is a no-op", "[RadioButton][ZeroSize][Rendering]") {
    RadioButton button("Zero");
    button.setChecked(true);
    CHECK(drawAtZeroSize(button));
}

TEST_CASE("ProgressIndicator zero-size drawing is a no-op",
          "[ProgressIndicator][ZeroSize][Rendering]") {
    ProgressIndicator progress(0.0, 100.0, 50.0);
    CHECK(drawAtZeroSize(progress));
}

TEST_CASE("Slider zero-size drawing is a no-op", "[Slider][ZeroSize][Rendering]") {
    Slider slider(0.0, 100.0, 50.0);
    CHECK(drawAtZeroSize(slider));
}

TEST_CASE("Label zero-size drawing is a no-op", "[Label][ZeroSize][Rendering]") {
    Label label("Zero");
    CHECK(drawAtZeroSize(label));
}

TEST_CASE("Menu item zero-size drawing is a no-op", "[UIMenuItem][ZeroSize][Rendering]") {
    UIMenuItem item("Zero");
    CHECK(drawAtZeroSize(item));
}

TEST_CASE("Menu separator zero-size drawing is a no-op", "[UIMenuSeparator][ZeroSize][Rendering]") {
    UIMenuSeparator separator;
    CHECK(drawAtZeroSize(separator));
}

TEST_CASE("View zero-size drawing is a no-op", "[View][ZeroSize][Rendering]") {
    View view;
    view.addChild<Button>("Zero");
    CHECK(drawAtZeroSize(view));
}

TEST_CASE("TextField zero-size drawing is a no-op", "[TextField][ZeroSize][Rendering]") {
    TextField field;
    field.setText("Zero");
    CHECK(drawAtZeroSize(field));
}

TEST_CASE("TextEditor zero-size drawing is a no-op", "[TextEditor][ZeroSize][Rendering]") {
    TextEditor editor;
    Text::TextDocument document;
    document.assign("Zero");
    editor.setDocument(std::move(document));
    CHECK(drawAtZeroSize(editor));
}

TEST_CASE("TextEditorView zero-size drawing is a no-op", "[TextEditorView][ZeroSize][Rendering]") {
    TextEditorView view;
    Text::TextDocument document;
    document.assign("Zero");
    view.setDocument(std::move(document));
    CHECK(drawAtZeroSize(view));
}

TEST_CASE("ParagraphLayoutView zero-size drawing is a no-op",
          "[ParagraphLayoutView][ZeroSize][Rendering]") {
    Text::TextDocument document;
    document.assign("Zero");
    ParagraphLayoutView view;
    view.setDocument(document);
    CHECK(drawAtZeroSize(view));
}

TEST_CASE("Viewport zero-size drawing is a no-op", "[Viewport][ZeroSize][Rendering]") {
    Viewport viewport;
    viewport.setContentSize({100.0, 100.0});
    CHECK(drawAtZeroSize(viewport));
}
