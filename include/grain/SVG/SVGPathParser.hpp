#pragma once

#include <grain/Graphics/GraphicCompoundPath.hpp>

#include <string_view>

namespace Grain {

// Parses SVG path data (the "d" attribute) into a compound path.
// Supports M/L/H/V/C/S/Q/T/A/Z in absolute and relative form,
// including implicit command repetition.
class SVGPathParser {
public:
    // Returns false when the data is malformed; out may be partially filled.
    [[nodiscard]] static auto parse(std::string_view data, GraphicCompoundPath& out) -> bool;
};

} // namespace Grain
