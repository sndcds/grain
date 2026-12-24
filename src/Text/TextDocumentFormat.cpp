#include <grain/Text/TextDocumentFormat.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace Grain::Text {

TextDocumentFormat::TextDocumentFormat(double page_width, double margin_left, double margin_right,
                                       std::vector<double> tab_stops) {
    validate(page_width, margin_left, margin_right, tab_stops);

    page_width_ = page_width;
    margin_left_ = margin_left;
    margin_right_ = margin_right;
    tab_stops_ = std::move(tab_stops);
}

void TextDocumentFormat::setPageWidth(double page_width) {
    validate(page_width, margin_left_, margin_right_, tab_stops_);
    page_width_ = page_width;
}

void TextDocumentFormat::setMargins(double margin_left, double margin_right) {
    validate(page_width_, margin_left, margin_right, tab_stops_);

    margin_left_ = margin_left;
    margin_right_ = margin_right;
}

void TextDocumentFormat::setTabStops(std::vector<double> tab_stops) {
    validate(page_width_, margin_left_, margin_right_, tab_stops);
    tab_stops_ = std::move(tab_stops);
}

void TextDocumentFormat::addTabStop(double position) {
    if (!std::isfinite(position) || position <= 0.0) {
        throw std::invalid_argument("Tab stop position must be finite and greater than zero");
    }

    auto updated = tab_stops_;
    const auto iterator = std::lower_bound(updated.begin(), updated.end(), position);

    if (iterator != updated.end() && *iterator == position) {
        throw std::invalid_argument("Tab stop position already exists");
    }

    updated.insert(iterator, position);
    validate(page_width_, margin_left_, margin_right_, updated);
    tab_stops_.swap(updated);
}

void TextDocumentFormat::clearTabStops() noexcept {
    tab_stops_.clear();
}

void TextDocumentFormat::swap(TextDocumentFormat& other) noexcept {
    std::swap(page_width_, other.page_width_);
    std::swap(margin_left_, other.margin_left_);
    std::swap(margin_right_, other.margin_right_);
    tab_stops_.swap(other.tab_stops_);
}

void TextDocumentFormat::validate(double page_width, double margin_left, double margin_right,
                                  const std::vector<double>& tab_stops) {
    if (!std::isfinite(page_width) || page_width <= 0.0) {
        throw std::invalid_argument("Page width must be finite and greater than zero");
    }

    if (!std::isfinite(margin_left) || !std::isfinite(margin_right) || margin_left < 0.0 ||
        margin_right < 0.0) {
        throw std::invalid_argument("Page margins must be finite and non-negative");
    }

    if (margin_left >= page_width || margin_right >= page_width - margin_left) {
        throw std::invalid_argument("Page margins must leave a positive text width");
    }

    const auto content_width = page_width - margin_left - margin_right;
    double previous = 0.0;

    for (const auto position : tab_stops) {
        if (!std::isfinite(position) || position <= 0.0) {
            throw std::invalid_argument("Tab stop position must be finite and greater than zero");
        }

        if (position >= content_width) {
            throw std::invalid_argument("Tab stop position must be inside the text width");
        }

        if (position <= previous) {
            throw std::invalid_argument("Tab stops must be strictly increasing");
        }

        previous = position;
    }
}

} // namespace Grain::Text
