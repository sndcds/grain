
#include <grain/Synth/Connector.hpp>

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace Grain::Synth;

TEST_CASE(
    "Connector stores its metadata",
    "[Synth][Connector]"
) {
    Connector connector(
        "audio_in",
        ConnectorType::Audio,
        ConnectorDirection::Input,
        ChannelLayout::Stereo
    );

    REQUIRE(connector.name() == "audio_in");
    REQUIRE(connector.type() == ConnectorType::Audio);
    REQUIRE(connector.direction() == ConnectorDirection::Input);
    REQUIRE(connector.channelLayout() == ChannelLayout::Stereo);
}

TEST_CASE(
    "Control connector has no channel layout by default",
    "[Synth][Connector]"
) {
    Connector connector(
        "frequency",
        ConnectorType::Control,
        ConnectorDirection::Input
    );

    REQUIRE(connector.name() == "frequency");
    REQUIRE(connector.type() == ConnectorType::Control);
    REQUIRE(connector.direction() == ConnectorDirection::Input);
    REQUIRE(connector.channelLayout() == ChannelLayout::None);
}

TEST_CASE(
    "Connector instances have independent metadata",
    "[Synth][Connector]"
) {
    Connector audio_output(
        "audio_out",
        ConnectorType::Audio,
        ConnectorDirection::Output,
        ChannelLayout::Mono
    );

    Connector control_input(
        "gain",
        ConnectorType::Control,
        ConnectorDirection::Input
    );

    REQUIRE(audio_output.name() == "audio_out");
    REQUIRE(audio_output.type() == ConnectorType::Audio);
    REQUIRE(audio_output.direction() == ConnectorDirection::Output);
    REQUIRE(audio_output.channelLayout() == ChannelLayout::Mono);

    REQUIRE(control_input.name() == "gain");
    REQUIRE(control_input.type() == ConnectorType::Control);
    REQUIRE(control_input.direction() == ConnectorDirection::Input);
    REQUIRE(control_input.channelLayout() == ChannelLayout::None);
}

TEST_CASE(
    "Audio connector requires a channel layout",
    "[Synth][Connector]"
) {
    Connector connector(
        "audio_in",
        ConnectorType::Audio,
        ConnectorDirection::Input
    );

    REQUIRE_FALSE(connector.isValid());
}

TEST_CASE(
    "Audio connector accepts mono and stereo layouts",
    "[Synth][Connector]"
) {
    Connector mono(
        "mono",
        ConnectorType::Audio,
        ConnectorDirection::Input,
        ChannelLayout::Mono
    );

    Connector stereo(
        "stereo",
        ConnectorType::Audio,
        ConnectorDirection::Output,
        ChannelLayout::Stereo
    );

    REQUIRE(mono.isValid());
    REQUIRE(stereo.isValid());
}

TEST_CASE(
    "Control connector requires no channel layout",
    "[Synth][Connector]"
) {
    Connector control(
        "frequency",
        ConnectorType::Control,
        ConnectorDirection::Input
    );

    Connector invalid_control(
        "gain",
        ConnectorType::Control,
        ConnectorDirection::Input,
        ChannelLayout::Mono
    );

    REQUIRE(control.isValid());
    REQUIRE_FALSE(invalid_control.isValid());
}

TEST_CASE(
    "AudioOrControl connector is valid only as an input",
    "[Synth][Connector]"
) {
    Connector input(
        "Frequency",
        ConnectorType::AudioOrControl,
        ConnectorDirection::Input
    );

    Connector output(
        "Frequency",
        ConnectorType::AudioOrControl,
        ConnectorDirection::Output
    );

    Connector invalid_layout(
        "Frequency",
        ConnectorType::AudioOrControl,
        ConnectorDirection::Input,
        ChannelLayout::Mono
    );

    REQUIRE(input.isValid());
    REQUIRE_FALSE(output.isValid());
    REQUIRE_FALSE(invalid_layout.isValid());
}