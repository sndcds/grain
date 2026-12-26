#pragma once

#include <grain/Events/Emitter.hpp>
#include <grain/Signal/Signal.hpp>
#include <grain/UI/Viewport.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace Grain {

struct SignalViewStyle {
    Color background{0.075F, 0.085F, 0.11F, 1.0F};
    Color waveform{0.25F, 0.85F, 0.55F, 1.0F};
    Color grid{0.65F, 0.70F, 0.78F, 0.35F};
    Color sub_grid{0.65F, 0.70F, 0.78F, 0.14F};
    Color selection{0.20F, 0.45F, 0.90F, 0.28F};
    Color region{0.35F, 0.65F, 0.90F, 0.90F};
    Color current_region{0.95F, 0.75F, 0.25F, 1.0F};
    Color locked_region{0.55F, 0.58F, 0.65F, 0.90F};
    Color region_left{0.20F, 0.90F, 0.45F, 1.0F};
    Color region_right{0.95F, 0.30F, 0.35F, 1.0F};
    Color region_dim{0.0F, 0.0F, 0.0F, 0.25F};
    Color channel_indicator{1.0F, 1.0F, 1.0F, 0.90F};
    Color channel_indicator_dim{1.0F, 1.0F, 1.0F, 0.25F};

    double waveform_line_width = 1.0;
    double sample_dot_radius = 2.5;
    double sample_dot_zoom_threshold = 8.0;
    double region_handle_height = 6.0;
    double region_handle_min_width = 4.0;
    double region_handle_spacing = 2.0;
    double region_handle_top = 12.0;
    double region_edge_hit_slop = 8.0;
};

// A shared-signal waveform viewer with horizontal sample zoom and fixed-height amplitude drawing.
// Viewport::zoom() is the number of screen pixels per sample. Logical content X is the sample
// index. The Signal is shared because region editing mutates it. Call refresh() after external
// sample or region changes; SignalView does not assume that audio producers and the UI thread are
// synchronized.
class SignalView : public Viewport {
  public:
    explicit SignalView(std::shared_ptr<Signal> signal = nullptr);
    ~SignalView() override = default;

    void setSignal(std::shared_ptr<Signal> signal);

    [[nodiscard]] auto signal() const noexcept -> const std::shared_ptr<Signal>& {
        return signal_;
    }

    // Rebuilds the envelope and revalidates channel, selection, and current-region state.
    void refresh();

    [[nodiscard]] auto setChannel(int32_t channel) -> bool;

    [[nodiscard]] auto channel() const noexcept -> int32_t {
        return channel_;
    }

    // Returns -1 for an empty or missing signal.
    [[nodiscard]] auto lastSampleIndex() const noexcept -> int64_t;

    void setCanSelect(bool can_select);

    [[nodiscard]] auto canSelect() const noexcept -> bool {
        return can_select_;
    }

    [[nodiscard]] auto hasSelection() const noexcept -> bool;
    [[nodiscard]] auto selection() const noexcept -> std::optional<SignalSampleRange>;

    // Endpoints are inclusive and may be reversed. A selection needs two distinct valid endpoints.
    [[nodiscard]] auto setSelection(int64_t first, int64_t second) -> bool;
    void removeSelection();

    void setShowRegions(bool show_regions);

    [[nodiscard]] auto showRegions() const noexcept -> bool {
        return show_regions_;
    }

    [[nodiscard]] auto currentSignalRegion() const noexcept -> SignalRegion* {
        return current_region_;
    }

    [[nodiscard]] auto hasCurrentRegion() const noexcept -> bool {
        return current_region_ != nullptr;
    }

    [[nodiscard]] auto canEditRegion() const noexcept -> bool {
        return current_region_ != nullptr && !current_region_->isLocked();
    }

    [[nodiscard]] auto selectRegion(SignalRegion* region) -> bool;
    [[nodiscard]] auto addRegionAtSelection() -> SignalRegion*;
    // Interactive removal honors the region lock; Signal::removeRegion remains programmatic.
    [[nodiscard]] auto removeCurrentRegion() -> bool;
    void toggleRegionLock();

    [[nodiscard]] auto setRegionLeftToViewX(double x) -> bool;
    [[nodiscard]] auto setRegionRightToViewX(double x) -> bool;
    [[nodiscard]] auto setRegionLeftToMouseX() -> bool;
    [[nodiscard]] auto setRegionRightToMouseX() -> bool;

    [[nodiscard]] auto isSampleInView(int64_t index) const noexcept -> bool;
    [[nodiscard]] auto isRegionInView(const SignalRegion* region) const noexcept -> bool;
    [[nodiscard]] auto isRegionInView() const noexcept -> bool;
    [[nodiscard]] auto isRegionLeftInView() const noexcept -> bool;
    [[nodiscard]] auto isRegionRightInView() const noexcept -> bool;

    // View-local screen coordinates.
    [[nodiscard]] auto regionLeftX() const noexcept -> double;
    [[nodiscard]] auto regionRightX() const noexcept -> double;
    [[nodiscard]] auto regionHandleRect(const SignalRegion* region) const -> Rectd;

    void scrollLeft();
    void scrollRight();
    void centerAtIndex(int64_t index);
    void zoomUpToOneSamplePerPixel();
    void zoomToRegion(SignalRegion* region = nullptr);
    void zoomRegion();
    void zoomFit();
    void showRegionLeft();
    void showRegionRight();

    [[nodiscard]] auto sampleIndexFromViewX(double x) const noexcept -> int64_t;
    [[nodiscard]] auto viewXFromSampleIndex(int64_t index) const noexcept -> double;
    // Inclusive indices inside the continuous visible interval; invalid when no signal is visible.
    [[nodiscard]] auto visibleSampleRange() const noexcept -> SignalSampleRange;
    [[nodiscard]] auto samplesInView() const noexcept -> double;
    [[nodiscard]] auto samplesPerPixel() const noexcept -> double;
    [[nodiscard]] auto samplesForWidth(double width) const noexcept -> double;

    [[nodiscard]] auto setVerticalScale(double scale) -> bool;

    [[nodiscard]] auto verticalScale() const noexcept -> double {
        return vertical_scale_;
    }

    void setSignalStyle(const SignalViewStyle& style);
    void setStyle(const LayoutViewStyle& style) override;

    [[nodiscard]] auto signalStyle() const noexcept -> const SignalViewStyle& {
        return signal_style_;
    }

    // These wrappers keep the inverse-zoom content height synchronized with Viewport zoom/scroll.
    void setZoom(double zoom);
    void zoomIn();
    void zoomOut();
    void resetZoom();
    void zoomAt(const Vec2d& local_position, double factor);
    void setScrollPosition(const Vec2d& position);
    void setScrollPosition(double x, double y);
    void scrollBy(const Vec2d& offset);

    auto layoutPositioning(const Rectd& bounds) -> LayoutResult& override;
    auto onKeyEvent(const Event& event) -> bool override;
    auto onMouseEvent(const Event& event) -> bool override;

    [[nodiscard]] auto accessibilityInfo() const -> AccessibilityInfo override;
    [[nodiscard]] auto performAccessibilityAction(AccessibilityAction action) -> bool override;

    Events::Emitter<> signalChanged;
    Events::Emitter<int32_t> channelChanged;
    Events::Emitter<> selectionChanged;
    Events::Emitter<SignalRegion*> currentRegionChanged;
    Events::Emitter<SignalRegion*> regionAdded;
    Events::Emitter<> regionRemoved;
    Events::Emitter<SignalRegion*> regionEdited;
    Events::Emitter<> viewportChanged;
    Events::Emitter<double> verticalScaleChanged;

  protected:
    void onInteractionCancelled() override;

  private:
    class ContentView;

    struct EnvelopeBucket {
        float minimum = 0.0F;
        float maximum = 0.0F;
    };

    struct RegionLayout {
        SignalRegion* region = nullptr;
        Rectd handle;
    };

    enum class DragMode : uint8_t {
        None,
        Select,
        RegionLeft,
        RegionRight,
        RegionMove,
        ZoomX,
        ZoomY
    };

    static constexpr int64_t kEnvelopeSamplesPerBucket = 64;
    static constexpr int64_t kDirectEnvelopeSampleLimit = 65536;
    static constexpr double kMinimumZoom = 0.000000001;
    static constexpr double kMaximumZoom = 64.0;

    std::shared_ptr<Signal> signal_;
    SignalViewStyle signal_style_;

    int32_t channel_ = 0;
    int64_t selection_anchor_ = -1;
    int64_t selection_focus_ = -1;
    SignalRegion* current_region_ = nullptr;

    bool can_select_ = true;
    bool show_regions_ = true;
    bool fit_to_view_ = true;
    double vertical_scale_ = 1.0;

    std::vector<EnvelopeBucket> envelope_;
    std::vector<float> sample_buffer_;
    mutable std::vector<RegionLayout> region_layout_;

    DragMode drag_mode_ = DragMode::None;
    Vec2d drag_start_position_{};
    Vec2d drag_start_scroll_position_{};
    Vec2d last_mouse_position_{};
    SignalSampleRange drag_original_range_{};
    double drag_start_vertical_scale_ = 1.0;
    double drag_start_zoom_ = 1.0;

    void rebuildEnvelope();
    void updateInternalViewStyles();
    void updateZoomGeometry();
    void updateContentSize();
    [[nodiscard]] auto fitZoom() const noexcept -> double;
    [[nodiscard]] auto maximumZoom() const noexcept -> double;

    void drawWaveform(GraphicContext& gc, const Rectd& dirty_rect, const Rectd& local_bounds);
    void drawDetailedWaveform(
        GraphicContext& gc,
        const Rectd& dirty_rect,
        const Rectd& local_bounds,
        int64_t first_sample,
        int64_t last_sample
    );
    void drawEnvelope(
        GraphicContext& gc,
        const Rectd& dirty_rect,
        const Rectd& local_bounds,
        int64_t first_sample,
        int64_t last_sample
    );
    void drawOverlays(GraphicContext& gc, const Rectd& dirty_rect, const Rectd& local_bounds);

    [[nodiscard]] auto amplitudeToY(double amplitude, const Rectd& local_bounds) const noexcept
        -> double;
    [[nodiscard]] auto readSamples(int64_t first_sample, int64_t sample_count) -> bool;

    void rebuildRegionLayout() const;
    void setCurrentRegion(SignalRegion* region);
    void emitViewportChange(const Vec2d& previous_scroll, double previous_zoom);
    void cancelDrag();
    [[nodiscard]] auto insideContentViewport(const Vec2d& position) const noexcept -> bool;
};

} // namespace Grain
