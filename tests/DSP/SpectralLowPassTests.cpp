
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/DSP/SpectralLowPass.hpp>
#include <grain/DSP/SpectralProcessor.hpp>
#include <grain/Signal/Signal.hpp>

#include <complex>
#include <cstddef>
#include <limits>
#include <memory>
#include <algorithm>

namespace Grain::DSPTests {

TEST_CASE("SpectralLowPass preserves bins below cutoff", "[DSP][SpectralLowPass]")
{
    constexpr std::size_t fft_size = 64;
    constexpr float sample_rate = 48000.0f;

    std::unique_ptr<Grain::Partials> partials;
    REQUIRE(Grain::Partials::create(fft_size, partials) == Grain::Result::Success);

    auto spectrum = partials->mutSpectrum();

    for (std::size_t bin = 0; bin < spectrum.size(); ++bin) {
        spectrum[bin] = {
            static_cast<float>(bin + 1),
            static_cast<float>(bin + 1)
        };
    }

    DSP::SpectralLowPass low_pass(1500.0f);

    const DSP::SpectralContext context {
        .sample_rate = sample_rate,
        .fft_size = fft_size,
        .hop_size = 16
    };

    REQUIRE(low_pass.process(*partials, context) == Grain::Result::Success);

    const auto result_spectrum = partials->spectrum();

    for (std::size_t bin = 0; bin < result_spectrum.size(); ++bin) {
        const float frequency =
            static_cast<float>(bin) * sample_rate / static_cast<float>(fft_size);

        if (frequency <= 1500.0f) {
            REQUIRE(result_spectrum[bin].real() == Catch::Approx(static_cast<float>(bin + 1)));
            REQUIRE(result_spectrum[bin].imag() == Catch::Approx(static_cast<float>(bin + 1)));
        }
        else {
            REQUIRE(result_spectrum[bin].real() == Catch::Approx(0.0f));
            REQUIRE(result_spectrum[bin].imag() == Catch::Approx(0.0f));
        }
    }
}


TEST_CASE("SpectralLowPass accepts valid cutoff frequencies", "[DSP][SpectralLowPass]")
{
    DSP::SpectralLowPass low_pass;

    REQUIRE(low_pass.setCutoffFrequency(1000.0f) == Grain::Result::Success);
    REQUIRE(low_pass.cutoffFrequency() == Catch::Approx(1000.0f));

    REQUIRE(low_pass.setCutoffFrequency(0.0f) == Grain::Result::Success);
    REQUIRE(low_pass.cutoffFrequency() == Catch::Approx(0.0f));
}


TEST_CASE("SpectralLowPass rejects invalid cutoff frequencies", "[DSP][SpectralLowPass]")
{
    DSP::SpectralLowPass low_pass;

    REQUIRE(low_pass.setCutoffFrequency(-1.0f) == Grain::Result::InvalidArgument);

    REQUIRE(
        low_pass.setCutoffFrequency(std::numeric_limits<float>::quiet_NaN())
        == Grain::Result::InvalidArgument
    );

    REQUIRE(
        low_pass.setCutoffFrequency(std::numeric_limits<float>::infinity())
        == Grain::Result::InvalidArgument
    );
}


TEST_CASE("SpectralLowPass rejects mismatched processing context", "[DSP][SpectralLowPass]")
{
    constexpr std::size_t fft_size = 64;

    std::unique_ptr<Grain::Partials> partials;
    REQUIRE(Grain::Partials::create(fft_size, partials) == Grain::Result::Success);

    DSP::SpectralLowPass low_pass(1000.0f);

    DSP::SpectralContext context {
        .sample_rate = 48000.0f,
        .fft_size = 128,
        .hop_size = 32
    };

    REQUIRE(low_pass.process(*partials, context) == Grain::Result::InvalidArgument);

    context.fft_size = fft_size;
    context.sample_rate = 0.0f;

    REQUIRE(low_pass.process(*partials, context) == Grain::Result::InvalidArgument);
}


TEST_CASE("SpectralProcessor applies SpectralLowPass", "[DSP][SpectralProcessor]")
{
    constexpr int32_t sample_count = 48000;
    constexpr float sample_rate = 48000.0f;

    Grain::Signal input;
    Grain::Signal output;

    REQUIRE(input.configure(
        1,
        sample_rate,
        sample_count,
        Grain::SignalSampleType::Float32
    ) == 0);

    std::vector<float> samples(static_cast<std::size_t>(sample_count));

    for (int32_t i = 0; i < sample_count; ++i) {
        const float time = static_cast<float>(i) / sample_rate;

        samples[static_cast<std::size_t>(i)] =
            0.4f * std::sin(2.0f * 3.14159265358979323846f * 440.0f * time) +
            0.4f * std::sin(2.0f * 3.14159265358979323846f * 8000.0f * time);
    }

    REQUIRE(input.writeChannel(0, 0, samples) == Grain::Result::Success);

    Grain::DSP::SpectralProcessorConfiguration configuration;
    configuration.fft_size = 2048;
    configuration.hop_size = 512;

    std::unique_ptr<Grain::DSP::SpectralProcessor> processor;

    REQUIRE(
        Grain::DSP::SpectralProcessor::create(configuration, processor)
        == Grain::Result::Success
    );

    Grain::DSP::SpectralLowPass low_pass(1000.0f);

    REQUIRE(
        processor->process(input, output, low_pass)
        == Grain::Result::Success
    );

    std::vector<float> result(static_cast<std::size_t>(sample_count));

    REQUIRE(output.readChannel(0, 0, result) == Grain::Result::Success);

    double input_energy = 0.0;
    double output_energy = 0.0;

    for (std::size_t i = 0; i < result.size(); ++i) {
        input_energy += static_cast<double>(samples[i]) * samples[i];
        output_energy += static_cast<double>(result[i]) * result[i];
    }

    REQUIRE(output_energy < input_energy * 0.6);
    REQUIRE(output_energy > input_energy * 0.01);
}


TEST_CASE("SpectralLowPass applies a cosine transition", "[DSP][SpectralLowPass]")
{
    constexpr std::size_t fft_size = 64;
    constexpr float sample_rate = 48000.0f;

    std::unique_ptr<Grain::Partials> partials;
    REQUIRE(Grain::Partials::create(fft_size, partials) == Grain::Result::Success);

    auto spectrum = partials->mutSpectrum();

    std::fill(spectrum.begin(), spectrum.end(), std::complex<float>{1.0f, 0.0f});

    DSP::SpectralLowPass low_pass(6000.0f, 3000.0f);

    const DSP::SpectralContext context {
        .sample_rate = sample_rate,
        .fft_size = fft_size,
        .hop_size = 16
    };

    REQUIRE(low_pass.process(*partials, context) == Grain::Result::Success);

    const auto result_spectrum = partials->spectrum();

    REQUIRE(result_spectrum[6].real() == Catch::Approx(1.0f));
    REQUIRE(result_spectrum[7].real() == Catch::Approx(0.853553f).margin(1.0e-5f));
    REQUIRE(result_spectrum[8].real() == Catch::Approx(0.5f).margin(1.0e-5f));
    REQUIRE(result_spectrum[9].real() == Catch::Approx(0.146447f).margin(1.0e-5f));
    REQUIRE(result_spectrum[10].real() == Catch::Approx(0.0f).margin(1.0e-5f));
}


TEST_CASE("SpectralLowPass configures transition width", "[DSP][SpectralLowPass]")
{
    DSP::SpectralLowPass low_pass;

    REQUIRE(low_pass.setTransitionWidth(2000.0f) == Grain::Result::Success);
    REQUIRE(low_pass.transitionWidth() == Catch::Approx(2000.0f));

    REQUIRE(low_pass.setTransitionWidth(0.0f) == Grain::Result::Success);
    REQUIRE(low_pass.transitionWidth() == Catch::Approx(0.0f));

    REQUIRE(low_pass.setTransitionWidth(-1.0f) == Grain::Result::InvalidArgument);
    REQUIRE(
        low_pass.setTransitionWidth(std::numeric_limits<float>::quiet_NaN())
        == Grain::Result::InvalidArgument
    );
}


} // namespace Grain::DSPTests
