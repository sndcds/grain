#include <grain/UI/SignalView.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>

namespace Grain {

namespace {

constexpr double kMinus10DbAmplitude = 0.31622776601683794;
constexpr double kMinus20DbAmplitude = 0.1;
constexpr double kVerticalInset = 8.0;
constexpr int64_t kEnvelopeReadChunkSize = 8192;

[[nodiscard]] auto hasSamples(const std::shared_ptr<Signal>& signal) noexcept -> bool {
    return signal != nullptr && signal->hasData() && signal->sampleCount() > 0;
}

[[nodiscard]] auto finiteSample(float sample) noexcept -> float {
    return std::isfinite(sample) ? sample : 0.0F;
}

[[nodiscard]] auto overlaps(const Rectd& first, const Rectd& second) noexcept -> bool {
    return first.x < second.right() && second.x < first.right() && first.y < second.bottom()
        && second.y < first.bottom();
}

[[nodiscard]] auto nonNegativeFinite(double value, double fallback) noexcept -> double {
    return std::isfinite(value) ? std::max(0.0, value) : fallback;
}

} // namespace

void SignalView::rebuildEnvelope() {
    envelope_.clear();
    if (!hasSamples(signal_) || !signal_->hasChannelAndData(channel_)) {
        return;
    }

    const int64_t sample_count = signal_->sampleCount();
    const int64_t bucket_count = sample_count / kEnvelopeSamplesPerBucket
        + (sample_count % kEnvelopeSamplesPerBucket != 0 ? 1 : 0);
    if (static_cast<uint64_t>(bucket_count) > std::numeric_limits<size_t>::max()) {
        return;
    }

    envelope_.resize(static_cast<size_t>(bucket_count));
    for (auto& bucket : envelope_) {
        bucket.minimum = std::numeric_limits<float>::infinity();
        bucket.maximum = -std::numeric_limits<float>::infinity();
    }

    for (int64_t first_sample = 0; first_sample < sample_count;) {
        const int64_t read_count = std::min(kEnvelopeReadChunkSize, sample_count - first_sample);
        if (!readSamples(first_sample, read_count)) {
            envelope_.clear();
            return;
        }

        for (int64_t index = 0; index < read_count; ++index) {
            const int64_t sample_index = first_sample + index;
            const size_t bucket_index
                = static_cast<size_t>(sample_index / kEnvelopeSamplesPerBucket);
            const float sample = finiteSample(sample_buffer_[static_cast<size_t>(index)]);
            auto& bucket = envelope_[bucket_index];
            bucket.minimum = std::min(bucket.minimum, sample);
            bucket.maximum = std::max(bucket.maximum, sample);
        }

        first_sample += read_count;
    }
}

auto SignalView::readSamples(int64_t first_sample, int64_t sample_count) -> bool {
    if (!hasSamples(signal_) || !signal_->hasChannelAndData(channel_) || first_sample < 0
        || sample_count < 0 || first_sample > signal_->sampleCount()
        || sample_count > signal_->sampleCount() - first_sample
        || static_cast<uint64_t>(sample_count) > std::numeric_limits<size_t>::max()) {
        return false;
    }

    sample_buffer_.resize(static_cast<size_t>(sample_count));
    if (sample_count == 0) {
        return true;
    }

    const std::span<float> output(sample_buffer_.data(), sample_buffer_.size());
    return signal_->readChannel(channel_, first_sample, output) == Result::Success;
}

void SignalView::drawWaveform(
    GraphicContext& gc,
    const Rectd& dirty_rect,
    const Rectd& local_bounds
) {
    if (local_bounds.width <= 0.0 || local_bounds.height <= 0.0) {
        return;
    }

    gc.save();
    gc.beginPath();

    gc.setFillColor(signal_style_.background);
    gc.fillRect(local_bounds);

    const double current_zoom = zoom() > 0.0 ? zoom() : 1.0;
    const double dirty_left = std::max(local_bounds.x, dirty_rect.x);
    const double dirty_right = std::min(local_bounds.right(), dirty_rect.right());

    if (dirty_right > dirty_left) {
        const auto draw_grid_line = [&](double amplitude, const Color& color) {
            const double y = amplitudeToY(amplitude, local_bounds);
            gc.setFillColor(color);
            gc.fillRect({dirty_left, y, dirty_right - dirty_left, 1.0 / current_zoom});
        };

        draw_grid_line(0.0, signal_style_.grid);
        draw_grid_line(1.0, signal_style_.grid);
        draw_grid_line(-1.0, signal_style_.grid);
        draw_grid_line(kMinus10DbAmplitude, signal_style_.sub_grid);
        draw_grid_line(-kMinus10DbAmplitude, signal_style_.sub_grid);
        draw_grid_line(kMinus20DbAmplitude, signal_style_.sub_grid);
        draw_grid_line(-kMinus20DbAmplitude, signal_style_.sub_grid);
    }

    if (hasSamples(signal_) && signal_->hasChannelAndData(channel_) && dirty_right > dirty_left) {
        const int64_t last_sample = lastSampleIndex();
        const double first_logical = std::max(0.0, std::floor(dirty_rect.x) - 1.0);
        const double last_logical
            = std::min(local_bounds.width, std::ceil(dirty_rect.right()) + 1.0);

        const auto to_sample_index = [last_sample](double value) {
            const long double clamped = std::clamp(
                static_cast<long double>(value),
                static_cast<long double>(0),
                static_cast<long double>(last_sample)
            );
            return static_cast<int64_t>(clamped);
        };

        const int64_t first_sample = to_sample_index(std::floor(first_logical));
        const int64_t last_visible_sample = to_sample_index(std::ceil(last_logical));

        if (last_visible_sample >= first_sample) {
            const int64_t sample_count = last_visible_sample - first_sample + 1;
            if (zoom() >= 1.0 && sample_count <= kDirectEnvelopeSampleLimit) {
                drawDetailedWaveform(
                    gc,
                    dirty_rect,
                    local_bounds,
                    first_sample,
                    last_visible_sample
                );
            } else {
                drawEnvelope(gc, dirty_rect, local_bounds, first_sample, last_visible_sample);
            }
        }
    }

    drawOverlays(gc, dirty_rect, local_bounds);

    gc.beginPath();
    gc.restore();
}

void SignalView::drawDetailedWaveform(
    GraphicContext& gc,
    const Rectd& dirty_rect,
    const Rectd& local_bounds,
    int64_t first_sample,
    int64_t last_sample
) {
    (void)dirty_rect;

    const int64_t sample_count = last_sample - first_sample + 1;
    if (!readSamples(first_sample, sample_count)) {
        return;
    }

    const double current_zoom = zoom() > 0.0 ? zoom() : 1.0;
    gc.beginPath();

    for (int64_t index = 0; index < sample_count; ++index) {
        const int64_t sample_index = first_sample + index;
        const float sample = finiteSample(sample_buffer_[static_cast<size_t>(index)]);
        const Vec2d point{
            static_cast<double>(sample_index),
            amplitudeToY(static_cast<double>(sample), local_bounds)
        };
        if (index == 0) {
            gc.moveTo(point);
        } else {
            gc.lineTo(point);
        }
    }

    gc.setStrokeColor(signal_style_.waveform);
    gc.setStrokeWidth(nonNegativeFinite(signal_style_.waveform_line_width, 1.0) / current_zoom);
    gc.setStrokeJoinStyle(StrokeJoinStyle::Round);
    gc.setStrokeSolid();
    gc.strokePath();

    if (current_zoom >= signal_style_.sample_dot_zoom_threshold || sample_count == 1) {
        gc.setFillColor(signal_style_.waveform);
        const double radius
            = nonNegativeFinite(signal_style_.sample_dot_radius, 2.5) / current_zoom;
        for (int64_t index = 0; index < sample_count; ++index) {
            const float sample = finiteSample(sample_buffer_[static_cast<size_t>(index)]);
            gc.fillCircle(
                {static_cast<double>(first_sample + index),
                 amplitudeToY(static_cast<double>(sample), local_bounds)},
                radius
            );
        }
    }
}

void SignalView::drawEnvelope(
    GraphicContext& gc,
    const Rectd& dirty_rect,
    const Rectd& local_bounds,
    int64_t first_sample,
    int64_t last_sample
) {
    const int64_t sample_count = last_sample - first_sample + 1;
    const bool read_direct = sample_count <= kDirectEnvelopeSampleLimit;
    if (read_direct) {
        if (!readSamples(first_sample, sample_count)) {
            return;
        }
    } else if (envelope_.empty()) {
        return;
    }

    const double current_zoom = zoom() > 0.0 ? zoom() : 1.0;
    const double left = std::max(local_bounds.x, dirty_rect.x);
    const double right = std::min(local_bounds.right(), dirty_rect.right());
    if (right <= left) {
        return;
    }

    const double column_count_value = std::ceil((right - left) * current_zoom);
    const int64_t column_count
        = static_cast<int64_t>(std::clamp(column_count_value, 1.0, 1000000.0));
    const int64_t envelope_bucket_count = static_cast<int64_t>(envelope_.size());

    gc.setFillColor(signal_style_.waveform);

    for (int64_t column = 0; column < column_count; ++column) {
        const double logical_left = left + static_cast<double>(column) / current_zoom;
        const double logical_right = left + static_cast<double>(column + 1) / current_zoom;

        int64_t column_first = static_cast<int64_t>(std::floor(logical_left));
        int64_t column_last = static_cast<int64_t>(std::ceil(logical_right)) - 1;
        column_first = std::clamp(column_first, first_sample, last_sample);
        column_last = std::clamp(column_last, first_sample, last_sample);
        if (column_last < column_first) {
            continue;
        }

        float minimum = std::numeric_limits<float>::infinity();
        float maximum = -std::numeric_limits<float>::infinity();

        if (read_direct) {
            for (int64_t sample_index = column_first; sample_index <= column_last; ++sample_index) {
                const float sample = finiteSample(
                    sample_buffer_[static_cast<size_t>(sample_index - first_sample)]
                );
                minimum = std::min(minimum, sample);
                maximum = std::max(maximum, sample);
            }
        } else {
            const int64_t first_bucket = std::clamp(
                column_first / kEnvelopeSamplesPerBucket,
                int64_t{0},
                envelope_bucket_count - 1
            );
            const int64_t last_bucket = std::clamp(
                column_last / kEnvelopeSamplesPerBucket,
                int64_t{0},
                envelope_bucket_count - 1
            );

            for (int64_t bucket_index = first_bucket; bucket_index <= last_bucket; ++bucket_index) {
                const auto& bucket = envelope_[static_cast<size_t>(bucket_index)];
                minimum = std::min(minimum, bucket.minimum);
                maximum = std::max(maximum, bucket.maximum);
            }
        }

        if (!std::isfinite(minimum) || !std::isfinite(maximum)) {
            continue;
        }

        double top = amplitudeToY(static_cast<double>(maximum), local_bounds);
        double bottom = amplitudeToY(static_cast<double>(minimum), local_bounds);
        if (bottom < top) {
            std::swap(top, bottom);
        }

        gc.fillRect(
            {logical_left, top, 1.0 / current_zoom, std::max(1.0 / current_zoom, bottom - top)}
        );
    }
}

void SignalView::drawOverlays(
    GraphicContext& gc,
    const Rectd& dirty_rect,
    const Rectd& local_bounds
) {
    const double current_zoom = zoom() > 0.0 ? zoom() : 1.0;
    const double vertical_inset
        = std::min(kVerticalInset / current_zoom, local_bounds.height / 2.0);
    const double overlay_height = std::max(0.0, local_bounds.height - 2.0 * vertical_inset);

    if (const auto selected_range = selection(); selected_range.has_value()) {
        gc.setFillColor(signal_style_.selection);
        gc.fillRect(
            {static_cast<double>(selected_range->left),
             local_bounds.y + vertical_inset,
             std::max(
                 1.0 / current_zoom,
                 static_cast<double>(selected_range->right - selected_range->left)
             ),
             overlay_height}
        );
    }

    const double dirty_left = std::max(local_bounds.x, dirty_rect.x);
    const double dirty_right = std::min(local_bounds.right(), dirty_rect.right());

    if (show_regions_ && current_region_ != nullptr && dirty_right > dirty_left) {
        const double region_left = static_cast<double>(current_region_->left());
        const double region_right = static_cast<double>(current_region_->right());
        gc.setFillColor(signal_style_.region_dim);

        const double left_end = std::min(region_left, dirty_right);
        if (left_end > dirty_left) {
            gc.fillRect({dirty_left, local_bounds.y, left_end - dirty_left, local_bounds.height});
        }

        const double right_start = std::max(region_right, dirty_left);
        if (right_start < dirty_right) {
            gc.fillRect(
                {right_start, local_bounds.y, dirty_right - right_start, local_bounds.height}
            );
        }
    }

    if (show_regions_) {
        rebuildRegionLayout();
        for (const auto& layout : region_layout_) {
            const Rectd& screen = layout.handle;
            const Rectd logical{
                scrollPosition().x + screen.x / current_zoom,
                screen.y / current_zoom,
                screen.width / current_zoom,
                screen.height / current_zoom
            };

            const Color& color = layout.region->isLocked() ? signal_style_.locked_region
                : layout.region == current_region_         ? signal_style_.current_region
                                                           : signal_style_.region;
            gc.setFillColor(color);
            gc.fillRect(logical);
        }

        if (current_region_ != nullptr) {
            const double line_width = 2.0 / current_zoom;
            const bool coincident = current_region_->left() == current_region_->right();
            const double left_x
                = static_cast<double>(current_region_->left()) - (coincident ? line_width : 0.0);
            gc.setFillColor(signal_style_.region_left);
            gc.fillRect({left_x, local_bounds.y, line_width, local_bounds.height});
            gc.setFillColor(signal_style_.region_right);
            gc.fillRect(
                {static_cast<double>(current_region_->right()),
                 local_bounds.y,
                 line_width,
                 local_bounds.height}
            );
        }
    }

    if (hasSamples(signal_) && signal_->channelCount() > 1) {
        constexpr double radius = 4.0;
        constexpr double spacing = 12.0;
        for (int32_t channel = 0; channel < signal_->channelCount(); ++channel) {
            const double screen_x = 10.0 + static_cast<double>(channel) * spacing;
            gc.setFillColor(
                channel == channel_ ? signal_style_.channel_indicator
                                    : signal_style_.channel_indicator_dim
            );
            gc.fillCircle(
                {scrollPosition().x + screen_x / current_zoom, 10.0 / current_zoom},
                radius / current_zoom
            );
        }
    }
}

auto SignalView::amplitudeToY(double amplitude, const Rectd& local_bounds) const noexcept
    -> double {
    const double current_zoom = zoom() > 0.0 ? zoom() : 1.0;
    const double inset = std::min(kVerticalInset / current_zoom, local_bounds.height / 2.0);
    const double usable_height = std::max(0.0, local_bounds.height - 2.0 * inset);
    return local_bounds.centerY() - amplitude * vertical_scale_ * usable_height / 2.0;
}

void SignalView::rebuildRegionLayout() const {
    std::vector<RegionLayout> result;
    if (signal_ == nullptr || !show_regions_) {
        region_layout_ = std::move(result);
        return;
    }

    struct Item {
        SignalRegion* region;
        double x0;
        double x1;
    };

    std::vector<Item> items;
    items.reserve(signal_->regionCount());

    const double viewport_width = contentViewportSize().width;
    const double minimum_width = nonNegativeFinite(signal_style_.region_handle_min_width, 4.0);

    for (size_t index = 0; index < signal_->regionCount(); ++index) {
        SignalRegion* region = signal_->regionAt(index);
        if (region == nullptr || !region->range().isValid()) {
            continue;
        }

        const double x0 = viewXFromSampleIndex(region->left());
        const double x1 = viewXFromSampleIndex(region->right());
        if (std::max(x0, x1) < -minimum_width
            || std::min(x0, x1) > viewport_width + minimum_width) {
            continue;
        }
        items.push_back({region, x0, x1});
    }

    std::sort(items.begin(), items.end(), [](const Item& first, const Item& second) {
        if (first.region->left() != second.region->left()) {
            return first.region->left() < second.region->left();
        }
        return first.region->right() < second.region->right();
    });

    const double handle_height = nonNegativeFinite(signal_style_.region_handle_height, 6.0);
    const double handle_spacing = nonNegativeFinite(signal_style_.region_handle_spacing, 2.0);
    const double handle_top = nonNegativeFinite(signal_style_.region_handle_top, 12.0);

    result.reserve(items.size());
    for (const auto& item : items) {
        Rectd
            handle{item.x0, handle_top, std::max(minimum_width, item.x1 - item.x0), handle_height};

        for (size_t index = 0; index < result.size();) {
            if (overlaps(handle, result[index].handle)) {
                handle.y = result[index].handle.bottom() + handle_spacing;
                index = 0;
            } else {
                ++index;
            }
        }

        result.push_back({item.region, handle});
    }

    region_layout_ = std::move(result);
}

auto SignalView::regionHandleRect(const SignalRegion* region) const -> Rectd {
    rebuildRegionLayout();
    const auto iterator = std::find_if(
        region_layout_.begin(),
        region_layout_.end(),
        [region](const RegionLayout& layout) { return layout.region == region; }
    );
    return iterator != region_layout_.end() ? iterator->handle : Rectd{};
}

} // namespace Grain
