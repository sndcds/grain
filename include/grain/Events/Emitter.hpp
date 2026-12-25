#pragma once

#include <sigslot/signal.hpp>

#include <condition_variable>
#include <cstddef>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <utility>

namespace Grain::Events {

template <typename... Args> class Emitter {
  public:
    using Connection = sigslot::connection;
    using ScopedConnection = sigslot::scoped_connection;

    Emitter() = default;

    Emitter(const Emitter&) = delete;
    auto operator=(const Emitter&) -> Emitter& = delete;

    Emitter(Emitter&&) = delete;
    auto operator=(Emitter&&) -> Emitter& = delete;

    template <typename... ConnectArgs> [[nodiscard]] auto connect(ConnectArgs&&... args) {
        return signal_.connect(std::forward<ConnectArgs>(args)...);
    }

    void emit(Args... args) {
        signal_(args...);
    }

    void disconnectAll() {
        signal_.disconnect_all();
    }

    [[nodiscard]] auto slotCount() {
        return signal_.slot_count();
    }

  private:
    sigslot::signal_st<Args...> signal_;
};

// Copy-on-write emission permits slots to disconnect during callbacks and
// allows native accessibility adapters to marshal emissions to the main thread.
// shutdown() rejects new work and drains active calls. Producers must still be
// joined before the emitter's memory is destroyed.
template <typename... Args> class ThreadSafeEmitter {
    struct State {
        std::mutex mutex;
        std::condition_variable idle;
        std::size_t active_emissions = 0;
        bool accepting = true;
    };

    inline static thread_local const State* current_emission_ = nullptr;

  public:
    using Connection = sigslot::connection;
    using ScopedConnection = sigslot::scoped_connection;

    ThreadSafeEmitter() : state_(std::make_shared<State>()) {}
    ~ThreadSafeEmitter() {
        shutdown();
    }

    ThreadSafeEmitter(const ThreadSafeEmitter&) = delete;
    auto operator=(const ThreadSafeEmitter&) -> ThreadSafeEmitter& = delete;

    ThreadSafeEmitter(ThreadSafeEmitter&&) = delete;
    auto operator=(ThreadSafeEmitter&&) -> ThreadSafeEmitter& = delete;

    template <typename... ConnectArgs> [[nodiscard]] auto connect(ConnectArgs&&... args) {
        auto state = state_;
        std::lock_guard lock(state->mutex);
        if (!state->accepting) {
            return sigslot::connection{};
        }
        return signal_.connect(std::forward<ConnectArgs>(args)...);
    }

    void emit(Args... args) {
        auto state = state_;
        {
            std::lock_guard lock(state->mutex);
            if (!state->accepting) {
                return;
            }
            ++state->active_emissions;
        }

        const auto* previous_emission = current_emission_;
        current_emission_ = state.get();
        try {
            signal_(args...);
        } catch (...) {
            current_emission_ = previous_emission;
            completeEmission(state);
            throw;
        }
        current_emission_ = previous_emission;
        completeEmission(state);
    }

    // Stops new emissions and connections, drains active calls, then disconnects
    // slots. Calling shutdown from this emitter's own callback would deadlock or
    // destroy an active emitter, so that programmer-contract violation aborts.
    void shutdown() {
        auto state = state_;
        if (current_emission_ == state.get()) {
            std::abort();
        }

        std::unique_lock lock(state->mutex);
        state->accepting = false;
        state->idle.wait(lock, [&state]() { return state->active_emissions == 0; });
        lock.unlock();
        signal_.disconnect_all();
    }

    [[nodiscard]] auto isShutdown() const -> bool {
        auto state = state_;
        std::lock_guard lock(state->mutex);
        return !state->accepting;
    }

    void disconnectAll() {
        signal_.disconnect_all();
    }

    [[nodiscard]] auto slotCount() {
        return signal_.slot_count();
    }

  private:
    static void completeEmission(const std::shared_ptr<State>& state) {
        std::lock_guard lock(state->mutex);
        --state->active_emissions;
        if (state->active_emissions == 0) {
            state->idle.notify_all();
        }
    }

    // Declare state before signal so signal is destroyed first. Late emissions
    // during that destruction window see the shutdown gate without touching signal_.
    std::shared_ptr<State> state_;
    sigslot::signal<Args...> signal_;
};

} // namespace Grain::Events
