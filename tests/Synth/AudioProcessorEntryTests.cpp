
#include <catch2/catch_test_macros.hpp>

#include <grain/Synth/AudioProcessorEntry.hpp>

#include <array>

namespace Grain::Synth {

TEST_CASE("AudioProcessorEntry stores processor and connections", "[Synth][AudioProcessorEntry]")
{
    class TestProcessor : public AudioProcessor {
    public:
        auto prepare(const AudioProcessContext&) -> bool override {
            return true;
        }

        auto reset() -> void override {
        }

        auto process(const AudioProcessorContext&) -> void override {
        }
    };

    TestProcessor processor;

    const std::array<AudioBufferConnection, 1> inputs {
        AudioBufferConnection {
            .connector_ = {
                .node_id_ = 10,
                .connector_id_ = 1
            },
            .buffer_index_ = 2
        }
    };

    const std::array<AudioBufferConnection, 1> outputs {
        AudioBufferConnection {
            .connector_ = {
                .node_id_ = 20,
                .connector_id_ = 3
            },
            .buffer_index_ = 5
        }
    };

    const AudioProcessorEntry entry {
        .processor_ = &processor,
        .inputs_ = inputs,
        .outputs_ = outputs
    };

    REQUIRE(entry.processor_ == &processor);

    REQUIRE(entry.inputs_.size() == 1);
    REQUIRE(entry.inputs_[0].connector_.node_id_ == 10);
    REQUIRE(entry.inputs_[0].buffer_index_ == 2);

    REQUIRE(entry.outputs_.size() == 1);
    REQUIRE(entry.outputs_[0].connector_.node_id_ == 20);
    REQUIRE(entry.outputs_[0].buffer_index_ == 5);
}


TEST_CASE("AudioProcessorEntry supports empty connections", "[Synth][AudioProcessorEntry]")
{
    const AudioProcessorEntry entry {};

    REQUIRE(entry.processor_ == nullptr);
    REQUIRE(entry.inputs_.empty());
    REQUIRE(entry.outputs_.empty());
}

} // namespace Grain::Synth
