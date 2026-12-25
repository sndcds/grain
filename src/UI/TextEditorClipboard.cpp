#include <grain/UI/TextEditorClipboard.hpp>

#include <grain/Platform/App.hpp>

#include <utility>

namespace Grain {

namespace {

struct RichClipboardState {
    std::string plain_text;
    std::optional<Text::TextDocument> document_fragment;
};

auto richClipboardState() -> RichClipboardState& {
    static RichClipboardState state;
    return state;
}

class AppTextEditorClipboard final : public TextEditorClipboard {
  public:
    auto write(const TextEditorClipboardContent& content) -> bool override {
        if (!App::instance().setClipboardText(content.plain_text)) {
            return false;
        }

        auto& state = richClipboardState();
        state.plain_text = content.plain_text;
        state.document_fragment = content.document_fragment;
        return true;
    }

    auto read() const -> std::optional<TextEditorClipboardContent> override {
        const auto plain_text = App::instance().clipboardText();
        if (!plain_text.has_value()) {
            return std::nullopt;
        }

        TextEditorClipboardContent result{*plain_text, std::nullopt};
        const auto& state = richClipboardState();
        if (state.document_fragment.has_value() && state.plain_text == *plain_text) {
            result.document_fragment = state.document_fragment;
        }
        return result;
    }
};

} // namespace

auto defaultTextEditorClipboard() -> std::shared_ptr<TextEditorClipboard> {
    static const auto clipboard = std::make_shared<AppTextEditorClipboard>();
    return clipboard;
}

} // namespace Grain
