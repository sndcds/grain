#pragma once

#include <grain/Text/TextDocument.hpp>

#include <memory>
#include <optional>
#include <string>

namespace Grain {

struct TextEditorClipboardContent {
    std::string plain_text;
    std::optional<Text::TextDocument> document_fragment;
};

// Clipboard coordination is injectable so UI tests never access the real
// system clipboard. Rich fragments and plain text must describe the same range.
class TextEditorClipboard {
  public:
    virtual ~TextEditorClipboard() = default;

    virtual auto write(const TextEditorClipboardContent& content) -> bool = 0;
    [[nodiscard]] virtual auto read() const -> std::optional<TextEditorClipboardContent> = 0;
};

// The production clipboard writes plain text through App::instance(). Rich
// data is process-local and is returned only while that plain text still
// matches the system clipboard; external changes therefore use text fallback.
[[nodiscard]] auto defaultTextEditorClipboard() -> std::shared_ptr<TextEditorClipboard>;

} // namespace Grain
