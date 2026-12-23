#pragma once

#include <grain/UI/UIElement.hpp>
#include <grain/UI/Component.hpp>
#include <grain/Graphics/GraphicContext.hpp>
#include <grain/Input/Event.hpp>

#include <memory>
#include <utility>
#include <vector>
#include <concepts>


namespace Grain {

class Window;
class Popup;
class Component;
struct LayoutViewStyle;


namespace Platform {
class View;
}


class View : public UIElement {
public:
	View();
	View(const View&) = delete;

	virtual ~View();

	auto operator = (const View&) -> View& = delete;
	View(View&&) = delete;
	auto operator = (View&&) -> View& = delete;

	[[nodiscard]] auto rootView() -> View*;

	[[nodiscard]] auto rootView() const -> const View*;

	[[nodiscard]] auto type() const -> UIElementType override {
		return UIElementType::View;
	}

	void setVisible(bool visible) {
		if (visible_ == visible) {
			return;
		}

		visible_ = visible;
		requestRedraw();
	}

	[[nodiscard]]
	auto visible() const -> bool {
		return visible_;
	}

	//--------------------------------------------------------------------------
	//	Focus
	//--------------------------------------------------------------------------

	[[nodiscard]]
	auto canGetFocus() const -> bool override {
		return can_get_focus_ && visible_;
	}

	void setCanGetFocus(bool can_get_focus) {
		can_get_focus_ = can_get_focus;
	}

	[[nodiscard]]
	auto focused() const -> bool override {
		return focused_;
	}

	void setFocused(bool focused) override;

	virtual void onFocusChanged(bool focused) {}

	//--------------------------------------------------------------------------

	[[nodiscard]] auto bounds() const -> const Rectd& {
	        return layout_result_.bounds;
	}

	void setLayoutBounds(const Rectd& bounds) {
		layout_result_.bounds = bounds;

		layout_result_.allocated_size = {
			bounds.width,
			bounds.height
		};
	}

	[[nodiscard]] auto preferredSize() const -> const Sized& {
		return layout_result_.preferred_size;
	}

	[[nodiscard]] auto contains(const Vec2d& pos) const -> bool {
		return bounds().contains(pos);
	}

	template <typename T, typename... Args>
	requires std::derived_from<T, UIElement>
	auto addChild(Args&&... args) -> T& {
		static_assert(std::is_base_of_v<UIElement, T>);

		auto child = std::make_unique<T>(
			std::forward<Args>(args)...
		);

		T& result = *child;
		result.parent_ = this;

		if constexpr (std::derived_from<T, Component>) {
			result.setView(this);
		}

		children_.push_back(std::move(child));

		requestRedraw();

		return result;
	}


	auto elementCount_() -> size_t { return children_.size(); }

	virtual void drawChildren(GraphicContext& gc, const Rectd& dirty_rect);
	virtual void drawContent(GraphicContext& gc, const Rectd& dirty_rect);

	void draw(GraphicContext& gc, const Rectd& dirty_rect) override;

	virtual void requestRedraw();
	void requestRedraw(const Rectd& dirty_rect);

	void layoutSizing() override;
	void layoutPreferredSizing() override;
	void layoutGrow() override;

	auto layoutPositioning(const Rectd& bounds) -> LayoutResult& override;

	void positionChildren(const Vec2d& position);

	virtual void setStyle(const LayoutViewStyle& style) {
		style_ = &style;
	}

	[[nodiscard]] auto style() const -> const LayoutViewStyle& {
		return *style_;
	}

	void clearHoverState();

	auto element() -> LayoutElementStyle override {
		return style_->element;
	}

	void dispatchMouseEvent(const Event& event);
	virtual void onMouseEvent(const Event& event);
	virtual void onKeyEvent(const Event& event);

	virtual void handleKeyEvent(const Event& event);
	virtual void handleEvent(const Event& event);

	[[nodiscard]] auto mousePos() -> Vec2d;

	template <typename Visitor>
	auto traverse(Visitor&& visitor) -> bool {
		return traverseImpl(*this, visitor, false);
	}

	template <typename Visitor>
	auto traverseReverse(Visitor&& visitor) -> bool {
		return traverseImpl(*this, visitor, true);
	}

	template <typename Visitor>
	auto traversePostOrder(Visitor&& visitor) -> bool {
		return traversePostOrderImpl(*this, visitor);
	}

	Grain::Events::Emitter<> layoutChanged;

private:
	class Impl;
	std::unique_ptr<Impl> impl_;

	bool visible_ = true;
	bool can_get_focus_ = false;
	bool focused_ = false;

	template <typename Visitor>
	static auto traverseImpl(
		UIElement& element,
		Visitor& visitor,
		bool reverse
	) -> bool
	{
		// Visit current element.
		// Returning false stops the entire traversal.
		if (!std::invoke(visitor, element)) {
			return false;
		}

		// Components are leaves; only Views have children.
		if (element.type() != UIElementType::View) {
			return true;
		}

		auto& view = static_cast<View&>(element);

		if (reverse) {
			for (auto it = view.children_.rbegin();
				 it != view.children_.rend();
				 ++it) {
				if (!traverseImpl(**it, visitor, reverse)) {
					return false;
				}
				 }
		} else {
			for (auto& child : view.children_) {
				if (!traverseImpl(*child, visitor, reverse)) {
					return false;
				}
			}
		}

		return true;
	}

	template <typename Visitor>
	static auto traversePostOrderImpl(
		UIElement& element,
		Visitor& visitor
	) -> bool
	{
		if (element.type() == UIElementType::View) {

			auto& view = static_cast<View&>(element);

			for (auto& child : view.children_) {
				if (!traversePostOrderImpl(*child, visitor)) {
					return false;
				}
			}
		}

		// Visit current element AFTER its children.
		return std::invoke(visitor, element);
	}

    void attach();

    [[nodiscard]]
    auto platformView() -> Platform::View*;


	void focusNextElement(bool reverse = false);

	void updateFocusedElement(UIElement* element);

    void updateHoveredComponent(Component* component);

	auto hitTest(const Vec2d& pos) -> UIElement*;

	[[nodiscard]]
	auto queryMousePos() const -> Vec2d;

    Vec2d mouse_pos_;

	std::vector<std::unique_ptr<UIElement>> children_;

    // Interaction states
    Component* hovered_component_ = nullptr;
	UIElement* focused_element_ = nullptr;

	UIElement* mouse_capture_target_ = nullptr;
	MouseButton mouse_capture_button_ = MouseButton::None;

	const LayoutViewStyle* style_ = nullptr;

    friend class Window;
	friend class Popup;
};

} // namespace Grain