
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grain/Signal/SignalFFT.hpp>

#include <array>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace Grain::SignalTests {

TEST_CASE("SignalFFT transforms a selected channel range", "[Signal][FFT]")
{
    Signal input;

    REQUIRE(input.configure(2, 48000, 8, SignalSampleType::Float32) == SignalData::kErrNone);

    // Channel 1 contains the selected four samples at offset 2.
    const std::array<float, 8> samples = {
        99.0f, 99.0f, 1.0f, 0.0f, -1.0f, 0.0f, 88.0f, 88.0f
    };

    REQUIRE(input.writeChannel(1, 0, samples) == Result::Success);

    FFTConfiguration configuration;
    configuration.size = 4;

    std::unique_ptr<Partials> output;

    REQUIRE(
        SignalFFT::forward(
            input,
            1,
            2,
            configuration,
            output
        ) == Result::Success
    );

    REQUIRE(output != nullptr);
    REQUIRE(output->fftSize() == 4);
    REQUIRE(output->binCount() == 3);
    REQUIRE(output->hasNyquistBin());

    const auto spectrum = output->spectrum();

    REQUIRE(spectrum[0].real() == Catch::Approx(0.0f));
    REQUIRE(spectrum[0].imag() == Catch::Approx(0.0f));

    REQUIRE(spectrum[1].real() == Catch::Approx(2.0f));
    REQUIRE(spectrum[1].imag() == Catch::Approx(0.0f));

    REQUIRE(spectrum[2].real() == Catch::Approx(0.0f));
    REQUIRE(spectrum[2].imag() == Catch::Approx(0.0f));
}


TEST_CASE("SignalFFT supports odd FFT sizes", "[Signal][FFT]")
{
    Signal input;

    REQUIRE(input.configure(1, 48000, 3, SignalSampleType::Float32) == SignalData::kErrNone);

    const std::array<float, 3> samples = {
        1.0f, 0.0f, 0.0f
    };

    REQUIRE(input.writeChannel(0, 0, samples) == Result::Success);

    FFTConfiguration configuration;
    configuration.size = 3;

    std::unique_ptr<Partials> output;

    REQUIRE(
        SignalFFT::forward(
            input,
            0,
            0,
            configuration,
            output
        ) == Result::Success
    );

    REQUIRE(output != nullptr);
    REQUIRE(output->fftSize() == 3);
    REQUIRE(output->binCount() == 2);
    REQUIRE_FALSE(output->hasNyquistBin());

    for (const std::complex<float>& bin : output->spectrum()) {
        REQUIRE(bin.real() == Catch::Approx(1.0f));
        REQUIRE(bin.imag() == Catch::Approx(0.0f));
    }
}


TEST_CASE("SignalFFT validates its input", "[Signal][FFT]")
{
    Signal input;

    REQUIRE(input.configure(1, 48000, 8, SignalSampleType::Float32) == SignalData::kErrNone);

    FFTConfiguration configuration;
    configuration.size = 4;

    std::unique_ptr<Partials> output;

    SECTION("rejects an invalid channel")
    {
        REQUIRE(
            SignalFFT::forward(input, 1, 0, configuration, output) ==
            Result::InvalidArgument
        );
    }

    SECTION("rejects a negative start index")
    {
        REQUIRE(
            SignalFFT::forward(input, 0, -1, configuration, output) ==
            Result::InvalidArgument
        );
    }

    SECTION("rejects a range extending beyond the signal")
    {
        REQUIRE(
            SignalFFT::forward(input, 0, 6, configuration, output) ==
            Result::InvalidArgument
        );
    }

    SECTION("rejects a zero FFT size")
    {
        configuration.size = 0;

        REQUIRE(
            SignalFFT::forward(input, 0, 0, configuration, output) ==
            Result::InvalidArgument
        );
    }

    SECTION("rejects an uninitialized signal")
    {
        Signal uninitialized;

        REQUIRE(
            SignalFFT::forward(uninitialized, 0, 0, configuration, output) ==
            Result::NotInitialized
        );
    }
}


TEST_CASE("SignalFFT preserves output on failure", "[Signal][FFT]")
{
    Signal input;

    REQUIRE(input.configure(1, 48000, 4, SignalSampleType::Float32) == SignalData::kErrNone);

    const std::array<float, 4> samples = {
        1.0f, 0.0f, -1.0f, 0.0f
    };

    REQUIRE(input.writeChannel(0, 0, samples) == Result::Success);

    std::unique_ptr<Partials> output;

    REQUIRE(Partials::create(2, output) == Result::Success);
    REQUIRE(output->setBin(0, {7.0f, 8.0f}) == Result::Success);

    Partials* originalOutput = output.get();

    FFTConfiguration configuration;
    configuration.size = 4;

    REQUIRE(
        SignalFFT::forward(
            input,
            0,
            1,
            configuration,
            output
        ) == Result::InvalidArgument
    );

    REQUIRE(output.get() == originalOutput);
    REQUIRE(output->fftSize() == 2);
    REQUIRE(output->spectrum()[0].real() == Catch::Approx(7.0f));
    REQUIRE(output->spectrum()[0].imag() == Catch::Approx(8.0f));
}



TEST_CASE("SignalFFT converts integer sample formats", "[Signal][FFT]")
{
    Signal input;

    REQUIRE(input.configure(1, 48000, 4, SignalSampleType::Int16) == SignalData::kErrNone);

    input.writeInt16(0, 0, 16384);
    input.writeInt16(0, 1, 0);
    input.writeInt16(0, 2, -16384);
    input.writeInt16(0, 3, 0);

    FFTConfiguration configuration;
    configuration.size = 4;

    std::unique_ptr<Partials> output;

    REQUIRE(
        SignalFFT::forward(
            input,
            0,
            0,
            configuration,
            output
        ) == Result::Success
    );

    REQUIRE(output != nullptr);

    const auto spectrum = output->spectrum();

    REQUIRE(spectrum[0].real() == Catch::Approx(0.0f));
    REQUIRE(spectrum[1].real() == Catch::Approx(1.0f));
    REQUIRE(spectrum[2].real() == Catch::Approx(0.0f));

    for (const std::complex<float>& bin : spectrum) {
        REQUIRE(bin.imag() == Catch::Approx(0.0f));
    }
}

} // namespace Grain::SignalTests
