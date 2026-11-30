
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
        ++processed_frames;
        last_frame_index = context.frame_index;

        return partials.scale(0.5f);
    }

    std::size_t processed_frames = 0;
    std::size_t last_frame_index = 0;
};


TEST_CASE("SpectralEffect modifies a spectrum", "[DSP][SpectralEffect]")
{
    std::unique_ptr<Partials> partials;

    REQUIRE(Partials::create(8, partials) == Result::Success);
    REQUIRE(partials->setBin(1, {4.0f, 2.0f}) == Result::Success);

    TestSpectralEffect effect;

    const SpectralContext context{
        .sample_rate = 48000.0f,
        .fft_size = 8,
        .hop_size = 2,
        .frame_index = 3,
        .frame_start_sample = 6
    };

    REQUIRE(effect.process(*partials, context) == Result::Success);

    REQUIRE(partials->spectrum()[1].real() == 2.0f);
    REQUIRE(partials->spectrum()[1].imag() == 1.0f);

    REQUIRE(effect.processed_frames == 1);
    REQUIRE(effect.last_frame_index == 3);
}

} // namespace Grain::DSP::Tests
