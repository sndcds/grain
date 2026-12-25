#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Image/Image.hpp>
#include <grain/Text/TextDocument.hpp>
#include <grain/UI/LayoutEngine.hpp>
#include <grain/UI/ParagraphLayoutView.hpp>
#include <grain/UI/View.hpp>
#include <grain/UI/Viewport.hpp>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using namespace Grain;
using namespace Grain::Text;

namespace {

using Clock = std::chrono::steady_clock;

template <typename Setup, typename Operation>
void measure(std::string_view name, int rounds, Setup&& setup, Operation&& operation) {
    std::vector<double> samples;
    samples.reserve(static_cast<std::size_t>(rounds));
    std::size_t checksum = 0;

    for (int round = 0; round < rounds; ++round) {
        auto context = setup();
        const auto start = Clock::now();
        checksum += operation(*context);
        const auto end = Clock::now();
        samples.push_back(std::chrono::duration<double, std::milli>(end - start).count());
    }

    std::sort(samples.begin(), samples.end());
    std::cout << name << "_rounds=" << rounds << '\n'
              << name << "_median_ms=" << samples[samples.size() / 2] << '\n'
              << name << "_checksum=" << checksum << '\n';
}

struct LayoutContext {
    View root;
    LayoutEngine engine;
    View* target = nullptr;
};

auto makeComponentStyle() -> LayoutComponentStyle {
    LayoutComponentStyle style;
    style.element.sizing.width.type = LayoutSizingType::Fixed;
    style.element.sizing.width.min_value = 12.0;
    style.element.sizing.width.max_value = 12.0;
    style.element.sizing.height.type = LayoutSizingType::Fixed;
    style.element.sizing.height.min_value = 10.0;
    style.element.sizing.height.max_value = 10.0;
    return style;
}

void populateLayout(View& view, int depth) {
    const auto component_style = makeComponentStyle();
    view.addChild<Component>().setStyle(component_style);
    view.addChild<Component>().setStyle(component_style);

    if (depth == 0) {
        return;
    }

    for (int index = 0; index < 4; ++index) {
        auto& child = view.addChild<View>();

        LayoutViewStyle style;
        style.direction =
            index % 2 == 0 ? LayoutDirection::TopToBottom : LayoutDirection::LeftToRight;
        style.element.padding = {1.0, 1.0, 1.0, 1.0};
        style.element.child_gap = 1.0;
        child.setStyle(style);

        populateLayout(child, depth - 1);
    }
}

auto makeLayoutContext() -> std::unique_ptr<LayoutContext> {
    auto context = std::make_unique<LayoutContext>();
    populateLayout(context->root, 4);

    context->root.traverse([&context](UIElement& element) {
        if (context->target == nullptr && &element != &context->root) {
            context->target = element.asView();
        }
        return true;
    });

    if (context->target == nullptr) {
        throw std::runtime_error("Missing benchmark layout target");
    }
    return context;
}

auto makeDirtyLayoutContext() -> std::unique_ptr<LayoutContext> {
    auto context = makeLayoutContext();
    context->root.setLayoutBounds(Rectd{100.0, 200.0, 1200.0, 800.0});
    context->root.updateLayoutIfNeeded();
    return context;
}

auto measureDirtyLayout(LayoutContext& context) -> std::size_t {
    std::size_t checksum = 0;

    for (std::size_t pass = 0; pass < 100; ++pass) {
        auto style = context.target->style();
        style.element.padding.left = 1.0 + static_cast<double>(pass % 5U);
        context.target->setStyle(style);
        context.root.updateLayoutIfNeeded();

        checksum +=
            static_cast<std::size_t>(context.target->preferredSize().width +
                                     context.target->bounds().width + context.root.bounds().width);
    }

    return checksum;
}

enum class DocumentKind {
    Plain,
    Formatting,
    InlineObjects,
};

struct DocumentContext {
    TextDocument document;
    ParagraphLayoutView view;
};

struct DrawContext {
    std::unique_ptr<DocumentContext> document;
    Image image;
    std::unique_ptr<GraphicContext> gc;
};

auto makeDocumentContext(DocumentKind kind) -> std::unique_ptr<DocumentContext> {
    auto context = std::make_unique<DocumentContext>();

    const int paragraph_count = kind == DocumentKind::Plain ? 1000 : 200;
    std::string text;

    for (int index = 0; index < paragraph_count; ++index) {
        text += "Paragraph " + std::to_string(index) +
                " with repeatable text for layout benchmarks and wrapping behavior.";
        if (index + 1 < paragraph_count) {
            text += '\n';
        }
    }

    context->document.assign(text);

    ParagraphStyle style;
    style.font_family = "Helvetica";
    style.font_size = 12.0;
    style.line_height = 16.0;
    const auto style_id = context->document.addParagraphStyle(style);

    std::shared_ptr<Image> image;
    if (kind == DocumentKind::InlineObjects) {
        image = std::make_shared<Image>();
        if (!image->create(2, 2, 4, Image::PixelType::UInt8)) {
            throw std::runtime_error("Could not create benchmark image");
        }
    }

    TextFormatting bold;
    bold.bold = true;
    std::uint64_t object_id = 1;

    for (int index = 0; index < paragraph_count; ++index) {
        auto* paragraph = context->document.paragraph(static_cast<std::size_t>(index));
        if (paragraph == nullptr) {
            throw std::runtime_error("Missing benchmark paragraph");
        }

        static_cast<void>(
            context->document.setParagraphStyle(static_cast<std::size_t>(index), style_id));

        const auto grapheme_count = paragraph->graphemeCount();

        if (kind == DocumentKind::Formatting) {
            for (GraphemeIndex start = 0; start < grapheme_count; start += 4) {
                const auto length = std::min<GraphemeIndex>(2, grapheme_count - start);
                paragraph->addFormatting({{start, length}, bold, TextFormatField::Bold});
            }
        } else if (kind == DocumentKind::InlineObjects) {
            for (GraphemeIndex position = 0; position < grapheme_count; position += 8) {
                paragraph->addInlineObject({
                    .position = position,
                    .width = 18.0,
                    .height = 16.0,
                    .object_id = object_id++,
                    .image = image,
                });
            }
        }
    }

    context->document.setFormat(TextDocumentFormat{840.0, 20.0, 20.0, {200.0, 400.0, 600.0}});
    context->view.setDocument(context->document);
    return context;
}

auto makeDrawContext(DocumentKind kind) -> std::unique_ptr<DrawContext> {
    auto context = std::make_unique<DrawContext>();
    context->document = makeDocumentContext(kind);

    if (!context->image.create(840, 240, 4, Image::PixelType::UInt8)) {
        throw std::runtime_error("Could not create benchmark drawing image");
    }

    context->gc = GraphicContext::createGraphicContext(context->image);
    if (context->gc == nullptr) {
        throw std::runtime_error("Could not create benchmark graphic context");
    }

    // Warm paragraph layout and font measurements during setup. The timed
    // operation below measures redraw and visible-range lookup work only.
    context->document->view.drawContent(*context->gc, Rectd{0.0, 0.0, 840.0, 240.0});
    return context;
}

auto measureDocument(DocumentContext& context,
                     ParagraphContentSizeMode mode = ParagraphContentSizeMode::Accurate)
    -> std::size_t {
    const auto size = context.view.contentSize(mode);
    return static_cast<std::size_t>(size.width * 100.0 + size.height);
}

auto measureDraw(DrawContext& context) -> std::size_t {
    for (int pass = 0; pass < 50; ++pass) {
        context.document->view.drawContent(*context.gc, Rectd{0.0, 0.0, 840.0, 240.0});
    }

    return measureDocument(*context.document, ParagraphContentSizeMode::Lazy);
}

auto makeEditContext() -> std::unique_ptr<DocumentContext> {
    auto context = makeDocumentContext(DocumentKind::Plain);
    static_cast<void>(context->view.contentSize());
    return context;
}

auto measureStructuralEdits(DocumentContext& context) -> std::size_t {
    std::size_t checksum = 0;

    for (std::size_t pass = 0; pass < 10; ++pass) {
        const auto style_id = context.document.paragraph(0)->styleId();
        const auto index = (pass * 97U) % (context.document.paragraphCount() - 1U);

        if (!context.document.insertParagraph(
                index, "Inserted paragraph with repeatable text for layout benchmarks and wrapping "
                       "behavior.")) {
            throw std::runtime_error("Could not insert benchmark paragraph");
        }
        if (!context.document.setParagraphStyle(index, style_id)) {
            throw std::runtime_error("Could not style benchmark paragraph");
        }
        checksum += measureDocument(context);

        if (!context.document.eraseParagraph(index)) {
            throw std::runtime_error("Could not erase benchmark paragraph");
        }
        checksum += measureDocument(context);
    }

    return checksum;
}

struct ScrollContext {
    Viewport viewport;
};

auto makeScrollContext() -> std::unique_ptr<ScrollContext> {
    auto context = std::make_unique<ScrollContext>();
    context->viewport.setContentSize({20000.0, 20000.0});
    context->viewport.setHorizontalScrollBarVisibility(ScrollBarVisibility::Always);
    context->viewport.setVerticalScrollBarVisibility(ScrollBarVisibility::Always);
    context->viewport.layoutPositioning(Rectd{100.0, 200.0, 800.0, 600.0});
    return context;
}

} // namespace

int main() {
    std::cout << std::fixed << std::setprecision(3);

    measure(
        "nested_layout_100_passes", 7, [] { return makeLayoutContext(); },
        [](LayoutContext& context) {
            std::size_t checksum = 0;
            for (int pass = 0; pass < 100; ++pass) {
                context.engine.layout(context.root, Rectd{100.0, 200.0, 1200.0, 800.0});
                const auto& bounds = context.root.bounds();
                checksum += static_cast<std::size_t>(bounds.width + bounds.height);
            }
            return checksum;
        });

    measure(
        "nested_layout_dirty_100_passes", 7, [] { return makeDirtyLayoutContext(); },
        [](LayoutContext& context) { return measureDirtyLayout(context); });

    measure(
        "large_document_content_size", 5, [] { return makeDocumentContext(DocumentKind::Plain); },
        [](DocumentContext& context) { return measureDocument(context); });

    measure(
        "large_document_lazy_content_size", 5,
        [] { return makeDocumentContext(DocumentKind::Plain); },
        [](DocumentContext& context) {
            return measureDocument(context, ParagraphContentSizeMode::Lazy);
        });

    measure(
        "structural_edits_10_roundtrips_content_size", 5, [] { return makeEditContext(); },
        [](DocumentContext& context) { return measureStructuralEdits(context); });

    measure(
        "formatting_runs_content_size", 5,
        [] { return makeDocumentContext(DocumentKind::Formatting); },
        [](DocumentContext& context) { return measureDocument(context); });

    measure(
        "inline_objects_content_size", 5,
        [] { return makeDocumentContext(DocumentKind::InlineObjects); },
        [](DocumentContext& context) { return measureDocument(context); });

    measure(
        "formatting_runs_redraw_50_passes", 5,
        [] { return makeDrawContext(DocumentKind::Formatting); },
        [](DrawContext& context) { return measureDraw(context); });

    measure(
        "inline_objects_redraw_50_passes", 5,
        [] { return makeDrawContext(DocumentKind::InlineObjects); },
        [](DrawContext& context) { return measureDraw(context); });

    measure(
        "scroll_200000_operations", 7, [] { return makeScrollContext(); },
        [](ScrollContext& context) {
            std::size_t checksum = 0;

            for (std::size_t index = 0; index < 200000; ++index) {
                const double x = static_cast<double>((index * 37U) % 10000U);
                const double y = static_cast<double>((index * 91U) % 10000U);
                context.viewport.setScrollPosition({x, y});
                checksum += static_cast<std::size_t>(context.viewport.scrollPosition().x +
                                                     context.viewport.scrollPosition().y);
                context.viewport.scrollBy({0.5, -0.25});
                checksum += static_cast<std::size_t>(context.viewport.scrollPosition().x +
                                                     context.viewport.scrollPosition().y);
            }

            return checksum;
        });

    return 0;
}
