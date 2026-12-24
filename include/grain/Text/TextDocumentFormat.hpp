#pragma once

#include <vector>

namespace Grain::Text {

// All dimensions are logical pixels. Tab stops are relative to the left text
// edge after the left page margin and must be strictly increasing.
class TextDocumentFormat {
  public:
    TextDocumentFormat() = default;

    TextDocumentFormat(double page_width, double margin_left, double margin_right,
                       std::vector<double> tab_stops = {});

    [[nodiscard]] auto pageWidth() const noexcept -> double {
        return page_width_;
    }

    [[nodiscard]] auto marginLeft() const noexcept -> double {
        return margin_left_;
    }

    [[nodiscard]] auto marginRight() const noexcept -> double {
        return margin_right_;
    }

    [[nodiscard]] auto contentWidth() const noexcept -> double {
        return page_width_ - margin_left_ - margin_right_;
    }

    [[nodiscard]] auto tabStops() const noexcept -> const std::vector<double>& {
        return tab_stops_;
    }

    void setPageWidth(double page_width);
    void setMargins(double margin_left, double margin_right);
    void setTabStops(std::vector<double> tab_stops);
    void addTabStop(double position);
    void clearTabStops() noexcept;

    void swap(TextDocumentFormat& other) noexcept;

    [[nodiscard]] auto operator==(const TextDocumentFormat&) const -> bool = default;

  private:
    double page_width_ = 600.0;
    double margin_left_ = 0.0;
    double margin_right_ = 0.0;
    std::vector<double> tab_stops_;

    static void validate(double page_width, double margin_left, double margin_right,
                         const std::vector<double>& tab_stops);
};

} // namespace Grain::Text
