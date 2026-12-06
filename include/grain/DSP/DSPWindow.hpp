#pragma once

#include <grain/Core/Result.hpp>

#include <cstdint>

namespace Grain {

class DSPWindow {

public:
    enum class WindowType : int8_t {
        Kaiser = 0, First = 0,
        Sinc = 1,       // Lanczos
        Sine = 2,       // Hanning if Beta = 2
        Hanning = 3,
        Hamming = 4,
        Blackman = 5,
        FlatTop = 6,
        BlackmanHarris = 7,
        BlackmanNuttall = 8,
        Nuttall = 9,
        KaiserBessel = 10,
        Trapezoid = 11,
        Gauss = 12,
        Last = 13
    };

    static auto hanningWindow(float t) -> float;
    static auto hanningLeft(float t) -> float;
    static auto hanningWindowSymmetric(int32_t window_size, float* out_data) -> bool;
    static auto hanningWindowPeriodic(int32_t window_size, float* out_data) -> bool;

    static auto window(
        int32_t window_size,
        WindowType window_type,
        float alpha,
        float beta,
        bool unity_gain,
        float* out_data
    ) -> Result;
};


} // End of namespace Grain
