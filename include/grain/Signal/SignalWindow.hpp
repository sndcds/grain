
#pragma once

#include <grain/Core/Result.hpp>
#include <grain/DSP/DSPWindow.hpp>
#include <grain/Signal/Signal.hpp>

#include <cstdint>

namespace Grain {

struct SignalWindowConfiguration {
    DSPWindow::WindowType window_type = DSPWindow::WindowType::Hanning;
    float alpha = 0.0f;
    float beta = 2.0f;
    bool unity_gain = false;
};

class SignalWindow {
public:
    /**
     * Applies a window function to a selected Signal channel range.
     *
     * The selected samples are converted to float and multiplied by
     * the generated window coefficients.
     *
     * The result is stored in a new mono Float32 Signal with the
     * sample rate of the input.
     *
     * The input Signal remains unchanged. The output is replaced
     * only if processing succeeds.
     *
     * The sample count must be at least 2 and fit in int32_t,
     * as required by DSPWindow.
     */
    [[nodiscard]]
    static auto apply(
        const Signal& input,
        int32_t channelIndex,
        int64_t startSampleIndex,
        int64_t sampleCount,
        Signal& output,
        const SignalWindowConfiguration& configuration = {}
    ) noexcept -> Result;
};

} // namespace Grain
