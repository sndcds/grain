
#include <grain/Synth/Connector.hpp>

#include <utility>

namespace Grain::Synth {

Connector::Connector(
    std::string name,
    ConnectorType type,
    ConnectorDirection direction,
    ChannelLayout channel_layout
)
    : name_(std::move(name)),
      type_(type),
      direction_(direction),
      channel_layout_(channel_layout) {
}

auto Connector::name() const noexcept -> std::string_view {
    return name_;
}

auto Connector::type() const noexcept -> ConnectorType {
    return type_;
}

auto Connector::direction() const noexcept -> ConnectorDirection {
    return direction_;
}

auto Connector::channelLayout() const noexcept -> ChannelLayout {
    return channel_layout_;
}

auto Connector::isValid() const noexcept -> bool {
    switch (type_) {
    case ConnectorType::Audio:
        return channel_layout_ == ChannelLayout::Mono ||
               channel_layout_ == ChannelLayout::Stereo;

    case ConnectorType::Control:
        return channel_layout_ == ChannelLayout::None;

    case ConnectorType::AudioOrControl:
        return direction_ == ConnectorDirection::Input &&
               channel_layout_ == ChannelLayout::None;
    }

    return false;
}

} // namespace Grain::Synth
