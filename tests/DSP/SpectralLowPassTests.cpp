
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/DSP/SpectralLowPass.hpp>

#include <complex>
#include <cstddef>
#include <limits>
#include <memory>

namespace Grain::DSPTests {

TEST_CASE("SpectralLowPass preserves bins below cutoff", "[DSP][SpectralLowPass]")
{
    constexpr std::size_t fftSize = 64;
    constexpr float sampleRate = 48000.0f;

    std::unique_ptr<Grain::Partials> partials;
    REQUIRE(Grain::Partials::create(fftSize, partials) == Grain::Result::Success);

    auto spectrum = partials->mutSpectrum();

    for (std::size_t bin = 0; bin < spectrum.size(); ++bin) {
        spectrum[bin] = {
            static_cast<float>(bin + 1),
            static_cast<float>(bin + 1)
        };
    }

    DSP::SpectralLowPass lowPass(1500.0f);

    const DSP::SpectralContext context {
        .sampleRate = sampleRate,
        .fftSize = fftSize,
        .hopSize = 16
    };

    REQUIRE(lowPass.process(*partials, context) == Grain::Result::Success);

    const auto resultSpectrum = partials->spectrum();

    for (std::size_t bin = 0; bin < resultSpectrum.size(); ++bin) {
        const float frequency =
            static_cast<float>(bin) * sampleRate / static_cast<float>(fftSize);

        if (frequency <= 1500.0f) {
            REQUIRE(resultSpectrum[bin].real() == Catch::Approx(static_cast<float>(bin + 1)));
            REQUIRE(resultSpectrum[bin].imag() == Catch::Approx(static_cast<float>(bin + 1)));
        }
        else {
            REQUIRE(resultSpectrum[bin].real() == Catch::Approx(0.0f));
            REQUIRE(resultSpectrum[bin].imag() == Catch::Approx(0.0f));
        }
    }
}

TEST_CASE("SpectralLowPass accepts valid cutoff frequencies", "[DSP][SpectralLowPass]")
{
    DSP::SpectralLowPass lowPass;

    REQUIRE(lowPass.setCutoffFrequency(1000.0f) == Grain::Result::Success);
    REQUIRE(lowPass.cutoffFrequency() == Catch::Approx(1000.0f));

    REQUIRE(lowPass.setCutoffFrequency(0.0f) == Grain::Result::Success);
    REQUIRE(lowPass.cutoffFrequency() == Catch::Approx(0.0f));
}

TEST_CASE("SpectralLowPass rejects invalid cutoff frequencies", "[DSP][SpectralLowPass]")
{
    DSP::SpectralLowPass lowPass;

    REQUIRE(lowPass.setCutoffFrequency(-1.0f) == Grain::Result::InvalidArgument);

    REQUIRE(
        lowPass.setCutoffFrequency(std::numeric_limits<float>::quiet_NaN())
        == Grain::Result::InvalidArgument
    );

    REQUIRE(
        lowPass.setCutoffFrequency(std::numeric_limits<float>::infinity())
        == Grain::Result::InvalidArgument
    );
}

TEST_CASE("SpectralLowPass rejects mismatched processing context", "[DSP][SpectralLowPass]")
{
    constexpr std::size_t fftSize = 64;

    std::unique_ptr<Grain::Partials> partials;
    REQUIRE(Grain::Partials::create(fftSize, partials) == Grain::Result::Success);

    DSP::SpectralLowPass lowPass(1000.0f);

    DSP::SpectralContext context {
        .sampleRate = 48000.0f,
        .fftSize = 128,
        .hopSize = 32
    };

    REQUIRE(lowPass.process(*partials, context) == Grain::Result::InvalidArgument);

    context.fftSize = fftSize;
    context.sampleRate = 0.0f;

    REQUIRE(lowPass.process(*partials, context) == Grain::Result::InvalidArgument);
}

} // namespace Grain::DSPTests
