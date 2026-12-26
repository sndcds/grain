#include <catch2/catch_test_macros.hpp>

#include <grain/Signal/Signal.hpp>

#include <cstdint>
#include <stdexcept>
#include <utility>

namespace Grain::SignalRegionTests {

TEST_CASE("SignalSampleRange uses inclusive sample endpoints", "[SignalRegion][Range]") {
    constexpr SignalSampleRange range{2, 4};

    STATIC_REQUIRE(range.isValid());
    STATIC_REQUIRE(range.length() == 3U);
    STATIC_REQUIRE(range.center() == 3.0);
    STATIC_REQUIRE(range.contains(2));
    STATIC_REQUIRE(range.contains(4));
    STATIC_REQUIRE_FALSE(range.contains(5));
    STATIC_REQUIRE(range.intersects({4, 8}));
    STATIC_REQUIRE_FALSE(range.intersects({5, 8}));

    constexpr auto normalized = SignalSampleRange::normalized(8, 3);
    STATIC_REQUIRE(normalized == SignalSampleRange{3, 8});
    STATIC_REQUIRE_FALSE(SignalSampleRange::normalized(-1, 4).isValid());
    STATIC_REQUIRE_FALSE(SignalSampleRange{}.isValid());
}

TEST_CASE("SignalRegion rejects invalid edits without changing its range", "[SignalRegion]") {
    SignalRegion region("A", {2, 4});

    CHECK(region.name() == "A");
    CHECK(region.setLeft(1));
    CHECK(region.range() == SignalSampleRange{1, 4});
    CHECK(region.setRight(6));
    CHECK(region.range() == SignalSampleRange{1, 6});
    CHECK(region.length() == 6U);

    CHECK_FALSE(region.setLeft(7));
    CHECK_FALSE(region.setRight(0));
    CHECK_FALSE(region.setRange({-1, 3}));
    CHECK_FALSE(region.setRange(region.range()));
    CHECK(region.range() == SignalSampleRange{1, 6});

    region.setName("Renamed");
    CHECK(region.name() == "Renamed");

    CHECK_FALSE(region.isLocked());
    region.toggleLocked();
    CHECK(region.isLocked());
    region.setLocked(false);
    CHECK_FALSE(region.isLocked());

    REQUIRE_THROWS_AS(SignalRegion("Invalid", {-1, 2}), std::invalid_argument);
    REQUIRE_THROWS_AS(SignalRegion("Invalid", {3, 2}), std::invalid_argument);
}

TEST_CASE("Signal owns regions with stable identities", "[Signal][SignalRegion]") {
    Signal signal;
    REQUIRE(signal.configure(1, 48000, 100, SignalSampleType::Float32) == SignalData::kErrNone);

    SignalRegion* first = signal.addRegion("First", 10, 19);
    SignalRegion* second = signal.addRegion("Second", {30, 39});

    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    CHECK(signal.regionCount() == 2U);
    CHECK(signal.regionAt(0) == first);
    CHECK(signal.regionAt(1) == second);
    CHECK(signal.ownsRegion(first));
    CHECK(signal.ownsRegion(second));
    CHECK(signal.addRegion("Outside", 99, 100) == nullptr);
    CHECK(signal.addRegion("Invalid", {8, 7}) == nullptr);

    Signal moved(std::move(signal));
    CHECK(signal.regionCount() == 0U);
    REQUIRE(moved.regionCount() == 2U);
    CHECK(moved.regionAt(0) == first);
    CHECK(moved.ownsRegion(first));
    CHECK(moved.ownsRegion(second));

    CHECK(moved.removeRegion(first));
    CHECK_FALSE(moved.ownsRegion(first));
    CHECK_FALSE(moved.removeRegion(first));
    CHECK(moved.regionCount() == 1U);
    CHECK(moved.removeRegionAt(0));
    CHECK(moved.regionCount() == 0U);
}

TEST_CASE("Signal sample lifetime operations define region lifetime", "[Signal][SignalRegion]") {
    Signal signal;
    REQUIRE(signal.configure(1, 48000, 100, SignalSampleType::Float32) == SignalData::kErrNone);

    SignalRegion* region = signal.addRegion("Region", 10, 19);
    REQUIRE(region != nullptr);

    signal.writeFloat(0, 10, 1.0F);
    signal.clear();
    CHECK(signal.readFloat(0, 10) == 0.0F);
    CHECK(signal.regionCount() == 1U);
    CHECK(signal.ownsRegion(region));

    REQUIRE(signal.growIfNeeded(200) == SignalData::kErrNone);
    CHECK(signal.regionAt(0) == region);

    REQUIRE(signal.configure(1, 48000, 50, SignalSampleType::Float32) == SignalData::kErrNone);
    CHECK(signal.regionCount() == 0U);

    region = signal.addRegion("Region", 10, 19);
    REQUIRE(region != nullptr);
    signal.free();
    CHECK(signal.regionCount() == 0U);
    CHECK(signal.addRegion("No data", 0, 1) == nullptr);
}

} // namespace Grain::SignalRegionTests
