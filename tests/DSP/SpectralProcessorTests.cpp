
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


class ContextRecordingEffect final : public Grain::DSP::SpectralEffect {
public:
    Grain::DSP::SpectralContext first_context;
    Grain::DSP::SpectralContext last_context;
    std::size_t frame_count = 0;

    [[nodiscard]]
    auto process(
        Grain::Partials&,
        const Grain::DSP::SpectralContext& context
    ) noexcept -> Grain::Result override
    {
        if (frame_count == 0) {
            first_context = context;
        }

        last_context = context;
        ++frame_count;

        return Grain::Result::Success;
    }
};


TEST_CASE("SpectralProcessor creation", "[DSP][SpectralProcessor]")
{
    SECTION("creates with a valid configuration")
    {
        SpectralProcessorConfiguration configuration;
        configuration.fft_size = 64;
        configuration.hop_size = 16;
        configuration.fft_backend = FFTBackendType::Portable;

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
        configuration.fft_backend = FFTBackendType::Portable;

        std::unique_ptr<SpectralProcessor> processor;

        REQUIRE(
            SpectralProcessor::create(configuration, processor)
            == Result::Success
        );

        REQUIRE(processor != nullptr);
        REQUIRE(processor->fftSize() == configuration.fft_size);
        REQUIRE(processor->hopSize() == configuration.hop_size);
    }

    SECTION("accepts a hop size equal to the FFT size")
    {
        SpectralProcessorConfiguration configuration;
        configuration.fft_size = 64;
        configuration.hop_size = 64;
        configuration.fft_backend = FFTBackendType::Portable;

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
    configuration.fft_size = 64;
    configuration.hop_size = 16;
    configuration.fft_backend = FFTBackendType::Portable;

    std::unique_ptr<SpectralProcessor> processor;

    SECTION("rejects an FFT size of zero")
    {
        configuration.fft_size = 0;

        REQUIRE(
            SpectralProcessor::create(configuration, processor)
            == Result::InvalidArgument
        );

        REQUIRE(processor == nullptr);
    }

    SECTION("rejects an FFT size smaller than two")
    {
        configuration.fft_size = 1;

        REQUIRE(
            SpectralProcessor::create(configuration, processor)
            == Result::InvalidArgument
        );

        REQUIRE(processor == nullptr);
    }

    SECTION("rejects a zero hop size")
    {
        configuration.hop_size = 0;

        REQUIRE(
            SpectralProcessor::create(configuration, processor)
            == Result::InvalidArgument
        );

        REQUIRE(processor == nullptr);
    }

    SECTION("rejects a hop size larger than the FFT size")
    {
        configuration.hop_size = 65;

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
        configuration.window_type = DSPWindow::WindowType::Last;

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
    configuration.fft_size = 64;
    configuration.hop_size = 16;
    configuration.fft_backend = FFTBackendType::FFTW;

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
    configuration.fft_size = 64;
    configuration.hop_size = 16;
    configuration.fft_backend = FFTBackendType::Portable;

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
    constexpr int32_t sample_count = 257;
    constexpr float sample_rate = 48000.0f;

    Grain::Signal input;
    Grain::Signal output;

    REQUIRE(input.configure(
        1,
        sample_rate,
        sample_count,
        Grain::SignalSampleType::Float32
    ) == 0);

    std::vector<float> input_samples(sample_count);

    for (int32_t i = 0; i < sample_count; ++i) {
        input_samples[static_cast<std::size_t>(i)] =
            0.5f * std::sin(2.0f * 3.14159265358979323846f *
                            440.0f * static_cast<float>(i) / sample_rate);
    }

    REQUIRE(input.writeChannel(0, 0, input_samples) == Grain::Result::Success);

    Grain::DSP::SpectralProcessorConfiguration configuration;
    configuration.fft_size = 64;
    configuration.hop_size = 16;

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

    std::vector<float> output_samples(sample_count);

    REQUIRE(output.readChannel(0, 0, output_samples) == Grain::Result::Success);

    for (int32_t i = 0; i < sample_count; ++i) {
        INFO("Sample index: " << i);

        REQUIRE(
            std::abs(
                output_samples[static_cast<std::size_t>(i)] -
                input_samples[static_cast<std::size_t>(i)]
            ) < 1.0e-4f
        );
    }
}


TEST_CASE("SpectralProcessor supports effects that modify the spectrum", "[DSP][SpectralProcessor]")
{
    constexpr int32_t sample_count = 257;
    constexpr float sample_rate = 48000.0f;

    Grain::Signal input;
    Grain::Signal output;

    REQUIRE(input.configure(
        1,
        sample_rate,
        sample_count,
        Grain::SignalSampleType::Float32
    ) == 0);

    std::vector<float> input_samples(sample_count, 0.5f);

    REQUIRE(input.writeChannel(0, 0, input_samples) == Grain::Result::Success);

    Grain::DSP::SpectralProcessorConfiguration configuration;
    configuration.fft_size = 64;
    configuration.hop_size = 16;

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

    std::vector<float> output_samples(sample_count);

    REQUIRE(output.readChannel(0, 0, output_samples) == Grain::Result::Success);

    for (int32_t i = 0; i < sample_count; ++i) {
        INFO("Sample index: " << i);
        REQUIRE(std::abs(output_samples[static_cast<std::size_t>(i)]) < 1.0e-6f);
    }
}


TEST_CASE("SpectralProcessor provides correct frame context", "[DSP][SpectralProcessor]")
{
    constexpr int32_t sample_count = 257;
    constexpr float sample_rate = 48000.0f;

    Grain::Signal input;
    Grain::Signal output;

    REQUIRE(input.configure(
        1,
        sample_rate,
        sample_count,
        Grain::SignalSampleType::Float32
    ) == 0);

    std::vector<float> input_samples(sample_count, 0.0f);

    REQUIRE(input.writeChannel(0, 0, input_samples) == Grain::Result::Success);

    Grain::DSP::SpectralProcessorConfiguration configuration;
    configuration.fft_size = 64;
    configuration.hop_size = 16;

    std::unique_ptr<Grain::DSP::SpectralProcessor> processor;

    REQUIRE(
        Grain::DSP::SpectralProcessor::create(configuration, processor)
        == Grain::Result::Success
    );

    ContextRecordingEffect effect;

    REQUIRE(
        processor->process(input, output, effect)
        == Grain::Result::Success
    );

    REQUIRE(effect.frame_count == 20);

    CHECK(effect.first_context.sample_rate == sample_rate);
    CHECK(effect.first_context.fft_size == 64);
    CHECK(effect.first_context.hop_size == 16);
    CHECK(effect.first_context.frame_index == 0);
    CHECK(effect.first_context.frame_start_sample == -48);
    CHECK(effect.first_context.channel_index == 0);

    CHECK(effect.last_context.frame_index == 19);
    CHECK(effect.last_context.frame_start_sample == 256);
    CHECK(effect.last_context.channel_index == 0);
}


} // namespace Grain::DSP::Tests
