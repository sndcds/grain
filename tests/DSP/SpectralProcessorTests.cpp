
#include <catch2/catch_test_macros.hpp>

#include <grain/DSP/SpectralProcessor.hpp>

#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <vector>
#include <algorithm>
#include <complex>

namespace Grain::DSP::Tests {

class IdentitySpectralEffect final : public Grain::DSP::SpectralEffect {
public:
    [[nodiscard]]
    auto process(
        Grain::Partials&,
        const Grain::DSP::SpectralContext&
    ) noexcept -> Grain::Result override
    {
        return Grain::Result::Success;
    }
};


class ZeroSpectralEffect final : public Grain::DSP::SpectralEffect {
public:
    [[nodiscard]]
    auto process(
        Grain::Partials& partials,
        const Grain::DSP::SpectralContext&
    ) noexcept -> Grain::Result override
    {
        std::fill(
            partials.mutSpectrum().begin(),
            partials.mutSpectrum().end(),
            std::complex<float>{0.0f, 0.0f}
        );

        return Grain::Result::Success;
    }
};


TEST_CASE("SpectralProcessor creation", "[DSP][SpectralProcessor]")
{
    SECTION("creates with a valid configuration")
    {
        SpectralProcessorConfiguration configuration;
        configuration.fftSize = 64;
        configuration.hopSize = 16;
        configuration.fftBackend = FFTBackendType::Portable;

        std::unique_ptr<SpectralProcessor> processor;

        REQUIRE(
            SpectralProcessor::create(configuration, processor)
            == Result::Success
        );

        REQUIRE(processor != nullptr);
        REQUIRE(processor->fftSize() == 64);
        REQUIRE(processor->hopSize() == 16);
    }

    SECTION("creates with the default configuration")
    {
        SpectralProcessorConfiguration configuration;
        configuration.fftBackend = FFTBackendType::Portable;

        std::unique_ptr<SpectralProcessor> processor;

        REQUIRE(
            SpectralProcessor::create(configuration, processor)
            == Result::Success
        );

        REQUIRE(processor != nullptr);
        REQUIRE(processor->fftSize() == configuration.fftSize);
        REQUIRE(processor->hopSize() == configuration.hopSize);
    }

    SECTION("accepts a hop size equal to the FFT size")
    {
        SpectralProcessorConfiguration configuration;
        configuration.fftSize = 64;
        configuration.hopSize = 64;
        configuration.fftBackend = FFTBackendType::Portable;

        std::unique_ptr<SpectralProcessor> processor;

        REQUIRE(
            SpectralProcessor::create(configuration, processor)
            == Result::Success
        );

        REQUIRE(processor != nullptr);
    }
}


TEST_CASE("SpectralProcessor validates its configuration", "[DSP][SpectralProcessor]")
{
    SpectralProcessorConfiguration configuration;
    configuration.fftSize = 64;
    configuration.hopSize = 16;
    configuration.fftBackend = FFTBackendType::Portable;

    std::unique_ptr<SpectralProcessor> processor;

    SECTION("rejects an FFT size of zero")
    {
        configuration.fftSize = 0;

        REQUIRE(
            SpectralProcessor::create(configuration, processor)
            == Result::InvalidArgument
        );

        REQUIRE(processor == nullptr);
    }

    SECTION("rejects an FFT size smaller than two")
    {
        configuration.fftSize = 1;

        REQUIRE(
            SpectralProcessor::create(configuration, processor)
            == Result::InvalidArgument
        );

        REQUIRE(processor == nullptr);
    }

    SECTION("rejects a zero hop size")
    {
        configuration.hopSize = 0;

        REQUIRE(
            SpectralProcessor::create(configuration, processor)
            == Result::InvalidArgument
        );

        REQUIRE(processor == nullptr);
    }

    SECTION("rejects a hop size larger than the FFT size")
    {
        configuration.hopSize = 65;

        REQUIRE(
            SpectralProcessor::create(configuration, processor)
            == Result::InvalidArgument
        );

        REQUIRE(processor == nullptr);
    }

    SECTION("rejects a non-finite alpha")
    {
        configuration.alpha = std::numeric_limits<float>::quiet_NaN();

        REQUIRE(
            SpectralProcessor::create(configuration, processor)
            == Result::InvalidArgument
        );

        REQUIRE(processor == nullptr);
    }

    SECTION("rejects a non-finite beta")
    {
        configuration.beta = std::numeric_limits<float>::infinity();

        REQUIRE(
            SpectralProcessor::create(configuration, processor)
            == Result::InvalidArgument
        );

        REQUIRE(processor == nullptr);
    }

    SECTION("rejects an invalid window type")
    {
        configuration.windowType = DSPWindow::WindowType::Last;

        REQUIRE(
            SpectralProcessor::create(configuration, processor)
            == Result::InvalidArgument
        );

        REQUIRE(processor == nullptr);
    }
}


TEST_CASE("SpectralProcessor handles unsupported FFT backends", "[DSP][SpectralProcessor]")
{
    SpectralProcessorConfiguration configuration;
    configuration.fftSize = 64;
    configuration.hopSize = 16;
    configuration.fftBackend = FFTBackendType::FFTW;

    std::unique_ptr<SpectralProcessor> processor;

    REQUIRE(
        SpectralProcessor::create(configuration, processor)
        == Result::Unsupported
    );

    REQUIRE(processor == nullptr);
}


TEST_CASE("SpectralProcessor move operations", "[DSP][SpectralProcessor]")
{
    SpectralProcessorConfiguration configuration;
    configuration.fftSize = 64;
    configuration.hopSize = 16;
    configuration.fftBackend = FFTBackendType::Portable;

    std::unique_ptr<SpectralProcessor> source;

    REQUIRE(
        SpectralProcessor::create(configuration, source)
        == Result::Success
    );

    SECTION("move construction")
    {
        SpectralProcessor moved(std::move(*source));

        REQUIRE(moved.fftSize() == 64);
        REQUIRE(moved.hopSize() == 16);

        REQUIRE(source->fftSize() == 0);
        REQUIRE(source->hopSize() == 0);
    }

    SECTION("move assignment")
    {
        std::unique_ptr<SpectralProcessor> destination;

        REQUIRE(
            SpectralProcessor::create(configuration, destination)
            == Result::Success
        );

        *destination = std::move(*source);

        REQUIRE(destination->fftSize() == 64);
        REQUIRE(destination->hopSize() == 16);

        REQUIRE(source->fftSize() == 0);
        REQUIRE(source->hopSize() == 0);
    }
}


TEST_CASE("SpectralProcessor preserves signal with identity effect", "[DSP][SpectralProcessor]")
{
    constexpr int32_t sampleCount = 257;
    constexpr float sampleRate = 48000.0f;

    Grain::Signal input;
    Grain::Signal output;

    REQUIRE(input.configure(
        1,
        sampleRate,
        sampleCount,
        Grain::SignalSampleType::Float32
    ) == 0);

    std::vector<float> inputSamples(sampleCount);

    for (int32_t i = 0; i < sampleCount; ++i) {
        inputSamples[static_cast<std::size_t>(i)] =
            0.5f * std::sin(2.0f * 3.14159265358979323846f *
                            440.0f * static_cast<float>(i) / sampleRate);
    }

    REQUIRE(input.writeChannel(0, 0, inputSamples) == Grain::Result::Success);

    Grain::DSP::SpectralProcessorConfiguration configuration;
    configuration.fftSize = 64;
    configuration.hopSize = 16;

    std::unique_ptr<Grain::DSP::SpectralProcessor> processor;

    REQUIRE(
        Grain::DSP::SpectralProcessor::create(configuration, processor)
        == Grain::Result::Success
    );

    IdentitySpectralEffect effect;

    REQUIRE(
        processor->process(input, output, effect)
        == Grain::Result::Success
    );

    std::vector<float> outputSamples(sampleCount);

    REQUIRE(output.readChannel(0, 0, outputSamples) == Grain::Result::Success);

    for (int32_t i = 0; i < sampleCount; ++i) {
        INFO("Sample index: " << i);

        REQUIRE(
            std::abs(
                outputSamples[static_cast<std::size_t>(i)] -
                inputSamples[static_cast<std::size_t>(i)]
            ) < 1.0e-4f
        );
    }
}


TEST_CASE("SpectralProcessor supports effects that modify the spectrum", "[DSP][SpectralProcessor]")
{
    constexpr int32_t sampleCount = 257;
    constexpr float sampleRate = 48000.0f;

    Grain::Signal input;
    Grain::Signal output;

    REQUIRE(input.configure(
        1,
        sampleRate,
        sampleCount,
        Grain::SignalSampleType::Float32
    ) == 0);

    std::vector<float> inputSamples(sampleCount, 0.5f);

    REQUIRE(input.writeChannel(0, 0, inputSamples) == Grain::Result::Success);

    Grain::DSP::SpectralProcessorConfiguration configuration;
    configuration.fftSize = 64;
    configuration.hopSize = 16;

    std::unique_ptr<Grain::DSP::SpectralProcessor> processor;

    REQUIRE(
        Grain::DSP::SpectralProcessor::create(configuration, processor)
        == Grain::Result::Success
    );

    ZeroSpectralEffect effect;

    REQUIRE(
        processor->process(input, output, effect)
        == Grain::Result::Success
    );

    std::vector<float> outputSamples(sampleCount);

    REQUIRE(output.readChannel(0, 0, outputSamples) == Grain::Result::Success);

    for (int32_t i = 0; i < sampleCount; ++i) {
        INFO("Sample index: " << i);
        REQUIRE(std::abs(outputSamples[static_cast<std::size_t>(i)]) < 1.0e-6f);
    }
}


} // namespace Grain::DSP::Tests
