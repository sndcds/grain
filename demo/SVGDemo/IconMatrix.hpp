#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace Grain::SVGDemo {

// Builds a single SVG document that arranges every *.svg icon in a
// directory into a square matrix (grid). Each icon is wrapped in a <g>
// that carries the icon root's paint attributes and a transform placing
// it into its cell. Returns std::nullopt when the directory is missing
// or contains no icons.
auto buildIconMatrixSVG(const std::filesystem::path& dir) -> std::optional<std::string>;

} // namespace Grain::SVGDemo
