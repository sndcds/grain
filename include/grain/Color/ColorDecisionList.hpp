#pragma once

#include <grain/Color/Color.hpp>
#include <grain/Color/HSVColor.hpp>

#include <algorithm>
#include <cmath>

namespace Grain {

/**
 * @brief CDL (Color Decision List) color grade parameters.
 *
 * A CDL encodes the standard ASC-CDL lift/gamma/gain adjustments used in
 * color grading. Values are stored as scalar multipliers plus HSV-based
 * color tints. apply() transforms a Color through the CDL pipeline:
 *
 *   out = clamp((in + lift - blackPoint) * gain) ^ (1 / gamma)
 *
 * Defaults are identity (no-op): blackPoint = 0.063, lift = 0, gamma = 2.0
 * (with 0.5 HSV value), gain = 2.0 (with 0.5 HSV value).
 */
class ColorDecisionList {
public:
    float blackPoint = 0.063f;
    float lift = 0.0f;
    float gamma = 2.0f;
    float gain = 2.0f;
    HSVColor liftHSV{0.0f, 0.0f, 0.0f};
    HSVColor gammaHSV{0.0f, 0.0f, 0.5f};
    HSVColor gainHSV{0.0f, 0.0f, 0.5f};

    ColorDecisionList() = default;

    // Resets to identity (no-op) values.
    void init() noexcept {
        blackPoint = 0.063f;
        lift = 0.0f;
        gamma = 2.0f;
        gain = 2.0f;
        liftHSV = {0.0f, 0.0f, 0.0f};
        gammaHSV = {0.0f, 0.0f, 0.5f};
        gainHSV = {0.0f, 0.0f, 0.5f};
    }

    // Per-channel RGB parameters derived from the HSV tints.
    struct RGBParams {
        Color lift;
        Color gamma;
        Color gain;
    };

    [[nodiscard]] auto buildRGBParams() const noexcept -> RGBParams {
        RGBParams p;
        // Lift: HSV tint converted to RGB, plus scalar lift added to each channel.
        p.lift = liftHSV.toColor();
        p.lift.red += lift;
        p.lift.green += lift;
        p.lift.blue += lift;

        // Gamma: invert hue by +0.5, value = 1 - v, then scale by gamma scalar.
        HSVColor gammaInv{gammaHSV.hue + 0.5f, gammaHSV.saturation,
                          std::clamp(1.0f - gammaHSV.value, 0.0001f, 1.0f)};
        p.gamma = gammaInv.toColor();
        p.gamma.red = std::clamp(p.gamma.red * gamma, 0.0001f, 1000.0f);
        p.gamma.green = std::clamp(p.gamma.green * gamma, 0.0001f, 1000.0f);
        p.gamma.blue = std::clamp(p.gamma.blue * gamma, 0.0001f, 1000.0f);

        // Gain: HSV tint scaled by gain scalar.
        p.gain = gainHSV.toColor();
        p.gain.red *= gain;
        p.gain.green *= gain;
        p.gain.blue *= gain;
        return p;
    }

    // Applies the CDL to a color: out = clamp((in - lift + blackPoint) * gain)^(1/gamma)
    // using the per-channel params from buildRGBParams().
    [[nodiscard]] auto apply(const Color& in) const noexcept -> Color {
        const auto p = buildRGBParams();
        auto channel = [&](float c, float liftC, float gammaC, float gainC) -> float {
            float v = (c + liftC - blackPoint) * gainC;
            v = std::clamp(v, 0.0f, 1000.0f);
            return std::pow(v, 1.0f / gammaC);
        };
        return {
            std::clamp(channel(in.red,   p.lift.red,   p.gamma.red,   p.gain.red),   0.0f, 1.0f),
            std::clamp(channel(in.green, p.lift.green, p.gamma.green, p.gain.green), 0.0f, 1.0f),
            std::clamp(channel(in.blue,  p.lift.blue,  p.gamma.blue,  p.gain.blue),  0.0f, 1.0f),
            in.alpha
        };
    }
};

} // namespace Grain
