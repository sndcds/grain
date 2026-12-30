#pragma once

#include <grain/SVG/SVG.hpp>
#include <grain/Events/Emitter.hpp>
#include <grain/UI/View.hpp>

#include <filesystem>
#include <string>
#include <string_view>

namespace Grain {

// A view that renders an SVG document, scaled to fit the view bounds.
class SVGView : public View {
  public:
    SVGView();

    // Loads an SVG from XML text. Returns false when parsing fails.
    auto loadXML(std::string_view xml) -> bool;

    // Loads an SVG from a file. Returns false when the file cannot be
    // read or parsed.
    auto loadFile(const std::filesystem::path& file_path) -> bool;

    [[nodiscard]] auto isLoaded() const -> bool { return loaded_; }

    // Content size in SVG user units, used for the viewport scroll area.
    [[nodiscard]] auto contentSize() const -> Sized;

    void drawContent(GraphicContext& gc, const Rectd& dirty_rect) override;

    auto onKeyEvent(const Event& event) -> bool override;

    // Keyboard zoom requests (PageUp/PageDown/Home), connected by the window.
    Events::Emitter<> zoom_in_requested;
    Events::Emitter<> zoom_out_requested;
    Events::Emitter<> zoom_reset_requested;

  private:
    SVG svg_;
    std::string error_message_;
    bool loaded_ = false;
};

} // namespace Grain
