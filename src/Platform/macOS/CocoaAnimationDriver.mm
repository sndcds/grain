#include "CocoaAnimationDriver.hpp"

#include <CoreVideo/CoreVideo.h>
#include <dispatch/dispatch.h>

#include <atomic>
#include <memory>
#include <utility>

namespace Grain {

struct CocoaAnimationDriver::State {
    explicit State(std::function<void()> tick_callback) : tick_callback(std::move(tick_callback)) {}

    std::function<void()> tick_callback;
    std::atomic_bool tick_queued{false};
    std::atomic_bool running{false};
};

namespace {

CVReturn displayLinkCallback(CVDisplayLinkRef, const CVTimeStamp*, const CVTimeStamp*,
                             CVOptionFlags, CVOptionFlags*, void* context) {
    auto* source = static_cast<CocoaAnimationDriver*>(context);

    if (source != nullptr) {
        source->scheduleTick();
    }

    return kCVReturnSuccess;
}

} // namespace

CocoaAnimationDriver::CocoaAnimationDriver(std::function<void()> tick_callback)
    : state_(std::make_shared<State>(std::move(tick_callback))) {
    CVDisplayLinkCreateWithActiveCGDisplays(&display_link_);

    if (display_link_ != nullptr) {
        CVDisplayLinkSetOutputCallback(display_link_, displayLinkCallback, this);
    }
}

CocoaAnimationDriver::~CocoaAnimationDriver() {
    stop();

    if (display_link_ != nullptr) {
        CVDisplayLinkRelease(display_link_);
        display_link_ = nullptr;
    }

    // Queued blocks retain State independently and observe running == false.
    state_.reset();
}

void CocoaAnimationDriver::start() {
    if (display_link_ == nullptr) {
        return;
    }

    bool expected = false;
    if (!state_->running.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
        return;
    }

    if (CVDisplayLinkStart(display_link_) != kCVReturnSuccess) {
        state_->running.store(false, std::memory_order_release);
    }
}

void CocoaAnimationDriver::stop() {
    const bool was_running = state_->running.exchange(false, std::memory_order_acq_rel);
    if (display_link_ == nullptr || !was_running) {
        return;
    }

    CVDisplayLinkStop(display_link_);
}

bool CocoaAnimationDriver::isRunning() const noexcept {
    return state_->running.load(std::memory_order_acquire);
}

void CocoaAnimationDriver::scheduleTick() {
    const auto state = state_;
    if (!state->running.load(std::memory_order_acquire)) {
        return;
    }

    bool expected = false;
    if (!state->tick_queued.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
        return;
    }

    dispatch_async(dispatch_get_main_queue(), ^{
      runMainThreadTickForState(state);
    });
}

void CocoaAnimationDriver::runMainThreadTickForState(const std::shared_ptr<State>& state) {
    if (state->running.load(std::memory_order_acquire) && state->tick_callback) {
        state->tick_callback();
    }

    state->tick_queued.store(false, std::memory_order_release);
}

void CocoaAnimationDriver::runMainThreadTick() {
    runMainThreadTickForState(state_);
}

} // namespace Grain
