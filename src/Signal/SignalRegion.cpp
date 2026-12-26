#include <grain/Signal/SignalRegion.hpp>

#include <stdexcept>
#include <utility>

namespace Grain {

SignalRegion::SignalRegion(std::string name, SignalSampleRange range)
    : name_(std::move(name)), range_(range) {
    if (!range_.isValid()) {
        throw std::invalid_argument("SignalRegion requires a nonnegative inclusive sample range");
    }
}

void SignalRegion::setName(std::string name) {
    name_ = std::move(name);
}

auto SignalRegion::setRange(SignalSampleRange range) noexcept -> bool {
    if (!range.isValid() || range == range_) {
        return false;
    }

    range_ = range;
    return true;
}

auto SignalRegion::setLeft(int64_t left) noexcept -> bool {
    return setRange({left, right()});
}

auto SignalRegion::setRight(int64_t right) noexcept -> bool {
    return setRange({left(), right});
}

} // namespace Grain
