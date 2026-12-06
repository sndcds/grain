#include <grain/DSP/DSPWindow.hpp>
#include <grain/Math/Math.hpp>

namespace Grain {

auto DSPWindow::hanningWindow(float t) -> float {
    if (t <= 0.0F) {
        return 0.0F;
    }

    if (t >= 1.0F) {
        return 0.0F;
    }

    return 0.5F * (1.0F - cosf(2.0F * std::numbers::pi_v<float> * t));
}

auto DSPWindow::hanningLeft(float t) -> float {
    if (t <= 0.0F) {
        return 0.0F;
    }

    if (t >= 1.0F) {
        return 1.0F;
    }

    return 0.5F * (1.0F - cosf(std::numbers::pi_v<float> * t));
}

auto DSPWindow::hanningWindowSymmetric(int32_t window_size, float *out_data) -> bool {
    if (window_size <= 1 || (out_data == nullptr)) {
        return false;
    }

    for (int32_t i = 0; i < window_size; i++) {
        out_data[i] = 0.5F * (1.0F - cosf((2.0F * std::numbers::pi_v<float> * i) / (window_size - 1)));
    }

    return true;
}

auto DSPWindow::hanningWindowPeriodic(int32_t window_size, float* out_data) -> bool {
    if (window_size <= 0 || (out_data == nullptr)) {
        return false;
    }

    for (int32_t i = 0; i < window_size; i++) {
        out_data[i] = 0.5F * (1.0F - cosf((2.0F * std::numbers::pi_v<float> * i) / window_size));
    }

    return true;
}

auto DSPWindow::window(
    int32_t window_size,
    WindowType window_type,
    float alpha,
    float beta,
    bool unity_gain,
    float *out_data
) -> Result {
    constexpr float pi = std::numbers::pi;
    constexpr float tau = pi * 2.0F;

    if (window_type < WindowType::First ||
        window_type >= WindowType::Last ||
        window_size < 2
    ) {
        return Result::InvalidArgument;
    }

    if (out_data == nullptr) {
        return Result::NullPtr;
    }

    if (window_type == WindowType::Kaiser ||
        window_type == WindowType::FlatTop
    ) {
        alpha = 0.0F;
    }
    else {
        alpha = std::clamp(alpha, 0.0F, 1.0F);
    }

    beta = std::clamp(beta, 0.0F, 10.0F);


    float *win_coef = out_data;

    auto top_width = static_cast<int32_t>(alpha * static_cast<float>(window_size));
    if (top_width % 2 != 0) {
        top_width++;
    }
    if (top_width > window_size) {
        top_width = window_size;
    }

    int32_t m = window_size - top_width;
    float dm = static_cast<float>(m) + 1;


    // Calculate the window for width / 2 points, then fold the window over (at the bottom)
    // top_width points will be set to 1

    int32_t j = 0;

    switch (window_type) {
        case WindowType::Kaiser: {
            float arg;
            for (j = 0; j < window_size; j++) {
                arg = beta * static_cast<float>(std::sqrt(1.0 - std::pow((static_cast<double>(2 * j + 2) - dm) / dm, 2.0)));
                win_coef[j] = static_cast<float>(Math::bessel(arg) / Math::bessel(beta));
            }
            break;
        }

        case WindowType::Sinc: {    // Lanczos
            for (j = 0; j < window_size; j++) {
                win_coef[j] = static_cast<float>(Math::sinc(static_cast<double>(2 * j + 1 - m) / dm * std::numbers::pi));
            }
            for (j = 0; j < window_size; j++) {
                win_coef[j] = std::pow(win_coef[j], beta);
            }
            break;
        }

        case WindowType::Sine: {
            for (j = 0; j < window_size / 2; j++) {
                win_coef[j] = std::sin(static_cast<float>(j + 1) * pi / dm);
            }
            for (j = 0; j < window_size / 2; j++) {
                win_coef[j] = std::pow(win_coef[j], beta);
            }
            break;
        }

        case WindowType::Hanning: {
            for (j = 0; j < m / 2; j++) {
                win_coef[j] = 0.5F - 0.5F * std::cos(
                    tau * static_cast<float>(j) / static_cast<float>(m - 1)
                );
            }
            break;
        }

        case WindowType::Hamming: {
            for (j = 0; j < m / 2; j++) {
                win_coef[j] = 0.54F - 0.46F * std::cos(static_cast<float>(j + 1) * tau / dm);
            }
            break;
        }

        case WindowType::Blackman: {
            for (j = 0; j < m / 2; j++) {
                win_coef[j] =
                        0.42F
                        - 0.50F * std::cos(static_cast<float>(j + 1) * tau / dm)
                        + 0.08F * std::cos(static_cast<float>(j + 1) * tau * 2.0F / dm);
            }
            break;
        }

        case WindowType::FlatTop: {
            for (j = 0; j <= m / 2; j++) {
                win_coef[j] =
                        1.0F
                        - 1.93293488969227F * std::cos(static_cast<float>(j + 1) * tau / dm)
                        + 1.28349769674027F * std::cos(static_cast<float>(j + 1) * tau * 2.0F / dm)
                        - 0.38130801681619F * std::cos(static_cast<float>(j + 1) * tau * 3.0F / dm)
                        + 0.02929730258511F * std::cos(static_cast<float>(j + 1) * tau * 4.0F / dm);
            }
            break;
        }

        case WindowType::BlackmanHarris: {
            for (j = 0; j < m / 2; j++) {
                win_coef[j] =
                        0.35875F
                        - 0.48829F * std::cos(static_cast<float>(j + 1) * tau / dm)
                        + 0.14128F * std::cos(static_cast<float>(j + 1) * tau * 2.0F / dm)
                        - 0.01168F * std::cos(static_cast<float>(j + 1) * tau * 3.0F / dm);
            }
            break;
        }

        case WindowType::BlackmanNuttall: {
            for (j = 0; j < m / 2; j++) {
                win_coef[j] =
                        0.3535819F
                        - 0.4891775F * std::cos(static_cast<float>(j + 1) * tau / dm)
                        + 0.1365995F * std::cos(static_cast<float>(j + 1) * tau * 2.0F / dm)
                        - 0.0106411F * std::cos(static_cast<float>(j + 1) * tau * 3.0F / dm);
            }
            break;
        }

        case WindowType::Nuttall: {
            for (j = 0; j < m / 2; j++) {
                win_coef[j] =
                        0.355768F
                        - 0.487396F * std::cos(static_cast<float>(j + 1) * tau / dm)
                        + 0.144232F * std::cos(static_cast<float>(j + 1) * tau * 2.0F / dm)
                        - 0.012604F * std::cos(static_cast<float>(j + 1) * tau * 3.0F / dm);
            }
            break;
        }

        case WindowType::KaiserBessel: {
            for (j = 0; j <= m / 2; j++) {
                win_coef[j] =
                        0.402F
                        - 0.498F * std::cos(tau * static_cast<float>(j + 1) / dm)
                        + 0.098F * std::cos(2.0F * tau * static_cast<float>(j + 1) / dm)
                        + 0.001F * std::cos(3.0F * tau * static_cast<float>(j + 1) / dm);
            }
            break;
        }

        case WindowType::Trapezoid: {
            // Rectangle for alpha = 1, triangle for alpha = 0
            int32_t k = m / 2;
            if (m % 2) {
                k++;
            }
            for (j = 0; j < k; j++) {
                win_coef[j] = static_cast<float>(j + 1) / static_cast<float>(k);
            }
            break;
        }

        case WindowType::Gauss: {
            // This definition is from http://en.wikipedia.org/wiki/Window_function (Gauss Generalized normal window)
            // We set their p = 2, and use alpha in the numerator, instead of sigma in the denominator, as most others do.
            // alpha = M_E puts the Gauss window response midway between the Hanning and the Flattop (basically what we want).
            // It also gives the same bw as the Gauss window used in the HP 89410A Vector Signal Analyzer.
            // alpha = 1.8 puts it quite close to the Hanning.

            for (j = 0; j < m / 2; j++) {
                win_coef[j] = (static_cast<float>(j + 1) - static_cast<float>(dm) / 2.0F) / (dm / 2.0F) * static_cast<float>(std::numbers::e);
                win_coef[j] *= win_coef[j];
                win_coef[j] = std::exp(-win_coef[j]);
            }
            break;
        }

        default: ;
    }

    // Fold the coefficients over
    for (j = 0; j < m / 2; j++) {
        win_coef[window_size - j - 1] = win_coef[j];
    }

    // This is the flat top if alpha > 0. Cannot be applied to a Kaiser or Flat Top
    if (window_type != WindowType::Kaiser && window_type != WindowType::FlatTop) {
        for (j = m / 2; j < window_size - m / 2; j++) {
            win_coef[j] = 1;
        }
    }

    // This will set the gain of the window to 1. Only the Flattop window has unity gain by design
    if (unity_gain) {
        float sum = 0.0F;

        for (j = 0; j < window_size; j++) {
            sum += win_coef[j];
        }

        sum /= static_cast<float>(window_size);

        if (sum != 0.0) {
            for (j = 0; j < window_size; j++) {
                win_coef[j] /= sum;
            }
        }
    }

    // The result is return via pointer `out_data`
    return Result::Success;
}

} // End of namespace Grain
