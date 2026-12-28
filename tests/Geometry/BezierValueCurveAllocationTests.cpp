#include <grain/Geometry/BezierValueCurve.hpp>
#include <grain/UI/BezierCurveControl.hpp>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <new>
#include <vector>

namespace {

std::atomic<std::size_t> failed_allocation_size = 0;
std::atomic<std::size_t> failed_allocation_attempts = 0;
constexpr std::size_t kPointCount = 16;
constexpr int kSplitSegment = 7;
constexpr std::size_t kGrownBufferSize
    = 2 * kPointCount * sizeof(Grain::BezierValueCurvePoint);

void armAllocationFailure(std::size_t size) noexcept {
    failed_allocation_attempts.store(0, std::memory_order_relaxed);
    failed_allocation_size.store(size, std::memory_order_relaxed);
}

void disarmAllocationFailure() noexcept {
    failed_allocation_size.store(0, std::memory_order_relaxed);
}

auto makeCurve() -> std::shared_ptr<Grain::BezierValueCurve> {
    using Grain::BezierValueCurve;
    using PointType = Grain::BezierValueCurvePoint::PointType;
    constexpr std::array<double, kPointCount> kX{
        -8.0, -7.0, -6.0, -5.0, -4.0, -3.0, -2.0, -1.0,
        0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0
    };
    constexpr std::array<double, kPointCount> kY{
        0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0,
        -1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0
    };
    constexpr std::array<PointType, kPointCount> kTypes{
        PointType::Linear,
        PointType::Linear,
        PointType::Linear,
        PointType::Linear,
        PointType::Linear,
        PointType::Linear,
        PointType::Left,
        PointType::Right,
        PointType::Left,
        PointType::Right,
        PointType::Linear,
        PointType::Linear,
        PointType::Linear,
        PointType::Linear,
        PointType::Linear,
        PointType::Linear
    };

    auto curve = std::make_shared<BezierValueCurve>();
    for (std::size_t index = 0; index < kX.size(); ++index) {
        static_cast<void>(
            curve->addPoint(kX[index], kY[index], 0.0, 0.0, 0.0, 0.0, kTypes[index])
        );
    }
    static_cast<void>(curve->segmentAtIndex(kSplitSegment));
    return curve;
}

auto expectUnchanged(
    const std::shared_ptr<Grain::BezierValueCurve>& curve,
    const std::vector<Grain::BezierValueCurve::PointState>& expected,
    int expected_modification_count,
    const char* context
) -> bool {
    if (curve->pointCount() != static_cast<int>(kPointCount)
        || curve->modificationCount() != expected_modification_count
        || curve->capturePointStates() != expected) {
        std::fprintf(stderr, "%s: curve changed after allocation failure\n", context);
        return false;
    }
    return true;
}

auto testModelAllocationFailure() -> bool {
    auto curve = makeCurve();
    if (!curve->canSplitSegment(kSplitSegment, 0.5F)) {
        std::fprintf(stderr, "model: fixture cannot be split\n");
        return false;
    }
    const auto before = curve->capturePointStates();
    const int modification_count = curve->modificationCount();
    armAllocationFailure(kGrownBufferSize);
    bool threw = false;
    try {
        static_cast<void>(curve->split(kSplitSegment, 0.5F));
    } catch (const std::bad_alloc&) {
        threw = true;
    }
    disarmAllocationFailure();

    if (!threw || failed_allocation_attempts.load(std::memory_order_relaxed) != 1) {
        std::fprintf(
            stderr,
            "model: allocation fault missed (threw=%d, attempts=%zu, points=%d)\n",
            threw ? 1 : 0,
            failed_allocation_attempts.load(std::memory_order_relaxed),
            curve->pointCount()
        );
        return false;
    }
    return expectUnchanged(curve, before, modification_count, "model");
}

auto testControlAllocationFailure() -> bool {
    auto curve = makeCurve();
    if (!curve->canSplitSegment(kSplitSegment, 0.5F)) {
        std::fprintf(stderr, "control: fixture cannot be split\n");
        return false;
    }
    Grain::BezierCurveControl control{curve};
    const auto before = curve->capturePointStates();
    const int modification_count = curve->modificationCount();
    const std::size_t undo_steps = control.undoSteps();
    const std::size_t redo_steps = control.redoSteps();
    int curve_changes = 0;
    auto connection = control.curveChanged.connect([&] { ++curve_changes; });

    armAllocationFailure(kGrownBufferSize);
    bool threw = false;
    try {
        static_cast<void>(control.splitSegment(kSplitSegment, 0.5));
    } catch (const std::bad_alloc&) {
        threw = true;
    }
    disarmAllocationFailure();

    if (!threw || failed_allocation_attempts.load(std::memory_order_relaxed) != 1) {
        std::fprintf(stderr, "control: point-buffer allocation was not faulted exactly once\n");
        return false;
    }
    if (control.undoSteps() != undo_steps || control.redoSteps() != redo_steps
        || curve_changes != 0) {
        std::fprintf(stderr, "control: history or notifications changed after allocation failure\n");
        return false;
    }
    return expectUnchanged(curve, before, modification_count, "control");
}

} // namespace

auto operator new(std::size_t size) -> void* {
    const std::size_t fail_size = failed_allocation_size.load(std::memory_order_relaxed);
    if (fail_size != 0 && size == fail_size) {
        failed_allocation_attempts.fetch_add(1, std::memory_order_relaxed);
        failed_allocation_size.store(0, std::memory_order_relaxed);
        throw std::bad_alloc();
    }
    if (void* memory = std::malloc(size == 0 ? 1 : size)) {
        return memory;
    }
    throw std::bad_alloc();
}

auto operator new[](std::size_t size) -> void* {
    return ::operator new(size);
}

void operator delete(void* memory) noexcept {
    std::free(memory);
}

void operator delete[](void* memory) noexcept {
    std::free(memory);
}

void operator delete(void* memory, std::size_t) noexcept {
    std::free(memory);
}

void operator delete[](void* memory, std::size_t) noexcept {
    std::free(memory);
}

auto main() -> int {
    if (!testModelAllocationFailure() || !testControlAllocationFailure()) {
        return 1;
    }
    return 0;
}
