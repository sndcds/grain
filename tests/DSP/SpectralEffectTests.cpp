
#include <catch2/catch_test_macros.hpp>

#include <grain/DSP/SpectralEffect.hpp>

#include <memory>

namespace Grain::DSP::Tests {

class TestSpectralEffect final : public SpectralEffect {
public:
    auto process(
        Partials& partials,
        const SpectralContext& context
    ) noexcept -> Result override
    {
        ++processedFrames;
        lastFrameIndex = context.frameIndex;

        return partials.scale(0.5f);
    }

    std::size_t processedFrames = 0;
    std::size_t lastFrameIndex = 0;
};


TEST_CASE("SpectralEffect modifies a spectrum", "[DSP][SpectralEffect]")
{
    std::unique_ptr<Partials> partials;

    REQUIRE(Partials::create(8, partials) == Result::Success);
    REQUIRE(partials->setBin(1, {4.0f, 2.0f}) == Result::Success);

    TestSpectralEffect effect;

    const SpectralContext context{
        .sampleRate = 48000.0f,
        .fftSize = 8,
        .hopSize = 2,
        .frameIndex = 3,
        .frameStartSample = 6
    };

    REQUIRE(effect.process(*partials, context) == Result::Success);

    REQUIRE(partials->spectrum()[1].real() == 2.0f);
    REQUIRE(partials->spectrum()[1].imag() == 1.0f);

    REQUIRE(effect.processedFrames == 1);
    REQUIRE(effect.lastFrameIndex == 3);
}

} // namespace Grain::DSP::Tests
