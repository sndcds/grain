
#include <catch2/catch_test_macros.hpp>

#include <grain/DSP/SpectralProcessor.hpp>

#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>

namespace Grain::DSP::Tests {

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

} // namespace Grain::DSP::Tests
