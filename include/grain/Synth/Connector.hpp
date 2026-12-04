#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace Grain::Synth {

//------------------------------------------------------------------------------
//  ConnectorType
//------------------------------------------------------------------------------

enum class ConnectorType : std::uint8_t {
    Audio,
    Control,
    AudioOrControl
};

//------------------------------------------------------------------------------
//  ConnectorDirection
//------------------------------------------------------------------------------

enum class ConnectorDirection : std::uint8_t {
    Input,
    Output
};

//------------------------------------------------------------------------------
//  ChannelLayout
//------------------------------------------------------------------------------

enum class ChannelLayout : std::uint8_t {
    None,
    Mono,
    Stereo
};

//------------------------------------------------------------------------------
//  Connector
//------------------------------------------------------------------------------

class Connector {
public:
    Connector(
        std::string name,
        ConnectorType type,
        ConnectorDirection direction,
        ChannelLayout channel_layout = ChannelLayout::None
    );

    [[nodiscard]] auto name() const noexcept -> std::string_view;
    [[nodiscard]] auto type() const noexcept -> ConnectorType;
    [[nodiscard]] auto direction() const noexcept -> ConnectorDirection;
    [[nodiscard]] auto channelLayout() const noexcept -> ChannelLayout;

    [[nodiscard]] auto isValid() const noexcept -> bool;

private:
    std::string name_;
    ConnectorType type_;
    ConnectorDirection direction_;
    ChannelLayout channel_layout_;
};

} // namespace Grain::Synth
