#pragma once

#include <CoreVideo/CoreVideo.h>

#include <functional>
#include <memory>

namespace Grain {

class CocoaAnimationDriver {
  public:
    explicit CocoaAnimationDriver(std::function<void()> tickCallback);

    ~CocoaAnimationDriver();

    CocoaAnimationDriver(const CocoaAnimationDriver&) = delete;
    CocoaAnimationDriver& operator=(const CocoaAnimationDriver&) = delete;

    void start();
    void stop();

    [[nodiscard]] bool isRunning() const noexcept;

    // Called by the CoreVideo / GCD callbacks.
    void scheduleTick();
    void runMainThreadTick();

  private:
    struct State;

    static void runMainThreadTickForState(const std::shared_ptr<State>& state);

    CVDisplayLinkRef display_link_ = nullptr;
    std::shared_ptr<State> state_;
};

} // namespace Grain