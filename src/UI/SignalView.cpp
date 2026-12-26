#include <grain/UI/SignalView.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <utility>

namespace Grain {

namespace {

[[nodiscard]] auto hasSamples(const std::shared_ptr<Signal>& signal) noexcept -> bool {
    return signal != nullptr && signal->hasData() && signal->sampleCount() > 0;
}

[[nodiscard]] auto clampIndex(int64_t index, int64_t last_sample_index) noexcept -> int64_t {
    return last_sample_index >= 0 ? std::clamp(index, int64_t{0}, last_sample_index) : -1;
}

[[nodiscard]] auto clampRoundedIndex(double value, int64_t last_sample_index) noexcept -> int64_t {
    if (last_sample_index < 0 || !std::isfinite(value)) {
        return 0;
    }

    long double rounded = std::round(static_cast<long double>(value));
    rounded = std::clamp(
        rounded,
        static_cast<long double>(0),
        static_cast<long double>(last_sample_index)
    );
    return static_cast<int64_t>(rounded);
}

} // namespace

class SignalView::ContentView final : public View {
  public:
    explicit ContentView(SignalView& owner) : owner_(owner) {
        setAccessibilityHidden(true);
    }

    void drawContent(GraphicContext& gc, const Rectd& dirty_rect) override {
        owner_.drawWaveform(gc, dirty_rect, Rectd{0.0, 0.0, bounds().width, bounds().height});
    }

  private:
    SignalView& owner_;
};

SignalView::SignalView(std::shared_ptr<Signal> signal) {
    setCanGetFocus(true);
    setResizeMode(ViewportResizeMode::KeepVisibleCenter);
    setHorizontalScrollBarVisibility(ScrollBarVisibility::Automatic);
    setVerticalScrollBarVisibility(ScrollBarVisibility::Never);
    setScrollStep(1.0);
    setAccessibilityHint(
        "Arrow keys scroll, plus and minus zoom, number keys select channels, and N adds a region "
        "from the selection."
    );

    LayoutViewStyle layout_style = style();
    layout_style.background = signal_style_.background;
    setStyle(layout_style);

    auto& waveform_view = contentView().addChild<ContentView>(*this);
    LayoutViewStyle waveform_style;
    waveform_style.background = Color::transparent();
    waveform_style.element.sizing.width.type = LayoutSizingType::Grow;
    waveform_style.element.sizing.height.type = LayoutSizingType::Grow;
    waveform_view.setStyle(waveform_style);
    updateInternalViewStyles();

    if (signal != nullptr) {
        setSignal(std::move(signal));
    } else {
        updateZoomGeometry();
    }
}

void SignalView::setSignal(std::shared_ptr<Signal> signal) {
    if (signal_ == signal) {
        return;
    }

    cancelDrag();
    removeSelection();
    setCurrentRegion(nullptr);

    signal_ = std::move(signal);
    channel_ = 0;
    fit_to_view_ = true;

    rebuildEnvelope();
    updateZoomGeometry();
    rebuildRegionLayout();
    requestLayout();
    requestRedraw();
    signalChanged.emit();
    emitAccessibilityChange();
}

void SignalView::refresh() {
    cancelDrag();

    const int32_t previous_channel = channel_;
    const int64_t previous_anchor = selection_anchor_;
    const int64_t previous_focus = selection_focus_;

    if (signal_ != nullptr && !signal_->hasChannel(channel_)) {
        channel_ = 0;
    }

    if (selection_anchor_ >= 0 || selection_focus_ >= 0) {
        if (!hasSamples(signal_)) {
            selection_anchor_ = -1;
            selection_focus_ = -1;
        } else {
            const int64_t last_sample = lastSampleIndex();
            if (selection_anchor_ >= 0) {
                selection_anchor_ = clampIndex(selection_anchor_, last_sample);
            }
            if (selection_focus_ >= 0) {
                selection_focus_ = clampIndex(selection_focus_, last_sample);
            }
            if (selection_focus_ >= 0 && selection_anchor_ == selection_focus_) {
                selection_anchor_ = -1;
                selection_focus_ = -1;
            }
        }
    }

    if (current_region_ != nullptr
        && (signal_ == nullptr || !signal_->ownsRegion(current_region_))) {
        setCurrentRegion(nullptr);
    }

    rebuildEnvelope();
    updateZoomGeometry();
    rebuildRegionLayout();
    requestLayout();
    requestRedraw();

    if (channel_ != previous_channel) {
        channelChanged.emit(channel_);
    }
    if (selection_anchor_ != previous_anchor || selection_focus_ != previous_focus) {
        selectionChanged.emit();
    }
    emitAccessibilityChange();
}

auto SignalView::setChannel(int32_t channel) -> bool {
    if (signal_ == nullptr || !signal_->hasChannelAndData(channel) || channel == channel_) {
        return false;
    }

    cancelDrag();
    channel_ = channel;
    rebuildEnvelope();
    requestRedraw();
    channelChanged.emit(channel_);
    emitAccessibilityChange();
    return true;
}

auto SignalView::lastSampleIndex() const noexcept -> int64_t {
    return hasSamples(signal_) ? signal_->sampleCount() - 1 : -1;
}

void SignalView::setCanSelect(bool can_select) {
    if (can_select_ == can_select) {
        return;
    }

    can_select_ = can_select;
    if (!can_select_) {
        if (drag_mode_ == DragMode::Select) {
            cancelDrag();
        }
        removeSelection();
    }
    requestRedraw();
}

auto SignalView::hasSelection() const noexcept -> bool {
    return selection_anchor_ >= 0 && selection_focus_ >= 0 && selection_anchor_ != selection_focus_;
}

auto SignalView::selection() const noexcept -> std::optional<SignalSampleRange> {
    if (!hasSelection()) {
        return std::nullopt;
    }
    return SignalSampleRange::normalized(selection_anchor_, selection_focus_);
}

auto SignalView::setSelection(int64_t first, int64_t second) -> bool {
    if (!hasSamples(signal_)) {
        return false;
    }

    const int64_t last_sample = lastSampleIndex();
    if (first < 0 || second < 0 || first > last_sample || second > last_sample || first == second) {
        return false;
    }

    const auto normalized = SignalSampleRange::normalized(first, second);
    if (selection_anchor_ == normalized.left && selection_focus_ == normalized.right) {
        return false;
    }

    selection_anchor_ = normalized.left;
    selection_focus_ = normalized.right;
    requestRedraw();
    selectionChanged.emit();
    emitAccessibilityChange();
    return true;
}

void SignalView::removeSelection() {
    if (selection_anchor_ < 0 && selection_focus_ < 0) {
        return;
    }

    selection_anchor_ = -1;
    selection_focus_ = -1;
    requestRedraw();
    selectionChanged.emit();
    emitAccessibilityChange();
}

void SignalView::setShowRegions(bool show_regions) {
    if (show_regions_ == show_regions) {
        return;
    }

    show_regions_ = show_regions;
    if (!show_regions_ && drag_mode_ != DragMode::None && drag_mode_ != DragMode::Select
        && drag_mode_ != DragMode::ZoomX && drag_mode_ != DragMode::ZoomY) {
        cancelDrag();
    }
    rebuildRegionLayout();
    requestRedraw();
}

auto SignalView::selectRegion(SignalRegion* region) -> bool {
    if (signal_ == nullptr || !signal_->ownsRegion(region)) {
        return false;
    }

    setCurrentRegion(region);
    return true;
}

auto SignalView::addRegionAtSelection() -> SignalRegion* {
    const auto selected_range = selection();
    if (!selected_range.has_value() || !hasSamples(signal_)
        || selected_range->right >= signal_->sampleCount()) {
        return nullptr;
    }

    SignalRegion* region = signal_->addRegion("Unnamed", *selected_range);
    if (region == nullptr) {
        return nullptr;
    }

    setCurrentRegion(region);
    removeSelection();
    rebuildRegionLayout();
    requestRedraw();
    regionAdded.emit(region);
    emitAccessibilityChange();
    return region;
}

auto SignalView::removeCurrentRegion() -> bool {
    if (current_region_ == nullptr || signal_ == nullptr || !signal_->ownsRegion(current_region_)
        || current_region_->isLocked()) {
        return false;
    }

    SignalRegion* removed = current_region_;
    cancelDrag();
    setCurrentRegion(nullptr);
    if (!signal_->removeRegion(removed)) {
        return false;
    }

    rebuildRegionLayout();
    requestRedraw();
    regionRemoved.emit();
    emitAccessibilityChange();
    return true;
}

void SignalView::toggleRegionLock() {
    if (current_region_ == nullptr) {
        return;
    }

    current_region_->toggleLocked();
    if (current_region_->isLocked()) {
        cancelDrag();
    }
    rebuildRegionLayout();
    requestRedraw();
    regionEdited.emit(current_region_);
    emitAccessibilityChange();
}

auto SignalView::setRegionLeftToViewX(double x) -> bool {
    if (!canEditRegion() || !hasSamples(signal_) || !std::isfinite(x)) {
        return false;
    }

    const int64_t left = std::min(sampleIndexFromViewX(x), current_region_->right());
    if (!current_region_->setLeft(left)) {
        return false;
    }

    rebuildRegionLayout();
    requestRedraw();
    regionEdited.emit(current_region_);
    emitAccessibilityChange();
    return true;
}

auto SignalView::setRegionRightToViewX(double x) -> bool {
    if (!canEditRegion() || !hasSamples(signal_) || !std::isfinite(x)) {
        return false;
    }

    const int64_t right = std::max(sampleIndexFromViewX(x), current_region_->left());
    if (!current_region_->setRight(right)) {
        return false;
    }

    rebuildRegionLayout();
    requestRedraw();
    regionEdited.emit(current_region_);
    emitAccessibilityChange();
    return true;
}

auto SignalView::setRegionLeftToMouseX() -> bool {
    return setRegionLeftToViewX(last_mouse_position_.x);
}

auto SignalView::setRegionRightToMouseX() -> bool {
    return setRegionRightToViewX(last_mouse_position_.x);
}

auto SignalView::isSampleInView(int64_t index) const noexcept -> bool {
    if (!hasSamples(signal_) || index < 0 || index > lastSampleIndex()) {
        return false;
    }

    const double first = scrollPosition().x;
    const double last = first + samplesInView();
    const double sample = static_cast<double>(index);
    return sample >= first && sample <= last;
}

auto SignalView::isRegionInView(const SignalRegion* region) const noexcept -> bool {
    if (region == nullptr || signal_ == nullptr || !signal_->ownsRegion(region)
        || !hasSamples(signal_)) {
        return false;
    }

    const double first = scrollPosition().x;
    const double last = first + samplesInView();
    return static_cast<double>(region->right()) >= first
        && static_cast<double>(region->left()) <= last;
}

auto SignalView::isRegionInView() const noexcept -> bool {
    return isRegionInView(current_region_);
}

auto SignalView::isRegionLeftInView() const noexcept -> bool {
    return current_region_ != nullptr && isSampleInView(current_region_->left());
}

auto SignalView::isRegionRightInView() const noexcept -> bool {
    return current_region_ != nullptr && isSampleInView(current_region_->right());
}

auto SignalView::regionLeftX() const noexcept -> double {
    return current_region_ != nullptr ? viewXFromSampleIndex(current_region_->left()) : 0.0;
}

auto SignalView::regionRightX() const noexcept -> double {
    return current_region_ != nullptr ? viewXFromSampleIndex(current_region_->right()) : 0.0;
}

void SignalView::scrollLeft() {
    if (!hasSamples(signal_)) {
        return;
    }
    scrollBy({-samplesInView() / 4.0, 0.0});
}

void SignalView::scrollRight() {
    if (!hasSamples(signal_)) {
        return;
    }
    scrollBy({samplesInView() / 4.0, 0.0});
}

void SignalView::centerAtIndex(int64_t index) {
    if (!hasSamples(signal_)) {
        return;
    }

    index = clampIndex(index, lastSampleIndex());
    setScrollPosition({static_cast<double>(index) - samplesInView() / 2.0, 0.0});
}

void SignalView::zoomUpToOneSamplePerPixel() {
    if (hasSamples(signal_)) {
        setZoom(1.0);
    }
}

void SignalView::zoomToRegion(SignalRegion* region) {
    if (region == nullptr) {
        region = current_region_;
    }
    if (!hasSamples(signal_) || signal_->ownsRegion(region) == false) {
        return;
    }

    const Vec2d previous_scroll = scrollPosition();
    const double previous_zoom = zoom();
    const double region_length = static_cast<double>(region->length());
    const double target_span = std::max(2.0, region_length * 1.2);

    fit_to_view_ = false;
    Viewport::setZoom(contentViewportSize().width / target_span);
    updateContentSize();
    Viewport::setScrollPosition({region->center() - samplesInView() / 2.0, 0.0});
    rebuildRegionLayout();
    emitViewportChange(previous_scroll, previous_zoom);
}

void SignalView::zoomRegion() {
    zoomToRegion(current_region_);
}

void SignalView::zoomFit() {
    if (!hasSamples(signal_)) {
        return;
    }

    const Vec2d previous_scroll = scrollPosition();
    const double previous_zoom = zoom();
    const auto selected_range = selection();

    if (selected_range.has_value()) {
        fit_to_view_ = false;
        Viewport::setZoom(
            contentViewportSize().width / static_cast<double>(selected_range->length())
        );
        updateContentSize();
        Viewport::setScrollPosition({selected_range->center() - samplesInView() / 2.0, 0.0});
    } else {
        fit_to_view_ = true;
        updateZoomGeometry();
        Viewport::setScrollPosition({0.0, 0.0});
    }

    if (selected_range.has_value()) {
        removeSelection();
    }
    rebuildRegionLayout();
    requestRedraw();
    emitViewportChange(previous_scroll, previous_zoom);
}

void SignalView::showRegionLeft() {
    if (current_region_ == nullptr) {
        return;
    }

    setScrollPosition({static_cast<double>(current_region_->left()) - samplesInView() * 0.2, 0.0});
}

void SignalView::showRegionRight() {
    if (current_region_ == nullptr) {
        return;
    }

    setScrollPosition({static_cast<double>(current_region_->right()) - samplesInView() * 0.8, 0.0});
}

auto SignalView::sampleIndexFromViewX(double x) const noexcept -> int64_t {
    const int64_t last_sample = lastSampleIndex();
    if (last_sample < 0 || zoom() <= 0.0) {
        return 0;
    }
    return clampRoundedIndex(scrollPosition().x + x / zoom(), last_sample);
}

auto SignalView::viewXFromSampleIndex(int64_t index) const noexcept -> double {
    return (static_cast<double>(index) - scrollPosition().x) * zoom();
}

auto SignalView::visibleSampleRange() const noexcept -> SignalSampleRange {
    const int64_t last_sample = lastSampleIndex();
    const double viewport_width = contentViewportSize().width;
    const double scroll_x = scrollPosition().x;
    const double visible_samples = samplesInView();
    if (last_sample < 0 || !std::isfinite(viewport_width) || viewport_width <= 0.0
        || !std::isfinite(scroll_x) || !std::isfinite(visible_samples) || visible_samples < 0.0) {
        return {};
    }

    const long double first = std::clamp(
        static_cast<long double>(scroll_x),
        static_cast<long double>(0),
        static_cast<long double>(last_sample)
    );
    const long double last = std::clamp(
        static_cast<long double>(scroll_x) + static_cast<long double>(visible_samples),
        static_cast<long double>(0),
        static_cast<long double>(last_sample)
    );
    if (last < first) {
        return {};
    }

    const int64_t left = clampIndex(static_cast<int64_t>(std::ceil(first)), last_sample);
    const int64_t right = clampIndex(static_cast<int64_t>(std::floor(last)), last_sample);
    return right >= left ? SignalSampleRange{left, right} : SignalSampleRange{};
}

auto SignalView::samplesInView() const noexcept -> double {
    const double viewport_width = contentViewportSize().width;
    const double current_zoom = zoom();
    return std::isfinite(viewport_width) && std::isfinite(current_zoom) && current_zoom > 0.0
        ? viewport_width / current_zoom
        : 0.0;
}

auto SignalView::samplesPerPixel() const noexcept -> double {
    const double current_zoom = zoom();
    return std::isfinite(current_zoom) && current_zoom > 0.0 ? 1.0 / current_zoom : 0.0;
}

auto SignalView::samplesForWidth(double width) const noexcept -> double {
    return width * samplesPerPixel();
}

auto SignalView::setVerticalScale(double scale) -> bool {
    if (!std::isfinite(scale) || scale <= 0.0) {
        return false;
    }

    const double new_scale = std::clamp(scale, 0.05, 16.0);
    if (new_scale == vertical_scale_) {
        return false;
    }

    vertical_scale_ = new_scale;
    requestRedraw();
    verticalScaleChanged.emit(vertical_scale_);
    return true;
}

void SignalView::setSignalStyle(const SignalViewStyle& style) {
    signal_style_ = style;

    LayoutViewStyle layout_style = this->style();
    layout_style.background = signal_style_.background;
    setStyle(layout_style);
    rebuildRegionLayout();
    requestRedraw();
}

void SignalView::setStyle(const LayoutViewStyle& style) {
    Viewport::setStyle(style);
    updateInternalViewStyles();
}

void SignalView::setZoom(double zoom) {
    if (!hasSamples(signal_) || !std::isfinite(zoom)) {
        return;
    }

    const Vec2d previous_scroll = scrollPosition();
    const double previous_zoom = this->zoom();
    fit_to_view_ = false;
    Viewport::setZoom(zoom);
    updateContentSize();
    rebuildRegionLayout();
    emitViewportChange(previous_scroll, previous_zoom);
}

void SignalView::zoomIn() {
    setZoom(zoom() * 1.2);
}

void SignalView::zoomOut() {
    setZoom(zoom() / 1.2);
}

void SignalView::resetZoom() {
    setZoom(1.0);
}

void SignalView::zoomAt(const Vec2d& local_position, double factor) {
    if (!hasSamples(signal_) || !std::isfinite(factor) || factor <= 0.0
        || !std::isfinite(local_position.x) || !std::isfinite(local_position.y)) {
        return;
    }

    const Vec2d previous_scroll = scrollPosition();
    const double previous_zoom = zoom();
    fit_to_view_ = false;
    Viewport::zoomAt(local_position, factor);
    updateContentSize();
    rebuildRegionLayout();
    emitViewportChange(previous_scroll, previous_zoom);
}

void SignalView::setScrollPosition(const Vec2d& position) {
    if (!std::isfinite(position.x) || !std::isfinite(position.y)) {
        return;
    }

    const Vec2d previous_scroll = scrollPosition();
    const double previous_zoom = zoom();
    Viewport::setScrollPosition(position);
    rebuildRegionLayout();
    emitViewportChange(previous_scroll, previous_zoom);
}

void SignalView::setScrollPosition(double x, double y) {
    setScrollPosition(Vec2d{x, y});
}

void SignalView::scrollBy(const Vec2d& offset) {
    setScrollPosition(scrollPosition() + offset);
}

auto SignalView::layoutPositioning(const Rectd& bounds) -> LayoutResult& {
    Viewport::layoutPositioning(bounds);
    updateZoomGeometry();
    auto& result = Viewport::layoutPositioning(bounds);
    if (fit_to_view_) {
        Viewport::setScrollPosition({0.0, 0.0});
    }
    rebuildRegionLayout();
    return result;
}

auto SignalView::accessibilityInfo() const -> AccessibilityInfo {
    auto info = Viewport::accessibilityInfo();

    if (hasSamples(signal_)) {
        std::string value = std::to_string(channel_ + 1) + " of "
            + std::to_string(signal_->channelCount()) + " channels, "
            + std::to_string(signal_->sampleCount()) + " samples";

        if (const auto selected_range = selection(); selected_range.has_value()) {
            value += ", selection " + std::to_string(selected_range->left) + " through "
                + std::to_string(selected_range->right);
        }
        if (current_region_ != nullptr) {
            value += ", region " + current_region_->name();
        }
        info.value = std::make_shared<std::string>(std::move(value));
    }

    if (lastSampleIndex() > 0) {
        info.actions |= AccessibilityAction::SelectAll;
    }
    return info;
}

auto SignalView::performAccessibilityAction(AccessibilityAction action) -> bool {
    if (action == AccessibilityAction::SelectAll) {
        return setSelection(0, lastSampleIndex());
    }

    const Vec2d previous_scroll = scrollPosition();
    const double previous_zoom = zoom();
    const bool handled = Viewport::performAccessibilityAction(action);
    emitViewportChange(previous_scroll, previous_zoom);
    return handled;
}

void SignalView::updateInternalViewStyles() {
    if (auto* clip_view = contentView().parentView(); clip_view != nullptr) {
        LayoutViewStyle clip_style = clip_view->style();
        clip_style.background = Color::transparent();
        clip_view->setStyle(clip_style);
    }

    LayoutViewStyle content_style = contentView().style();
    content_style.background = Color::transparent();
    contentView().setStyle(content_style);
}

void SignalView::updateZoomGeometry() {
    const double fit_zoom = fitZoom();
    const double minimum_zoom = std::min(1.0, fit_zoom);
    const double maximum_zoom = maximumZoom();

    Viewport::setMinZoom(minimum_zoom);
    Viewport::setMaxZoom(maximum_zoom);
    Viewport::setZoom(fit_to_view_ ? fit_zoom : std::clamp(zoom(), minimum_zoom, maximum_zoom));
    updateContentSize();

    if (fit_to_view_) {
        Viewport::setScrollPosition({0.0, 0.0});
    }
}

void SignalView::updateContentSize() {
    const double logical_width
        = hasSamples(signal_) ? static_cast<double>(signal_->sampleCount()) : 0.0;
    const double current_zoom = zoom() > 0.0 ? zoom() : 1.0;
    const double visible_height = contentViewportSize().height;
    const double logical_height = visible_height > 0.0 ? visible_height / current_zoom : 0.0;

    Viewport::setContentSize({logical_width, logical_height});
}

auto SignalView::fitZoom() const noexcept -> double {
    const double viewport_width = contentViewportSize().width;
    if (!hasSamples(signal_) || !std::isfinite(viewport_width) || viewport_width <= 0.0) {
        return 1.0;
    }

    return std::max(kMinimumZoom, viewport_width / static_cast<double>(signal_->sampleCount()));
}

auto SignalView::maximumZoom() const noexcept -> double {
    return std::max(kMaximumZoom, fitZoom());
}

void SignalView::setCurrentRegion(SignalRegion* region) {
    if (current_region_ == region) {
        return;
    }

    current_region_ = region;
    rebuildRegionLayout();
    requestRedraw();
    currentRegionChanged.emit(current_region_);
    emitAccessibilityChange();
}

void SignalView::emitViewportChange(const Vec2d& previous_scroll, double previous_zoom) {
    if (previous_scroll == scrollPosition() && previous_zoom == zoom()) {
        return;
    }

    viewportChanged.emit();
    emitAccessibilityChange();
}

} // namespace Grain
