#include <grain/Geometry/Bezier.hpp>
#include <grain/Geometry/BezierValueCurve.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <random>

using namespace Grain;

namespace {

void requirePoint(const Vec2d& actual, const Vec2d& expected, double margin = 1.0e-9) {
    CHECK(actual.x == Catch::Approx(expected.x).margin(margin));
    CHECK(actual.y == Catch::Approx(expected.y).margin(margin));
}

void requireSameGeometry(const Bezier& actual, const Bezier& expected) {
    constexpr std::array<double, 7> kSamples{0.0, 0.1, 0.25, 0.5, 0.75, 0.9, 1.0};
    for (const double t : kSamples) {
        requirePoint(actual.posOnCurve(t), expected.posOnCurve(t), 1.0e-7);
    }
}

} // namespace

TEST_CASE("BezierValueCurve segments use updated and limited controls", "[BezierValueCurve]") {
    BezierValueCurve curve;
    auto* first
        = curve.addPoint(0.0, 0.0, 0.0, 0.0, 2.0, 1.0, BezierValueCurvePoint::PointType::Smooth1);
    auto* second
        = curve.addPoint(10.0, 0.0, -2.0, 1.0, 0.0, 0.0, BezierValueCurvePoint::PointType::Smooth1);
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);

    first->setRight({20.0, 5.0});
    second->setLeft({-20.0, -5.0});
    requirePoint(first->right(), {20.0, 5.0});
    requirePoint(second->left(), {-20.0, -5.0});
    static_cast<void>(curve._update());

    requirePoint(first->usedRightPos(), {10.0, 2.5});
    requirePoint(second->usedLeftPos(), {0.0, -2.5});
    const Bezier segment(*first, *second);
    requirePoint(segment.pos_[0], {0.0, 0.0});
    requirePoint(segment.pos_[1], {10.0, 2.5});
    requirePoint(segment.pos_[2], {0.0, -2.5});
    requirePoint(segment.pos_[3], {10.0, 0.0});

    static_cast<void>(first->setPointType(BezierValueCurvePoint::PointType::Linear));
    static_cast<void>(second->setPointType(BezierValueCurvePoint::PointType::Linear));
    static_cast<void>(curve._update());
    const Bezier linear(*first, *second);
    requirePoint(linear.pos_[1], first->pos());
    requirePoint(linear.pos_[2], second->pos());
}

TEST_CASE(
    "Bezier point-pair construction follows the reference control selection",
    "[BezierValueCurve][Reference]"
) {
    using PointType = BezierValueCurvePoint::PointType;
    constexpr std::array<PointType, 6> kTypes{
        PointType::Linear,
        PointType::Corner,
        PointType::Left,
        PointType::Right,
        PointType::Smooth1,
        PointType::Smooth2
    };

    for (const bool vary_second : {false, true}) {
        BezierValueCurve curve;
        static_cast<void>(curve.addLinearPoint(-1.0, 0.0));
        static_cast<void>(curve.addLinearPoint(0.0, 0.0));
        static_cast<void>(curve.addLinearPoint(1.0, 0.0));
        static_cast<void>(curve.addLinearPoint(2.0, 0.0));
        auto* first = curve.mutPointAtIndex(1);
        auto* second = curve.mutPointAtIndex(2);
        REQUIRE(first != nullptr);
        REQUIRE(second != nullptr);

        for (const auto type : kTypes) {
            static_cast<void>(first->setPointType(vary_second ? PointType::Corner : type));
            static_cast<void>(second->setPointType(vary_second ? type : PointType::Corner));
            first->setLeft({-0.2, -0.3});
            first->setRight({0.25, 0.35});
            second->setLeft({-0.3, 0.2});
            second->setRight({0.2, -0.25});
            static_cast<void>(curve._update());

            const Bezier segment(*first, *second);
            const Vec2d expected_right = first->usesRightControl() ? first->usedRightPos()
                                                                      : first->pos();
            const Vec2d expected_left = second->usesLeftControl() ? second->usedLeftPos()
                                                                 : second->pos();
            requirePoint(segment.pos_[0], first->pos());
            requirePoint(segment.pos_[1], expected_right);
            requirePoint(segment.pos_[2], expected_left);
            requirePoint(segment.pos_[3], second->pos());
        }
    }
}

TEST_CASE(
    "BezierValueCurve automatic Left and Right handles keep constant model length",
    "[BezierValueCurve][Types]"
) {
    using PointType = BezierValueCurvePoint::PointType;

    auto horizontal_right_handle = [] {
        BezierValueCurve curve;
        static_cast<void>(curve.addLinearPoint(0.0, 0.0));
        static_cast<void>(curve.addPoint(2.0, 0.0, 0.0, 0.0, 0.0, 0.0, PointType::Right));
        static_cast<void>(curve.addLinearPoint(4.0, 0.0));
        static_cast<void>(curve._update());
        const auto* point = curve.pointAtIndex(1);
        REQUIRE(point != nullptr);
        return point->usedRightPos() - point->pos();
    }();

    auto vertical_right_handle = [] {
        BezierValueCurve curve;
        static_cast<void>(curve.addLinearPoint(2.0, -2.0));
        static_cast<void>(curve.addPoint(2.0, 0.0, 0.0, 0.0, 0.0, 0.0, PointType::Right));
        static_cast<void>(curve.addLinearPoint(4.0, 0.0));
        static_cast<void>(curve._update());
        const auto* point = curve.pointAtIndex(1);
        REQUIRE(point != nullptr);
        return point->usedRightPos() - point->pos();
    }();

    auto horizontal_left_handle = [] {
        BezierValueCurve curve;
        static_cast<void>(curve.addLinearPoint(0.0, 0.0));
        static_cast<void>(curve.addPoint(2.0, 0.0, 0.0, 0.0, 0.0, 0.0, PointType::Left));
        static_cast<void>(curve.addLinearPoint(4.0, 0.0));
        static_cast<void>(curve._update());
        const auto* point = curve.pointAtIndex(1);
        REQUIRE(point != nullptr);
        return point->usedLeftPos() - point->pos();
    }();

    auto vertical_left_handle = [] {
        BezierValueCurve curve;
        static_cast<void>(curve.addLinearPoint(0.0, 0.0));
        static_cast<void>(curve.addPoint(2.0, 0.0, 0.0, 0.0, 0.0, 0.0, PointType::Left));
        static_cast<void>(curve.addLinearPoint(2.0, 2.0));
        static_cast<void>(curve._update());
        const auto* point = curve.pointAtIndex(1);
        REQUIRE(point != nullptr);
        return point->usedLeftPos() - point->pos();
    }();

    CHECK(horizontal_right_handle.length() == Catch::Approx(1.0).margin(1.0e-12));
    CHECK(vertical_right_handle.length() == Catch::Approx(1.0).margin(1.0e-12));
    CHECK(horizontal_left_handle.length() == Catch::Approx(1.0).margin(1.0e-12));
    CHECK(vertical_left_handle.length() == Catch::Approx(1.0).margin(1.0e-12));
    CHECK(vertical_right_handle.x == Catch::Approx(0.0).margin(1.0e-12));
    CHECK(vertical_right_handle.y == Catch::Approx(1.0).margin(1.0e-12));
    CHECK(vertical_left_handle.x == Catch::Approx(0.0).margin(1.0e-12));
    CHECK(vertical_left_handle.y == Catch::Approx(-1.0).margin(1.0e-12));
}

TEST_CASE(
    "BezierValueCurve split preserves midpoint and segment continuity",
    "[BezierValueCurve]"
) {
    BezierValueCurve curve;
    auto* first
        = curve.addPoint(0.0, 0.0, -2.0, -1.0, 2.0, 1.0, BezierValueCurvePoint::PointType::Smooth1);
    auto* second
        = curve
              .addPoint(10.0, 0.0, -2.0, -1.0, 2.0, 1.0, BezierValueCurvePoint::PointType::Smooth1);
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    static_cast<void>(curve._update());
    const Bezier original(*first, *second);
    const Vec2d midpoint = original.posOnCurve(0.5);
    const int modification_count = curve.modificationCount();

    REQUIRE(curve.split(0, 0.5F, true));
    REQUIRE(curve.pointCount() == 3);
    CHECK(curve.modificationCount() > modification_count);
    static_cast<void>(curve._update());

    const auto* new_first = curve.pointAtIndex(0);
    const auto* middle = curve.pointAtIndex(1);
    const auto* new_last = curve.pointAtIndex(2);
    REQUIRE(new_first != nullptr);
    REQUIRE(middle != nullptr);
    REQUIRE(new_last != nullptr);
    requirePoint(middle->pos(), midpoint);
    CHECK(middle->isSelected());

    const Bezier left(*new_first, *middle);
    const Bezier right(*middle, *new_last);
    requirePoint(left.pos_[3], midpoint);
    requirePoint(right.pos_[0], midpoint);
    requirePoint(left.posOnCurve(1.0), right.posOnCurve(0.0));

    const int count_after_split = curve.pointCount();
    CHECK_FALSE(curve.split(0, std::numeric_limits<float>::quiet_NaN()));
    CHECK_FALSE(curve.split(2, 0.5F));
    CHECK(curve.pointCount() == count_after_split);

    BezierValueCurve linear;
    static_cast<void>(linear.addLinearPoint(0.0, 0.0));
    static_cast<void>(linear.addLinearPoint(10.0, 0.0));
    REQUIRE(linear.split(0, 0.25F, true));
    static_cast<void>(linear._update());
    REQUIRE(linear.pointCount() == 3);
    requirePoint(linear.pointAtIndex(1)->pos(), {2.5, 0.0});
    CHECK(linear.pointAtIndex(1)->pointType() == BezierValueCurvePoint::PointType::Linear);
}

TEST_CASE(
    "BezierValueCurve deletion honors point protection and clear updates",
    "[BezierValueCurve]"
) {
    BezierValueCurve curve;
    for (int index = 0; index < 4; ++index) {
        static_cast<void>(curve.addLinearPoint(index, index));
    }
    REQUIRE(curve.pointCount() == 4);
    static_cast<void>(curve.mutPointAtIndex(1)->setUndeletable(true));
    curve.setDecayBeginIndex(2);
    curve.selectAllPoints();

    CHECK(curve.removeSelectedPoints() == 2);
    REQUIRE(curve.pointCount() == 2);
    CHECK(curve.pointAtIndex(0)->pos().x == Catch::Approx(1.0));
    CHECK(curve.pointAtIndex(1)->pos().x == Catch::Approx(2.0));
    CHECK_FALSE(curve.removePoint(0));
    CHECK_FALSE(curve.removePoint(1));

    CHECK(curve.mutPointAtIndex(0)->setUndeletable(false));
    CHECK(curve.removePoint(0));
    REQUIRE(curve.pointCount() == 1);
    CHECK(curve.pointAtIndex(0)->pos().x == Catch::Approx(2.0));

    const int modification_count = curve.modificationCount();
    curve.clear();
    CHECK(curve.pointCount() == 0);
    CHECK(curve.modificationCount() > modification_count);
    const int empty_modification_count = curve.modificationCount();
    curve.clear();
    CHECK(curve.modificationCount() == empty_modification_count);
}

TEST_CASE(
    "BezierValueCurve split preflight preserves sampled geometry",
    "[BezierValueCurve][Split]"
) {
    BezierValueCurve curve;
    static_cast<void>(
        curve.addPoint(0.0, 0.0, -2.0, -1.0, 2.0, 1.0, BezierValueCurvePoint::PointType::Smooth1)
    );
    static_cast<void>(
        curve.addPoint(10.0, 0.0, -2.0, -1.0, 2.0, 1.0, BezierValueCurvePoint::PointType::Smooth1)
    );
    const Bezier original = curve.segmentAtIndex(0);
    constexpr float kSplit = 0.5F;
    REQUIRE(curve.canSplitSegment(0, kSplit));
    REQUIRE(curve.split(0, kSplit, true));
    static_cast<void>(curve._update());
    REQUIRE(curve.pointCount() == 3);
    const Bezier left = curve.segmentAtIndex(0);
    const Bezier right = curve.segmentAtIndex(1);
    constexpr std::array<double, 7> kSamples{0.0, 0.1, 0.25, 0.5, 0.75, 0.9, 1.0};
    for (const double u : kSamples) {
        const double split = static_cast<double>(kSplit);
        requirePoint(left.posOnCurve(u), original.posOnCurve(u * split), 1.0e-7);
        requirePoint(right.posOnCurve(u), original.posOnCurve(split + u * (1.0 - split)), 1.0e-7);
    }
}

TEST_CASE(
    "BezierValueCurve rejects unrepresentable splits before mutation",
    "[BezierValueCurve][Split]"
) {
    BezierValueCurve curve;
    static_cast<void>(
        curve.addPoint(0.0, 0.0, 0.0, 0.0, 10.0, 10.0, BezierValueCurvePoint::PointType::Smooth1)
    );
    static_cast<void>(
        curve.addPoint(10.0, 0.0, -10.0, -10.0, 0.0, 0.0, BezierValueCurvePoint::PointType::Smooth1)
    );
    const Bezier original = curve.segmentAtIndex(0);
    const int modification_count = curve.modificationCount();

    CHECK_FALSE(curve.canSplitSegment(0, 0.9F));
    CHECK_FALSE(curve.split(0, 0.9F, true));
    CHECK(curve.pointCount() == 2);
    CHECK(curve.modificationCount() == modification_count);
    const Bezier after = curve.segmentAtIndex(0);
    for (int index = 0; index <= 10; ++index) {
        const double t = index / 10.0;
        requirePoint(after.posOnCurve(t), original.posOnCurve(t));
    }
}

TEST_CASE(
    "BezierValueCurve automatic endpoint split preserves sampled geometry",
    "[BezierValueCurve][Split]"
) {
    BezierValueCurve curve;
    static_cast<void>(
        curve.addPoint(0.0, 0.0, 0.0, 0.0, 1.0, 1.0, BezierValueCurvePoint::PointType::Right)
    );
    static_cast<void>(
        curve.addPoint(1.0, 0.0, -1.0, 1.0, 0.0, 0.0, BezierValueCurvePoint::PointType::Left)
    );
    const Bezier original = curve.segmentAtIndex(0);
    Bezier expected_left;
    Bezier expected_right;
    static_cast<void>(original.split(0.5, expected_left, expected_right));

    REQUIRE(curve.canSplitSegment(0, 0.5F));
    REQUIRE(curve.split(0, 0.5F));
    REQUIRE(curve.pointCount() == 3);
    static_cast<void>(curve._update());
    CHECK(curve.pointAtIndex(0)->pointType() == BezierValueCurvePoint::PointType::Smooth1);
    CHECK(curve.pointAtIndex(2)->pointType() == BezierValueCurvePoint::PointType::Smooth1);
    requireSameGeometry(curve.segmentAtIndex(0), expected_left);
    requireSameGeometry(curve.segmentAtIndex(1), expected_right);
}

TEST_CASE(
    "BezierValueCurve automatic interior split preserves neighboring geometry",
    "[BezierValueCurve][Split]"
) {
    using PointType = BezierValueCurvePoint::PointType;
    constexpr std::array<double, 6> kX{-1.0, 0.0, 1.0, 2.0, 3.0, 4.0};
    constexpr std::array<double, 6> kY{0.0, 0.0, 1.0, -1.0, 0.0, 0.0};
    constexpr std::array<PointType, 6> kTypes{
        PointType::Linear,
        PointType::Left,
        PointType::Right,
        PointType::Left,
        PointType::Right,
        PointType::Linear
    };
    BezierValueCurve curve;
    for (std::size_t index = 0; index < kX.size(); ++index) {
        static_cast<void>(curve.addPoint(kX[index], kY[index], 0.0, 0.0, 0.0, 0.0, kTypes[index]));
    }

    std::array<Bezier, 5> original;
    for (std::size_t index = 0; index < original.size(); ++index) {
        original[index] = curve.segmentAtIndex(static_cast<std::int32_t>(index));
    }
    Bezier expected_left;
    Bezier expected_right;
    static_cast<void>(original[2].split(0.5, expected_left, expected_right));

    REQUIRE(curve.canSplitSegment(2, 0.5F));
    REQUIRE(curve.split(2, 0.5F));
    REQUIRE(curve.pointCount() == 7);
    static_cast<void>(curve._update());
    CHECK(curve.pointAtIndex(1)->pointType() == PointType::Left);
    CHECK(curve.pointAtIndex(2)->pointType() == PointType::Smooth1);
    CHECK(curve.pointAtIndex(4)->pointType() == PointType::Smooth1);
    CHECK(curve.pointAtIndex(5)->pointType() == PointType::Right);

    requireSameGeometry(curve.segmentAtIndex(0), original[0]);
    requireSameGeometry(curve.segmentAtIndex(1), original[1]);
    requireSameGeometry(curve.segmentAtIndex(2), expected_left);
    requireSameGeometry(curve.segmentAtIndex(3), expected_right);
    requireSameGeometry(curve.segmentAtIndex(4), original[3]);
    requireSameGeometry(curve.segmentAtIndex(5), original[4]);
}

TEST_CASE(
    "BezierValueCurve tiny unrepresentable split is rejected atomically",
    "[BezierValueCurve][Split]"
) {
    constexpr double kScale = 1.0e-20;
    BezierValueCurve curve;
    static_cast<void>(curve.addPoint(
        0.0,
        0.0,
        0.0,
        0.0,
        10.0 * kScale,
        10.0 * kScale,
        BezierValueCurvePoint::PointType::Smooth1
    ));
    static_cast<void>(curve.addPoint(
        10.0 * kScale,
        0.0,
        -10.0 * kScale,
        -10.0 * kScale,
        0.0,
        0.0,
        BezierValueCurvePoint::PointType::Smooth1
    ));
    const Bezier original = curve.segmentAtIndex(0);
    const int modification_count = curve.modificationCount();

    CHECK_FALSE(curve.canSplitSegment(0, 0.9F));
    CHECK_FALSE(curve.split(0, 0.9F, true));
    REQUIRE(curve.pointCount() == 2);
    CHECK(curve.modificationCount() == modification_count);
    const Bezier after = curve.segmentAtIndex(0);
    for (int index = 0; index <= 10; ++index) {
        const double t = index / 10.0;
        CHECK(after.posOnCurve(t) == original.posOnCurve(t));
    }
}

TEST_CASE(
    "BezierValueCurve lookup invalidates failures and uses linear segments",
    "[BezierValueCurve][Lookup]"
) {
    BezierValueCurve curve;
    static_cast<void>(curve.addLinearPoint(0.0, 0.0));
    static_cast<void>(curve.addLinearPoint(1.0, 1.0));
    const float initial = curve.lookup(0.5F, 32);
    REQUIRE(initial != 0.0F);
    CHECK(curve.lookup(0.5F, 0) == 0.0F);

    curve.clear();
    CHECK(curve.lookup(0.5F, 32) == 0.0F);
    static_cast<void>(curve.addLinearPoint(0.0, 0.0));
    CHECK(curve.lookup(0.5F, 32) == 0.0F);

    static_cast<void>(curve.addLinearPoint(1.0, 1.0));
    REQUIRE(curve.lookup(0.5F, 32) != 0.0F);
    REQUIRE(curve.removePoint(1));
    CHECK(curve.pointCount() == 1);
    CHECK(curve.lookup(0.5F, 32) == 0.0F);

    BezierValueCurve linearized;
    auto* first
        = linearized
              .addPoint(0.0, 0.0, 0.0, 0.0, 1.0, 1.0, BezierValueCurvePoint::PointType::Smooth1);
    auto* second
        = linearized
              .addPoint(1.0, 0.0, -1.0, 1.0, 0.0, 0.0, BezierValueCurvePoint::PointType::Smooth1);
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    REQUIRE(linearized.lookup(0.5F, 64) != 0.0F);
    static_cast<void>(first->setPointType(BezierValueCurvePoint::PointType::Linear));
    static_cast<void>(second->setPointType(BezierValueCurvePoint::PointType::Linear));
    static_cast<void>(linearized._update());
    CHECK(linearized.lookup(0.5F, 64) == Catch::Approx(0.0F).margin(1.0e-5F));
    const Bezier segment = linearized.segmentAtIndex(0);
    const Vec2d third = (second->pos() - first->pos()) * (1.0 / 3.0);
    requirePoint(segment.pos_[1], first->pos() + third);
    requirePoint(segment.pos_[2], first->pos() + third * 2.0);
}

TEST_CASE("Bezier hit finds the global closest basin", "[BezierValueCurve][Hit]") {
    const Bezier
        bezier{{301.417, 402.854}, {589.458, 346.552}, {189.549, 484.735}, {149.589, 328.964}};
    constexpr double kExpectedT = 0.5599024763796479;
    const Vec2d click = bezier.posOnCurve(kExpectedT);
    const double hit = bezier.hit(click, 6.0);
    REQUIRE(hit != std::numeric_limits<double>::max());
    CHECK(hit == Catch::Approx(kExpectedT).margin(1.0e-5));
    CHECK(bezier.posOnCurve(hit).distance(click) < 1.0e-4);
}

TEST_CASE("Bezier bounds include translated curve extrema", "[BezierValueCurve][Hit]") {
    const Bezier bezier{{10.0, 20.0}, {8.0, 19.0}, {7.0, 22.0}, {13.0, 20.0}};
    const Rectd bounds = bezier.bounds();
    CHECK(bounds.x == Catch::Approx(8.451546301053785));
    CHECK(bounds.y == Catch::Approx(19.789623230186365));
    CHECK(bounds.right() == Catch::Approx(13.0));
    CHECK(bounds.bottom() == Catch::Approx(20.70420393030746));
    const Vec2d click = bezier.posOnCurve(0.5);
    REQUIRE(bounds.contains(click));
    const double hit = bezier.hit(click, 1.0e-6);
    REQUIRE(hit != std::numeric_limits<double>::max());
    CHECK(hit == Catch::Approx(0.5).margin(1.0e-5));
}

TEST_CASE(
    "Bezier bounds and hit testing preserve large translation extrema",
    "[BezierValueCurve][Hit]"
) {
    constexpr double kX = 1.0e16;
    const Bezier bezier{{kX - 40.0, 0.0}, {kX - 14.0, 0.0}, {kX - 16.0, 0.0}, {kX - 38.0, 0.0}};
    const Vec2d click = bezier.posOnCurve(0.5);
    REQUIRE(click.x == 9999999999999980.0);
    const Rectd bounds = bezier.bounds();
    CHECK(bounds.x <= click.x);
    CHECK(bounds.right() >= click.x);
    REQUIRE(bounds.contains(click, 0.0));
    const double hit = bezier.hit(click, 0.0);
    REQUIRE(hit != std::numeric_limits<double>::max());
    CHECK(hit >= 0.0);
    CHECK(hit <= 1.0);
    CHECK(bezier.posOnCurve(hit) == click);
}

TEST_CASE(
    "Bezier bounds reconstruct outward edges for high-dynamic-range endpoints",
    "[BezierValueCurve][Hit]"
) {
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    const auto requireEndpointHits = [](const Bezier& bezier, const Rectd& bounds) {
        for (const double t : {0.0, 1.0}) {
            const Vec2d endpoint = bezier.posOnCurve(t);
            CAPTURE(t, endpoint.x, endpoint.y, bounds.x, bounds.y, bounds.right(), bounds.bottom());
            CHECK(bounds.contains(endpoint));
            REQUIRE(bounds.contains(endpoint, 0.0));
            const double hit = bezier.hit(endpoint, 0.0);
            REQUIRE(hit != std::numeric_limits<double>::max());
            CHECK(bezier.posOnCurve(hit) == endpoint);
        }
    };

    const Bezier horizontal{{1.0, 0.0}, {1.0, 0.0}, {1.0, 0.0}, {-1.0e20, 0.0}};
    const Rectd horizontal_bounds = horizontal.bounds();
    CHECK(horizontal_bounds.right() >= std::nextafter(1.0, kInfinity));
    requireEndpointHits(horizontal, horizontal_bounds);

    const Bezier vertical{{0.0, 1.0}, {0.0, 1.0}, {0.0, 1.0}, {0.0, -1.0e20}};
    const Rectd vertical_bounds = vertical.bounds();
    CHECK(vertical_bounds.bottom() >= std::nextafter(1.0, kInfinity));
    requireEndpointHits(vertical, vertical_bounds);
}

TEST_CASE("Bezier bounds contain finite endpoints at double limits", "[BezierValueCurve][Hit]") {
    constexpr double kMaximum = std::numeric_limits<double>::max();
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    const Bezier positive_x{{kMaximum, 0.0}, {kMaximum, 0.0}, {kMaximum, 0.0}, {kMaximum, 0.0}};
    const Bezier negative_x{{-kMaximum, 0.0}, {-kMaximum, 0.0}, {-kMaximum, 0.0}, {-kMaximum, 0.0}};
    const Bezier mixed_x{{-kMaximum, 0.0}, {-kMaximum, 0.0}, {kMaximum, 0.0}, {kMaximum, 0.0}};
    const Bezier positive_y{{0.0, kMaximum}, {0.0, kMaximum}, {0.0, kMaximum}, {0.0, kMaximum}};
    const Bezier negative_y{{0.0, -kMaximum}, {0.0, -kMaximum}, {0.0, -kMaximum}, {0.0, -kMaximum}};
    const Bezier mixed_y{{0.0, -kMaximum}, {0.0, -kMaximum}, {0.0, kMaximum}, {0.0, kMaximum}};

    for (const Bezier* bezier :
         {&positive_x, &negative_x, &mixed_x, &positive_y, &negative_y, &mixed_y}) {
        const Rectd bounds = bezier->bounds();
        CHECK(std::isfinite(bounds.x));
        CHECK(std::isfinite(bounds.y));
        CHECK_FALSE(std::isnan(bounds.width));
        CHECK_FALSE(std::isnan(bounds.height));
        for (const double t : {0.0, 1.0}) {
            const Vec2d endpoint = bezier->posOnCurve(t);
            CAPTURE(t, endpoint.x, endpoint.y, bounds.x, bounds.y, bounds.width, bounds.height);
            CHECK(bounds.contains(endpoint));
            CHECK(bounds.contains(endpoint, 0.0));
        }
    }

    CHECK(positive_x.bounds().right() == kInfinity);
    CHECK(negative_x.bounds().x == -kMaximum);
    CHECK(mixed_x.bounds().right() == kInfinity);
    CHECK(positive_y.bounds().bottom() == kInfinity);
    CHECK(negative_y.bounds().y == -kMaximum);
    CHECK(mixed_y.bounds().bottom() == kInfinity);
}

TEST_CASE("Bezier repeated-control evaluation stays inside its bounds", "[BezierValueCurve][Hit]") {
    constexpr double kX = 1.0e16;
    const Bezier bezier{{kX - 8.0, 0.0}, {kX - 8.0, 0.0}, {kX - 8.0, 0.0}, {kX - 10.0, 0.0}};
    const Rectd bounds = bezier.bounds();
    for (int index = 0; index <= 64; ++index) {
        const Vec2d point = bezier.posOnCurve(index / 64.0);
        CHECK(bounds.contains(point, 0.0));
    }
    const Vec2d click = bezier.posOnCurve(0.45);
    REQUIRE(bounds.contains(click, 0.0));
    const double hit = bezier.hit(click, 0.0);
    REQUIRE(hit != std::numeric_limits<double>::max());
    CHECK(bezier.posOnCurve(hit) == click);
}

TEST_CASE("Bezier bounds and hit testing preserve tiny curve extrema", "[BezierValueCurve][Hit]") {
    const Bezier bezier{{0.0, 0.0}, {1.0e-20, 2.0e-20}, {-1.0e-20, 2.0e-20}, {0.0, 0.0}};
    const Vec2d click = bezier.posOnCurve(0.5);
    const Rectd bounds = bezier.bounds();
    CHECK(bounds.width > 0.0);
    CHECK(bounds.height == Catch::Approx(1.5e-20).margin(1.0e-32));
    REQUIRE(bounds.contains(click, 0.0));
    const double hit = bezier.hit(click, 1.0e-20);
    REQUIRE(hit != std::numeric_limits<double>::max());
    CHECK(hit == Catch::Approx(0.5).margin(1.0e-5));
}

TEST_CASE(
    "BezierValueCurve extreme linear split is rejected atomically",
    "[BezierValueCurve][Split]"
) {
    constexpr double kMax = std::numeric_limits<double>::max();
    BezierValueCurve curve;
    static_cast<void>(curve.addLinearPoint(-kMax, 0.0));
    static_cast<void>(curve.addLinearPoint(kMax, 0.0));
    const Vec2d first_pos = curve.pointAtIndex(0)->pos();
    const Vec2d second_pos = curve.pointAtIndex(1)->pos();
    const int modification_count = curve.modificationCount();

    CHECK_FALSE(curve.canSplitSegment(0, 0.5F));
    CHECK_FALSE(curve.split(0, 0.5F, true));
    REQUIRE(curve.pointCount() == 2);
    CHECK(curve.modificationCount() == modification_count);
    CHECK(curve.pointAtIndex(0)->pos() == first_pos);
    CHECK(curve.pointAtIndex(1)->pos() == second_pos);
    CHECK(curve.pointAtIndex(0)->left() == Vec2d{});
    CHECK(curve.pointAtIndex(0)->right() == Vec2d{});
    CHECK(curve.pointAtIndex(1)->left() == Vec2d{});
    CHECK(curve.pointAtIndex(1)->right() == Vec2d{});
}

TEST_CASE(
    "BezierValueCurve rejects non-finite split geometry before mutation",
    "[BezierValueCurve][Split]"
) {
    constexpr double kMax = std::numeric_limits<double>::max();
    BezierValueCurve curve;
    static_cast<void>(
        curve.addPoint(-kMax, -kMax, 0.0, 0.0, 1.0, -kMax, BezierValueCurvePoint::PointType::Corner)
    );
    static_cast<void>(
        curve.addPoint(kMax, kMax, -1.0, kMax, 0.0, 0.0, BezierValueCurvePoint::PointType::Corner)
    );
    const Vec2d first_pos = curve.pointAtIndex(0)->pos();
    const Vec2d first_left = curve.pointAtIndex(0)->left();
    const Vec2d first_right = curve.pointAtIndex(0)->right();
    const Vec2d second_pos = curve.pointAtIndex(1)->pos();
    const Vec2d second_left = curve.pointAtIndex(1)->left();
    const Vec2d second_right = curve.pointAtIndex(1)->right();
    const int modification_count = curve.modificationCount();

    CHECK_FALSE(curve.canSplitSegment(0, 0.5F));
    CHECK_FALSE(curve.split(0, 0.5F, true));
    REQUIRE(curve.pointCount() == 2);
    CHECK(curve.modificationCount() == modification_count);
    CHECK(curve.pointAtIndex(0)->pos() == first_pos);
    CHECK(curve.pointAtIndex(0)->left() == first_left);
    CHECK(curve.pointAtIndex(0)->right() == first_right);
    CHECK(curve.pointAtIndex(1)->pos() == second_pos);
    CHECK(curve.pointAtIndex(1)->left() == second_left);
    CHECK(curve.pointAtIndex(1)->right() == second_right);
}

TEST_CASE("Bezier bounds enclose sampled curves across numeric scales", "[BezierValueCurve][Hit]") {
    std::mt19937_64 random(0x6b65726e656cULL);
    std::uniform_real_distribution<double> coordinate(-10.0, 10.0);
    constexpr std::array<double, 5> kScales{1.0e-20, 1.0e-10, 1.0, 1.0e10, 1.0e20};
    constexpr std::array<double, 5> kTranslations{0.0, 1.0e16, -1.0e16, 1.0e30, -1.0e30};
    for (std::size_t case_index = 0; case_index < 40; ++case_index) {
        const double scale = kScales[case_index % kScales.size()];
        const double translation
            = kTranslations[(case_index / kScales.size()) % kTranslations.size()] * scale;
        Bezier bezier;
        for (auto& point : bezier.pos_) {
            point
                = {translation + coordinate(random) * scale,
                   -translation * 0.5 + coordinate(random) * scale};
        }
        const Rectd bounds = bezier.bounds();
        for (int sample_index = 0; sample_index <= 64; ++sample_index) {
            const double t = sample_index / 64.0;
            const Vec2d point = bezier.posOnCurve(t);
            CAPTURE(case_index, sample_index, scale, translation);
            REQUIRE(std::isfinite(point.x));
            REQUIRE(std::isfinite(point.y));
            CHECK(bounds.contains(point, 0.0));
        }
    }
}

TEST_CASE(
    "BezierValueCurve point-state mementos restore data order and backpointers",
    "[BezierValueCurve][Undo]"
) {
    BezierValueCurve curve;
    static_cast<void>(curve.addLinearPoint(0.0, 1.0));
    static_cast<void>(curve.addLinearPoint(10.0, 5.0));
    REQUIRE(curve.mutPointAtIndex(0) != nullptr);
    REQUIRE(curve.mutPointAtIndex(1) != nullptr);
    static_cast<void>(curve.mutPointAtIndex(0)->setUndeletable(true));
    static_cast<void>(curve.mutPointAtIndex(0)->select());
    curve.setDecayBeginIndex(1);
    static_cast<void>(curve._update());

    const auto states = curve.capturePointStates();
    const int modification_count = curve.modificationCount();
    curve.clear();
    static_cast<void>(curve.addLinearPoint(99.0, 99.0));
    REQUIRE(curve.pointCount() == 1);

    curve.restorePointStates(states);
    CHECK(curve.modificationCount() > modification_count);
    REQUIRE(curve.pointCount() == 2);
    CHECK(curve.capturePointStates() == states);
    static_cast<void>(curve._update());
    CHECK(curve.capturePointStates() == states);
    CHECK(curve.pointAtIndex(0)->isSelected());
    CHECK_FALSE(curve.pointAtIndex(0)->isDeleteable());
    CHECK(curve.pointAtIndex(1)->isDecayBegin());

    auto reordered = states;
    std::swap(reordered[0], reordered[1]);
    curve.restorePointStates(reordered);
    static_cast<void>(curve._update());
    CHECK(curve.capturePointStates() == reordered);

    const int before_pointer_edit = curve.modificationCount();
    curve.mutPointAtIndex(0)->setY(42.0);
    CHECK(curve.modificationCount() > before_pointer_edit);
    CHECK(curve.pointAtIndex(0)->pos().y == Catch::Approx(42.0));
}

TEST_CASE(
    "BezierValueCurve setLimits clamp dragged points to the configured max",
    "[BezierValueCurve][Limits]"
) {
    BezierValueCurve curve;
    static_cast<void>(curve.addLinearPoint(10.0, 200.0));
    static_cast<void>(curve.addLinearPoint(20.0, 300.0));
    curve.setLimits(0.0, 255.0, 190.0, 410.0);
    curve.selectAllPoints();
    curve.rememberAllPoints();
    REQUIRE(curve.moveRememberedSelectedPoints({1000.0, 1000.0}));
    CHECK(curve.pointAtIndex(0)->pos().x == Catch::Approx(255.0));
    CHECK(curve.pointAtIndex(0)->pos().y == Catch::Approx(410.0));
    CHECK(curve.pointAtIndex(1)->pos().x == Catch::Approx(255.0));
    CHECK(curve.pointAtIndex(1)->pos().y == Catch::Approx(410.0));

    static_cast<void>(curve.mutPointAtIndex(0)->setHorizontalFixed(true));
    curve.rememberAllPoints();
    REQUIRE(curve.moveRememberedSelectedPoints({-1000.0, -1000.0}));
    CHECK(curve.pointAtIndex(0)->pos().x == Catch::Approx(255.0));
    CHECK(curve.pointAtIndex(0)->pos().y == Catch::Approx(190.0));
}
