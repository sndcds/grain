#include <grain/UI/Accessibility.hpp>

#include <grain/Text/TextDocument.hpp>
#include <grain/UI/UIElement.hpp>
#include <grain/UI/View.hpp>

#include <utility>

namespace Grain {

namespace {

void appendDirectChild(UIElement& element, std::vector<UIElement*>& result) {
    if (element.accessibilityHidden() || !element.visible()) {
        return;
    }

    auto* view = element.asView();
    if (element.accessibilityRole() != AccessibilityRole::Ignored) {
        result.push_back(&element);
        return;
    }

    if (view == nullptr) {
        return;
    }

    for (std::size_t index = 0; index < view->elementCount_(); ++index) {
        if (auto* child = view->elementAt(index)) {
            appendDirectChild(*child, result);
        }
    }
}

void appendAccessibilityTree(UIElement& element, std::size_t depth, bool expose_element,
                             std::vector<AccessibilityTreeEntry>& result) {
    if (element.accessibilityHidden() || !element.visible()) {
        return;
    }

    auto* view = element.asView();
    if (element.accessibilityRole() == AccessibilityRole::Ignored) {
        if (view != nullptr) {
            for (auto* child : collectAccessibilityChildren(*view)) {
                appendAccessibilityTree(*child, depth, true, result);
            }
        }
        return;
    }

    if (expose_element) {
        result.push_back(AccessibilityTreeEntry{&element, depth});
    }

    if (view == nullptr) {
        return;
    }

    const std::size_t child_depth = expose_element ? depth + 1 : depth;
    for (auto* child : collectAccessibilityChildren(*view)) {
        appendAccessibilityTree(*child, child_depth, true, result);
    }
}

} // namespace

auto collectAccessibilityChildren(View& view) -> std::vector<UIElement*> {
    std::vector<UIElement*> result;
    for (std::size_t index = 0; index < view.elementCount_(); ++index) {
        if (auto* child = view.elementAt(index)) {
            appendDirectChild(*child, result);
        }
    }
    return result;
}

auto AccessibilityTextCache::value(const Text::TextDocument& document) const
    -> std::shared_ptr<const std::string> {
    const std::uint64_t revision = document.revision();
    const std::size_t paragraph_count = document.paragraphCount();

    bool matches = value_ != nullptr && document_ == &document && revision_ == revision &&
                   paragraphs_.size() == paragraph_count;
    for (std::size_t index = 0; matches && index < paragraph_count; ++index) {
        const auto* paragraph = document.paragraph(index);
        const ParagraphRevision current{paragraph != nullptr ? paragraph->instanceId() : 0,
                                        paragraph != nullptr ? paragraph->revision() : 0};
        matches = paragraphs_[index] == current;
    }

    if (matches) {
        return value_;
    }

    std::vector<ParagraphRevision> updated_paragraphs;
    updated_paragraphs.reserve(paragraph_count);
    for (std::size_t index = 0; index < paragraph_count; ++index) {
        const auto* paragraph = document.paragraph(index);
        updated_paragraphs.push_back(
            ParagraphRevision{paragraph != nullptr ? paragraph->instanceId() : 0,
                              paragraph != nullptr ? paragraph->revision() : 0});
    }

    auto snapshot = std::make_shared<std::string>(document.plainText());
    value_ = std::move(snapshot);
    paragraphs_ = std::move(updated_paragraphs);
    document_ = &document;
    revision_ = revision;
    return value_;
}

void AccessibilityTextCache::invalidate() noexcept {
    value_.reset();
    paragraphs_.clear();
    document_ = nullptr;
    revision_ = 0;
}

auto collectAccessibilityTree(View& root, bool include_root)
    -> std::vector<AccessibilityTreeEntry> {
    std::vector<AccessibilityTreeEntry> result;
    appendAccessibilityTree(root, 0, include_root, result);
    return result;
}

} // namespace Grain
