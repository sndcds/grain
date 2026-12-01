
#pragma once

#include <grain/Synth/AudioProcessContext.hpp>
#include <grain/Synth/AudioRenderPlan.hpp>

#include <algorithm>
#include <cstddef>
#include <span>

namespace Grain::Synth {

class AudioRenderEngine {
public:
    auto prepare(
        AudioRenderPlan& plan,
        const AudioProcessContext& context,
        std::size_t output_buffer_index
    ) -> bool {
        plan_ = nullptr;

        if (output_buffer_index >= plan.bufferCount()) {
            return false;
        }

        if (plan.buffers()[output_buffer_index].size() < context.block_size_) {
            return false;
        }

        if (!plan.prepareRuntime(context)) {
            return false;
        }

        plan_ = &plan;
        process_context_ = context;
        process_context_.block_position_ = 0;
        output_buffer_index_ = output_buffer_index;

        return true;
    }

    auto render(std::span<float> output) -> bool {
        if (plan_ == nullptr || output.size() < process_context_.block_size_) {
            return false;
        }

        plan_->process(process_context_);

        const std::span<const float> source =
            plan_->bufferView(output_buffer_index_).samples();

        std::copy_n(
            source.begin(),
            process_context_.block_size_,
            output.begin()
        );

        process_context_.block_position_ += process_context_.block_size_;

        return true;
    }

    auto renderToBuffer(std::span<float> output) -> bool {
        if (plan_ == nullptr || process_context_.block_size_ == 0) {
            return false;
        }

        if (output.size() % process_context_.block_size_ != 0) {
            return false;
        }

        for (std::size_t offset = 0;
             offset < output.size();
             offset += process_context_.block_size_) {
            if (!render(output.subspan(offset, process_context_.block_size_))) {
                return false;
            }
             }

        return true;
    }

    auto reset() -> void {
        if (plan_ == nullptr) {
            return;
        }

        plan_->reset();
        process_context_.block_position_ = 0;
    }

    auto samplePosition() const -> std::uint64_t {
        return process_context_.block_position_;
    }

private:
    AudioRenderPlan* plan_ = nullptr;
    AudioProcessContext process_context_;
    std::size_t output_buffer_index_ = 0;
};

} // namespace Grain::Synth
