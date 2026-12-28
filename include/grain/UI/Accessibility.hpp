#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Grain {

class UIElement;
class View;

namespace Text {
class TextDocument;
}

enum class AccessibilityRole : std::uint8_t {
    // Do not expose this element itself. Accessibility tree walkers promote its children.
    Ignored,
    Group,
    Button,
    StaticText,
    TextField,
    SecureTextField,
    Slider,
    TextDocument,
    TextArea,
    ScrollArea,
    Menu,
    MenuItem,
    Separator,
    CheckBox,
    RadioButton,
    ProgressIndicator,
    Image,
    SearchField,
    PopUpButton,
    ComboBox,
};

enum class AccessibilityAction : std::uint32_t {
    None = 0,
    Press = 1U << 0U,
    SelectAll = 1U << 1U,
    Increment = 1U << 2U,
    Decrement = 1U << 3U,
    ScrollLeft = 1U << 4U,
    ScrollRight = 1U << 5U,
    ScrollUp = 1U << 6U,
    ScrollDown = 1U << 7U,
    Clear = 1U << 8U,
    Cancel = 1U << 9U,
    ShowMenu = 1U << 10U,
    Dismiss = 1U << 11U,
    Undo = 1U << 12U,
    Redo = 1U << 13U,
};

[[nodiscard]] constexpr auto operator|(AccessibilityAction lhs, AccessibilityAction rhs) noexcept
    -> AccessibilityAction {
    return static_cast<AccessibilityAction>(static_cast<std::uint32_t>(lhs) |
                                            static_cast<std::uint32_t>(rhs));
}

[[nodiscard]] constexpr auto operator&(AccessibilityAction lhs, AccessibilityAction rhs) noexcept
    -> AccessibilityAction {
    return static_cast<AccessibilityAction>(static_cast<std::uint32_t>(lhs) &
                                            static_cast<std::uint32_t>(rhs));
}

constexpr auto operator|=(AccessibilityAction& lhs, AccessibilityAction rhs) noexcept
    -> AccessibilityAction& {
    lhs = lhs | rhs;
    return lhs;
}

[[nodiscard]] constexpr auto hasAccessibilityAction(AccessibilityAction actions,
                                                    AccessibilityAction action) noexcept -> bool {
    return action != AccessibilityAction::None && (actions & action) == action;
}

struct AccessibilityNumericValue {
    double value = 0.0;
    double minimum = 0.0;
    double maximum = 0.0;
    double step = 0.0;
};

struct AccessibilityScrollValue {
    double x = 0.0;
    double y = 0.0;
    double maximum_x = 0.0;
    double maximum_y = 0.0;
    double step = 1.0;
};

struct AccessibilityInfo {
    AccessibilityRole role = AccessibilityRole::Group;

    std::string label;
    std::shared_ptr<const std::string> value;
    std::string hint;

    bool hidden = false;
    bool enabled = true;
    bool focused = false;
    bool pressed = false;
    bool active = false;

    // Empty when the property does not apply to the element.
    std::optional<bool> editable;
    std::optional<bool> selected;

    std::optional<AccessibilityNumericValue> numeric_value;
    std::optional<AccessibilityScrollValue> scroll_value;

    // Actions available in the current state. Performers recheck state before acting.
    AccessibilityAction actions = AccessibilityAction::None;
};

// A main-thread cache shared by document-backed views. Callers must provide the
// same external synchronization as for the document itself.
class AccessibilityTextCache {
  public:
    [[nodiscard]] auto value(const Text::TextDocument& document) const
        -> std::shared_ptr<const std::string>;

    void invalidate() noexcept;

  private:
    struct ParagraphRevision {
        std::uint64_t identity = 0;
        std::uint64_t revision = 0;

        auto operator==(const ParagraphRevision&) const -> bool = default;
    };

    mutable const Text::TextDocument* document_ = nullptr;
    mutable std::uint64_t revision_ = 0;
    mutable std::shared_ptr<const std::string> value_;
    mutable std::vector<ParagraphRevision> paragraphs_;
};

struct AccessibilityTreeEntry {
    UIElement* element = nullptr;
    std::size_t depth = 0;
};

// Returns direct visible, exposed children. Ignored containers are promoted;
// hidden elements prune their whole subtree.
[[nodiscard]] auto collectAccessibilityChildren(View& view) -> std::vector<UIElement*>;

// Returns visible, exposed elements in tree order. Ignored containers are
// promoted without increasing depth; hidden elements prune their whole subtree.
[[nodiscard]] auto collectAccessibilityTree(View& root, bool include_root = false)
    -> std::vector<AccessibilityTreeEntry>;

} // namespace Grain
